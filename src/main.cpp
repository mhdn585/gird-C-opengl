/// Cuadrícula 2D interactiva con OpenGL.
///
/// Flujo: menú en terminal (pide alto y ancho) -> sesión de ventana
/// (pan/zoom) -> Ctrl+C vuelve al menú / Ctrl+Q termina el programa.

#include <exception>
#include <iostream>

#include "app/Application.h"
#include "app/ExitReason.h"
#include "app/SignalHandler.h"
#include "cli/MenuInput.h"
#include "scene/Grid.h"

namespace {

void printControlsHint() {
    std::cout << "  - Arrastra con el botón izquierdo para moverte por la cuadrícula.\n"
                 "  - Rueda del ratón: scroll arriba acerca, scroll abajo aleja.\n"
                 "  - Las líneas se deciman al alejarse (LOD) para no fundirse.\n"
                 "  - Ctrl+C: vuelve a este menú.   Ctrl+Q: sale del programa.\n";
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

                const scene::Grid grid{dimensions->rows, dimensions->cols};
                std::cout << "\nAbriendo ventana: " << grid.rows() << " filas x " << grid.cols()
                          << " columnas...\n";

                app::Application application{grid};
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
