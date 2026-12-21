#pragma once

#include <cstdint>
#include <memory>

#include "app/ExitReason.h"
#include "render/Renderer.h"
#include "scene/Camera2D.h"
#include "scene/CellFill.h"
#include "scene/Grid.h"
#include "scene/GridLod.h"
#include "scene/LodMode.h"

struct GLFWwindow;

namespace app {

/// Dueña de la ventana OpenGL: crea el contexto, conecta las entradas del
/// usuario (ratón/teclado/señales) con la cámara y dibuja cada frame.
///
/// El modo LOD se decide en el menú, antes de abrir la ventana, y se respeta
/// durante toda la sesión:
///  - `Adaptive`: la geometría se reconstruye cuando el paso "bonito" cambia.
///  - `Flat`: la geometría se construye una vez (una línea por celda, todo al
///    mismo brillo) y el zoom no la toca.
///
/// En ambos modos los vértices se guardan relativos a `origin_`, un punto cerca
/// de la cámara: así siguen siendo precisos con mundos de 2e12 celdas. Si la
/// cámara se aleja demasiado de ese punto, se re-basea (re-subida ocasional,
/// nunca por cada frame de zoom).
///
/// El relleno de celdas (opcional, decidido en el menú) se dibuja con dos
/// triángulos por celda o bloque —GL_QUADS no existe en core profile— antes que
/// las líneas: método 1, clic derecho pinta/despinta la celda bajo el cursor;
/// método 2, patrón aleatorio determinista por hash con el % pedido. Al alejar
/// hasta que la celda mide menos de un píxel (o cuando el rango no cabe en el
/// buffer), el relleno se dibuja AGREGADO en bloques de `fillStride_` celdas
/// (ver scene::computeFillStride): nunca desaparece por zoom ni por tamaño de
/// la cuadrícula. El método es el punto de 1 px: cada primitiva mide
/// exactamente un píxel (scene::fillQuadWidth), a cambio de re-subir la
/// geometría casi en cada paso de zoom mientras la celda sea sub-píxel.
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

    /// Lanza std::runtime_error si no se puede crear la ventana, GLEW, o si la
    /// geometría pedida no cabe en memoria / en un buffer OpenGL.
    Application(const scene::Grid& grid, scene::LodMode mode, const scene::FillChoice& fill);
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
    /// Reconstruye la geometría (LOD o plana) alrededor de la cámara y actualiza
    /// el título.
    void refreshGeometry();
    /// Relleno: celdas visibles (+margen) -> quads de relleno con stride
    /// agregado. Solo hace trabajo si algo cambió desde la última subida (clic,
    /// rango fuera del margen, o cambio de stride por zoom).
    void refreshFillGeometry();
    /// Rango de celdas tocado por la vista actual.
    [[nodiscard]] scene::CellRange visibleCellRange() const;
    void updateTitle();
    /// True si hay (re)construir geometría este frame: cambió el paso LOD o la
    /// cámara se alejó del origen de rebasing.
    [[nodiscard]] bool needsRebuild() const;
    /// Red de seguridad: la geometría plana cabe en un buffer OpenGL. El aviso de
    /// memoria lo da el menú (cli::MenuInput::validateMode).
    void ensureFlatGeometryFits() const;

    void handleKey(int key, int action, int mods);
    void handleMouseButton(int button, int action);
    void handleCursorPos(double x, double y);
    void handleScroll(double yOffset);
    void handleFramebufferSize(int width, int height);

    const scene::Grid& grid_;
    scene::LodMode mode_;
    scene::FillChoice fill_{};      ///< Decidido en el menu, fijo en la sesion.
    scene::ClickFillState clicks_;  ///< Metodo 1: celdas marcadas a mano.
    WindowPtr window_;    // declarado antes que renderer_ => se destruye después: el
    scene::Camera2D camera_; // contexto OpenGL sigue vivo al liberar VAO/VBO/shader.
    render::Renderer renderer_;
    ExitReason reason_ = ExitReason::CloseButton;
    scene::Origin origin_{};      // referencia de los vértices subidos a la GPU
    std::int64_t lodStep_ = 0;    // paso LOD actual (0 = todavía no calculado)
    bool geometryBuilt_ = false;  // false hasta la primera subida de geometría
    bool dirty_ = true;           // false => la pantalla ya refleja el estado actual
    bool fillDirty_ = true;       // true => hay que re-subir el buffer de relleno
    bool fillRangeValid_ = false; // false hasta la primera subida de relleno
    std::int64_t fillStride_ = -1; // stride usado en la última subida (-1 = nada subido)
    double fillQuadW_ = -1.0;      // ancho de quad de la última subida (== upx en
                                   // zona sub-pixel: cambia con cada paso de zoom)
    scene::CellRange fillRange_{};  // rango cubierto por el ultimo upload
    bool dragging_ = false;
    double cursorX_ = 0.0;
    double cursorY_ = 0.0;
    int fbWidth_ = kInitialWidth;
    int fbHeight_ = kInitialHeight;
};

} // namespace app
