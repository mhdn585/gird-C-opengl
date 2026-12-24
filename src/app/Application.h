#pragma once

#include <cstdint>
#include <memory>
#include <utility>

#include "app/ExitReason.h"
#include "app/RamPoller.h"
#include "render/Renderer.h"
#include "scene/Cam3D.h"
#include "scene/Camera2D.h"
#include "scene/Grid.h"
#include "scene/GridLod.h"
#include "scene/Ram3D.h"
#include "scene/RamLayout.h"
#include "scene/Rotacion.h"
#include "scene/Secuencia3D.h"

struct GLFWwindow;

namespace app {

/// Dueña de la ventana OpenGL del monitor RAM: crea el contexto, conecta las
/// entradas (ratón/teclado/señales) con la cámara y dibuja cada frame.
///
/// La cuadrícula representa la RAM física (1 celda = 1 pagina de 4 KiB) y el
/// relleno coloreado es la asignacion: los spans de `RamLayout` (procesos
/// ordenados de mayor a menor PSS) se emiten como rectangulos con color de
/// mapa de calor, del mas liviano al mas pesado para que al solaparse gane
/// el grande. El relleno NUNCA desaparece al alejar: cada rectangulo tiene un
/// lado minimo de 1 px (ver scene::buildRamFillGeometry).
///
/// Los datos llegan por `poller_` (hilo de sondeo de /proc, 1 s): el bucle
/// pregunta una vez por frame y, si hay snapshot mas nuevo, reconstruye el
/// layout y marca el relleno como sucio. La geometria de lineas no depende de
/// los datos: solo de la camara (LOD + rebasing).
///
/// Espacio cambia entre el mapa 2D y un RELIEVE 3D (port del mecanismo de
/// `ramview-3D-test`, con desviaciones documentadas): la cuadrícula se tumba
/// (0,9 s), cada PROCESO se extruye a una altura propia segun sus MiB con el
/// mismo v del mapa de calor (1,2 s) y la escena rígida gira 60° sobre X
/// (0,9 s); el arrastre orbita y la rueda acerca. La vuelta replica las fases
/// en espejo. En TresD el sondeo re-sube suelo y prismas como en 2D.
///
/// `run()` es bloqueante: retorna al cerrarse la ventana con el motivo de
/// salida.
class Application {
public:
    static constexpr int kInitialWidth = 1280;
    static constexpr int kInitialHeight = 720;

    /// Inicializa GLFW (una vez por proceso). False si no hay sesión gráfica.
    static bool initializeGLFW();
    static void shutdownGLFW();

    /// Lanza std::runtime_error si no se puede crear la ventana o GLEW.
    /// `initial` es el primer snapshot (ya escaneado por el llamador antes de
    /// abrir la ventana, para que el frame 0 muestre datos reales).
    Application(const scene::Grid& grid, const RamPoller& poller, RamSnapshot initial);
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
    /// Reconstruye la geometría LOD de líneas alrededor de la cámara.
    void refreshGeometry();
    /// Version con origen y densidad explicitos: la entrada en 3D re-encuadra
    /// el LOD al fit de la hoja (no al zoom 2D en curso) y re-basea al centro
    /// exacto de la grid.
    void refreshGeometryCon(const scene::Origin& origen, double unitsPerPixel);
    /// Re-sube el relleno coloreado si algo lo pide (snapshot nuevo, zoom o
    /// re-base del origen). Barato: ~3 quads por proceso.
    void refreshFill();
    /// Re-sube suelo/prismas del modo 3D si algo lo pide (mismos gatillos que
    /// refreshFill, + el progreso de extrusion de la secuencia).
    void refreshRelieve3D();
    /// Proceso bajo el cursor (o -1) + título informativo.
    void updateHover();
    void updateTitle();

    // --- modo 3D (Espacio) ---
    /// Espacio: DosD inicia la ida (re-encuadre LOD al fit 3D y re-base al
    /// centro de la grid); TresD inicia la vuelta desde la pose del arrastre.
    /// Durante Transicion se ignora (bloqueada).
    void toggle3D();
    /// Handoffs de la secuencia: al acabar la ida siembra el arrastre en el
    /// angulo de reposo; al acabar la vuelta restaura la geometria del 2D.
    void avanzarSecuencia3D(double dt);
    /// VP + modelo (dobles -> float) y pase 3D del renderer.
    void render3D();
    /// Hover en 3D: raycast cursor-hoja (solo en etapa TresD).
    void updateHover3D();
    /// Angulos del grupo rigido para el frame actual: los de la secuencia
    /// (DosD/Transicion) o los del arrastre (TresD). {X, Y}.
    [[nodiscard]] std::pair<double, double> angulos3D() const;
    [[nodiscard]] const char* etiquetaFase3D() const;
    /// True si hay (re)construir geometría de líneas este frame.
    [[nodiscard]] bool needsRebuild() const;

    void handleKey(int key, int action, int mods);
    void handleMouseButton(int button, int action);
    void handleCursorPos(double x, double y);
    void handleScroll(double yOffset);
    void handleFramebufferSize(int width, int height);

    const scene::Grid& grid_;
    const RamPoller& poller_;
    scene::RamLayout layout_;             ///< Asignacion proceso -> celdas.
    std::uint64_t appliedSeq_ = 0;        ///< Snapshot ya reflejado en layout_.
    WindowPtr window_;    // declarado antes que renderer_ => se destruye después: el
    scene::Camera2D camera_; // contexto OpenGL sigue vivo al liberar VAO/VBO/shader.
    render::Renderer renderer_;
    ExitReason reason_ = ExitReason::CloseButton;
    scene::Origin origin_{};      // referencia de los vértices subidos a la GPU
    std::int64_t lodStep_ = 0;    // paso LOD actual (0 = todavía no calculado)
    bool geometryBuilt_ = false;  // false hasta la primera subida de geometría
    bool dirty_ = true;           // false => la pantalla ya refleja el estado actual
    bool fillDirty_ = true;       // true => hay que re-subir el buffer de relleno
    double fillUpp_ = -1.0;       // unitsPerPixel de la última subida del relleno
    std::int64_t hoverSpan_ = -1; // span bajo el cursor (-1 = fuera/libre)
    bool dragging_ = false;
    double cursorX_ = 0.0;
    double cursorY_ = 0.0;
    int fbWidth_ = kInitialWidth;
    int fbHeight_ = kInitialHeight;

    // --- estado del modo 3D ---
    scene::Secuencia3D secuencia3d_;        ///< Ida/vuelta con Espacio.
    scene::Rotacion rotacion3d_;            ///< Arrastre orbital en etapa TresD.
    scene::ConfEscena3D conf3d_{};          ///< Encuadre derivado de la grid.
    std::vector<double> alturas3d_;         ///< Una altura por span (MiB->v).
    double dolly3d_ = 1.0;                  ///< Rueda en 3D: 0,5x (lejos) .. 4x.
    double prismaProgresoPrev_ = -1.0;      ///< Ultimo progreso subido a GL.
    bool arrastrando3d_ = false;
    double tPrev_ = 0.0;                    ///< Reloj del tick de animacion.

    /// Rango de dolly de la rueda en 3D (multiplicador sobre la distancia
    /// de fit; 1 = encuadre inicial). Base por scroll identica al zoom 2D.
    static constexpr double kDolly3DMin = 0.5;
    static constexpr double kDolly3DMax = 4.0;
    static constexpr double kDolly3DBase = 1.15;
};

} // namespace app
