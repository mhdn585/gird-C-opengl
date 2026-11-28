#include "app/Application.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <format>
#include <stdexcept>
#include <string>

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

} // namespace

// ---------------------------------------------------------------------------
// Ciclo de vida de GLFW (una vez por proceso, alrededor del bucle de sesiones)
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

Application::Application(const scene::Grid& grid, scene::LodMode mode)
    : grid_{grid}, mode_{mode} {
    const std::string title = std::format("Cuadrícula 2D — {} filas × {} columnas",
                                          grid_.rows(), grid_.cols());

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
    glfwWindowHint(GLFW_SAMPLES, 4); // MSAA para líneas más suaves
    glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);

    window_.reset(
        glfwCreateWindow(kInitialWidth, kInitialHeight, title.c_str(), nullptr, nullptr));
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
    renderer_.initialize(mode_ == scene::LodMode::Adaptive ? render::BufferUsage::Dynamic
                                                           : render::BufferUsage::Static);
    if (mode_ == scene::LodMode::Flat) {
        ensureFlatGeometryFits();
    }
    refreshGeometry();

    GLFWwindow* window = window_.get();
    while (!glfwWindowShouldClose(window)) {
        // Ctrl+C con foco en la terminal llega como SIGINT.
        if (SignalHandler::interrupted()) {
            reason_ = ExitReason::ReturnToMenu;
            break;
        }

        // Se espera a que haya eventos (con despertador periodico para poder ver
        // la senal de INT). Sin eventos no se gasta CPU ni GPU.
        glfwWaitEventsTimeout(0.25);

        // LOD: la geometria se regenera cuando el paso "bonito" cambia. En modo
        // plano el unico motivo es re-basear el origen por precision.
        if (needsRebuild()) {
            refreshGeometry();
        }

        if (!dirty_ || fbWidth_ <= 0 || fbHeight_ <= 0) {
            continue; // nada que repintar (o ventana minimizada)
        }

        const scene::Camera2D::Vec2 origin{origin_.x, origin_.y};
        renderer_.draw(camera_.projectionMatrix(fbWidth_, fbHeight_, origin), fbWidth_,
                       fbHeight_);
        glfwSwapBuffers(window);
        dirty_ = false; // solo se repinta cuando algo cambia (pan/zoom/resize/damage)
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
        mode_ == scene::LodMode::Adaptive
            ? scene::buildLodGeometry(grid_, camera_.unitsPerPixel(), origin_)
            : scene::buildFlatGeometry(grid_, origin_);
    lodStep_ = geometry.step;
    renderer_.uploadLevels(geometry);
    geometryBuilt_ = true;
    dirty_ = true;

    updateTitle();
}

void Application::updateTitle() {
    std::string title = std::format("Cuadrícula 2D — {} filas × {} columnas — LOD: {}",
                                    grid_.rows(), grid_.cols(), scene::titleName(mode_));
    if (mode_ == scene::LodMode::Adaptive) {
        title += std::format(" — paso: {}", lodStep_);
    }
    glfwSetWindowTitle(window_.get(), title.c_str());
}

bool Application::needsRebuild() const {
    if (!geometryBuilt_) {
        return true;
    }

    // 1) LOD: cambiar de peldaño de paso obliga a regenerar la decimación.
    if (mode_ == scene::LodMode::Adaptive &&
        scene::computeStep(camera_.unitsPerPixel()) != lodStep_) {
        return true;
    }

    // 2) Rebase: si la cámara se alejó demasiado del origen de los vértices,
    //    las coordenadas locales perderían resolución frente al espaciado de
    //    línea más pequeño dibujado.
    const auto center = camera_.center();
    const double drift = std::hypot(center.x - origin_.x, center.y - origin_.y);
    const double halfSpan = 0.5 * static_cast<double>(std::max(fbWidth_, fbHeight_)) *
                            camera_.unitsPerPixel();
    const double spacing =
        mode_ == scene::LodMode::Adaptive ? static_cast<double>(lodStep_) : 1.0;
    // Si la propia pantalla ya cubre más de la cota de precisión, re-basear no
    // ganaría nada: se deja margen de una pantalla para no re-subir sin motivo.
    const double budget = std::max(halfSpan, spacing * kFloatPrecisionUnits);
    return drift > budget;
}

void Application::ensureFlatGeometryFits() const {
    const std::int64_t lines = scene::flatLineCount(grid_);

    // Red de seguridad: el menu ya valida esto antes de abrir la ventana, pero la
    // app no debe intentar reservar lo que es imposible de indexar.
    if (lines > scene::kMaxLinesPerBuffer) {
        throw std::overflow_error(
            std::format("El modo plano necesitaría {} líneas de cuadrícula; el máximo "
                        "indexable por un buffer OpenGL es {}.",
                        lines, scene::kMaxLinesPerBuffer));
    }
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
        closeSession(ExitReason::ReturnToMenu);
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
}

void Application::handleScroll(double yOffset) {
    camera_.zoomByScroll(yOffset, cursorX_, cursorY_, fbWidth_, fbHeight_);
    dirty_ = true;
}

void Application::handleFramebufferSize(int width, int height) {
    fbWidth_ = width;
    fbHeight_ = height;
    dirty_ = true;
}

} // namespace app
