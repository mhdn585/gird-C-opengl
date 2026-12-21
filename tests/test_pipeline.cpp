// Pipeline de datos SIN GUI sobre un arbol /proc FALSO en /tmp (sin root):
// RamPoller::scanOnce -> RamLayout::build -> buildRamFillGeometry. Compila el
// RamPoller real (no toca OpenGL) para probar tambien el mapeo ProcessInfo ->
// RamProcess y que el PSS llega en KiB sin convertir.

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <format>
#include <fstream>
#include <set>
#include <source_location>
#include <string>
#include <vector>

#include <unistd.h>

#include "app/RamPoller.h"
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

void writeFile(const std::filesystem::path& path, std::string_view content) {
    std::ofstream out(path, std::ios::binary);
    out.write(content.data(), static_cast<std::streamsize>(content.size()));
}

} // namespace

int main() {
    namespace fs = std::filesystem;

    const fs::path root = fs::temp_directory_path() /
                          std::format("ramview_pipe_{}", static_cast<long>(::getpid()));
    std::error_code ec;
    fs::remove_all(root, ec);
    fs::create_directories(root);

    writeFile(root / "meminfo", "MemTotal:       8388608 kB\nMemAvailable:  4194304 kB\n");

    // pid 100: el gordo -> 644 MiB de PSS = 659.456 KiB -> 164.864 paginas.
    const fs::path p100 = root / "100";
    fs::create_directories(p100);
    writeFile(p100 / "status", "Name:	gordo\nState:	S (sleeping)\nPPid:	1\n"
                               "Uid:	1000	1000	1000	1000\nVmSize:	1 kB\nThreads:	1\n");
    writeFile(p100 / "comm", "gordo\n");
    writeFile(p100 / "stat", "100 (gordo) S 1 100 100 0 -1 1 1 2 0 0 10 5 0 0 20 0 1 0 500 8 1");
    writeFile(p100 / "smaps_rollup",
              "00400000-7ffd0000 ---p 00000000 00:00 0  [rollup]\n"
              "Rss:  700000 kB\nPss:  659456 kB\nPss_Anon:  600000 kB\nPss_File:  50000 kB\n"
              "Pss_Shmem:  9456 kB\nPrivate_Clean:  2 kB\nPrivate_Dirty:  659454 kB\n"
              "Shared_Clean:  0 kB\nShared_Dirty:  0 kB\nSwap:  0 kB\nSwapPss:  0 kB\n");

    // pid 200: mediano -> 4096 KiB = 1024 paginas.
    const fs::path p200 = root / "200";
    fs::create_directories(p200);
    writeFile(p200 / "status", "Name:	medio\nState:	S (sleeping)\nPPid:	1\n"
                               "Uid:	1000	1000	1000	1000\nVmSize:	1 kB\nThreads:	1\n");
    writeFile(p200 / "comm", "medio\n");
    writeFile(p200 / "stat", "200 (medio) S 1 200 200 0 -1 1 1 2 0 0 10 5 0 0 20 0 1 0 501 8 1");
    writeFile(p200 / "smaps_rollup",
              "00400000-7ffd0000 ---p 00000000 00:00 0  [rollup]\n"
              "Rss:  5000 kB\nPss:  4096 kB\n");

    // pid 300: sub-pagina (1 KiB) -> 0 paginas, no debe aparecer.
    const fs::path p300 = root / "300";
    fs::create_directories(p300);
    writeFile(p300 / "status", "Name:	minimo\nState:	S (sleeping)\nPPid:	1\n"
                               "Uid:	1000	1000	1000	1000\nVmSize:	1 kB\nThreads:	1\n");
    writeFile(p300 / "comm", "minimo\n");
    writeFile(p300 / "stat", "300 (minimo) S 1 300 300 0 -1 1 1 2 0 0 10 5 0 0 20 0 1 0 502 8 1");
    writeFile(p300 / "smaps_rollup",
              "00400000-7ffd0000 ---p 00000000 00:00 0  [rollup]\n"
              "Pss:  1 kB\n");

    // --- scan (mismo codigo que la app, via RamPoller::scanOnce) ---
    const app::RamPoller poller(root.string());
    const auto snap = poller.scanOnce();
    check(snap.memTotalKib == 8'388'608, "meminfo: MemTotal en KiB, sin convertir");
    check(snap.procs.size() == 3, "tres procesos leidos del arbol falso");

    bool pssKrudo = true;  // los pss deben llegar en KiB crudos del kernel
    for (const auto& p : snap.procs) {
        if (p.name == "gordo" && p.pssKib != 659'456) {
            pssKrudo = false;
        }
        if (p.name == "medio" && p.pssKib != 4'096) {
            pssKrudo = false;
        }
    }
    check(pssKrudo, "PSS llega en KiB crudos (el camino bueno: /4, sin conversion)");

    // --- layout ---
    const auto layout = scene::RamLayout::build(snap.procs, snap.memTotalKib);
    check(layout.capacity() == 2'097'152, "capacidad = 8 GiB / 4 KiB paginas");
    check(layout.spans().size() == 2, "el sub-pagina (1 KiB) queda fuera");
    check(layout.spans()[0].name == "gordo" && layout.spans()[0].pages == 164'864,
          "gordo: 644 MiB -> 164.864 paginas, primero");
    check(layout.spans()[1].name == "medio" && layout.spans()[1].pages == 1'024,
          "medio: 4096 KiB -> 1024 paginas, segundo");
    check(layout.spans()[0].firstCell == 0 && layout.spans()[0].lastCell == 164'864 &&
              layout.spans()[1].firstCell == 164'864,
          "spans contiguos desde la celda 0");
    check(layout.usedPages() == 164'864 + 1'024, "paginas usadas = suma de ambos");

    // --- geometria coloreada ---
    const auto geo = scene::buildRamFillGeometry(layout, scene::Origin{0.0, 0.0}, 1.0);
    check(!geo.empty() && geo.size() % 30u == 0, "geometria valida (multiplo de 6 verts x 5)");
    // El ultimo quad debe ser del proceso maximo (rojo) por el apilado.
    const std::size_t lastTri = (geo.size() / 30u) - 1u;
    const float r = geo[lastTri * 30u + 2u];
    check(r > 0.99f, "el triangulo emitido por ultimo es rojo (proceso maximo arriba)");

    // --- hover: la pagina 0 resuelve a 'gordo' ---
    check(layout.spanIndexAt(0) == 0, "celda 0 -> gordo");
    check(layout.spanIndexAt(164'863) == 0, "ultima pagina de gordo -> gordo");
    check(layout.spanIndexAt(164'864) == 1, "primera pagina de medio -> medio");

    fs::remove_all(root, ec);
    if (failures != 0) {
        std::printf("test_pipeline: %d fallo(s) (tras %d asserts)\n", failures,
                    static_cast<int>(assertSites.size()));
        return 1;
    }
    std::printf("test_pipeline: OK (%d asserts)\n", static_cast<int>(assertSites.size()));
    return 0;
}
