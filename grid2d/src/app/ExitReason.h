#pragma once

namespace app {

/// Motivo por el que terminó una sesión de ventana.
enum class ExitReason {
    ReturnToMenu, ///< Ctrl+C: cerrar la ventana y volver a preguntar dimensiones.
    Quit,         ///< Ctrl+Q: terminar el programa por completo.
    CloseButton,  ///< Botón X de la ventana (se trata como volver al menú).
};

} // namespace app
