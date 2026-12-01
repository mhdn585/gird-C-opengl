/// Cuadrícula 2D interactiva con OpenGL.
///
/// Flujo: menú en terminal (pide alto, ancho, si se usa LOD y si se rellenan
/// celdas) -> sesión de ventana (pan/zoom/relleno) -> Ctrl+C vuelve al menú /
/// Ctrl+Q termina el programa.

#include <exception>
#include <iostream>

#include "app/Application.h"
#include "app/ExitReason.h"
#include "app/SignalHandler.h"
#include "cli/MenuInput.h"
#include "scene/CellFill.h"
#include "scene/Grid.h"
#include "scene/LodMode.h"

namespace {

void printControlsHint() {
    std::cout << "  - Arrastra con el botón izquierdo para moverte por la cuadrícula.\n"
                 "  - Rueda del ratón: scroll arriba acerca, scroll abajo aleja.\n"
                 "  - Con relleno por clic: botón derecho pinta/despinta una celda.\n"
                 "  - Ctrl+C: vuelve a este menú.   Ctrl+Q: sale del programa.\n";
}

void printLodHint() {
    std::cout << "  - LOD activado (s): las líneas se deciman al alejarse para no fundirse.\n"
                 "  - LOD desactivado (n): cuadrícula plana, una línea por celda siempre.\n";
}

} // namespace

int main() {
    app::SignalHandler::install();

    if (!app::Application::initializeGLFW()) {
        std::cerr << "Error: no se pudo inicializar GLFW. Este programa necesita una "
                     "sesión gráfica (X11 o Wayland).\n";
        return 1;
    }

    int exitCode = 0;
    {
        cli::MenuInput menu;
        try {
            while (true) {
                std::cout << "\n=== Cuadrícula 2D (OpenGL) ===\n"
                             "Introduce las dimensiones de la cuadrícula ('q' para salir):\n";
                printControlsHint();

                const auto dimensions = menu.readDimensions();
                if (!dimensions) {
                    break; // 'q', EOF o Ctrl+C en el menú: terminar el programa
                }

                std::cout << "¿Cómo quieres la cuadrícula? (se elige antes de abrir la ventana):\n";
                printLodHint();
                const auto mode = menu.readLodMode();
                if (!mode) {
                    break; // 'q' / EOF en la pregunta de LOD: terminar el programa
                }

                // El limite de 2e12 celdas totales ya se aplico al leer las
                // dimensiones (vale para los dos modos). Aqui se comprueba lo que
                // añade el modo plano y se avisa antes de abrir nada.
                if (!cli::MenuInput::validateMode(dimensions->rows, dimensions->cols, *mode)) {
                    continue; // no es combinable: volver a preguntar dimensiones y modo
                }

                const auto fill = menu.readFillChoice();
                if (!fill) {
                    break; // 'q' / EOF en la pregunta de relleno: terminar el programa
                }

                const scene::Grid grid{dimensions->rows, dimensions->cols};
                std::cout << "\nAbriendo ventana: " << grid.rows() << " filas x " << grid.cols()
                          << " columnas, modo " << scene::displayName(*mode) << ", relleno "
                          << scene::fillDisplayName(fill->mode);
                if (fill->mode == scene::FillMode::Random) {
                    std::cout << " (" << fill->percent << " %)";
                }
                if (fill->mode != scene::FillMode::None) {
                    std::cout << ", resolución " << scene::fillStyleDisplayName(fill->style);
                }
                std::cout << "...\n";

                app::Application application{grid, *mode, *fill};
                if (application.run() == app::ExitReason::Quit) {
                    break; // Ctrl+Q
                }
                // Ctrl+C o botón X: volver al menú y volver a preguntar.
            }
        } catch (const std::exception& error) {
            std::cerr << "\nError: " << error.what() << '\n';
            exitCode = 1;
        }
    }

    app::Application::shutdownGLFW();
    std::cout << "\nPrograma finalizado.\n";
    return exitCode;
}
