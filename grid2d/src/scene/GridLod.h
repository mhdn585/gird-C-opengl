#pragma once

#include <cstdint>
#include <vector>

#include "scene/Grid.h"

namespace scene {

/// Punto de referencia de los vértices. La geometría NO se almacena en
/// coordenadas absolutas de mundo sino relativas a este origen, porque un
/// `float` (lo que entiende la GPU) sólo tiene ~7 dígitos: a 2e12 unidades de
/// distancia del origen, dos celdas contiguas serían el mismo número. Con el
/// origen junto a la cámara, las coordenadas locales son pequeñas y cada celda
/// sigue siendo distinguible.
struct Origin {
    double x = 0.0;
    double y = 0.0;
};

/// Geometría de la cuadrícula: vértices de líneas agrupados por nivel.
///
/// Cada línea pertenece a EXACTAMENTE un nivel (prioridad super > major >
/// minor); así ningún píxel se dibuja dos veces y no hay "engrosamiento" ni
/// masa gris al solaparse. Las líneas de borde de la cuadrícula (x=0, x=cols,
/// y=0, y=rows) van siempre al nivel `super`, caigan o no en múltiplos del paso.
///
/// En modo plano (sin LOD) `step` vale 1 y TODAS las líneas caen en `super`:
/// el renderer dibuja un único draw call, todo al mismo brillo.
struct LodGeometry {
    std::int64_t step = 1; ///< Paso actual, en celdas (1, 2, 5, 10, 20, 50, ...); 0 si la
                           ///< cuadrícula no tiene celdas (geometría vacía).
    Origin origin{};      ///< Referencia de las coordenadas de los vértices.

    std::vector<float> minor; ///< Múltiplos de `step` (solo con LOD).
    std::vector<float> major; ///< Múltiplos de 5*step (excluidos de minor).
    std::vector<float> super; ///< Múltiplos de 25*step + bordes (excluidos de los otros).
};

/// Redondea `minStep` ARRIBA al entero "bonito" más cercano de la secuencia
/// 1, 2, 5, 10, 20, 50, 100, ... (nunca por debajo de 1 celda).
[[nodiscard]] std::int64_t niceStep(double minStep) noexcept;

/// Paso LOD (en celdas) tal que dos líneas consecutivas del mismo nivel estén
/// separadas al menos `minPx` píxeles en pantalla con el zoom dado, y nunca
/// menor que 1 celda (la celda es la unidad semántica definida por el usuario;
/// no se subdivide).
///
/// `unitsPerPixel` = unidades del mundo por píxel (camera.unitsPerPixel()).
[[nodiscard]] std::int64_t computeStep(double unitsPerPixel, double minPx = 12.0) noexcept;

/// Máximo de líneas por eje que el LOD acepta generar: la geometría no se
/// culla a la vista (se construye entera), así que sin este suelo un zoom
/// profundo en una cuadrícula extremadamente alargada (eje de ~2e12) pediría
/// miles de millones de vértices. El valor alinea la memoria con el presupuesto
/// que el proyecto ya acepta para el relleno (kMaxFillCellsPerUpload: ~2M de
/// primitivas, decenas de MB). El límite de índice duro lo sigue vigilando
/// kMaxLinesPerBuffer en el renderer (defensa en profundidad).
inline constexpr std::int64_t kMaxLodLinesPerAxis = 2'000'000;

/// Paso mínimo (en celdas) para que las líneas de UN eje quepan en el
/// presupuesto: extent/step + 1 <= kMaxLodLinesPerAxis. Vale 1 salvo en
/// cuadrículas extremadamente alargadas (un eje por encima de ~2e6 celdas no
/// admite ya paso 1... en la práctica, solo los ejes de miles de millones).
/// La comprobación es por división (un producto desbordaría int64 a 2e12).
[[nodiscard]] std::int64_t minStepForBudget(const Grid& grid) noexcept;

/// El paso que la geometría usa de verdad: max(computeStep, suelo de presupuesto
/// cuantizado con niceStep). ES la función de decisión de reconstrucción
/// (app::Application::needsRebuild) para que el paso observado por la app y el
/// generado por buildLodGeometry no puedan divergir al acercar de más.
[[nodiscard]] std::int64_t stepFor(const Grid& grid, double unitsPerPixel,
                                   double minPx = 12.0) noexcept;

/// Genera los vértices (x0,y0,x1,y1,...) de los tres niveles para ver la
/// cuadrícula con el zoom actual. Pura y determinista: solo depende de
/// (rows, cols, unitsPerPixel, minPx, origin).
[[nodiscard]] LodGeometry buildLodGeometry(const Grid& grid, double unitsPerPixel,
                                          const Origin& origin, double minPx = 12.0);

/// Cuadrícula plana: una línea por celda, sin decimación y sin depender del
/// zoom. Se construye UNA vez por sesión. Todas las líneas van a `super`
/// (brillo máximo) para que el aspecto sea el de la cuadrícula original.
[[nodiscard]] LodGeometry buildFlatGeometry(const Grid& grid, const Origin& origin);

/// Nº de líneas que genera el modo plano: (rows+1) horizontales + (cols+1)
/// verticales. Sirve para avisar antes de intentar subirlas a la GPU.
[[nodiscard]] std::int64_t flatLineCount(const Grid& grid) noexcept;

/// Bytes de VBO que supone ese nº de líneas (2 vértices x 2 float por línea).
constexpr std::int64_t flatGeometryBytes(std::int64_t lines) noexcept {
    return lines * 16;
}

/// A partir de este nº de líneas, el modo plano avisa de consumo de memoria.
inline constexpr std::int64_t kFlatWarnLines = 1'000'000;

/// Máximo de líneas indexables por un solo buffer OpenGL: `GLsizei` es un int32,
/// así que un VBO no puede apuntar a más de ~1.07e9 líneas de 2 vértices. Es un
/// límite de la API, no una decisión del programa.
inline constexpr std::int64_t kMaxLinesPerBuffer = (2'147'483'647LL - 1) / 2;

} // namespace scene
