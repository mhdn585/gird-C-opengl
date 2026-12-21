#include "scene/RamLayout.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace scene {

std::int64_t capacityForMemKib(std::uint64_t memTotalKib) noexcept {
    const std::uint64_t pages = memTotalKib / kPageKib;
    if (pages > static_cast<std::uint64_t>(kMaxCapacityPages)) {
        return kMaxCapacityPages;
    }
    return static_cast<std::int64_t>(pages);
}

GridDims gridDimsForCapacity(std::int64_t capacity) noexcept {
    if (capacity <= 0) {
        return {};
    }
    // ~16:9 para aprovechar la ventana 1280x720. A escala <= 2^27 el double
    // es exacto para estos enteros; se ajusta por si el ceil redondeo al reves.
    const double target = static_cast<double>(capacity) * (16.0 / 9.0);
    std::int64_t cols = static_cast<std::int64_t>(std::ceil(std::sqrt(target)));
    if (cols < 1) {
        cols = 1;
    }
    if (cols > capacity) {
        cols = capacity;
    }
    std::int64_t rows = (capacity + cols - 1) / cols;
    while (cols * rows < capacity) {  // sin desborde: <= 2^27 * 2
        ++rows;
    }
    return {cols, rows};
}

HeatRgb heatColor(double value) noexcept {
    const double v = std::clamp(value, 0.0, 1.0);
    HeatRgb c{};
    // Cuatro bandas continuas en las cotas 0.25/0.5/0.75 (azul -> cian ->
    // verde -> amarillo -> rojo). lround en vez de truncar: 0.5*4*255 debe
    // dar 255 estable, no bailar entre 254 y 255 segun la coma flotante.
    if (v < 0.25) {
        c.g = static_cast<unsigned char>(std::lround(v * 4.0 * 255.0));
        c.b = 255;
    } else if (v < 0.5) {
        c.g = 255;
        c.b = static_cast<unsigned char>(std::lround((0.5 - v) * 4.0 * 255.0));
    } else if (v < 0.75) {
        c.r = static_cast<unsigned char>(std::lround((v - 0.5) * 4.0 * 255.0));
        c.g = 255;
    } else {
        c.r = 255;
        c.g = static_cast<unsigned char>(std::lround((1.0 - v) * 4.0 * 255.0));
    }
    return c;
}

RamLayout RamLayout::build(std::vector<RamProcess> processes, std::uint64_t memTotalKib) {
    RamLayout out;
    out.capacity_ = capacityForMemKib(memTotalKib);
    out.dims_ = gridDimsForCapacity(out.capacity_);

    // Mayor PSS primero; empate -> pid menor primero (orden estable entre
    // refescos: los procesos identicos no se barajan cada segundo).
    std::sort(processes.begin(), processes.end(),
              [](const RamProcess& a, const RamProcess& b) {
                  if (a.pssKib != b.pssKib) {
                      return a.pssKib > b.pssKib;
                  }
                  return a.pid < b.pid;
              });

    if (!processes.empty()) {
        out.maxPssKib_ = processes.front().pssKib;
    }

    std::int64_t offset = 0;
    for (const auto& p : processes) {
        const std::int64_t pages = pagesFromKib(p.pssKib);
        if (pages <= 0) {
            continue;  // sub-pagina: celda 0, reflejo honesto de la realidad
        }
        if (offset >= out.capacity_) {
            ++out.dropped_;  // ya no cabe ni una celda mas
            continue;
        }
        ProcessSpan span;
        span.pid = p.pid;
        span.name = p.name;
        span.pssKib = p.pssKib;
        span.firstCell = offset;
        span.pages = std::min(pages, out.capacity_ - offset);  // recorte defensivo
        span.lastCell = offset + span.pages;
        span.color = heatColor(out.maxPssKib_ > 0
                                   ? static_cast<double>(p.pssKib) /
                                         static_cast<double>(out.maxPssKib_)
                                   : 0.0);
        offset = span.lastCell;
        out.usedPages_ += span.pages;
        out.spans_.push_back(std::move(span));
    }
    return out;
}

std::int64_t RamLayout::spanIndexAt(std::int64_t cell) const noexcept {
    if (cell < 0) {
        return -1;
    }
    // Spans ordenados por firstCell: ultimo span que empieza <= cell.
    auto it = std::upper_bound(spans_.begin(), spans_.end(), cell,
                               [](std::int64_t value, const ProcessSpan& s) {
                                   return value < s.firstCell;
                               });
    if (it == spans_.begin()) {
        return -1;
    }
    --it;
    if (cell < it->lastCell) {
        return static_cast<std::int64_t>(it - spans_.begin());
    }
    return -1;  // celda libre (hueco de redondeo: nunca lo hay, son contiguos)
}

std::vector<CellRect> spanRects(const ProcessSpan& span, const GridDims& dims) noexcept {
    std::vector<CellRect> rects;
    if (span.pages <= 0 || dims.cols <= 0 || dims.rows <= 0) {
        return rects;
    }
    const std::int64_t c = dims.cols;
    const std::int64_t first = span.firstCell;
    const std::int64_t last = span.lastCell;  // exclusivo
    // El layout rellena desde la fila SUPERIOR: la fila-0-de-layout es la
    // ultima de la grid (fila = rows-1). Esta lambda hace la inversion.
    auto filaDe = [r = dims.rows](std::int64_t filaArriba) noexcept {
        return r - 1 - filaArriba;
    };

    const std::int64_t filaTop = first / c;
    const std::int64_t filaBottom = (last - 1) / c;
    const std::int64_t colFirst = first % c;
    const std::int64_t colLast = (last - 1) % c;

    if (filaTop == filaBottom) {
        rects.push_back({colFirst, colLast, filaDe(filaTop), filaDe(filaTop)});
        return rects;
    }
    // Cabecera: primera fila, del colFirst al borde derecho.
    if (colFirst != 0) {
        rects.push_back({colFirst, c - 1, filaDe(filaTop), filaDe(filaTop)});
    }
    // Bloque central: filas completas, UN rectangulo (incluye las filas
    // superiores/enteras cuando empiezan o terminan en borde).
    const std::int64_t firstFull = (colFirst == 0) ? filaTop : filaTop + 1;
    const std::int64_t lastFull = (colLast == c - 1) ? filaBottom : filaBottom - 1;
    if (firstFull <= lastFull) {
        // Ojo con la inversion: ultima fila visual arriba = menor `fila`.
        rects.push_back({0, c - 1, filaDe(lastFull), filaDe(firstFull)});
    }
    // Pie: ultima fila, desde el borde izquierdo hasta colLast.
    if (colLast != c - 1) {
        rects.push_back({0, colLast, filaDe(filaBottom), filaDe(filaBottom)});
    }
    return rects;
}

std::vector<float> buildRamFillGeometry(const RamLayout& layout, const Origin& origin,
                                        double unitsPerPixel) {
    std::vector<float> out;
    const auto& spans = layout.spans();
    out.reserve(spans.size() * 3u * 18u);  // <=3 rects x 6 verts x 5 floats

    const double upp = unitsPerPixel > 0.0 ? unitsPerPixel : 0.0;
    // Emision del mas liviano al mas pesado: al solaparse por el clamp de 1 px
    // gana el proceso grande (lo que se pinta ultimo queda arriba).
    for (auto it = spans.rbegin(); it != spans.rend(); ++it) {
        const ProcessSpan& span = *it;
        const float r = static_cast<float>(span.color.r) / 255.0f;
        const float g = static_cast<float>(span.color.g) / 255.0f;
        const float b = static_cast<float>(span.color.b) / 255.0f;
        for (const CellRect& rect : spanRects(span, layout.dims())) {
            double x0 = static_cast<double>(rect.col0) - origin.x;
            double x1 = static_cast<double>(rect.col1 + 1) - origin.x;
            double y0 = static_cast<double>(rect.fila0) - origin.y;
            double y1 = static_cast<double>(rect.fila1 + 1) - origin.y;
            // Minimo 1 px de lado: el rectangulo sub-pixel se extiende hasta
            // upp unidades (1 px justo) y nunca desaparece al alejar.
            if (x1 - x0 < upp) {
                x1 = x0 + upp;
            }
            if (y1 - y0 < upp) {
                y1 = y0 + upp;
            }
            const auto vertex = [&](float x, float y) {
                out.insert(out.end(), {x, y, r, g, b});
            };
            // Dos triangulos CCW (v0,v1,v2 + v0,v2,v3), orden circular igual
            // que el relleno historico: GL_QUADS no existe en core 3.3.
            const auto fx0 = static_cast<float>(x0);
            const auto fx1 = static_cast<float>(x1);
            const auto fy0 = static_cast<float>(y0);
            const auto fy1 = static_cast<float>(y1);
            vertex(fx0, fy0);
            vertex(fx1, fy0);
            vertex(fx1, fy1);
            vertex(fx0, fy0);
            vertex(fx1, fy1);
            vertex(fx0, fy1);
        }
    }
    return out;
}

std::int64_t cellIndexAtWorld(const GridDims& dims, double x, double y) noexcept {
    if (dims.cols <= 0 || dims.rows <= 0) {
        return -1;
    }
    const auto col = static_cast<std::int64_t>(std::floor(x));
    const auto fila = static_cast<std::int64_t>(std::floor(y));
    if (col < 0 || fila < 0 || col >= dims.cols || fila >= dims.rows) {
        return -1;  // fuera del mundo de la cuadrícula
    }
    // Invertir la fila: la fila grid 0 es la INFERIOR; el layout cuenta desde
    // arriba, donde vive la página 0 (el proceso más pesado).
    const auto filaArriba = dims.rows - 1 - fila;
    return filaArriba * dims.cols + col;
}

} // namespace scene
