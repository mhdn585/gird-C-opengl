#pragma once

#include <cstdint>
#include <optional>
#include <string_view>

#include "scene/LodMode.h"

namespace cli {

/// Dimensiones de la cuadrícula introducidas por el usuario.
struct Dimensions {
    std::int64_t rows; // alto: número de filas de celdas
    std::int64_t cols; // ancho: número de columnas de celdas
};

/// Extrae un entero de un texto (con espacios alrededor). Devuelve nullopt si
/// el texto vacío, no es numérico, tiene caracteres sobrantes o desborda
/// int64. Acepta signo negativo (el rango lo valida MenuInput).
[[nodiscard]] std::optional<std::int64_t> parseInteger(std::string_view text) noexcept;

/// Resultado de interpretar la respuesta a "¿Usar grid LOD?".
enum class LodAnswer {
    Quit,     ///< 'q'/'salir': terminar el programa (sin abrir ventana).
    Invalid,  ///< No reconocido: volver a preguntar.
    Flat,     ///< Cuadrícula plana, sin LOD.
    Adaptive, ///< Cuadrícula con LOD adaptativo.
};

/// Traduce una respuesta afirmativa/negativa. Pura y testeable.
[[nodiscard]] LodAnswer parseLodAnswer(std::string_view text) noexcept;

/// Pide y valida en la terminal el alto, el ancho y el modo de la cuadrícula.
///
/// Re-pregunta ante entradas inválidas. Devuelve std::nullopt cuando el
/// usuario pide salir ('q'), se recibe EOF o una señal interrumpe la lectura;
/// el llamador debe terminar el programa en ese caso.
class MenuInput {
public:
    static constexpr std::int64_t kMinCellsPerDimension = 1;
    /// 2 billones (2e12) de celdas: tope por eje y tope de producto. Con
    /// mínimo 1 en el otro eje, ambos topes son alcanzables (1 x 2e12).
    static constexpr std::int64_t kMaxCellsPerDimension = 2'000'000'000'000LL;
    static constexpr std::int64_t kMaxTotalCells = 2'000'000'000'000LL;

    std::optional<Dimensions> readDimensions();

    /// Pregunta si la cuadrícula usará el método LOD. Se responde ANTES de
    /// crear la ventana; nullopt = salir del programa.
    std::optional<scene::LodMode> readLodMode();

    [[nodiscard]] static bool acceptable(std::int64_t value) noexcept;

    /// rows*cols <= kMaxTotalCells sin desbordar (compara por división).
    [[nodiscard]] static bool totalWithinLimits(std::int64_t rows, std::int64_t cols) noexcept;

    /// Comprueba en el MENÚ, antes de abrir la ventana, si las dimensiones y el
    /// modo elegidos son combinables:
    ///  - devuelve false (y explica por qué) si el modo plano necesitaría más
    ///    líneas de las que un buffer OpenGL puede indexar;
    ///  - devuelve true imprimiendo un aviso de memoria cuando el modo plano es
    ///    grande pero viable (el usuario pidió permitirlo).
    /// No lee stdin: se puede testear directamente.
    [[nodiscard]] static bool validateMode(std::int64_t rows, std::int64_t cols,
                                           scene::LodMode mode);

private:
    /// Lee y valida un entero; re-pregunta con `prompt` ante errores.
    /// nullopt = salir del programa (EOF, señal o palabra 'q').
    std::optional<std::int64_t> readOne(std::string_view prompt);
};

} // namespace cli
