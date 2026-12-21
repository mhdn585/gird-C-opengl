#pragma once

namespace app {

/// Instalador/consultor del manejador de SIGINT (Ctrl+C desde la terminal).
///
/// El handler de señal hace lo mínimo indispensable: levantar un flag. Todo
/// el trabajo (cerrar la ventana) lo hace el bucle de la aplicación al pollear
/// `interrupted()`, porque llamar a GLFW dentro de un signal handler no es
/// async-signal-safe.
class SignalHandler {
public:
    /// Instala el handler de SIGINT sin SA_RESTART: la senal despierta al bucle
    /// de espera bloqueante (glfwWaitEventsTimeout) de inmediato en lugar de
    /// dejarlo dormido hasta el siguiente tick.
    static void install();

    /// Borra el flag pendiente (llamar al inicio de cada sesión).
    static void reset() noexcept;

    /// True si llegó un SIGINT desde el último reset().
    [[nodiscard]] static bool interrupted() noexcept;
};

} // namespace app
