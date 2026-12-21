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

} // namespace

int main() {
    using namespace scene;

    // --- ramas de excepcion: KiB = MiB x 1.024, KiB = GiB x 1.048.576 ---
    check(kibFromMib(25) == 25'600, "25 MiB -> 25.600 KiB");
    check(kibFromMib(644) == 659'456, "644 MiB -> 659.456 KiB");
    check(kibFromMib(0) == 0, "0 MiB -> 0 KiB");
    check(kibFromGib(4) == 4'194'304, "4 GiB -> 4.194.304 KiB");
    check(kibFromGib(1) == 1'048'576, "1 GiB -> 1.048.576 KiB");
    check(kibFromGib(512) == kMaxRamKib, "512 GiB == el techo kMaxRamKib");

    // --- camino bueno: /proc da KiB, solo se divide entre 4 (truncando) ---
    check(pagesFromKib(25'600) == 6'400, "25 MiB (25.600 KiB) -> 6.400 paginas");
    check(pagesFromKib(659'456) == 164'864, "644 MiB -> 164.864 paginas");
    // Contrato contra el prompt original (20-dic): su ejemplo de 4 GiB decia
    // "1.048.576 / 4" = 262.144, o sea los KiB de 1 GiB en vez del total. Lo
    // correcto es dividir el total (4.194.304): no mover este assert a 262.144.
    check(pagesFromKib(4'194'304) == 1'048'576, "4 GiB -> 1.048.576 paginas");
    check(pagesFromKib(4) == 1, "4 KiB == 1 pagina exacta");
    check(pagesFromKib(3) == 0, "3 KiB truncado -> 0 paginas");
    check(pagesFromKib(7) == 1, "7 KiB truncado -> 1 pagina");
    check(pagesFromKib(0) == 0, "0 KiB -> 0 paginas");

    // --- capacidad: memTotal en KiB -> paginas, topada a 512 GiB ---
    // Mismo contrato que arriba: maquina de 4 GiB -> 1.048.576 celdas, jamas
    // 262.144 (eso serian las paginas de 1 GiB).
    check(capacityForMemKib(kibFromGib(4)) == 1'048'576, "maquina de 4 GiB -> 1.048.576 celdas");
    check(capacityForMemKib(kibFromMib(25)) == 6'400, "maquina de 25 MiB -> 6.400 celdas");
    check(capacityForMemKib(kibFromGib(512)) == kMaxCapacityPages, "512 GiB == 2^27 paginas exactas");
    check(kMaxCapacityPages == (1LL << 27), "el techo es 2^27 paginas");
    check(capacityForMemKib(kibFromGib(1024)) == kMaxCapacityPages, "1 TiB -> techo 512 GiB");
    check(capacityForMemKib(0) == 0, "sin memTotal -> capacidad 0");

    // --- dimensiones de la grid: ~16:9, cubren la capacidad, sin derroche ---
    {
        for (const std::int64_t cap : {std::int64_t{1}, std::int64_t{3}, std::int64_t{10},
                                       std::int64_t{6400}, std::int64_t{1'048'576},
                                       kMaxCapacityPages}) {
            const auto d = gridDimsForCapacity(cap);
            check(d.cols >= 1 && d.rows >= 1, "dimensiones positivas");
            check(d.cols * d.rows >= cap, "la grid cubre toda la capacidad");
            check((d.cols - 1) * d.rows < cap || d.cols == cap,
                  "no sobra una columna entera de celdas");
            check(d.cols >= d.rows, "mas columnas que filas (proporcion horizontal)");
            // El ratio ~16:9 solo puede exigirse cuando la formula tiene
            // holgura: con capacidad 3 lo honesto es una fila de 3 celdas.
            if (cap >= 20) {
                const double ratio = static_cast<double>(d.cols) / static_cast<double>(d.rows);
                check(ratio > 1.0 && ratio < 2.7, "ratio dentro de lo razonable para ~16:9");
            }
        }
        const auto vacia = gridDimsForCapacity(0);
        check(vacia.cols == 0 && vacia.rows == 0, "capacidad 0 -> grid 0x0");
        const auto uno = gridDimsForCapacity(1);
        check(uno.cols == 1 && uno.rows == 1, "una pagina -> grid 1x1");
    }

    if (failures != 0) {
        std::printf("test_units: %d fallo(s) (tras %d asserts)\n", failures,
                    static_cast<int>(assertSites.size()));
        return 1;
    }
    std::printf("test_units: OK (%d asserts)\n", static_cast<int>(assertSites.size()));
    return 0;
}
