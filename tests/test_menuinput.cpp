#include <cstdio>
#include <cstdint>
#include <optional>
#include <set>
#include <source_location>
#include <string>

#include "cli/MenuInput.h"

namespace {

int failures = 0;

/// Aserciones ejecutadas, deduplicadas por linea de codigo (un check() en un bucle
/// cuenta 1, no por iteracion).
std::set<int> assertSites;

void check(bool condition, const char* what,
           std::source_location loc = std::source_location::current()) {
    assertSites.insert(loc.line());
    if (!condition) {
        ++failures;
        std::printf("FALLO: %s\n", what);
    }
}

void checkParsed(std::string_view text, std::optional<std::int64_t> expected, const char* what,
                 std::source_location loc = std::source_location::current()) {
    assertSites.insert(loc.line());
    const auto got = cli::parseInteger(text);
    const bool ok = (got.has_value() == expected.has_value()) &&
                    (!got.has_value() || *got == *expected);
    if (!ok) {
        ++failures;
        std::printf("FALLO: %s (parseInteger(\"%s\"))\n", what, std::string(text).c_str());
    }
}

void checkLod(std::string_view text, cli::LodAnswer expected, const char* what,
              std::source_location loc = std::source_location::current()) {
    assertSites.insert(loc.line());
    const auto got = cli::parseLodAnswer(text);
    if (got != expected) {
        ++failures;
        std::printf("FALLO: parseLodAnswer(\"%s\") != esperado (%s)\n", std::string(text).c_str(),
                    what);
    }
}

} // namespace

int main() {
    using cli::LodAnswer;
    using cli::MenuInput;

    constexpr std::int64_t kMax = MenuInput::kMaxCellsPerDimension;

    // --- parseInteger: ahora de 64 bits ---
    checkParsed("42", 42, "entero simple");
    checkParsed("  7 ", 7, "espacios alrededor");
    checkParsed("-3", -3, "negativo (el rango lo valida MenuInput)");
    checkParsed("0", 0, "cero se parsea bien");
    checkParsed("", std::nullopt, "vacio invalido");
    checkParsed("   ", std::nullopt, "solo espacios invalido");
    checkParsed("abc", std::nullopt, "texto no numerico");
    checkParsed("3.5", std::nullopt, "decimal rechazado");
    checkParsed("12x", std::nullopt, "caracteres sobrantes rechazados");
    checkParsed("99999999999999999999", std::nullopt, "desbordamiento int64 rechazado");
    checkParsed("200000", 200'000, "antiguo limite sigue parseable");
    checkParsed("2000000000000", kMax, "2e12 parseable");

    // --- Rango de dimensiones: 1 .. 2e12 por eje ---
    static_assert(kMax == 2'000'000'000'000LL);
    static_assert(MenuInput::kMaxTotalCells == 2'000'000'000'000LL);
    check(MenuInput::acceptable(1), "1 es aceptable");
    check(MenuInput::acceptable(200'000), "200000 es aceptable");
    check(MenuInput::acceptable(kMax), "el maximo por dimension es aceptable");
    check(!MenuInput::acceptable(0), "0 rechazado");
    check(!MenuInput::acceptable(-5), "negativo rechazado");
    check(!MenuInput::acceptable(kMax + 1), "por encima del maximo rechazado");

    // --- Las 4 combinaciones con dimensiones vacías (el menú no admite 0 celdas) ---
    check(!MenuInput::acceptable(0) && !MenuInput::acceptable(-1), "0 y negativos no son dimensión válida");
    check(!MenuInput::totalWithinLimits(0, 0), "0x0 rechazado");
    check(!MenuInput::totalWithinLimits(0, 12), "0 filas x 12 rechazado");
    check(!MenuInput::totalWithinLimits(12, 0), "12 filas x 0 rechazado");
    check(MenuInput::totalWithinLimits(12, 12), "12x12 aceptado (control no vacío)");
    check(!MenuInput::totalWithinLimits(0, kMax), "0 x 2e12 sigue rechazado (no es 0 celdas 'válidas')");

    // --- Tope de celdas TOTALES (filas x columnas <= 2e12), sin desbordar ---
    check(MenuInput::totalWithinLimits(12, 16), "12x16 = 192 aceptable");
    check(MenuInput::totalWithinLimits(200'000, 11), "200000x11 ya no excede el nuevo tope");
    check(MenuInput::totalWithinLimits(200'000, 200'000), "200000x200000 = 4e10 aceptable");
    check(MenuInput::totalWithinLimits(1, kMax), "1 x 2e12 = 2e12 aceptable (tope justo)");
    check(MenuInput::totalWithinLimits(kMax, 1), "2e12 x 1 aceptable");
    check(MenuInput::totalWithinLimits(1'414'213, 1'414'213), "cuadrado maximo ~2e12 aceptable");
    check(!MenuInput::totalWithinLimits(1'414'214, 1'414'214), "el siguiente cuadrado se pasa");
    check(!MenuInput::totalWithinLimits(kMax, 2), "2e12 x 2 = 4e12 rechazable");
    check(!MenuInput::totalWithinLimits(kMax, kMax), "2e12 x 2e12 rechazable (sin overflow)");
    check(!MenuInput::totalWithinLimits(0, 5), "filas 0 no cuenta como total valido");

    // --- El tope de 2e12 celdas: las 4 combinaciones de ejes que lo alcanzan ---
    check(MenuInput::totalWithinLimits(1, kMax) && MenuInput::totalWithinLimits(kMax, 1),
          "1x2e12 y 2e12x1 = 2e12 celdas: validas");
    check(MenuInput::totalWithinLimits(1'000'000, 2'000'000), "1e6 x 2e6 = 2e12 celdas: valida");
    check(MenuInput::totalWithinLimits(1'414'213, 1'414'213), "1414213^2 ~= 2e12: valida");
    check(!MenuInput::totalWithinLimits(1'000'001, 2'000'000), "1000001 x 2e6 = 2.000002e12: no");
    check(!MenuInput::totalWithinLimits(1'414'214, 1'414'214), "el cuadrado siguiente: no");
    check(!MenuInput::totalWithinLimits(2, kMax), "2 x 2e12 = 4e12: no");

    // --- El mismo tope rige con LOD y sin el; lo que cambia es lo que se puede dibujar ---
    check(MenuInput::validateMode(1, kMax, scene::LodMode::Adaptive),
          "1x2e12 con LOD: el menu la acepta (se deciman las lineas)");
    check(!MenuInput::validateMode(1, kMax, scene::LodMode::Flat),
          "1x2e12 plana: el menu la corta antes de abrir la ventana");
    check(MenuInput::validateMode(1'000'000, 2'000'000, scene::LodMode::Adaptive),
          "2e12 celdas (1e6x2e6) con LOD: aceptada");
    check(MenuInput::validateMode(1'000'000, 2'000'000, scene::LodMode::Flat),
          "1e6x2e6 plana: 3e6 lineas, por debajo del corte (solo aviso)");
    check(MenuInput::validateMode(12, 16, scene::LodMode::Flat), "12x16 plana: sin avisos");
    check(MenuInput::validateMode(12, 16, scene::LodMode::Adaptive), "12x16 con LOD: ok");
    check(MenuInput::validateMode(0, 0, scene::LodMode::Flat),
          "0x0: 0 lineas, nothing que indexar (readDimensions ya rechaza 0)");

    // --- parseLodAnswer: la pregunta de modo ---
    checkLod("s", LodAnswer::Adaptive, "'s' activa el LOD");
    checkLod("S", LodAnswer::Adaptive, "'S' mayuscula");
    checkLod("si", LodAnswer::Adaptive, "'si'");
    checkLod("Sí", LodAnswer::Adaptive, "'Sí' con acento");
    checkLod("  y  ", LodAnswer::Adaptive, "'y' con espacios");
    checkLod("yes", LodAnswer::Adaptive, "'yes'");
    checkLod("n", LodAnswer::Flat, "'n' modo plano");
    checkLod("NO", LodAnswer::Flat, "'NO' mayusculas");
    checkLod("q", LodAnswer::Quit, "'q' sale del programa");
    checkLod("salir", LodAnswer::Quit, "'salir' sale");
    checkLod("", LodAnswer::Invalid, "vacio re-pregunta");
    checkLod("tal vez", LodAnswer::Invalid, "respuesta ambigua re-pregunta");
    checkLod("1", LodAnswer::Invalid, "numeros no: solo s/n");

    if (failures != 0) {
        std::printf("test_menuinput: %d fallo(s) (tras %d asserts)\n", failures,
                    static_cast<int>(assertSites.size()));
        return 1;
    }
    std::printf("test_menuinput: OK (%d asserts)\n", static_cast<int>(assertSites.size()));
    return 0;
}
