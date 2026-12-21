#include "cli/MenuInput.h"

#include <charconv>
#include <cstdint>
#include <iostream>
#include <string>
#include <string_view>

namespace cli {

namespace {

std::string_view trimmed(std::string_view text) {
    constexpr auto isSpace = [](char c) {
        return c == ' ' || c == '\t' || c == '\r' || c == '\n';
    };
    while (!text.empty() && isSpace(text.front())) {
        text.remove_prefix(1);
    }
    while (!text.empty() && isSpace(text.back())) {
        text.remove_suffix(1);
    }
    return text;
}

bool isQuitWord(std::string_view text) {
    return text == "q" || text == "Q" || text == "salir" || text == "Salir" ||
           text == "SALIR";
}

} // namespace

std::optional<std::int64_t> parseInteger(std::string_view text) noexcept {
    const std::string_view value = trimmed(text);
    if (value.empty()) {
        return std::nullopt;
    }

    std::int64_t parsed = 0;
    const auto [last, ec] = std::from_chars(value.data(), value.data() + value.size(), parsed);
    if (ec != std::errc{} || last != value.data() + value.size()) {
        return std::nullopt; // no numérico, parcial (p.ej. "3.5") o desbordado
    }
    return parsed;
}

bool MenuInput::acceptable(std::int64_t value) noexcept {
    return value >= kMinCellsPerDimension && value <= kMaxCellsPerDimension;
}

bool MenuInput::totalWithinLimits(std::int64_t rows, std::int64_t cols) noexcept {
    if (rows < kMinCellsPerDimension || cols < kMinCellsPerDimension) {
        return false;
    }
    // Division en vez de producto: rows*cols con 2e12 x 2e12 desbordaria int64.
    return rows <= kMaxTotalCells / cols;
}

std::optional<Dimensions> MenuInput::readDimensions() {
    while (true) {
        const std::string_view rowsPrompt = "Altura  (filas de celdas)";
        const std::string_view colsPrompt = "Ancho   (columnas de celdas)";
        std::cout << "  " << rowsPrompt << " [1-" << kMaxCellsPerDimension << "]: "
                  << std::flush;
        const auto rows = readOne(rowsPrompt);
        if (!rows) {
            return std::nullopt;
        }

        std::cout << "  " << colsPrompt << " [1-" << kMaxCellsPerDimension << "]: "
                  << std::flush;
        const auto cols = readOne(colsPrompt);
        if (!cols) {
            return std::nullopt;
        }

        if (!totalWithinLimits(*rows, *cols)) {
            std::cout << "  Error: " << *rows << " x " << *cols
                      << " pasa del máximo de " << kMaxTotalCells
                      << " celdas totales (filas x columnas). Prueba con valores menores.\n";
            continue;
        }

        return Dimensions{*rows, *cols};
    }
}

std::optional<std::int64_t> MenuInput::readOne(std::string_view prompt) {
    const auto reprompt = [&prompt, this] {
        std::cout << "  " << prompt << " [1-" << kMaxCellsPerDimension << "]: " << std::flush;
    };

    while (true) {
        std::string line;
        if (!std::getline(std::cin, line)) {
            std::cout << "\n"; // EOF (Ctrl+D) o lectura interrumpida por una señal
            return std::nullopt;
        }

        const std::string_view value = trimmed(line);
        if (value.empty()) {
            continue;
        }
        if (isQuitWord(value)) {
            return std::nullopt;
        }

        const auto parsed = parseInteger(value);
        if (!parsed) {
            std::cout << "  Error: '" << value << "' no es un entero válido.\n";
            reprompt();
            continue;
        }
        if (!acceptable(*parsed)) {
            std::cout << "  Error: debe estar entre " << kMinCellsPerDimension << " y "
                      << kMaxCellsPerDimension << ".\n";
            reprompt();
            continue;
        }
        return parsed;
    }
}

} // namespace cli
