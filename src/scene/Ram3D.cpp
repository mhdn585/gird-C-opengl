#include "scene/Ram3D.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace scene {

double alturaMaxima(const GridDims& dims) noexcept {
    const std::int64_t menor = std::min(dims.cols, dims.rows);
    if (menor <= 0) {
        return 0.0;
    }
    return kFraccionHMax * static_cast<double>(menor);
}

std::vector<double> alturasProcesos(const RamLayout& layout) {
    const auto& spans = layout.spans();
    std::vector<double> alturas;
    if (spans.empty() || layout.maxPssKib() == 0) {
        return alturas;
    }
    const double hMax = alturaMaxima(layout.dims());
    const double hMin = kFraccionHorquilla * hMax;
    alturas.reserve(spans.size());
    for (const ProcessSpan& span : spans) {
        // v = pss/max: el mismo escalar que construyo span.color (heatColor).
        const double v = static_cast<double>(span.pssKib) /
                         static_cast<double>(layout.maxPssKib());
        alturas.push_back(hMin + std::clamp(v, 0.0, 1.0) * (hMax - hMin));
    }
    return alturas;
}

namespace {

/// Anade un quad (v0, v1, v2, v3) como dos triangulos CCW (v0,v1,v2 +
/// v0,v2,v3) con color rgb 0-255, en el formato 3D de 6 floats/vertice.
/// La normal apunta hacia donde se recorre el contorno en sentido antihorario:
/// GL_QUADS no existe en core 3.3, mismo patron que el relleno 2D.
void pushQuad(std::vector<float>& out,
              const std::array<float, 3>& v0, const std::array<float, 3>& v1,
              const std::array<float, 3>& v2, const std::array<float, 3>& v3,
              const std::array<float, 3>& rgb) {
    out.insert(out.end(), {v0[0], v0[1], v0[2], rgb[0], rgb[1], rgb[2]});
    out.insert(out.end(), {v1[0], v1[1], v1[2], rgb[0], rgb[1], rgb[2]});
    out.insert(out.end(), {v2[0], v2[1], v2[2], rgb[0], rgb[1], rgb[2]});
    out.insert(out.end(), {v0[0], v0[1], v0[2], rgb[0], rgb[1], rgb[2]});
    out.insert(out.end(), {v2[0], v2[1], v2[2], rgb[0], rgb[1], rgb[2]});
    out.insert(out.end(), {v3[0], v3[1], v3[2], rgb[0], rgb[1], rgb[2]});
}

/// Color 0-255 del span a floats 0-1.
std::array<float, 3> rgbDel(const ProcessSpan& span) {
    return {static_cast<float>(span.color.r) / 255.0f,
            static_cast<float>(span.color.g) / 255.0f,
            static_cast<float>(span.color.b) / 255.0f};
}

/// Esquinas del rect de celdas en coords centradas (relativas a `origin`):
/// x0 = col0 - origin.x, x1 = col1 + 1 - origin.x (inclusive + 1 = borde).
struct Esquinas {
    float x0, x1, y0, y1;
};

Esquinas esquinasDel(const CellRect& rect, const Origin& origin) {
    return {static_cast<float>(static_cast<double>(rect.col0) - origin.x),
            static_cast<float>(static_cast<double>(rect.col1 + 1) - origin.x),
            static_cast<float>(static_cast<double>(rect.fila0) - origin.y),
            static_cast<float>(static_cast<double>(rect.fila1 + 1) - origin.y)};
}

} // namespace

std::vector<float> buildRamSuelo3D(const RamLayout& layout, const Origin& origin) {
    std::vector<float> out;
    const auto& spans = layout.spans();
    out.reserve(spans.size() * 3u * 6u * 6u);  // <=3 rects x 6 verts x 6 floats
    // Del mas liviano al mas pesado (simetria con el builder 2D; en 3D da
    // igual: el depth test resuelve la visibilidad, no el orden de emision).
    for (auto it = spans.rbegin(); it != spans.rend(); ++it) {
        const ProcessSpan& span = *it;
        const auto rgb = rgbDel(span);
        for (const CellRect& rect : spanRects(span, layout.dims())) {
            const auto [x0, x1, y0, y1] = esquinasDel(rect, origin);
            pushQuad(out, {x0, y0, 0.0f}, {x1, y0, 0.0f}, {x1, y1, 0.0f}, {x0, y1, 0.0f}, rgb);
        }
    }
    return out;
}

std::vector<float> buildRamPrismas3D(const RamLayout& layout,
                                     const std::vector<double>& alturas,
                                     const Origin& origin, double progreso) {
    std::vector<float> out;
    const auto& spans = layout.spans();
    if (progreso <= 0.0 || alturas.empty() || spans.empty()) {
        return out;
    }
    const double p = std::clamp(progreso, 0.0, 1.0);
    out.reserve(spans.size() * 3u * 30u * 6u);  // <=3 rects x 30 verts x 6 floats
    for (std::size_t i = 0; i < spans.size(); ++i) {
        const ProcessSpan& span = spans[i];
        const double h = i < alturas.size() ? alturas[i] * p : 0.0;
        if (h <= 0.0) {
            continue;
        }
        const auto rgb = rgbDel(span);
        const float fh = static_cast<float>(h);
        const std::array<float, 3> lateral{rgb[0] * static_cast<float>(kSombraLateral),
                                           rgb[1] * static_cast<float>(kSombraLateral),
                                           rgb[2] * static_cast<float>(kSombraLateral)};
        for (const CellRect& rect : spanRects(span, layout.dims())) {
            const auto [x0, x1, y0, y1] = esquinasDel(rect, origin);
            // Ordenes CCW vistas desde fuera (normal = +Z arriba, ±X, ±Y):
            // top (x0,y0)->(x1,y0)->(x1,y1)->(x0,y1) a z = h; sin bottom (lo
            // tapa el suelo); laterales con z de 0 a h en el orden derivado
            // para cada cara. test_ram3d comprueba las normales.
            pushQuad(out, {x0, y0, fh}, {x1, y0, fh}, {x1, y1, fh}, {x0, y1, fh}, rgb);
            pushQuad(out, {x1, y0, 0.0f}, {x1, y1, 0.0f}, {x1, y1, fh}, {x1, y0, fh}, lateral);
            pushQuad(out, {x0, y0, 0.0f}, {x0, y0, fh}, {x0, y1, fh}, {x0, y1, 0.0f}, lateral);
            pushQuad(out, {x0, y1, 0.0f}, {x0, y1, fh}, {x1, y1, fh}, {x1, y1, 0.0f}, lateral);
            pushQuad(out, {x0, y0, 0.0f}, {x1, y0, 0.0f}, {x1, y0, fh}, {x0, y0, fh}, lateral);
        }
    }
    return out;
}

} // namespace scene
