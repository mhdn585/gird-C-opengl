#pragma once

namespace app {

/// Motivo por el que terminó la sesión de ventana. Sin menú terminal, los
/// tres motivos tienen el mismo efecto (salir); se conservan separados para
/// los mensajes de despedida y para no mentir sobre qué ocurrió.
enum class ExitReason {
    Interrupted,  ///< Ctrl+C (tecla o SIGINT): salir.
    Quit,         ///< Ctrl+Q: salir.
    CloseButton,  ///< Botón X de la ventana.
};

} // namespace app
