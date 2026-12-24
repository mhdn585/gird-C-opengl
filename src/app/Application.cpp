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

    // Encuadre 3D derivado de la grid y alturas del primer snapshot: el
    // relieve se mantiene al dia con el mismo pipeline que el mapa 2D.
    conf3d_.cols = static_cast<double>(grid_.cols());
    conf3d_.rows = static_cast<double>(grid_.rows());
    conf3d_.hMax = scene::alturaMaxima(layout_.dims());
    conf3d_.anchoPx = static_cast<double>(fbWidth_);
    conf3d_.altoPx = static_cast<double>(fbHeight_);
    alturas3d_ = scene::alturasProcesos(layout_);
}

Application::~Application() = default;

ExitReason Application::run() {
    SignalHandler::reset();

    camera_.fit(grid_.worldWidth(), grid_.worldHeight(), fbWidth_, fbHeight_);
    renderer_.initialize();
    refreshGeometry();
    updateTitle();
    tPrev_ = glfwGetTime();

    GLFWwindow* window = window_.get();
    while (!glfwWindowShouldClose(window)) {
        // Ctrl+C con foco en la terminal llega como SIGINT.
        if (SignalHandler::interrupted()) {
            reason_ = ExitReason::Interrupted;
            break;
        }

        // Se espera a que haya eventos (con despertador periodico para poder ver
        // la senal de INT y el tick del sondeo). Sin eventos no se gasta CPU ni GPU.
        // Con la secuencia 3D o el arrastre en curso, el despertador pasa a 1/60 s
        // como en la demo: sigue sin ser un bucle continuo (en reposo vuelve a 0.25).
        const bool enTresD = secuencia3d_.etapa() == scene::Etapa3D::TresD;
        const bool animando = secuencia3d_.activa() ||
                              (enTresD && (arrastrando3d_ || !rotacion3d_.converge()));
        glfwWaitEventsTimeout(animando ? 1.0 / 60.0 : 0.25);

        const double ahora = glfwGetTime();
        const double dt = ahora - tPrev_;
        tPrev_ = ahora;

        // Sondeo: si el hilo de /proc publico un snapshot mas nuevo, se aplica.
        // En 3D el pipeline es el mismo: alturas y relleno se re-sube con los
        // datos (el mapa NUNCA deja de actualizarse).
        if (auto snap = poller_.takeNewerThan(appliedSeq_)) {
            layout_ = scene::RamLayout::build(std::move(snap->procs), snap->memTotalKib);
            appliedSeq_ = snap->seq;
            alturas3d_ = scene::alturasProcesos(layout_);
            fillDirty_ = true; // el mapa de calor cambia con los datos
            hoverSpan_ = -1;   // los intervalos se barajaron: el hover viejo miente
            updateHover();
            updateTitle();
        }

        // Secuencia 3D / arrastre orbital (solo tienen reloj si estan activos).
        if (secuencia3d_.activa()) {
            avanzarSecuencia3D(dt);
        } else if (enTresD && (arrastrando3d_ || !rotacion3d_.converge())) {
            rotacion3d_.tick(dt);
            dirty_ = true;
        }

        if (secuencia3d_.etapa() == scene::Etapa3D::DosD) {
            // LOD: la geometria de lineas se regenera cuando el paso "bonito"
            // cambia o hace falta re-basear el origen. En 3D la camara 2D esta
            // congelada y el LOD se fijo al entrar: no se toca.
            if (needsRebuild()) {
                refreshGeometry();
            }
            refreshFill();
        } else {
            refreshRelieve3D();
        }

        if (!dirty_ || fbWidth_ <= 0 || fbHeight_ <= 0) {
            continue; // nada que repintar (o ventana minimizada)
        }

        if (secuencia3d_.etapa() == scene::Etapa3D::DosD) {
            const scene::Camera2D::Vec2 origin{origin_.x, origin_.y};
            renderer_.draw(camera_.projectionMatrix(fbWidth_, fbHeight_, origin), fbWidth_,
                           fbHeight_);
        } else {
            render3D();
        }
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
    refreshGeometryCon({std::round(camera_.center().x), std::round(camera_.center().y)},
                       camera_.unitsPerPixel());
}

void Application::refreshGeometryCon(const scene::Origin& origen, double unitsPerPixel) {
    origin_ = origen;

    const scene::LodGeometry geometry =
        scene::buildLodGeometry(grid_, unitsPerPixel, origin_);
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

// ---------------------------------------------------------------------------
// Modo 3D (port del mecanismo de ramview-3D-test con desviaciones
// documentadas: escena rigida, alturas por proceso, vuelta espejo)
// ---------------------------------------------------------------------------

void Application::refreshRelieve3D() {
    const double p = secuencia3d_.progresoExtrusion();
    if (!fillDirty_ && p == prismaProgresoPrev_) {
        return; // ni datos ni progreso: en reposo cero GL (regla del bucle)
    }
    if (fillDirty_) {
        renderer_.uploadSuelo3D(scene::buildRamSuelo3D(layout_, origin_));
    }
    renderer_.uploadPrismas3D(scene::buildRamPrismas3D(layout_, alturas3d_, origin_, p));
    fillDirty_ = false;
    prismaProgresoPrev_ = p;
    dirty_ = true;
}

void Application::toggle3D() {
    if (secuencia3d_.activa()) {
        return; // bloqueada durante la transicion, como la demo
    }
    if (secuencia3d_.etapa() == scene::Etapa3D::DosD) {
        // Re-encuadre del LOD al fit 3D (la hoja entera, no el zoom 2D en
        // curso) y re-base al centro exacto de la grid: los buffers 3D se
        // emiten alrededor de ese origen.
        const scene::Origin centroGrid{static_cast<double>(grid_.cols()) * 0.5,
                                       static_cast<double>(grid_.rows()) * 0.5};
        const double uppFit =
            std::max(centroGrid.x / static_cast<double>(fbWidth_ > 0 ? fbWidth_ : 1),
                     centroGrid.y / static_cast<double>(fbHeight_ > 0 ? fbHeight_ : 1));
        refreshGeometryCon(centroGrid, uppFit);
        dolly3d_ = 1.0;
        prismaProgresoPrev_ = -1.0;
        hoverSpan_ = -1;
        secuencia3d_.espacio();
    } else {
        // Desde TresD: la vuelta hereda la pose del arrastre sin saltos.
        const auto [rx, ry] = angulos3D();
        secuencia3d_.espacio(rx, ry);
    }
    updateTitle();
    dirty_ = true;
}

void Application::avanzarSecuencia3D(double dt) {
    const auto etapaAntes = secuencia3d_.etapa();
    const bool faseAntes = secuencia3d_.fase() != scene::Fase3D::Ninguna;
    secuencia3d_.tick(dt);
    const auto etapaAhora = secuencia3d_.etapa();

    if (etapaAhora != etapaAntes) {
        if (etapaAhora == scene::Etapa3D::TresD) {
            // Handoff (mismo pattern de la demo): el arrastre nace en el
            // angulo de reposo para que el control cambie sin salto visible.
            rotacion3d_.sembrar(scene::Secuencia3D::kAnguloReposo);
        } else if (etapaAhora == scene::Etapa3D::DosD) {
            // Fin de la vuelta: el 2D retoma su camara intacta; hay que
            // rehacer LOD/relleno con el origen y upp del Camera2D.
            rotacion3d_.reset();
            dolly3d_ = 1.0;
            prismaProgresoPrev_ = -1.0;
            hoverSpan_ = -1;
            refreshGeometry();
            updateHover();
        }
        updateTitle();
    } else if ((secuencia3d_.fase() != scene::Fase3D::Ninguna) != faseAntes) {
        updateTitle(); // cambio de fase dentro de la misma etapa
    }
    dirty_ = true;
}

std::pair<double, double> Application::angulos3D() const {
    if (secuencia3d_.etapa() == scene::Etapa3D::TresD) {
        return {rotacion3d_.x(), rotacion3d_.y()};
    }
    return {secuencia3d_.anguloGrupoX(), secuencia3d_.anguloGrupoY()};
}

void Application::render3D() {
    const auto [angX, angY] = angulos3D();
    const scene::Pose3D pose =
        scene::poseConProgreso(conf3d_, secuencia3d_.progresoCamara(), dolly3d_);
    const auto vp = scene::mul(scene::proyeccion3D(conf3d_, dolly3d_),
                               scene::mirada(pose.ojo, pose.objetivo, {0.0, 1.0, 0.0}));
    const auto modelo =
        scene::modeloEscena3D(scene::pivoteEscena3D(conf3d_), angX, angY);
    renderer_.draw3d(scene::aFloat(vp), scene::aFloat(modelo), fbWidth_, fbHeight_);
}

void Application::updateHover3D() {
    const auto [angX, angY] = angulos3D();
    const scene::Vec3 piv = scene::pivoteEscena3D(conf3d_);
    const scene::Pose3D pose =
        scene::poseConProgreso(conf3d_, secuencia3d_.progresoCamara(), dolly3d_);
    const std::int64_t celda = scene::celdaBajoCursor3D(
        pose, conf3d_.fovRad, scene::modeloEscena3D(piv, angX, angY),
        scene::modeloEscena3DInverso(piv, angX, angY), cursorX_, cursorY_, fbWidth_,
        fbHeight_, layout_.dims(), origin_);
    hoverSpan_ = celda < 0 ? -1 : layout_.spanIndexAt(celda);
}

const char* Application::etiquetaFase3D() const {
    switch (secuencia3d_.fase()) {
        case scene::Fase3D::Tumbado:
            return "3D: tumbando la cuadrícula…";
        case scene::Fase3D::Extrusion:
            return "3D: extruyendo los procesos…";
        case scene::Fase3D::Giro:
            return "3D: giro de 60°…";
        case scene::Fase3D::Regiro:
            return "3D: enderezando el relieve…";
        case scene::Fase3D::Pliegue:
            return "3D: plegando las torres…";
        case scene::Fase3D::Levantado:
            return "3D: levantando la cuadrícula…";
        case scene::Fase3D::Ninguna:
            break;
    }
    return secuencia3d_.etapa() == scene::Etapa3D::TresD ? "3D: arrastra para orbitar"
                                                         : "3D";
}

void Application::updateHover() {
    if (secuencia3d_.activa()) {
        hoverSpan_ = -1; // la transicion reacomoda el mapa: no hay celda fiable
        return;
    }
    if (secuencia3d_.etapa() == scene::Etapa3D::TresD) {
        updateHover3D();
        return;
    }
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
    if (secuencia3d_.etapa() != scene::Etapa3D::DosD) {
        title += std::format(" — {}", etiquetaFase3D()); // la "píldora" de la demo va aqui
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
    if (ctrl) {
        // Con la ventana enfocada, Ctrl+C NO produce SIGINT (el teclado va a la
        // ventana): lo capturamos aquí y lo tratamos igual que la señal.
        if (key == GLFW_KEY_Q) {
            closeSession(ExitReason::Quit);
        } else if (key == GLFW_KEY_C) {
            closeSession(ExitReason::Interrupted);
        }
        return;
    }

    if (key == GLFW_KEY_SPACE && action == GLFW_PRESS) {
        // Espacio: 2D -> secuencia de ida; 3D -> vuelta espejo. (GLFW_REPEAT
        // ignorado a proposito: mantener la tecla no reinicia la transicion.)
        toggle3D();
    }
}

void Application::handleMouseButton(int button, int action) {
    if (button != GLFW_MOUSE_BUTTON_LEFT) {
        return;
    }
    if (secuencia3d_.activa()) {
        return; // durante la transicion ni arrastre ni pan (como la demo)
    }
    if (secuencia3d_.etapa() == scene::Etapa3D::TresD) {
        arrastrando3d_ = (action == GLFW_PRESS);
        if (arrastrando3d_) {
            glfwGetCursorPos(window_.get(), &cursorX_, &cursorY_);
        }
        return;
    }

    dragging_ = (action == GLFW_PRESS);
    if (dragging_) {
        // Punto de anclaje del arrastre: el cursor donde se pulsó.
        glfwGetCursorPos(window_.get(), &cursorX_, &cursorY_);
    }
}

void Application::handleCursorPos(double x, double y) {
    if (secuencia3d_.activa()) {
        return; // entrada bloqueada durante la transicion
    }
    if (secuencia3d_.etapa() == scene::Etapa3D::TresD) {
        if (arrastrando3d_) {
            rotacion3d_.arrastrar(x - cursorX_, y - cursorY_);
            dirty_ = true;
        }
    } else if (dragging_) {
        camera_.panByPixels(x - cursorX_, y - cursorY_);
        dirty_ = true;
    }
    cursorX_ = x;
    cursorY_ = y;
    // Hover: solo cambia el titulo (no el framebuffer), pero hay que recalcular
    // cuando el cursor pasa de un proceso a otro (en 3D, por raycast al suelo).
    const auto before = hoverSpan_;
    updateHover();
    if (hoverSpan_ != before) {
        updateTitle();
    }
}

void Application::handleScroll(double yOffset) {
    if (secuencia3d_.activa()) {
        return;
    }
    if (secuencia3d_.etapa() == scene::Etapa3D::TresD) {
        // Rueda = dolly sobre la distancia de fit (el zoom ortografico 2D no
        // tiene traduccion directa a perspectiva).
        dolly3d_ = std::clamp(dolly3d_ * std::pow(kDolly3DBase, yOffset), kDolly3DMin,
                              kDolly3DMax);
        dirty_ = true;
        return;
    }
    camera_.zoomByScroll(yOffset, cursorX_, cursorY_, fbWidth_, fbHeight_);
    dirty_ = true;
}

void Application::handleFramebufferSize(int width, int height) {
    fbWidth_ = width;
    fbHeight_ = height;
    conf3d_.anchoPx = width > 0 ? static_cast<double>(width) : 1.0;
    conf3d_.altoPx = height > 0 ? static_cast<double>(height) : 1.0;
    dirty_ = true;
    updateHover(); // el mismo punto de pantalla ahora ve otra celda
    updateTitle();
}

} // namespace app
