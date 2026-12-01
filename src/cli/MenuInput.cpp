#include "cli/MenuInput.h"

#include <charconv>
#include <cstdint>
#include <format>
#include <iostream>
#include <string>

#include "scene/GridLod.h"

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

/// Pasa a minúsculas ASCII (deja intactos los bytes UTF-8 de "sí").
std::string lowered(std::string_view text) {
    std::string out(text);
    for (char& c : out) {
        if (c >= 'A' && c <= 'Z') {
            c = static_cast<char>(c - 'A' + 'a');
        }
    }
    return out;
}

/// Tamaño legible de un buffer de vértices, para los mensajes del menú.
std::string humanBytes(std::int64_t bytes) {
    const double value = static_cast<double>(bytes);
    if (value >= 1'099'511'627'776.0) {
        return std::format("{:.1f} TiB", value / 1'099'511'627'776.0);
    }
    if (value >= 1'073'741'824.0) {
        return std::format("{:.1f} GiB", value / 1'073'741'824.0);
    }
    return std::format("{:.1f} MiB", value / 1'048'576.0);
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

LodAnswer parseLodAnswer(std::string_view text) noexcept {
    const std::string value = lowered(trimmed(text));
    if (value.empty()) {
        return LodAnswer::Invalid;
    }
    if (isQuitWord(value)) {
        return LodAnswer::Quit;
    }
    if (value == "s" || value == "si" || value == "sí" || value == "y" || value == "yes") {
        return LodAnswer::Adaptive;
    }
    if (value == "n" || value == "no") {
        return LodAnswer::Flat;
    }
    return LodAnswer::Invalid;
}

FillAnswer parseFillAnswer(std::string_view text) noexcept {
    const std::string value = lowered(trimmed(text));
    if (value.empty()) {
        return FillAnswer::Invalid;
    }
    if (isQuitWord(value)) {
        return FillAnswer::Quit;
    }
    if (value == "s" || value == "si" || value == "sí" || value == "y" || value == "yes") {
        return FillAnswer::On;
    }
    if (value == "n" || value == "no") {
        return FillAnswer::Off;
    }
    return FillAnswer::Invalid;
}

FillMethodAnswer parseFillMethod(std::string_view text) noexcept {
    const std::string_view value = trimmed(text);
    if (isQuitWord(value)) {
        return FillMethodAnswer::Quit;
    }
    if (value == "1") {
        return FillMethodAnswer::Click;
    }
    if (value == "2") {
        return FillMethodAnswer::Random;
    }
    return FillMethodAnswer::Invalid;
}

FillStyleAnswer parseFillStyle(std::string_view text) noexcept {
    const std::string_view value = trimmed(text);
    if (isQuitWord(value)) {
        return FillStyleAnswer::Quit;
    }
    if (value == "1") {
        return FillStyleAnswer::Mosaic;
    }
    if (value == "2") {
        return FillStyleAnswer::Dots;
    }
    return FillStyleAnswer::Invalid;
}

bool MenuInput::acceptablePercent(std::int64_t value) noexcept {
    return value >= scene::kMinFillPercent && value <= scene::kMaxFillPercent;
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

bool MenuInput::validateMode(std::int64_t rows, std::int64_t cols, scene::LodMode mode) {
    // El tope de 2e12 celdas TOTALES ya se aplico en readDimensions: rige para los
    // dos modos, con o sin LOD. Aqui solo se comprueba lo que el modo plano añade:
    // sin decimacion hay una linea por celda, y eso tiene un techo fisico.
    if (mode != scene::LodMode::Flat) {
        return true; // con LOD el numero de lineas no depende de las celdas totales
    }

    const scene::Grid grid{rows, cols};
    const std::int64_t lines = scene::flatLineCount(grid);

    if (lines > scene::kMaxLinesPerBuffer) {
        std::cout << "  Error: sin LOD serian " << lines << " lineas ("
                  << humanBytes(scene::flatGeometryBytes(lines)) << " de vertices), y un buffer\n"
                  << "         OpenGL no puede indexar mas de " << scene::kMaxLinesPerBuffer
                  << " lineas ("
                  << humanBytes(scene::flatGeometryBytes(scene::kMaxLinesPerBuffer))
                  << ").\n"
                  << "         Responde 's' para usar LOD, o reduce filas/columnas.\n";
        return false;
    }

    if (lines > scene::kFlatWarnLines) {
        std::cout << "  Aviso: sin LOD serian " << lines << " lineas ("
                  << humanBytes(scene::flatGeometryBytes(lines)) << " de vertices).\n"
                  << "         Puede tardar o agotar la memoria; con LOD se dibuja un centenar.\n"
                  << "         Se continua igualmente (Ctrl+C vuelve al menu).\n";
    }
    return true;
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

std::optional<scene::LodMode> MenuInput::readLodMode() {
    const std::string_view prompt = "Usar grid LOD";
    while (true) {
        std::cout << "  " << prompt << "? [s/n] (q sale): " << std::flush;

        std::string line;
        if (!std::getline(std::cin, line)) {
            std::cout << "\n"; // EOF (Ctrl+D) o lectura interrumpida por una señal
            return std::nullopt;
        }

        const std::string_view value = trimmed(line);
        if (value.empty()) {
            continue;
        }

        switch (parseLodAnswer(value)) {
        case LodAnswer::Adaptive:
            return scene::LodMode::Adaptive;
        case LodAnswer::Flat:
            return scene::LodMode::Flat;
        case LodAnswer::Quit:
            return std::nullopt;
        case LodAnswer::Invalid:
            std::cout << "  Error: responde 's' (usar LOD) o 'n' (cuadrícula plana).\n";
            break;
        }
    }
}

std::optional<scene::FillChoice> MenuInput::readFillChoice() {
    // 1) ¿Rellenar celdas?
    bool quiere = false;
    while (!quiere) {
        std::cout << "  ¿Rellenar celdas? [s/n] (q sale): " << std::flush;

        std::string line;
        if (!std::getline(std::cin, line)) {
            std::cout << "\n"; // EOF (Ctrl+D) o lectura interrumpida por una señal
            return std::nullopt;
        }

        switch (parseFillAnswer(line)) {
        case FillAnswer::Off:
            return scene::FillChoice{}; // mode = None
        case FillAnswer::Quit:
            return std::nullopt;
        case FillAnswer::Invalid:
            std::cout << "  Error: responde 's' (rellenar) o 'n' (sin relleno).\n";
            break;
        case FillAnswer::On:
            quiere = true;
            break;
        }
    }

    // 2) ¿Con que metodo?
    std::cout << "¿Cómo quieres rellenar las celdas? (se elige antes de abrir la ventana):\n"
                 "  - Método 1 (1): clic derecho sobre una celda la pinta; otro clic la "
                 "des-pinta.\n"
                 "  - Método 2 (2): relleno aleatorio; cada celda se rellena con la "
                 "probabilidad\n"
                 "    que indiques (un numero del 1 al 100, interpretado como %).\n";

    scene::FillChoice choice{};
    bool elegido = false;
    while (!elegido) {
        std::cout << "  Método de relleno? [1/2] (q sale): " << std::flush;

        std::string line;
        if (!std::getline(std::cin, line)) {
            std::cout << "\n";
            return std::nullopt;
        }

        switch (parseFillMethod(line)) {
        case FillMethodAnswer::Click:
            choice.mode = scene::FillMode::Click;
            elegido = true;
            break;
        case FillMethodAnswer::Random:
            choice.mode = scene::FillMode::Random;
            elegido = true;
            break;
        case FillMethodAnswer::Quit:
            return std::nullopt;
        case FillMethodAnswer::Invalid:
            std::cout << "  Error: responde '1' (clic derecho) o '2' (aleatorio).\n";
            break;
        }
    }

    // 3) Metodo aleatorio: porcentaje 1..100 (probabilidad independiente por celda).
    if (choice.mode == scene::FillMode::Random) {
        while (true) {
            std::cout << "  Porcentaje de celdas a rellenar [" << scene::kMinFillPercent << "-"
                      << scene::kMaxFillPercent << "] (q sale): " << std::flush;

            std::string line;
            if (!std::getline(std::cin, line)) {
                std::cout << "\n";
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
                continue;
            }
            if (!acceptablePercent(*parsed)) {
                std::cout << "  Error: el porcentaje debe estar entre " << scene::kMinFillPercent
                          << " y " << scene::kMaxFillPercent << ".\n";
                continue;
            }

            choice.percent = static_cast<int>(*parsed);
            choice.seed = scene::makeFillSeed();
            break;
        }
    }

    // 4) Resolucion del relleno al alejar (ambos metodos): mosaico teselado por
    // defecto, o punto de 1 px exacto con stride continuo (mas fiel de tamano,
    // mas caro: re-construye casi cada paso de zoom).
    std::cout << "¿Resolución del relleno al alejar? (se elige antes de abrir la ventana):\n"
                 "  - (1) Mosaico (por defecto): bloques teselados de 1 a 2.5 px;\n"
                 "    la geometria apenas se reconstruye al hacer zoom.\n"
                 "  - (2) Punto 1px: cada celda/bloque mide exactamente 1 px por\n"
                 "    mucho zoom out que se haga; la geometria se reconstruye\n"
                 "    practicamente en cada paso de zoom.\n";

    while (true) {
        std::cout << "  Resolución del relleno? [1/2] (q sale): " << std::flush;

        std::string line;
        if (!std::getline(std::cin, line)) {
            std::cout << "\n";
            return std::nullopt;
        }

        switch (parseFillStyle(line)) {
        case FillStyleAnswer::Mosaic:
            choice.style = scene::FillStyle::Mosaic;
            return choice;
        case FillStyleAnswer::Dots:
            choice.style = scene::FillStyle::Dots1Px;
            return choice;
        case FillStyleAnswer::Quit:
            return std::nullopt;
        case FillStyleAnswer::Invalid:
            std::cout << "  Error: responde '1' (mosaico) o '2' (punto 1px).\n";
            break;
        }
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
