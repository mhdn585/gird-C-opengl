#pragma once

#include <cstdint>
#include <optional>
#include <string_view>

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

/// Pide y valida en la terminal el alto y el ancho de la cuadrícula.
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

    [[nodiscard]] static bool acceptable(std::int64_t value) noexcept;

    /// rows*cols <= kMaxTotalCells sin desbordar (compara por división).
    [[nodiscard]] static bool totalWithinLimits(std::int64_t rows, std::int64_t cols) noexcept;

private:
    /// Lee y valida un entero; re-pregunta con `prompt` ante errores.
    /// nullopt = salir del programa (EOF, señal o palabra 'q').
    std::optional<std::int64_t> readOne(std::string_view prompt);
};

} // namespace cli
