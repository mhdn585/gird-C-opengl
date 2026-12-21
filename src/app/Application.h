#pragma once

#include <cstdint>
#include <memory>

#include "app/ExitReason.h"
#include "render/Renderer.h"
#include "scene/Camera2D.h"
#include "scene/Grid.h"
#include "scene/GridLod.h"

struct GLFWwindow;

namespace app {

/// Dueña de la ventana OpenGL: crea el contexto, conecta las entradas del
/// usuario (ratón/teclado/señales) con la cámara y dibuja cada frame.
///
/// La geometría de la cuadrícula usa siempre el LOD adaptativo: se reconstruye
/// cuando el paso "bonito" cambia. Los vértices se guardan relativos a
/// `origin_`, un punto cerca de la cámara: así siguen siendo precisos con
/// mundos de 2e12 celdas. Si la cámara se aleja demasiado de ese punto, se
/// re-basea (re-subida ocasional, nunca por cada frame de zoom).
///
/// `run()` es bloqueante: retorna al cerrarse la ventana con el motivo de
/// salida, que decide si el programa vuelve al menú o termina.
class Application {
public:
    static constexpr int kInitialWidth = 1280;
    static constexpr int kInitialHeight = 720;

    /// Inicializa GLFW (una vez por proceso). False si no hay sesión gráfica.
    static bool initializeGLFW();
    static void shutdownGLFW();

    /// Lanza std::runtime_error si no se puede crear la ventana o GLEW.
    explicit Application(const scene::Grid& grid);
    Application(const Application&) = delete;
    Application& operator=(const Application&) = delete;
    ~Application();

    /// Bucle de la sesión. Retorna el motivo de salida.
    ExitReason run();

private:
    struct WindowDeleter {
        void operator()(GLFWwindow* window) const;
    };
    using WindowPtr = std::unique_ptr<GLFWwindow, WindowDeleter>;

    // Callbacks estáticos de GLFW: recuperan `this` via user pointer.
    // Ojo: GLFWkeyfun firma (window, KEY, scancode, action, mods).
    static void keyCallback(GLFWwindow* window, int key, int scancode, int action, int mods);
    static void mouseButtonCallback(GLFWwindow* window, int button, int action, int mods);
    static void cursorPosCallback(GLFWwindow* window, double x, double y);
    static void scrollCallback(GLFWwindow* window, double xOffset, double yOffset);
    static void framebufferSizeCallback(GLFWwindow* window, int width, int height);
    /// La ventana quedó dañada (otro programa la tapaba): hay que repintar.
    static void windowRefreshCallback(GLFWwindow* window);

    [[nodiscard]] static Application* fromWindow(GLFWwindow* window);

    void closeSession(ExitReason reason);
    /// Reconstruye la geometría LOD alrededor de la cámara y actualiza
    /// el título.
    void refreshGeometry();
    void updateTitle();
    /// True si hay (re)construir geometría este frame: cambió el paso LOD o la
    /// cámara se alejó del origen de rebasing.
    [[nodiscard]] bool needsRebuild() const;

    void handleKey(int key, int action, int mods);
    void handleMouseButton(int button, int action);
    void handleCursorPos(double x, double y);
    void handleScroll(double yOffset);
    void handleFramebufferSize(int width, int height);

    const scene::Grid& grid_;
    WindowPtr window_;    // declarado antes que renderer_ => se destruye después: el
    scene::Camera2D camera_; // contexto OpenGL sigue vivo al liberar VAO/VBO/shader.
    render::Renderer renderer_;
    ExitReason reason_ = ExitReason::CloseButton;
    scene::Origin origin_{};      // referencia de los vértices subidos a la GPU
    std::int64_t lodStep_ = 0;    // paso LOD actual (0 = todavía no calculado)
    bool geometryBuilt_ = false;  // false hasta la primera subida de geometría
    bool dirty_ = true;           // false => la pantalla ya refleja el estado actual
    bool dragging_ = false;
    double cursorX_ = 0.0;
    double cursorY_ = 0.0;
    int fbWidth_ = kInitialWidth;
    int fbHeight_ = kInitialHeight;
};

} // namespace app
