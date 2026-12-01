#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <unordered_set>
#include <utility>
#include <vector>

#include "scene/Grid.h"
#include "scene/GridLod.h" // Origin

namespace scene {

/// Como se rellenan (o no) las celdas de la cuadrícula durante una sesión.
///
/// Se decide en el menu, ANTES de crear la ventana, y no cambia mientras la
/// sesion dura. El relleno se dibuja con DOS TRIANGULOS por celda: la primitiva
/// GL_QUADS ya no existe en el core profile 3.3, pero (v0,v1,v2 + v0,v2,v3) con
/// orden circular coherente es exactamente el mismo quad relleno.
enum class FillMode {
    None,   ///< Sin relleno: la cuadrícula se ve igual que siempre.
    Click,  ///< El usuario pinta/despinta celdas con el boton derecho.
    Random, ///< Cada celda, con probabilidad percent/100, sale rellena (hash).
};

/// Como se escoge la primitiva de relleno cuando la celda mide menos de un
/// píxel en pantalla (estilo de resolución, elegido en el menú).
enum class FillStyle {
    /// Mosaico teselado (por defecto): stride cuantizado con niceStep y cada
    /// bloque dibujado de stride x stride celdas. Los bloques encajan sin
    /// huecos ni solapes: la densidad en pantalla es exacta y la geometría
    /// solo cambia en umbrales (pocas re-subidas). Contrapartida: un bloque
    /// puede medir hasta ~2.5 px.
    Mosaic,
    /// Punto de 1 px: stride = ceil(upx) CONTINUO y cada bloque dibujado con
    /// ancho = upx celdas (exactamente 1 px en pantalla). Contrapartidas: el
    /// ceil cambia casi en cada paso de zoom -> re-construccion y re-subida
    /// casi por clic de rueda, el patron "hierve" (las anclas se relanzan) y
    /// queda desalineado de la jerarquia x5/x25 de las lineas.
    Dots1Px,
};

/// Elección completa del usuario en el menú (método + parámetros).
struct FillChoice {
    FillMode mode = FillMode::None;
    int percent = 0;                 ///< Solo para Random: 1..100.
    std::uint64_t seed = 0;          ///< Solo para Random: semilla de la sesión.
    FillStyle style = FillStyle::Mosaic; ///< Solo con relleno: resolución al alejar.
};

/// Nombre legible del estilo de relleno, para mensajes del menú.
constexpr std::string_view fillStyleDisplayName(FillStyle style) noexcept {
    return style == FillStyle::Dots1Px ? "punto 1px" : "mosaico";
}

/// Nombre legible del modo, para mensajes del menú y de la ventana.
constexpr std::string_view fillDisplayName(FillMode mode) noexcept {
    switch (mode) {
    case FillMode::Click:
        return "clic derecho";
    case FillMode::Random:
        return "aleatorio";
    case FillMode::None:
        return "sin relleno";
    }
    return "sin relleno";
}

/// Celdas marcadas a mano con el botón derecho (método 1). La pareja (col,
/// fila) identifica la celda [col, col+1] x [fila, fila+1]. Quien llama es
/// responsable de no marcar celdas fuera de la grid (la app valida límites
/// antes de hacer toggle).
class ClickFillState {
public:
    /// Pinta la celda si estaba vacía, la vacía si estaba pintada (toggle).
    /// Devuelve el estado resultante (true = rellena).
    bool toggle(std::int64_t col, std::int64_t fila);

    [[nodiscard]] bool filled(std::int64_t col, std::int64_t fila) const noexcept;
    void clear();
    [[nodiscard]] std::size_t size() const noexcept { return cells_.size(); }
    [[nodiscard]] bool empty() const noexcept { return cells_.empty(); }

    /// Las celdas marcadas, para recorrerlas al generar geometria (culling).
    [[nodiscard]] const auto& cells() const noexcept { return cells_; }

private:
    struct PairHash {
        std::size_t operator()(const std::pair<std::int64_t, std::int64_t>& p) const noexcept;
    };
    std::unordered_set<std::pair<std::int64_t, std::int64_t>, PairHash> cells_;
};

/// Método 2: decisión determinista e independiente por celda, sin enumerar ni
/// almacenar nada: hash(col, fila, semilla) % 100 < percent. Equivale a tirar
/// un dado por celda, pero funciona hasta 2e12 celdas (O(1) memoria) y el
/// patrón es estable mientras no cambien la semilla ni el porcentaje.
[[nodiscard]] bool randomFilled(std::int64_t col, std::int64_t fila, std::uint64_t seed,
                                int percent) noexcept;

/// Semilla aleatoria de una sesión (std::random_device).
[[nodiscard]] std::uint64_t makeFillSeed();

/// Rango de celdas [col0..col1] x [fila0..fila1], inclusive por ambos lados.
/// Vacío si col1 < col0 o fila1 < fila0.
struct CellRange {
    std::int64_t col0 = 0;
    std::int64_t col1 = -1;
    std::int64_t fila0 = 0;
    std::int64_t fila1 = -1;
};

[[nodiscard]] constexpr bool isEmpty(const CellRange& r) noexcept {
    return r.col1 < r.col0 || r.fila1 < r.fila0;
}

/// Rango de celdas tocado por un rectángulo de mundo (esquinas sin ordenar;
/// clamp a la grid). floor/ceil en double: a esta escala (<= 2e12) siguen
/// siendo exactos para enteros.
[[nodiscard]] CellRange cellRangeFor(const Grid& grid, double x0, double y0, double x1,
                                     double y1) noexcept;

/// Stride de los bloques de relleno, en celdas (1 = exacto celda a celda).
///
/// El relleno NUNCA se descarta por alejar la cámara ni por tamaño de la
/// cuadrícula. Cuando la celda mide menos de kFillMinPx píxeles, o cuando el
/// rango visible no cabe en kMaxFillCellsPerUpload, las celdas se AGREGAN en
/// bloques `stride x stride` cuya celda ancla está rellena. Las anclas son
/// múltiplos ABSOLUTOS del stride: el patrón no cambia al hacer pan, solo
/// cuando cambia el stride (misma filosofía que el paso LOD de las líneas).
/// La densidad visual del patrón se conserva: las anclas son un muestreo de
/// los mismos dados de `randomFilled`.
///  - Click: solo la regla de píxeles manda (el coste es O(número de clics),
///    el presupuesto de vértices nunca lo limita).
///  - Random: regla de píxeles + subir el stride hasta que los bloques quepan
///    en kMaxFillCellsPerUpload. La comprobación es por división (un producto
///    de dimensiones desbordaría int64 a escala 2e12).
///
/// Con FillStyle::Dots1Px la cuantización es CONTINUA (ceil(upx), o doblado
/// puro si el presupuesto obliga) en vez de niceStep: el stride puede cambiar
/// en casi cada paso de zoom, y ese es el coste aceptado del punto exacto.
[[nodiscard]] std::int64_t computeFillStride(double unitsPerPixel,
                                             const CellRange& visible,
                                             FillMode mode,
                                             FillStyle style = FillStyle::Mosaic) noexcept;

/// Ancho en celdas de cada quad de relleno según el estilo:
///  - Mosaic: stride (mosaico teselado: ancho == separación entre anclas).
///  - Dots1Px: min(stride, max(upx, 1)): exactamente 1 px al alejar; con celda
///    >= 1 px se dibuja la celda entera (stride 1), y si el presupuesto subió
///    el stride por encima de upx el punto no se solapa (ancho <= stride).
[[nodiscard]] double fillQuadWidth(double unitsPerPixel, std::int64_t stride,
                                   FillStyle style) noexcept;

/// Triángulos de relleno (x0,y0,x1,y1,x2,y2,...) RELATIVOS a `origin`; cada
/// celda o bloque relleno son DOS triángulos CCW (v0=(col,fila),
/// v1=(col+ancho,fila), v2=(col+ancho,fila+alto), v3=(col,fila+alto)), con el
/// rectángulo clampeado al borde inferior-derecho de la grid. El ancho viene de
/// `fillQuadWidth` (el estilo Dots1Px necesita `unitsPerPixel`; Mosaic lo
/// ignora):
///  - Click: recorre SOLO las celdas marcadas, descartando las del rango
///    visible (barato: el número de clics). Cada una se dibuja con el ancho del
///    estilo para que un clic nunca desaparezca al alejar.
///  - Random: recorre las ANCLAS cuyos bloques tocan el rango visible (el
///    ancla de una celda visible puede quedar fuera del rango por la
///    izquierda/arriba y también se emite: todo píxel de la vista queda
///    cubierto). Coste O(celdas / stride^2) <= kMaxFillCellsPerUpload.
[[nodiscard]] std::vector<float> buildFillGeometry(const Grid& grid, const Origin& origin,
                                                   const FillChoice& choice,
                                                   const ClickFillState& clicks,
                                                   const CellRange& visible,
                                                   std::int64_t stride,
                                                   double unitsPerPixel = 1.0);

/// Tope de bloques que caben en una sola subida de relleno (protege la
/// memoria del VBO y el índice GLsizei). Con stride 1, cada bloque equivale a
/// una celda: es la unidad del presupuesto. `computeFillStride` sube el stride
/// para respetarlo; nunca se deja de dibujar por tamaño.
inline constexpr std::int64_t kMaxFillCellsPerUpload = 2'000'000;

/// Tamaño mínimo en pantalla de cada bloque de relleno. Por debajo, los
/// triángulos sub-píxel se aliasan como niebla de puntos o directamente no
/// rasterizan (los centros de píxel no los tocan): por eso se agrega.
inline constexpr double kFillMinPx = 1.0;

/// Rango de entrada del porcentaje del menú.
inline constexpr int kMinFillPercent = 1;
inline constexpr int kMaxFillPercent = 100;

} // namespace scene
