#pragma once

#include <cstdint>
#include <optional>
#include <string_view>

#include "scene/CellFill.h"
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

/// Resultado de interpretar la respuesta a "¿Rellenar celdas?".
enum class FillAnswer {
    Quit,   ///< 'q'/'salir': terminar el programa (sin abrir ventana).
    Invalid,///< No reconocido: volver a preguntar.
    Off,    ///< Sin relleno (cuadrícula como siempre).
    On,     ///< Rellenar: hay que preguntar el método.
};

/// Traduce el s/n de la pregunta de relleno. Pura y testeable.
[[nodiscard]] FillAnswer parseFillAnswer(std::string_view text) noexcept;

/// Resultado de interpretar la elección de método de relleno.
enum class FillMethodAnswer {
    Quit,
    Invalid,
    Click,  ///< Método 1: pintar con clic derecho.
    Random, ///< Método 2: relleno aleatorio con porcentaje.
};

/// Traduce '1'/'2' del menú de relleno. Pura y testeable.
[[nodiscard]] FillMethodAnswer parseFillMethod(std::string_view text) noexcept;

/// Resultado de interpretar la elección del estilo de resolución del relleno.
enum class FillStyleAnswer {
    Quit,
    Invalid,
    Mosaic, ///< Opción 1 (por defecto): bloques teselados niceStep.
    Dots,   ///< Opción 2: punto de 1 px exacto (stride continuo).
};

/// Traduce '1'/'2' de la pregunta de resolución. Pura y testeable.
[[nodiscard]] FillStyleAnswer parseFillStyle(std::string_view text) noexcept;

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

    /// Pide si se desean rellenar celdas, con qué método (1: clic derecho,
    /// 2: aleatorio con porcentaje 1-100) y con qué resolución al alejar
    /// (1: mosaico de bloques, por defecto; 2: punto de 1 px). Se responde
    /// ANTES de crear la ventana. Devuelve FillChoice con mode=None si el
    /// usuario dice 'n', y la semilla aleatoria de la sesión cuando usa el
    /// método 2. nullopt = salir del programa ('q', EOF o señal).
    std::optional<scene::FillChoice> readFillChoice();

    [[nodiscard]] static bool acceptable(std::int64_t value) noexcept;

    /// 1 <= percent <= 100 (el porcentaje del método aleatorio).
    [[nodiscard]] static bool acceptablePercent(std::int64_t value) noexcept;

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
