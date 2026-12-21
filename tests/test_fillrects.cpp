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
/// celdas en orden COLUMNA-mayor (cada columna de arriba a abajo, columnas de
/// izquierda a derecha), y los intervalos deben teselar EXACTAMENTE
/// [first, last) sin solapes (sin materializar celdas: funciona con spans de
/// 100M). Ademas nunca mas de 3 rectangulos.
void checkCoberturaExacta(std::int64_t first, std::int64_t last, const scene::GridDims& d,
                          const char* what,
                          std::source_location loc = std::source_location::current()) {
    assertSites.insert(loc.line());
    const auto rects = scene::spanRects(spanDe(first, last), d);
    bool ok = !rects.empty() && rects.size() <= 3;
    if (ok) {
        std::vector<std::pair<std::int64_t, std::int64_t>> intervalos;
        for (const auto& r : rects) {
            // Esquina SUPERIOR-IZQUIERDA del rect = menor indice en columna-
            // mayor (col0, y la fila mas alta = fila1 -> menor filaArriba).
            const std::int64_t c0 = r.col0 * d.rows + (d.rows - 1 - r.fila1);
            const std::int64_t c1 = r.col1 * d.rows + (d.rows - 1 - r.fila0);
            // Un rect multi-columna debe ser de alto completo para ser contiguo.
            if (r.col1 > r.col0 && (r.fila0 != 0 || r.fila1 != d.rows - 1)) {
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

    // --- columna izquierda completa (arriba->abajo) ---
    {
        const auto rects = scene::spanRects(spanDe(0, 3), d);
        check(rects.size() == 1 && rects[0].col0 == 0 && rects[0].col1 == 0 &&
                  rects[0].fila0 == 0 && rects[0].fila1 == 2,
              "celdas 0..2 -> rectangulo {col 0, filas 0..2} (columna llena)");
    }

    // --- ultima celda: esquina inferior derecha ---
    {
        const auto rects = scene::spanRects(spanDe(11, 12), d);
        check(rects.size() == 1 && rects[0].col0 == 3 && rects[0].col1 == 3 &&
                  rects[0].fila0 == 0 && rects[0].fila1 == 0,
              "celda 11 del layout = esquina INFERIOR derecha (col 3, fila grid 0)");
    }

    // --- dos columnas parciales sin bloque central ---
    {
        const auto rects = scene::spanRects(spanDe(1, 5), d);
        check(rects.size() == 2, "[1,5) abarca 2 columnas parciales: izq + der");
        check(rects[0].col0 == 0 && rects[0].col1 == 0 && rects[0].fila0 == 0 &&
                  rects[0].fila1 == 1,
              "columna izquierda parcial: col 0, filas 0..1 (celdas 1,2)");
        check(rects[1].col0 == 1 && rects[1].col1 == 1 && rects[1].fila0 == 1 &&
                  rects[1].fila1 == 2,
              "columna derecha parcial: col 1, filas 1..2 (celdas 3,4)");
    }

    // --- bloque central de columnas completas como UN rectangulo ---
    {
        const auto rects = scene::spanRects(spanDe(1, 10), d);
        check(rects.size() == 3, "[1,10) -> izquierda parcial + bloque + derecha parcial");
        const scene::CellRect* bloque = nullptr;
        for (const auto& r : rects) {
            if (r.col1 > r.col0) {
                bloque = &r;
            }
        }
        check(bloque != nullptr && bloque->col0 == 1 && bloque->col1 == 2 &&
                  bloque->fila0 == 0 && bloque->fila1 == 2,
              "el bloque central cubre dos columnas completas en un solo rect");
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
    // Una grid grande (como las reales: miles de columnas) debe seguir dando <=3.
    const scene::GridDims g{15'447, 8'689};
    checkCoberturaExacta(7, 100'000'000, g, "span de 100M de celdas");
    checkCoberturaExacta(1, 2, g, "dos celdas de una columna interior");

    // --- consistencia con el hover: cellIndexAtWorld debe ser el inverso
    //     exacto del orden de spanRects (si no, el titulo mentiria) ---
    {
        bool inverso = true;
        for (std::int64_t col = 0; col < d.cols && inverso; ++col) {
            for (std::int64_t fila = 0; fila < d.rows && inverso; ++fila) {
                // Punto dentro de la celda (col, fila) de la grid.
                const auto idx = scene::cellIndexAtWorld(d, col + 0.5, fila + 0.5);
                // Reconstruir el indice esperado en columna-mayor: la fila grid
                // 2 (arriba) es arriba=0, asi arriba = d.rows-1-fila.
                const std::int64_t esperado = col * d.rows + (d.rows - 1 - fila);
                if (idx != esperado) {
                    inverso = false;
                }
            }
        }
        check(inverso, "cellIndexAtWorld es el inverso de spanRects (columna-mayor)");
    }

    if (failures != 0) {
        std::printf("test_fillrects: %d fallo(s) (tras %d asserts)\n", failures,
                    static_cast<int>(assertSites.size()));
        return 1;
    }
    std::printf("test_fillrects: OK (%d asserts)\n", static_cast<int>(assertSites.size()));
    return 0;
}
