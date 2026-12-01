#include "scene/GridLod.h"

#include <algorithm>
#include <cmath>

namespace scene {

namespace {

/// Tope practico: por encima de el, la cuadricula ya es solo sus bordes. Coincide
/// con el maximo de celdas totales admitidas (cli::MenuInput).
constexpr std::int64_t kStepCeiling = 2'000'000'000'000LL;

constexpr double kRelEps = 1e-9;

/// Coordenada local (relativa al origen de rebasing) de una posicion de mundo.
float local(std::int64_t world, const Origin& origin, bool onX) noexcept {
    return static_cast<float>(static_cast<double>(world) - (onX ? origin.x : origin.y));
}

/// Anade una linea completa a `out`: vertical en x=`pos` recorriendo 0..length,
/// u horizontal en y=`pos` recorriendo 0..length. Las cuatro componentes se
/// expresan relativas a `origin`.
void insertLine(std::vector<float>& out, bool vertical, std::int64_t pos, std::int64_t length,
                const Origin& origin) {
    const float fixed = local(pos, origin, vertical);
    const float start = local(0, origin, !vertical);
    const float end = local(length, origin, !vertical);
    if (vertical) {
        out.insert(out.end(), {fixed, start, fixed, end});
    } else {
        out.insert(out.end(), {start, fixed, end, fixed});
    }
}

/// Reparte las lineas de un eje en los tres niveles.
///
/// `extent` es el tamano del eje recorrido (0..extent) y `length` el de la
/// linea dibujada en el otro eje. Reglas:
///  - multiples de 25*step -> super; multiples de 5*step -> major; resto -> minor;
///  - la posicion final (`extent`, el borde de la cuadricula) SIEMPRE va a super;
///  - cada posicion cae en un unico nivel (prioridad super > major > minor).
void addAxis(std::vector<float>& minor, std::vector<float>& major, std::vector<float>& super,
             bool vertical, std::int64_t extent, std::int64_t length, std::int64_t step,
             const Origin& origin) {
    const std::int64_t s5 = 5 * step;   // step <= 2e12 => 25*step <= 5e13, cabe con holgura
    const std::int64_t s25 = 25 * step;

    for (std::int64_t pos = 0; pos <= extent; pos += step) {
        if (pos == extent || pos % s25 == 0) {
            insertLine(super, vertical, pos, length, origin);
        } else if (pos % s5 == 0) {
            insertLine(major, vertical, pos, length, origin);
        } else {
            insertLine(minor, vertical, pos, length, origin);
        }
    }

    // Borde del extremo cuando no cae en un multiplo del paso.
    if (extent % step != 0) {
        insertLine(super, vertical, extent, length, origin);
    }
}

} // namespace

std::int64_t niceStep(double minStep) noexcept {
    if (!(minStep > 1.0) || std::isnan(minStep)) {
        return 1;
    }
    if (minStep > static_cast<double>(kStepCeiling)) {
        return kStepCeiling;
    }

    // Potencia de 10 mas grande con base*10 <= minStep. Se obtiene por
    // multiplicacion entera (log10/pow pierden exactitud cerca de 1e12).
    std::int64_t base = 1;
    while (static_cast<double>(base) * 10.0 <= minStep && base <= kStepCeiling / 10) {
        base *= 10;
    }

    const double f = minStep / static_cast<double>(base); // en (1, 10]
    std::int64_t mantissa;
    if (f <= 1.0 + kRelEps) {
        mantissa = 1;
    } else if (f <= 2.0 + kRelEps) {
        mantissa = 2;
    } else if (f <= 5.0 + kRelEps) {
        mantissa = 5;
    } else {
        mantissa = 10;
    }

    const std::int64_t step = base * mantissa;
    return std::min(step, kStepCeiling);
}

std::int64_t computeStep(double unitsPerPixel, double minPx) noexcept {
    if (!(unitsPerPixel > 0.0) || !std::isfinite(unitsPerPixel) || !(minPx > 0.0)) {
        return 1;
    }
    // minPx * upp = celdas minimas para respetar el espaciado en pantalla;
    // la celda (1) es el piso: no se subdivide al acercar.
    return niceStep(std::max(1.0, unitsPerPixel * minPx));
}

std::int64_t minStepForBudget(const Grid& grid) noexcept {
    const std::int64_t extent = std::max(grid.rows(), grid.cols());
    if (extent <= kMaxLodLinesPerAxis) {
        return 1; // el peor caso (paso 1) ya cabe: ni se hace la division
    }
    // Techo entero de extent / presupuesto, por division (nunca multiplicar:
    // extent puede llegar a 2e12).
    return extent / kMaxLodLinesPerAxis + (extent % kMaxLodLinesPerAxis ? 1 : 0);
}

std::int64_t stepFor(const Grid& grid, double unitsPerPixel, double minPx) noexcept {
    // El suelo de presupuesto se cuantiza con niceStep para respetar la
    // secuencia 1, 2, 5, 10, ... del LOD (y que niveles 5x/25x sigan alineados).
    return std::max(computeStep(unitsPerPixel, minPx), niceStep(minStepForBudget(grid)));
}

LodGeometry buildLodGeometry(const Grid& grid, double unitsPerPixel, const Origin& origin,
                             double minPx) {
    LodGeometry geometry;
    geometry.origin = origin;
    if (grid.empty()) {
        geometry.step = 0; // sin celdas: no hay ninguna linea que dibujar
        return geometry;
    }
    // stepFor (no computeStep a secas): con el suelo de acercamiento de la
    // camara, un zoom profundo podria pedir paso 1 en un eje de miles de
    // millones de celdas; el presupuesto del buffer impone el minimo.
    geometry.step = stepFor(grid, unitsPerPixel, minPx);
    const std::int64_t step = geometry.step;

    const auto floatsFor = [step](std::int64_t extent) {
        return static_cast<std::size_t>(extent / step + 2) * 4u;
    };
    geometry.minor.reserve(floatsFor(grid.cols()) + floatsFor(grid.rows()));
    geometry.major.reserve(floatsFor(grid.cols() / 5 + 2) + floatsFor(grid.rows() / 5 + 2));
    geometry.super.reserve(8u * 4u);

    // Lineas verticales: x recorre 0..cols y cada linea mide rows de alto.
    addAxis(geometry.minor, geometry.major, geometry.super, /*vertical=*/true, grid.cols(),
            grid.rows(), step, origin);
    // Lineas horizontales: y recorre 0..rows y cada linea mide cols de ancho.
    addAxis(geometry.minor, geometry.major, geometry.super, /*vertical=*/false, grid.rows(),
            grid.cols(), step, origin);
    return geometry;
}

LodGeometry buildFlatGeometry(const Grid& grid, const Origin& origin) {
    LodGeometry geometry;
    geometry.origin = origin;
    if (grid.empty()) {
        geometry.step = 0; // sin celdas: geometria vacia, no una celda inventada
        return geometry;
    }
    geometry.step = 1; // sin LOD: la celda es siempre la unidad dibujada

    const auto floatsFor = [](std::int64_t lines) {
        return static_cast<std::size_t>(lines) * 4u;
    };
    geometry.super.reserve(floatsFor(grid.cols() + 1) + floatsFor(grid.rows() + 1));

    for (std::int64_t x = 0; x <= grid.cols(); ++x) {
        insertLine(geometry.super, /*vertical=*/true, x, grid.rows(), origin);
    }
    for (std::int64_t y = 0; y <= grid.rows(); ++y) {
        insertLine(geometry.super, /*vertical=*/false, y, grid.cols(), origin);
    }
    return geometry;
}

std::int64_t flatLineCount(const Grid& grid) noexcept {
    if (grid.empty()) {
        return 0; // sin celdas no hay lineas: (rows+1) horizontales + (cols+1) verticales
    }
    return grid.rows() + grid.cols() + 2;
}

} // namespace scene
