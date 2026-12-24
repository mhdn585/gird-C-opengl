/// ramview: monitor grafico de la RAM del sistema.
///
/// La cuadrícula ES la RAM fisica (una celda = una pagina de 4 KiB, leida de
/// /proc) y cada proceso rellena sus celdas con el color de un mapa de calor
/// (rojo = mas PSS, azul = menos), ordenados de mayor a menor y de izquierda a
/// derecha. Pan/zoom como un mapa; los datos se refrescan cada segundo desde
/// un hilo de sondeo. Requiere root (smaps_rollup de procesos ajenos).
///
/// Ctrl+C (o Ctrl+Q, o el boton X) termina el programa: no hay menu.

#include <cstdlib>
#include <exception>
#include <format>
#include <iostream>
#include <string>

#include <unistd.h>

#include "app/Application.h"
#include "app/RamPoller.h"
#include "app/SignalHandler.h"
#include "scene/Grid.h"
#include "scene/RamLayout.h"

namespace {

void printHint() {
    std::cout << "  - Arrastra con el boton izquierdo para moverte; rueda para zoom.\n"
                 "  - Espacio: relieve 3D (la cuadrícula se tumba, cada proceso se\n"
                 "    extruye a la altura de sus MiB y gira 60°; arrastra para orbitar,\n"
                 "    rueda para acercar, Espacio vuelve al mapa 2D).\n"
                 "  - El titulo muestra el proceso bajo el cursor.\n"
                 "  - Ctrl+C o Ctrl+Q: salir.\n";
}

} // namespace

int main() {
    // Hooks de prueba (usados por la verificacion e2e sin sudo):
    //  - RAMVIEW_PROC_ROOT=<dir>: escanea un arbol /proc falso (misma inyeccion
    //    que los tests de la fase 1).
    //  - RAMVIEW_ALLOW_NONROOT=1: omite el chequeo de root; sin el, solo se
    //    veran los procesos del propio usuario (smaps_rollup ajeno = EACCES).
    const bool nonrootTest = std::getenv("RAMVIEW_ALLOW_NONROOT") != nullptr;
    const char* procRootEnv = std::getenv("RAMVIEW_PROC_ROOT");
    const std::string procRoot = procRootEnv != nullptr ? procRootEnv : "/proc";
    const bool customProcRoot = procRootEnv != nullptr;

    if (!customProcRoot && !nonrootTest && ::geteuid() != 0) {
        std::fprintf(stderr,
                     "ramview necesita permisos de root: los campos Pss de\n"
                     "/proc/<pid>/smaps_rollup solo son legibles para el dueno\n"
                     "del proceso o con CAP_SYS_PTRACE.\n"
                     "Ejecuta: sudo ./build/ramview\n");
        return 1;
    }

    app::SignalHandler::install();

    if (!app::Application::initializeGLFW()) {
        std::cerr << "Error: no se pudo inicializar GLFW. Este programa necesita una "
                     "sesion grafica (X11 o Wayland).\n";
        return 1;
    }

    int exitCode = 0;
    try {
        app::RamPoller poller(procRoot);
        auto snapshot = poller.scanOnce();
        if (snapshot.memTotalKib == 0) {
            throw std::runtime_error("no se pudo leer MemTotal de /proc/meminfo");
        }
        if (snapshot.procs.empty()) {
            throw std::runtime_error("/proc no devolvio ningun proceso legible");
        }

        const auto capacity = scene::capacityForMemKib(snapshot.memTotalKib);
        const auto dims = scene::gridDimsForCapacity(capacity);
        const scene::Grid grid{dims.rows, dims.cols};

        std::cout << std::format(
            "\nramview: {} KiB de RAM -> {} paginas de 4 KiB ({} x {} celdas)\n",
            snapshot.memTotalKib, capacity, dims.rows, dims.cols);
        if (snapshot.memTotalKib > scene::kMaxRamKib) {
            std::cout << std::format(
                "  (la maquina tiene mas de 512 GiB: la vista se recorta al techo)\n");
        }
        printHint();
        std::cout << "\n" << std::flush;

        poller.start();
        app::Application application{grid, poller, std::move(snapshot)};
        application.run(); // sin menu: cualquier motivo de salida termina
    } catch (const std::exception& error) {
        std::cerr << "\nError: " << error.what() << '\n';
        exitCode = 1;
    }

    app::Application::shutdownGLFW();
    return exitCode;
}
