// Tests del informe de consola: orden por PSS, unidades, %, barra, casos
// limite (sin datos, vacio, ceros).

#include <chrono>
#include <cstdio>
#include <set>
#include <source_location>
#include <string>
#include <vector>

#include "proc/ProcessInfo.h"
#include "report/ConsoleReport.h"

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

ramview::proc::ProcessInfo makeProc(pid_t pid, std::string name, std::uint64_t pssKb,
                                    bool hasMemory = true) {
    ramview::proc::ProcessInfo p;
    p.pid = pid;
    p.name = std::move(name);
    p.pss = pssKb;
    p.hasMemory = hasMemory;
    p.state = 'S';
    p.threads = 1;
    p.uid = 1000;
    return p;
}

bool contains(const std::string& hay, std::string_view needle) {
    return hay.find(needle) != std::string::npos;
}

/// Index de la primera aparicion del nombre de proceso en la tabla.
std::size_t rowOf(const std::string& report, std::string_view name) {
    return report.find(name);
}

} // namespace

int main() {
    using namespace ramview;

    proc::ScanResult scan;
    scan.memory.memTotalKb = 8'388'608;   // 8 GiB
    scan.memory.memAvailableKb = 4'194'304;
    scan.withoutMemoryData = 1;
    scan.timestamp = std::chrono::system_clock::now();

    auto grande = makeProc(11, "navegador", 1'500'000);   // ~1.43 GB
    grande.utime = 12345;
    grande.stime = 678;                                    // 130.23 s con clk=100
    grande.pssAnon = 1'400'000;
    grande.rss = 1'900'000;
    auto mini = makeProc(12, "mini", 1024);                // 1.0 MB exactos
    auto kth = makeProc(13, "kworker", 0);                 // PSS 0 real
    auto fantasma = makeProc(14, "fantasma", 0, false);    // sin datos
    scan.processes = {fantasma, kth, mini, grande};        // desorden a proposito

    const std::string r = report::renderReport(scan, 100.0);

    check(contains(r, "PSS"), "cabecera con la metrica protagonista");
    check(contains(r, "MemTotal"), "contexto de MemTotal");
    check(contains(r, "1.43 GB"), "1.500.000 kB como GB legible");
    check(contains(r, "1.0 MB"), "1024 kB = 1.0 MB");
    check(contains(r, "17.9"), "PSS/MemTotal como %MEM (17.88 -> 17.9)");
    check(contains(r, "130.2"), "CPU en segundos desde jiffies (13023/100)");
    check(contains(r, "\xe2\x96\x88"), "el maximo luce barra llena (U+2588)");
    check(contains(r, "\xe2\x96\x81"), "el minimo no-cero luce barra baja (U+2581)");
    check(contains(r, "\xe2\x80\x94"), "los procesos sin datos muestran em-dash");

    const std::size_t iGrande = rowOf(r, "navegador");
    const std::size_t iMini = rowOf(r, "mini");
    const std::size_t iKth = rowOf(r, "kworker");
    const std::size_t iFan = rowOf(r, "fantasma");
    check(iGrande < iMini && iMini < iKth, "tabla ordenada por PSS descendente");
    check(iKth < iFan, "los sin datos van al final");

    check(contains(r, "Top 5"), "pie con top 5 en texto plano");
    check(contains(r, "Total"), "pie con el total de PSS");

    // La fila de kworker (PSS 0) no debe llevar barra: los bloques son solo
    // para valores > 0.
    const std::size_t finFilaKth = r.find('\n', iKth);
    const std::string filaKth = r.substr(iKth, finFilaKth - iKth);
    check(!contains(filaKth, "\xe2\x96\x81") && !contains(filaKth, "\xe2\x96\x88"),
          "PSS 0 sin barra");

    // Escaneos degeneros no revientan.
    const proc::ScanResult vacio;
    const std::string rVacio = report::renderReport(vacio, 100.0);
    check(!rVacio.empty(), "escaneo vacio produce un informe minimo");

    if (failures != 0) {
        std::printf("test_report: %d fallo(s) (tras %d asserts)\n", failures,
                    static_cast<int>(assertSites.size()));
        return 1;
    }
    std::printf("test_report: OK (%d asserts)\n", static_cast<int>(assertSites.size()));
    return 0;
}
