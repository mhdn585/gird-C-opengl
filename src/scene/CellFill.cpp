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

} // namespace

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
                                    const CellRange& visible) {
    std::vector<float> out;
    if (choice.mode == FillMode::None || grid.empty() || isEmpty(visible)) {
        return out;
    }

    /// Una celda -> dos triangulos CCW: v0=(col,fila), v1=(col+1,fila),
    /// v2=(col+1,fila+1), v3=(col,fila+1). Cada coordenada se pasa por double
    /// ANTES del float final (mismo cuidado que los bordes de GridLod).
    const auto emitCell = [&](std::int64_t col, std::int64_t fila) {
        const double cx0 = static_cast<double>(col) - origin.x;
        const double cx1 = static_cast<double>(col + 1) - origin.x;
        const double cy0 = static_cast<double>(fila) - origin.y;
        const double cy1 = static_cast<double>(fila + 1) - origin.y;
        const float x0 = static_cast<float>(cx0);
        const float x1 = static_cast<float>(cx1);
        const float y0 = static_cast<float>(cy0);
        const float y1 = static_cast<float>(cy1);
        out.insert(out.end(), {x0, y0, x1, y0, x1, y1, // v0 v1 v2
                               x0, y0, x1, y1, x0, y1}); // v0 v2 v3
    };

    if (choice.mode == FillMode::Click) {
        // Solo lo que marco el usuario: coste O(clics), con culling al rango.
        for (const auto& [col, fila] : clicks.cells()) {
            if (col < visible.col0 || col > visible.col1 || fila < visible.fila0 ||
                fila > visible.fila1) {
                continue;
            }
            emitCell(col, fila);
        }
        return out;
    }

    // Random: el rango visible puede ser enorme en terminos absolutos; si no
    // cabe en el presupuesto, NO se dibuja niebla a medias (agujeros): mejor
    // nada (ocurre solo con pantallas gigantes a celda ~1px).
    const double w = static_cast<double>(visible.col1 - visible.col0) + 1.0;
    const double h = static_cast<double>(visible.fila1 - visible.fila0) + 1.0;
    if (w * h > static_cast<double>(kMaxFillCellsPerUpload)) {
        return out;
    }

    out.reserve(static_cast<std::size_t>(choice.percent >= 50 ? w * h * 6 : w * h * 3));
    for (std::int64_t fila = visible.fila0; fila <= visible.fila1; ++fila) {
        for (std::int64_t col = visible.col0; col <= visible.col1; ++col) {
            if (randomFilled(col, fila, choice.seed, choice.percent)) {
                emitCell(col, fila);
            }
        }
    }
    return out;
}

} // namespace scene
