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

/// Elección completa del usuario en el menú (método + parámetros).
struct FillChoice {
    FillMode mode = FillMode::None;
    int percent = 0;        ///< Solo para Random: 1..100.
    std::uint64_t seed = 0; ///< Solo para Random: semilla de la sesión.
};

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

/// Triángulos de relleno (x0,y0,x1,y1,x2,y2,...) RELATIVOS a `origin`, una
/// celda = dos triángulos CCW (v0=(col,fila), v1=(col+1,fila),
/// v2=(col+1,fila+1), v3=(col,fila+1)):
///  - Click: recorre SOLO las celdas marcadas, descartando las del rango
///    visible (barato: el número de clics).
///  - Random: recorre el rango visible (culling: nunca más de lo que cabe en
///    pantalla, topado a kMaxFillCellsPerUpload).
[[nodiscard]] std::vector<float> buildFillGeometry(const Grid& grid, const Origin& origin,
                                                   const FillChoice& choice,
                                                   const ClickFillState& clicks,
                                                   const CellRange& visible);

/// Topes del relleno:
/// - Si el recorrido produce más celdas que esto, se deja de añadir (protege
///   la memoria del VBO y el índice GLsizei).
inline constexpr std::int64_t kMaxFillCellsPerUpload = 2'000'000;

/// Con más unidades del mundo por píxel, las celdas miden menos de 1 px y el
/// relleno aleatorio sería una niebla de puntos: no se dibuja (las celdas
/// marcadas a mano SÍ, porque son escasas y el usuario las pidió ver).
inline constexpr double kMaxUppForRandomFill = 1.0;

/// Rango de entrada del porcentaje del menú.
inline constexpr int kMinFillPercent = 1;
inline constexpr int kMaxFillPercent = 100;

} // namespace scene
