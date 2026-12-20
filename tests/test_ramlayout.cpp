#include <cstdint>
#include <cstdio>
#include <set>
#include <source_location>
#include <string>
#include <vector>

#include "scene/RamLayout.h"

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

scene::RamProcess proc(std::int64_t pid, std::string name, std::uint64_t pssKib) {
    return {pid, std::move(name), pssKib};
}

} // namespace

int main() {
    using namespace scene;

    // --- truncado KiB -> paginas (política: hacia abajo) ---
    {
        // 30 KiB -> 7.5 paginas: se trunca a 7, no se redondea.
        std::vector<RamProcess> ps{proc(1, "trunc", 30)};
        const auto layout = RamLayout::build(ps, 1024 * 1024); // 1 GiB
        check(layout.spans().size() == 1, "un proceso produce un span");
        check(layout.spans()[0].pages == 7, "pss 30 KiB -> 7 paginas (truncado)");
    }

    // --- sub-pagina invisible: pss < 4 KiB no coloca celdas ---
    {
        std::vector<RamProcess> ps{proc(2, "mini", 3), proc(3, "cero", 0)};
        const auto layout = RamLayout::build(ps, 1024 * 1024);
        check(layout.spans().empty(), "procesos sub-pagina o PSS 0 no ocupan celdas");
        check(layout.usedPages() == 0, "usado == 0 con solo sub-paginas");
    }

    // --- orden descendente por PSS, desempate pid ascendente ---
    {
        std::vector<RamProcess> ps{proc(10, "a", 400'000), proc(30, "c", 1'000'000),
                                   proc(20, "b", 400'000)};
        const auto layout = RamLayout::build(ps, 16ULL * 1'048'576);
        check(layout.spans().size() == 3, "tres spans");
        check(layout.spans()[0].pid == 30, "el mas pesado primero");
        check(layout.spans()[1].pid == 10, "empate: pid menor antes");
        check(layout.spans()[2].pid == 20, "empate: pid mayor despues");
    }

    // --- intervalos contiguos desde la celda 0 ---
    {
        std::vector<RamProcess> ps{proc(1, "grande", 1'000'000), proc(2, "media", 400'000),
                                   proc(3, "chica", 80'000)};
        const auto layout = RamLayout::build(ps, 16ULL * 1'048'576);
        const auto& s = layout.spans();
        check(s[0].firstCell == 0, "el primero arranca en la celda 0");
        for (std::size_t i = 1; i < s.size(); ++i) {
            check(s[i].firstCell == s[i - 1].lastCell, "spans contiguos sin huecos");
        }
        std::int64_t suma = 0;
        for (const auto& sp : s) {
            check(sp.lastCell - sp.firstCell == sp.pages, "pages == last - first");
            suma += sp.pages;
        }
        check(suma == layout.usedPages(), "usedPages == suma de pages");
    }

    // --- ejemplo del usuario: 644 MiB -> 164.864 paginas ---
    {
        const std::uint64_t pss = kibFromMib(644);
        check(pss == 659'456, "644 MiB == 659.456 KiB");
        std::vector<RamProcess> ps{proc(7, "app", pss)};
        const auto layout = RamLayout::build(ps, 16ULL * 1'048'576);
        check(layout.spans()[0].pages == 164'864, "644 MiB -> 164.864 celdas");
        check(layout.spans()[0].lastCell == 164'864, "intervalo [0, 164.864)");
    }

    // --- color: maximo siempre rojo, normalizacion lineal pss/max ---
    {
        std::vector<RamProcess> ps{proc(1, "rojo", 1'000'000), proc(2, "azulado", 100'000)};
        const auto layout = RamLayout::build(ps, 16ULL * 1'048'576);
        check(layout.maxPssKib() == 1'000'000, "maxPssKib es el del primero");
        check(layout.spans()[0].color.r == 255 && layout.spans()[0].color.g == 0 &&
                  layout.spans()[0].color.b == 0,
              "el proceso maximo sale rojo intenso");
        check(layout.spans()[1].color.b == 255 && layout.spans()[1].color.r == 0,
              "10% del maximo cae en la banda azul");
    }

    // --- recorte por capacidad: el que no cabe entero se recorta, el resto se cae ---
    {
        const std::uint64_t memKiB = 1'000'000; // capacidad = 250.000 paginas
        std::vector<RamProcess> ps{proc(1, "gordo1", 800'000), // 200.000 paginas (entra)
                                   proc(2, "gordo2", 600'000), // 150.000 paginas (recorte)
                                   proc(3, "pobre", 8'000)};   // no cabe: descartado
        const auto layout = RamLayout::build(ps, memKiB);
        check(layout.capacity() == 250'000, "capacidad = memTotal/4");
        const auto& s = layout.spans();
        check(s.size() == 2, "el tercero, ya sin hueco, se descarta entero");
        check(s[1].lastCell == layout.capacity(), "el recortado termina en la capacidad");
        check(s[1].pages == layout.capacity() - s[1].firstCell, "recorte = lo que quedaba");
        check(layout.usedPages() == layout.capacity(), "la grid queda llena tras el recorte");
        check(layout.droppedByCapacity() == 1, "uno cae por capacidad");
    }

    // --- maquina > 512 GiB: se usa el techo, no la RAM real ---
    {
        std::vector<RamProcess> ps{proc(1, "x", kibFromGib(400))};
        const auto layout = RamLayout::build(ps, kibFromGib(1024));
        check(layout.capacity() == kMaxCapacityPages, "capacidad topada a 512 GiB");
        check(layout.spans()[0].pages == pagesFromKib(kibFromGib(400)),
              "proceso de 400 GiB mantiene sus paginas bajo el techo");
    }

    // --- memTotal 0 -> todo vacio, sin division por cero ---
    {
        std::vector<RamProcess> ps{proc(1, "x", 1000)};
        const auto layout = RamLayout::build(ps, 0);
        check(layout.capacity() == 0 && layout.spans().empty(), "memTotal 0: grid vacia");
        check(layout.spanIndexAt(0) == -1, "sin capacidad ninguna celda es libre");
    }

    // --- spanIndexAt: fronteras exactas del intervalo ---
    {
        std::vector<RamProcess> ps{proc(1, "a", 400'000), proc(2, "b", 200'000),
                                   proc(3, "c", 40'000)};
        const auto layout = RamLayout::build(ps, 16ULL * 1'048'576);
        const auto& s = layout.spans();
        check(layout.spanIndexAt(0) == 0, "primera celda -> span 0");
        check(layout.spanIndexAt(s[0].lastCell - 1) == 0, "ultimo cell del span 0 -> 0");
        check(layout.spanIndexAt(s[0].lastCell) == 1, "frontera: celda siguiente -> span 1");
        check(layout.spanIndexAt(s[2].lastCell - 1) == 2, "ultima celda usada -> span 2");
        check(layout.spanIndexAt(s[2].lastCell) == -1, "primera celda libre -> -1");
        check(layout.spanIndexAt(-1) == -1, "celda negativa -> -1");
        // Toda celda usada resuelve a su dueno (barrido completo de la grid).
        bool todoCorrecto = true;
        for (std::int64_t cell = 0; cell < layout.usedPages(); ++cell) {
            const auto idx = layout.spanIndexAt(cell);
            if (idx < 0 || cell < s[idx].firstCell || cell >= s[idx].lastCell) {
                todoCorrecto = false;
                break;
            }
        }
        check(todoCorrecto, "barrido total: cada celda usada resuelve a su dueno");
    }

    if (failures != 0) {
        std::printf("test_ramlayout: %d fallo(s) (tras %d asserts)\n", failures,
                    static_cast<int>(assertSites.size()));
        return 1;
    }
    std::printf("test_ramlayout: OK (%d asserts)\n", static_cast<int>(assertSites.size()));
    return 0;
}
