// ramview: consumo de RAM por proceso (PSS) desde /proc. Fase 1: informe
// de consola one-shot. Ver ramview/README.md.

#include <cstdio>
#include <string_view>

#include <unistd.h>

#include "proc/ProcScanner.h"
#include "report/ConsoleReport.h"

namespace {

void printUsage(std::FILE* out) {
    std::fputs(
        "Uso: sudo ramview\n"
        "  Lista el consumo de RAM de todos los procesos, ordenado por PSS\n"
        "  (Proportional Set Size) descendente. Requiere root: sin el, el\n"
        "  kernel no permite leer smaps_rollup de procesos ajenos.\n",
        out);
}

} // namespace

int main(int argc, char** argv) {
    for (int i = 1; i < argc; ++i) {
        const std::string_view arg = argv[i];
        if (arg == "-h" || arg == "--help") {
            printUsage(stdout);
            return 0;
        }
        std::fprintf(stderr, "ramview: argumento no reconocido: %s\n",
                     std::string(arg).c_str());
        printUsage(stderr);
        return 2;
    }

    if (::geteuid() != 0) {
        std::fprintf(stderr,
                     "ramview necesita permisos de root: los campos Pss de\n"
                     "/proc/<pid>/smaps_rollup solo son legibles para el dueño\n"
                     "del proceso o con CAP_SYS_PTRACE.\n"
                     "Ejecuta: sudo %s\n",
                     argc > 0 ? argv[0] : "ramview");
        return 1;
    }

    const ramview::proc::ScanResult scan = ramview::proc::scanProcesses();
    if (scan.processes.empty()) {
        std::fprintf(stderr, "ramview: /proc no devolvio ningun proceso legible\n");
        return 1;
    }

    const long ticks = ::sysconf(_SC_CLK_TCK);
    std::fputs(ramview::report::renderReport(
                   scan, ticks > 0 ? static_cast<double>(ticks) : 100.0)
                   .c_str(),
               stdout);
    return 0;
}
