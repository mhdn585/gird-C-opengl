#include "app/Application.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <format>
#include <stdexcept>
#include <string>
#include <utility>

#include <GL/glew.h>
#include <GLFW/glfw3.h>

#include "app/SignalHandler.h"

namespace app {

namespace {

void glfwErrorCallback(int /*error*/, const char* description) {
    std::fprintf(stderr, "[GLFW] %s\n", description);
}

/// Un float tiene una resolución de ~2^-23 de su magnitud. Exigir que la
/// magnitud local sea menor que `spacing * kFloatPrecisionUnits` garantiza que
/// dos líneas separadas `spacing` unidades se distinguen con holgura
/// (error <= spacing/64).
constexpr double kFloatPrecisionUnits = 131'072.0; // 2^17

constexpr double kKibPerGib = 1'048'576.0;

} // namespace

// ---------------------------------------------------------------------------
// Ciclo de vida de GLFW (una vez por proceso)
// ---------------------------------------------------------------------------

bool Application::initializeGLFW() {
    glfwSetErrorCallback(glfwErrorCallback);
    return glfwInit() == GLFW_TRUE;
}

void Application::shutdownGLFW() {
    glfwTerminate();
}

void Application::WindowDeleter::operator()(GLFWwindow* window) const {
    glfwDestroyWindow(window);
}

// ---------------------------------------------------------------------------
// Callbacks estáticos de GLFW -> métodos de instancia
// ---------------------------------------------------------------------------

Application* Application::fromWindow(GLFWwindow* window) {
    return static_cast<Application*>(glfwGetWindowUserPointer(window));
}

void Application::keyCallback(GLFWwindow* window, int key, int /*scancode*/, int action,
                              int mods) {
    if (auto* self = fromWindow(window)) {
        self->handleKey(key, action, mods);
    }
}

void Application::mouseButtonCallback(GLFWwindow* window, int button, int action,
                                      int /*mods*/) {
    if (auto* self = fromWindow(window)) {
        self->handleMouseButton(button, action);
    }
}

void Application::cursorPosCallback(GLFWwindow* window, double x, double y) {
    if (auto* self = fromWindow(window)) {
        self->handleCursorPos(x, y);
    }
}

void Application::scrollCallback(GLFWwindow* window, double /*xOffset*/, double yOffset) {
    if (auto* self = fromWindow(window)) {
        self->handleScroll(yOffset);
    }
}

void Application::framebufferSizeCallback(GLFWwindow* window, int width, int height) {
    if (auto* self = fromWindow(window)) {
        self->handleFramebufferSize(width, height);
    }
}

void Application::windowRefreshCallback(GLFWwindow* window) {
    if (auto* self = fromWindow(window)) {
        self->dirty_ = true; // el gestor de ventanas damageó la zona: hay que repintar
    }
}

// ---------------------------------------------------------------------------
// Application
// ---------------------------------------------------------------------------

Application::Application(const scene::Grid& grid, const RamPoller& poller,
                         RamSnapshot initial)
    : grid_{grid}, poller_{poller}, layout_{scene::RamLayout::build(std::move(initial.procs),
                                                                    initial.memTotalKib)},
      appliedSeq_{initial.seq} {
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
    glfwWindowHint(GLFW_SAMPLES, 4); // MSAA para líneas más suaves
    glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);

    window_.reset(glfwCreateWindow(kInitialWidth, kInitialHeight, "ramview", nullptr, nullptr));
    if (!window_) {
        const char* description = nullptr;
        glfwGetError(&description);
        throw std::runtime_error(std::string{"No se pudo crear la ventana OpenGL: "} +
                                 (description ? description : "error desconocido"));
    }

    glfwSetWindowUserPointer(window_.get(), this);
    glfwMakeContextCurrent(window_.get());
    glfwSwapInterval(1); // vsync

    glewExperimental = GL_TRUE;
    if (const GLenum err = glewInit(); err != GLEW_OK) {
        const auto* message = glewGetErrorString(err);
        throw std::runtime_error(std::string{"No se pudo inicializar GLEW: "} +
                                 reinterpret_cast<const char*>(message));
    }
    (void)glGetError(); // consume el error espurio que GLEW deja en algunos drivers

    glfwSetKeyCallback(window_.get(), keyCallback);
    glfwSetMouseButtonCallback(window_.get(), mouseButtonCallback);
    glfwSetCursorPosCallback(window_.get(), cursorPosCallback);
    glfwSetScrollCallback(window_.get(), scrollCallback);
    glfwSetFramebufferSizeCallback(window_.get(), framebufferSizeCallback);
    glfwSetWindowRefreshCallback(window_.get(), windowRefreshCallback);

    glfwGetFramebufferSize(window_.get(), &fbWidth_, &fbHeight_);
    glfwGetCursorPos(window_.get(), &cursorX_, &cursorY_);
}

Application::~Application() = default;

ExitReason Application::run() {
    SignalHandler::reset();

    camera_.fit(grid_.worldWidth(), grid_.worldHeight(), fbWidth_, fbHeight_);
    renderer_.initialize();
    refreshGeometry();
    updateTitle();

    GLFWwindow* window = window_.get();
    while (!glfwWindowShouldClose(window)) {
        // Ctrl+C con foco en la terminal llega como SIGINT.
        if (SignalHandler::interrupted()) {
            reason_ = ExitReason::Interrupted;
            break;
        }

        // Se espera a que haya eventos (con despertador periodico para poder ver
        // la senal de INT y el tick del sondeo). Sin eventos no se gasta CPU ni GPU.
        glfwWaitEventsTimeout(0.25);

        // Sondeo: si el hilo de /proc publico un snapshot mas nuevo, se aplica.
        if (auto snap = poller_.takeNewerThan(appliedSeq_)) {
            layout_ = scene::RamLayout::build(std::move(snap->procs), snap->memTotalKib);
            appliedSeq_ = snap->seq;
            fillDirty_ = true; // el mapa de calor cambia con los datos
            hoverSpan_ = -1;   // los intervalos se barajaron: el hover viejo miente
            updateHover();
            updateTitle();
        }

        // LOD: la geometria de lineas se regenera cuando el paso "bonito"
        // cambia o hace falta re-basear el origen.
        if (needsRebuild()) {
            refreshGeometry();
        }

        refreshFill();

        if (!dirty_ || fbWidth_ <= 0 || fbHeight_ <= 0) {
            continue; // nada que repintar (o ventana minimizada)
        }

        const scene::Camera2D::Vec2 origin{origin_.x, origin_.y};
        renderer_.draw(camera_.projectionMatrix(fbWidth_, fbHeight_, origin), fbWidth_,
                       fbHeight_);
        glfwSwapBuffers(window);
        dirty_ = false; // solo se repinta cuando algo cambia (pan/zoom/resize/damage/datos)
    }

    glfwSetWindowShouldClose(window, GLFW_TRUE);
    return reason_;
}

void Application::closeSession(ExitReason reason) {
    reason_ = reason;
    glfwSetWindowShouldClose(window_.get(), GLFW_TRUE);
}

void Application::refreshGeometry() {
    // Origen en la celda más cercana al centro: los valores redondos evitan que
    // un pan sub-píxel cambie las coordenadas locales de todos los vértices.
    origin_ = {std::round(camera_.center().x), std::round(camera_.center().y)};

    const scene::LodGeometry geometry =
        scene::buildLodGeometry(grid_, camera_.unitsPerPixel(), origin_);
    lodStep_ = geometry.step;
    renderer_.uploadLevels(geometry);
    geometryBuilt_ = true;
    fillDirty_ = true; // los vertices del relleno tambien dependen del origen
    dirty_ = true;

    updateTitle();
}

void Application::refreshFill() {
    const double upp = camera_.unitsPerPixel();
    if (!fillDirty_ && upp == fillUpp_) {
        return; // ni datos ni zoom: nada que re-subir
    }
    renderer_.uploadFill(scene::buildRamFillGeometry(layout_, origin_, upp));
    fillUpp_ = upp;
    fillDirty_ = false;
    dirty_ = true;
}

void Application::updateHover() {
    const auto world = camera_.screenToWorld(cursorX_, cursorY_, fbWidth_, fbHeight_);
    const std::int64_t cell = scene::cellIndexAtWorld(layout_.dims(), world.x, world.y);
    hoverSpan_ = cell < 0 ? -1 : layout_.spanIndexAt(cell);
}

void Application::updateTitle() {
    const double usedGiB = static_cast<double>(layout_.usedPages()) *
                                   scene::kPageKib / kKibPerGib;
    const double totalGiB =
        static_cast<double>(layout_.capacity()) * scene::kPageKib / kKibPerGib;
    std::string title = std::format(
        "ramview — {:.2f} / {:.1f} GiB — {} procesos", usedGiB, totalGiB,
        layout_.spans().size());
    if (layout_.droppedByCapacity() > 0) {
        title += std::format(" ({} sin hueco)", layout_.droppedByCapacity());
    }
    if (hoverSpan_ >= 0 && static_cast<std::size_t>(hoverSpan_) < layout_.spans().size()) {
        const auto& span = layout_.spans()[static_cast<std::size_t>(hoverSpan_)];
        title += std::format(" — {} ({}) — {:.1f} MiB", span.name, span.pid,
                             static_cast<double>(span.pssKib) / 1024.0);
    }
    glfwSetWindowTitle(window_.get(), title.c_str());
}

bool Application::needsRebuild() const {
    if (!geometryBuilt_) {
        return true;
    }

    // 1) LOD: cambiar de peldaño de paso obliga a regenerar la decimación.
    //    stepFor (no computeStep): incluye el suelo de presupuesto por líneas,
    //    que es el paso que buildLodGeometry usa realmente en el zoom profundo.
    if (scene::stepFor(grid_, camera_.unitsPerPixel()) != lodStep_) {
        return true;
    }

    // 2) Rebase: si la cámara se alejó demasiado del origen de los vértices,
    //    las coordenadas locales perderían resolución frente al espaciado de
    //    línea más pequeño dibujado.
    const auto center = camera_.center();
    const double drift = std::hypot(center.x - origin_.x, center.y - origin_.y);
    const double halfSpan = 0.5 * static_cast<double>(std::max(fbWidth_, fbHeight_)) *
                            camera_.unitsPerPixel();
    const double spacing = static_cast<double>(lodStep_);
    // Si la propia pantalla ya cubre más de la cota de precisión, re-basear no
    // ganaría nada: se deja margen de una pantalla para no re-subir sin motivo.
    const double budget = std::max(halfSpan, spacing * kFloatPrecisionUnits);
    return drift > budget;
}

// ---------------------------------------------------------------------------
// Entrada del usuario
// ---------------------------------------------------------------------------

void Application::handleKey(int key, int action, int mods) {
    if (action != GLFW_PRESS && action != GLFW_REPEAT) {
        return;
    }

    const bool ctrl = (mods & GLFW_MOD_CONTROL) != 0;
    if (!ctrl) {
        return;
    }

    // Con la ventana enfocada, Ctrl+C NO produce SIGINT (el teclado va a la
    // ventana): lo capturamos aquí y lo tratamos igual que la señal.
    if (key == GLFW_KEY_Q) {
        closeSession(ExitReason::Quit);
    } else if (key == GLFW_KEY_C) {
        closeSession(ExitReason::Interrupted);
    }
}

void Application::handleMouseButton(int button, int action) {
    if (button != GLFW_MOUSE_BUTTON_LEFT) {
        return;
    }

    dragging_ = (action == GLFW_PRESS);
    if (dragging_) {
        // Punto de anclaje del arrastre: el cursor donde se pulsó.
        glfwGetCursorPos(window_.get(), &cursorX_, &cursorY_);
    }
}

void Application::handleCursorPos(double x, double y) {
    if (dragging_) {
        camera_.panByPixels(x - cursorX_, y - cursorY_);
        dirty_ = true;
    }
    cursorX_ = x;
    cursorY_ = y;
    // Hover: solo cambia el titulo (no el framebuffer), pero hay que recalcular
    // cuando el cursor pasa de un proceso a otro.
    const auto before = hoverSpan_;
    updateHover();
    if (hoverSpan_ != before) {
        updateTitle();
    }
}

void Application::handleScroll(double yOffset) {
    camera_.zoomByScroll(yOffset, cursorX_, cursorY_, fbWidth_, fbHeight_);
    dirty_ = true;
}

void Application::handleFramebufferSize(int width, int height) {
    fbWidth_ = width;
    fbHeight_ = height;
    dirty_ = true;
    updateHover(); // el mismo punto de pantalla ahora ve otra celda
    updateTitle();
}

} // namespace app
