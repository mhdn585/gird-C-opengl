#include <cstdint>
#include <cstdio>
#include <set>
#include <source_location>
#include <vector>

#include "scene/RamLayout.h"

namespace {

int failures = 0;
std::set<int> assertSites;

void check(bool condition, const char* what,
           std::source_location loc = std::source_location::current()) {
    assertSites.insert(loc.line());
    if (!condition) {
        ++failures;
        std::printf("FALLO: %s\n", what);
    }
}

void checkColor(double v, unsigned char r, unsigned char g, unsigned char b,
                const char* what,
                std::source_location loc = std::source_location::current()) {
    assertSites.insert(loc.line());
    const auto c = scene::heatColor(v);
    if (c.r != r || c.g != g || c.b != b) {
        ++failures;
        std::printf("FALLO: heatColor(%g) == (%d,%d,%d), esperado (%d,%d,%d) (%s)\n", v,
                    static_cast<int>(c.r), static_cast<int>(c.g), static_cast<int>(c.b),
                    static_cast<int>(r), static_cast<int>(g), static_cast<int>(b), what);
    }
}

} // namespace

int main() {
    // --- extremos del gradiente ---
    checkColor(0.0, 0, 0, 255, "0 -> azul puro");
    checkColor(1.0, 255, 0, 0, "1 -> rojo intenso");
    checkColor(-5.0, 0, 0, 255, "negativo se clampea a 0");
    checkColor(9.0, 255, 0, 0, "mayor que 1 se clampea a 1");

    // --- cotas de banda (el gradiente es continuo: mismo color por ambas vias) ---
    checkColor(0.25, 0, 255, 255, "0.25 -> cian");
    checkColor(0.5, 0, 255, 0, "0.5 -> verde puro");
    checkColor(0.75, 255, 255, 0, "0.75 -> amarillo");

    // --- interior de bandas (lround, sin deriva de truncado) ---
    checkColor(0.125, 0, 128, 255, "mitad de banda 1 (127.5 -> 128)");
    checkColor(0.375, 0, 255, 128, "mitad de banda 2");
    checkColor(0.625, 128, 255, 0, "mitad de banda 3");
    checkColor(0.875, 255, 128, 0, "mitad de banda 4");

    // --- monotonicidad: subiendo el valor, R nunca baja y B nunca sube ---
    {
        unsigned char rPrev = 0;
        unsigned char bPrev = 255;
        bool ok = true;
        for (int i = 0; i <= 1000; ++i) {
            const auto c = scene::heatColor(i / 1000.0);
            if (c.r < rPrev || c.b > bPrev) {
                ok = false;
                break;
            }
            rPrev = c.r;
            bPrev = c.b;
        }
        check(ok, "R no decrece y B no crece a lo largo del gradiente");
    }

    if (failures != 0) {
        std::printf("test_heatmap: %d fallo(s) (tras %d asserts)\n", failures,
                    static_cast<int>(assertSites.size()));
        return 1;
    }
    std::printf("test_heatmap: OK (%d asserts)\n", static_cast<int>(assertSites.size()));
    return 0;
}
