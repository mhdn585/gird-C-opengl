#include <cstdint>
#include <cstdio>
#include <set>
#include <source_location>

#include "scene/Grid.h"

namespace {

int failures = 0;

/// Aserciones EJECUTADAS, deduplicadas por linea de codigo: un check() dentro de
/// un bucle cuenta 1, no una vez por iteracion (el numero de iteraciones cambia
/// segun el caso y no es una metrica estable).
std::set<int> assertSites;

void check(bool condition, const char* what,
           std::source_location loc = std::source_location::current()) {
    assertSites.insert(loc.line());
    if (!condition) {
        ++failures;
        std::printf("FALLO: %s\n", what);
    }
}

} // namespace

int main() {
    using scene::Grid;

    const Grid g{5, 8};
    check(g.rows() == 5 && g.cols() == 8, "dimensiones 5x8");
    check(g.worldWidth() == 8.0 && g.worldHeight() == 5.0, "mundo = ancho x alto en unidades");

    // 0 filas o 0 columnas = sin celdas. Grid guarda lo pedido (solo descarta
    // negativos); no inventa una celda de 1x1.
    const Grid degenerate{0, -3};
    check(degenerate.rows() == 0 && degenerate.cols() == 0, "dimensiones <=0 => 0x0 (no 1x1)");
    check(degenerate.worldWidth() == 0.0 && degenerate.worldHeight() == 0.0,
          "el mundo de una cuadrícula vacía mide 0x0");
    check(degenerate.empty(), "0x0 se reporta como vacía");
    check(Grid{0, 12}.empty() && Grid{12, 0}.empty(), "0 filas O 0 columnas => vacía");
    check(!g.empty(), "5x8 no está vacía");

    // 64 bits: el nuevo tope de 2e12 celdas cabe sin truncar (un int de 32 bits
    // se pararia en ~2.1e9).
    const Grid huge{1, 2'000'000'000'000LL};
    check(huge.cols() == 2'000'000'000'000LL, "columnas de 2e12 sin truncar");
    check(huge.worldWidth() == 2'000'000'000'000.0, "mundo de 2e12 exacto en double");
    check(huge.worldHeight() == 1.0, "una fila");

    // double es exacto para enteros hasta 2^53; 2e12 esta muy por debajo.
    const Grid square{1'414'213, 1'414'213};
    check(square.worldWidth() == 1'414'213.0 && square.worldHeight() == 1'414'213.0,
          "coordenadas de mundo exactas (sin error de coma flotante)");

    // La generacion de geometria vive en GridLod (ver test_gridlod.cpp).
    if (failures != 0) {
        std::printf("test_grid: %d fallo(s) (tras %d asserts)\n", failures,
                    static_cast<int>(assertSites.size()));
        return 1;
    }
    std::printf("test_grid: OK (%d asserts)\n", static_cast<int>(assertSites.size()));
    return 0;
}
