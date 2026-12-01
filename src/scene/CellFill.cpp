#include "scene/CellFill.h"

#include <algorithm>
#include <cmath>
#include <random>

namespace scene {

namespace {

/// hash splitmix64 (Chris Doty-Humphrey): difusion barata y bien distribuida de
/// 64 bits; con ella `hash % 100` es esencialmente uniforme.
constexpr std::uint64_t kGold64 = 0x9e3779b97f4a7c15ULL;

std::uint64_t splitmix64(std::uint64_t x) noexcept {
    x += kGold64;
    x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
    x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
    return x ^ (x >> 31);
}

/// Hash de una celda para el conjunto de clics: mezcla las dos coordenadas
/// de 64 bits (pueden llegar a 2e12, mucho mas de 2^32, asi que no vale
/// empaquetarlas en un solo int).
std::uint64_t cellHash(std::int64_t col, std::int64_t fila) noexcept {
    const auto cx = static_cast<std::uint64_t>(col);
    const auto fy = static_cast<std::uint64_t>(fila);
    return splitmix64(cx ^ splitmix64(fy + kGold64));
}

/// Division entera hacia arriba (a >= 0, b >= 1).
std::int64_t ceilDiv(std::int64_t a, std::int64_t b) noexcept {
    return a / b + (a % b != 0 ? 1 : 0);
}

/// Primer ancla <= `from`: multiplo de `stride` cuyo bloque [a, a+stride) toca
/// `from`. Empezar en el suelo (no en `from`) garantiza que todo pixel de la
/// vista queda cubierto aunque la ancla caiga fuera del rango por la
/// izquierda/arriba.
std::int64_t firstAnchor(std::int64_t from, std::int64_t stride) noexcept {
    return (from / stride) * stride;
}

} // namespace

std::int64_t computeFillStride(double unitsPerPixel, const CellRange& visible, FillMode mode,
                               FillStyle style) noexcept {
    const bool valid = (unitsPerPixel > 0.0 && std::isfinite(unitsPerPixel));
    const double upp = valid ? unitsPerPixel : 1.0;

    std::int64_t stride;
    if (style == FillStyle::Dots1Px) {
        // Cuantizacion CONTINUA: el menor entero de bloques que cubre 1 px.
        // (Con upx basura => 1, el camino exacto.)
        stride = valid ? std::max<std::int64_t>(1, static_cast<std::int64_t>(
                                                             std::ceil(upp * kFillMinPx)))
                       : 1;
    } else {
        // Regla de pixeles mosaico: niceStep cuantiza a 1, 2, 5, 10, ... asi el
        // stride solo cambia en umbrales (estable bajo pan y en el zoom, como el
        // paso LOD de las lineas). Con stride 1 el relleno es exactamente el
        // recorrido celda a celda de siempre.
        stride = niceStep(upp * kFillMinPx);
    }

    // Regla de presupuesto (solo Random): los bloques que hay que subir deben
    // caber en kMaxFillCellsPerUpload. Si no caben, se DUPLICA el stride
    // (re-cuantizado en Mosaic, doblado puro en Dots) hasta que quepan: mejor
    // bloques grandes que negro o que una cuadricula pintada a medias. La
    // comprobacion es por DIVISION porque nCol*nFila desbordaria int64 a 2e12.
    if (mode == FillMode::Random && !isEmpty(visible)) {
        const std::int64_t nCol = visible.col1 - visible.col0 + 1;
        const std::int64_t nFila = visible.fila1 - visible.fila0 + 1;
        // Termina: con stride >= max(nCol, nFila) hay 2x2 anclas < presupuesto,
        // y el tope superior (niceStep: kStepCeiling; Dots: el propio max) lo
        // garantiza.
        while (true) {
            const std::int64_t anclasCol = ceilDiv(nCol, stride) + 1; // +1: ancla inicial antes del rango
            const std::int64_t anclasFila = ceilDiv(nFila, stride) + 1;
            if (anclasCol <= kMaxFillCellsPerUpload / anclasFila) {
                break;
            }
            stride = (style == FillStyle::Dots1Px)
                         ? stride * 2
                         : niceStep(static_cast<double>(stride) * 2.0);
        }
    }
    return stride;
}

double fillQuadWidth(double unitsPerPixel, std::int64_t stride, FillStyle style) noexcept {
    if (style == FillStyle::Mosaic) {
        return static_cast<double>(std::max<std::int64_t>(1, stride));
    }
    // Dots1Px: 1 px exactos = upx celdas de ancho. max(_, 1): con celda >= 1 px
    // (upx <= 1, stride 1) se pinta la celda COMPLETA, no un puntito dentro.
    // min(_, stride): si el presupuesto subio el stride por encima de upx, el
    // punto sigue sin solaparse con el de la ancla vecina.
    const double upp = (unitsPerPixel > 0.0 && std::isfinite(unitsPerPixel)) ? unitsPerPixel
                                                                             : 1.0;
    return std::min(static_cast<double>(std::max<std::int64_t>(1, stride)),
                    std::max(upp * kFillMinPx, 1.0));
}

std::size_t ClickFillState::PairHash::operator()(
    const std::pair<std::int64_t, std::int64_t>& p) const noexcept {
    return static_cast<std::size_t>(cellHash(p.first, p.second));
}

bool ClickFillState::toggle(std::int64_t col, std::int64_t fila) {
    const auto key = std::make_pair(col, fila);
    if (!cells_.insert(key).second) {
        cells_.erase(key); // ya estaba: des-rellenar (toggle)
        return false;
    }
    return true;
}

bool ClickFillState::filled(std::int64_t col, std::int64_t fila) const noexcept {
    return cells_.find(std::make_pair(col, fila)) != cells_.end();
}

void ClickFillState::clear() { cells_.clear(); }

bool randomFilled(std::int64_t col, std::int64_t fila, std::uint64_t seed,
                  int percent) noexcept {
    if (percent <= 0) {
        return false;
    }
    if (percent >= 100) {
        return true;
    }
    const std::uint64_t h = splitmix64(cellHash(col, fila) ^ splitmix64(seed));
    return h % 100u < static_cast<std::uint64_t>(percent);
}

std::uint64_t makeFillSeed() {
    std::random_device rd;
    // random_device puede dar 32 bits segun la libreria: se combinan dos
    // extracciones para cubrir los 64 bits de la semilla.
    const auto lo = static_cast<std::uint64_t>(rd());
    const auto hi = static_cast<std::uint64_t>(rd());
    return (hi << 32) ^ lo;
}

CellRange cellRangeFor(const Grid& grid, double x0, double y0, double x1,
                       double y1) noexcept {
    CellRange r;
    if (grid.empty()) {
        return r; // vacio: col1 < col0
    }

    const double loX = std::min(x0, x1);
    const double hiX = std::max(x0, x1);
    const double loY = std::min(y0, y1);
    const double hiY = std::max(y0, y1);

    // La celda c ocupa [c, c+1); el rectangulo toca las celdas
    // floor(lo)..ceil(hi)-1, clamp a [0, tamano-1].
    const double cols = static_cast<double>(grid.cols());
    const double rows = static_cast<double>(grid.rows());
    const double clampedLoX = std::clamp(loX, 0.0, cols);
    const double clampedHiX = std::clamp(hiX, 0.0, cols);
    const double clampedLoY = std::clamp(loY, 0.0, rows);
    const double clampedHiY = std::clamp(hiY, 0.0, rows);

    r.col0 = static_cast<std::int64_t>(std::floor(clampedLoX));
    r.col1 = std::max(r.col0, static_cast<std::int64_t>(std::ceil(clampedHiX)) - 1);
    r.fila0 = static_cast<std::int64_t>(std::floor(clampedLoY));
    r.fila1 = std::max(r.fila0, static_cast<std::int64_t>(std::ceil(clampedHiY)) - 1);

    // Si el rectangulo cae entero fuera de la grid, el clamp lo colapsa a una
    // franja de borde: marcarlo vacio comparando contra el exterior real.
    if (hiX <= 0.0 || loX >= cols || hiY <= 0.0 || loY >= rows) {
        r.col1 = r.col0 - 1; // rango vacio
        r.fila1 = r.fila0 - 1;
    }
    return r;
}

std::vector<float> buildFillGeometry(const Grid& grid, const Origin& origin,
                                    const FillChoice& choice, const ClickFillState& clicks,
                                    const CellRange& visible, std::int64_t stride,
                                    double unitsPerPixel) {
    std::vector<float> out;
    if (choice.mode == FillMode::None || grid.empty() || isEmpty(visible)) {
        return out;
    }
    const std::int64_t s = std::max<std::int64_t>(1, stride);
    // Ancho del quad segun estilo: Mosaic tesela (ancho == stride); Dots1Px
    // clava 1 px (ancho == upx celdas). En celdas, double; el clamp al borde
    // de la grid se hace en emitBlock.
    const double ancho = fillQuadWidth(unitsPerPixel, s, choice.style);

    /// Una celda o bloque -> dos triangulos CCW: v0=(col,fila),
    /// v1=(col+ancho,fila), v2=(col+ancho,fila+alto), v3=(col,fila+alto). Cada
    /// coordenada se pasa por double ANTES del float final (mismo cuidado que
    /// los bordes de GridLod: restar el origin mantiene los vertices pequenos).
    const auto emitRect = [&](std::int64_t col, std::int64_t fila, double anchoC,
                              double altoC) {
        const double cx0 = static_cast<double>(col) - origin.x;
        const double cx1 = static_cast<double>(col) + anchoC - origin.x;
        const double cy0 = static_cast<double>(fila) - origin.y;
        const double cy1 = static_cast<double>(fila) + altoC - origin.y;
        const float x0 = static_cast<float>(cx0);
        const float x1 = static_cast<float>(cx1);
        const float y0 = static_cast<float>(cy0);
        const float y1 = static_cast<float>(cy1);
        out.insert(out.end(), {x0, y0, x1, y0, x1, y1, // v0 v1 v2
                               x0, y0, x1, y1, x0, y1}); // v0 v2 v3
    };

    /// Bloque de `ancho` celdas clampeado al borde inferior-derecho de la grid:
    /// en zooms gruesos el ultimo bloque no pinta fuera del mundo.
    const auto emitBlock = [&](std::int64_t col, std::int64_t fila) {
        emitRect(col, fila, std::min(ancho, static_cast<double>(grid.cols() - col)),
                 std::min(ancho, static_cast<double>(grid.rows() - fila)));
    };

    if (choice.mode == FillMode::Click) {
        // Solo lo que marco el usuario: coste O(clics), con culling al rango.
        // Cada clic ocupa el quad del estilo (stride celdas en Mosaic, 1 px en
        // Dots): asi un clic sigue siendo visible a cualquier alejamiento (a
        // sub-pixel un quad de 1 celda parpadearia por aliasing o no
        // rasterizaria). En Mosaic los quads de clics vecinos pueden solaparse:
        // es blanco sobre blanco.
        for (const auto& [col, fila] : clicks.cells()) {
            if (col < visible.col0 || col > visible.col1 || fila < visible.fila0 ||
                fila > visible.fila1) {
                continue;
            }
            emitBlock(col, fila);
        }
        return out;
    }

    // Random agregado por bloques: se recorren las ANCLAS (multiplos absolutos
    // de `stride`) cuyos bloques TOCAN el rango visible, no solo las anclas
    // dentro de el: si no, una franja delgada de vista dentro de un bloque
    // grande quedaria negra (agujeros). Con stride 1 esto es el recorrido
    // celda a celda exacto de siempre.
    const std::int64_t colBegin = firstAnchor(visible.col0, s);
    const std::int64_t filaBegin = firstAnchor(visible.fila0, s);

    // Reserva orientativa topada (la garantia de cabida la da computeFillStride;
    // aqui solo se evitan realocaciones). Comparacion por division: un producto
    // de dimensiones desbordaria int64 a escala 2e12.
    const std::int64_t anclasCol = ceilDiv(visible.col1 - colBegin + 1, s);
    const std::int64_t anclasFila = ceilDiv(visible.fila1 - filaBegin + 1, s);
    const std::int64_t anclas =
        (anclasCol > kMaxFillCellsPerUpload / std::max<std::int64_t>(1, anclasFila))
            ? kMaxFillCellsPerUpload
            : anclasCol * anclasFila;
    out.reserve(static_cast<std::size_t>(anclas) * (choice.percent >= 50 ? 12u : 6u));

    for (std::int64_t fila = filaBegin; fila <= visible.fila1; fila += s) {
        for (std::int64_t col = colBegin; col <= visible.col1; col += s) {
            // El bloque hereda la decision de su ancla: los mismos dados de
            // siempre, muestreados mas grueso al alejar (densidad conservada).
            if (randomFilled(col, fila, choice.seed, choice.percent)) {
                emitBlock(col, fila);
            }
        }
    }
    return out;
}

} // namespace scene
