#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <set>
#include <source_location>
#include <string>
#include <utility>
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

scene::ProcessSpan spanDe(std::int64_t first, std::int64_t last) {
    scene::ProcessSpan s;
    s.firstCell = first;
    s.lastCell = last;
    s.pages = last - first;
    return s;
}

/// Invariante: cada rectangulo de spanRects es un intervalo CONTIGUO de
/// celdas en orden fila-mayor desde arriba, y los intervalos deben teselar
/// EXACTAMENTE [first, last) sin solapes (sin materializar celdas: funciona
/// con spans de 100M). Ademas nunca mas de 3 rectangulos.
void checkCoberturaExacta(std::int64_t first, std::int64_t last, const scene::GridDims& d,
                          const char* what,
                          std::source_location loc = std::source_location::current()) {
    assertSites.insert(loc.line());
    const auto rects = scene::spanRects(spanDe(first, last), d);
    bool ok = !rects.empty() && rects.size() <= 3;
    if (ok) {
        std::vector<std::pair<std::int64_t, std::int64_t>> intervalos;
        for (const auto& r : rects) {
            // Fila superior del rect (mayor `fila` = mas arriba = menos
            // filaArriba) marca el inicio del intervalo de celdas.
            const std::int64_t c0 = (d.rows - 1 - r.fila1) * d.cols + r.col0;
            const std::int64_t c1 = (d.rows - 1 - r.fila0) * d.cols + r.col1;
            // Un rect multi-fila debe ser de ancho completo para ser contiguo.
            if (r.fila1 > r.fila0 && (r.col0 != 0 || r.col1 != d.cols - 1)) {
                ok = false;
            }
            intervalos.emplace_back(c0, c1);
        }
        std::sort(intervalos.begin(), intervalos.end());
        std::int64_t esperado = first;
        for (const auto& [ini, fin] : intervalos) {
            if (ini != esperado || fin < ini) {
                ok = false;
                break;
            }
            esperado = fin + 1;
        }
        if (esperado != last) {
            ok = false;
        }
    }
    if (!ok) {
        ++failures;
        std::printf("FALLO: [%lld, %lld) no tesela exactamente en %lldx%lld o da >3 rects (%s)\n",
                    static_cast<long long>(first), static_cast<long long>(last),
                    static_cast<long long>(d.cols), static_cast<long long>(d.rows), what);
    }
}

} // namespace

int main() {
    const scene::GridDims d{4, 3};  // 4 columnas, 3 filas (fila 0 = abajo)

    // --- celda individual en la esquina superior izquierda ---
    {
        const auto rects = scene::spanRects(spanDe(0, 1), d);
        check(rects.size() == 1, "una celda -> un rectangulo");
        check(rects[0].col0 == 0 && rects[0].col1 == 0 && rects[0].fila0 == 2 &&
                  rects[0].fila1 == 2,
              "celda 0 del layout = esquina SUPERIOR izquierda (fila grid 2)");
    }

    // --- fila superior completa ---
    {
        const auto rects = scene::spanRects(spanDe(0, 4), d);
        check(rects.size() == 1 && rects[0].col0 == 0 && rects[0].col1 == 3 &&
                  rects[0].fila0 == 2 && rects[0].fila1 == 2,
              "celdas 0..3 -> rectangulo {0..3, fila 2}");
    }

    // --- ultima celda: esquina inferior derecha ---
    {
        const auto rects = scene::spanRects(spanDe(11, 12), d);
        check(rects.size() == 1 && rects[0].col0 == 3 && rects[0].col1 == 3 &&
                  rects[0].fila0 == 0 && rects[0].fila1 == 0,
              "celda 11 del layout = esquina INFERIOR derecha (fila grid 0)");
    }

    // --- dos filas sin rectangulo central (solo cabecera y pie) ---
    {
        const auto rects = scene::spanRects(spanDe(1, 7), d);
        check(rects.size() == 2, "[1,7) cruza borde de fila: cabecera + pie");
        check(rects[0].col0 == 1 && rects[0].col1 == 3 && rects[0].fila0 == 2,
              "cabecera: cols 1..3 de la fila superior");
        check(rects[1].col0 == 0 && rects[1].col1 == 2 && rects[1].fila0 == 1,
              "pie: cols 0..2 de la fila intermedia");
    }

    // --- bloque central como UN rectangulo (no uno por fila) ---
    {
        const auto rects = scene::spanRects(spanDe(2, 12), d);
        check(rects.size() == 2, "cabecera + bloque hasta el fondo");
        const scene::CellRect* bloque = nullptr;
        for (const auto& r : rects) {
            if (r.fila1 > r.fila0) {
                bloque = &r;
            }
        }
        check(bloque != nullptr && bloque->col0 == 0 && bloque->col1 == 3 &&
                  bloque->fila0 == 0 && bloque->fila1 == 1,
              "el bloque central cubre dos filas completas en un solo rect");
    }

    // --- grid entera: un solo rectangulo ---
    {
        const auto rects = scene::spanRects(spanDe(0, 12), d);
        check(rects.size() == 1 && rects[0].col0 == 0 && rects[0].col1 == 3 &&
                  rects[0].fila0 == 0 && rects[0].fila1 == 2,
              "span total -> un rectangulo {0..3, 0..2}");
    }

    // --- spans vacios o degenerados ---
    check(scene::spanRects(spanDe(5, 5), d).empty(), "span vacio -> sin rectangulos");
    check(scene::spanRects(spanDe(0, 4), scene::GridDims{0, 0}).empty(),
          "dims 0x0 -> sin rectangulos");

    // --- propiedad: cobertura exacta (sin huecos ni solapes) para toda
    //     combinacion de intervalo en 4x3, y nunca mas de 3 rectangulos ---
    for (std::int64_t first = 0; first < 12; ++first) {
        for (std::int64_t last = first + 1; last <= 12; ++last) {
            checkCoberturaExacta(first, last, d, "barrido 4x3");
        }
    }
    // Una grid grande (como las reales: miles de filas) debe seguir dando <=3.
    const scene::GridDims g{15'447, 8'689};
    checkCoberturaExacta(7, 100'000'000, g, "span de 100M de celdas");
    checkCoberturaExacta(1, 2, g, "dos celdas de una fila interior");

    if (failures != 0) {
        std::printf("test_fillrects: %d fallo(s) (tras %d asserts)\n", failures,
                    static_cast<int>(assertSites.size()));
        return 1;
    }
    std::printf("test_fillrects: OK (%d asserts)\n", static_cast<int>(assertSites.size()));
    return 0;
}
