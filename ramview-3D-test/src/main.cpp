/// ramview-3D-test: port C++/OpenGL de la demo HTML '2d>3d/cubo2d-a-3d.html',
/// con menu de terminal para elegir demo ANTES de abrir la ventana.
///
/// Opcion 1 (la del HTML): un cuadrado 2D vive frente a la camara (etapa 1);
/// un click (o Espacio) dispara la secuencia: el cuadrado se tumba en el
/// mundo 3D, se extruye hacia arriba hasta volverse cubo con el cuadrado
/// como base y gira 60° sobre el eje X (etapa 2); en etapa 3 se rota
/// arrastrando sobre su centro desde esa pose inclinada.
/// Opcion 2: lo mismo con una cuadricula de N celdas (2..100) que se tumba
/// como piso y se extruye en columnas de altura decreciente (celda 1 la mas
/// alta). Lineas blancas sobre fondo negro, sin caras.
///
/// La etiqueta de etapa y el texto del boton viven en el TITULO de la ventana
/// (no hay texto en pantalla: desviacion documentada en el README).
/// Ctrl+C / Ctrl+Q / cerrar ventana: salir.

#include <cmath>
#include <cstdio>
#include <exception>
#include <format>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include <GL/glew.h>
#include <GLFW/glfw3.h>

#include "scene/CamPose.h"
#include "scene/Cuadricula.h"
#include "scene/Geometria.h"
#include "scene/Mat4.h"
#include "scene/Menu.h"
#include "scene/Rotacion.h"
#include "scene/Secuencia.h"
#include "render/RenderGL.h"

namespace {

struct WindowDeleter {
    void operator()(GLFWwindow* w) const { glfwDestroyWindow(w); }
};
using WindowPtr = std::unique_ptr<GLFWwindow, WindowDeleter>;

// Etiquetas literales de la demo (chip + boton del HTML).
constexpr const char* kEtiquetaEtapa1 = "Etapa 1: Mundo 2D — Cuadrado 2D";
constexpr const char* kEtiquetaTumbado = "Transición: el cuadrado se tumba en el mundo 3D…";
constexpr const char* kEtiquetaExtrusion = "Extrusión automática: el plano se convierte en cubo…";
constexpr const char* kEtiquetaGiro = "Giro de corrección: el cubo se inclina 60° sobre el eje X…";
constexpr const char* kEtiquetaEtapa3 = "Etapa 3: Cubo 3D — Inclinado 60°, arrastra para rotarlo";
constexpr const char* kBotonSiguiente = "Siguiente etapa →";
constexpr const char* kBotonPuntos = "…";
constexpr const char* kBotonReiniciar = "Reiniciar ↺";

class Demo {
public:
    bool iniciar(const scene::SeleccionDemo& sel);
    void bucle();
    ~Demo();

private:
    // --- callbacks GLFW -> metodos ---
    static void cbKey(GLFWwindow* w, int key, int scancode, int action, int mods);
    static void cbCursor(GLFWwindow* w, double x, double y);
    static void cbBoton(GLFWwindow* w, int boton, int accion, int mods);
    static void cbResize(GLFWwindow* w, int ancho, int alto);

    void manejarTecla(int key, int action, int mods);
    void moverCursor(double x, double y);
    void presionRaton(double x, double y);
    void soltarRaton();
    void ventanaRedimensionada(int ancho, int alto);

    void accionBoton();
    void refrescarUI();
    void pintar();
    /// Angulo actual del elemento sobre el eje X, en grados: el MISMO escalar
    /// que pintar() mete en rotacionX() (rotacion_ heredado en etapa 3, el de
    /// la secuencia en las fases automaticas), asi la consola no puede
    /// discrepar del dibujo ni durante el lerp del arrastre.
    [[nodiscard]] double gradosEjeX() const;
    /// Linea viva de consola (\\r): solo se llama cuando hubo frame nuevo.
    void emitirMedidor();

    static Demo* desdeVentana(GLFWwindow* w) {
        return static_cast<Demo*>(glfwGetWindowUserPointer(w));
    }

    WindowPtr ventana_;
    GLFWcursor* cursorMano_ = nullptr;  // forma estandar: grab/grabbing del HTML colapsan
    scene::ConfDemo conf_{};
    scene::Secuencia secuencia_{conf_};
    scene::Rotacion rotacion_;
    render::RenderGL render_;

    // Seleccion del menu: opcion 1 = cubo clasico; 2 = cuadricula en barras.
    scene::SeleccionDemo sel_{};
    scene::EstructuraGrid estruct_{};
    std::vector<double> alturas_;
    bool barras_ = false;
    double pBarraPrev_ = -1.0;  // ultimo progreso subido a la malla de cajas
    // Titulos: opcion 1 = literales del HTML (salvo el giro anadido y su
    // consecuencia en etapa 3); opcion 2 se re-escriben en iniciar().
    std::string etiqueta1_ = kEtiquetaEtapa1;
    std::string etiquetaTumbado_ = kEtiquetaTumbado;
    std::string etiquetaExtrusion_ = kEtiquetaExtrusion;
    std::string etiquetaGiro_ = kEtiquetaGiro;
    std::string etiquetaEtapa3_ = kEtiquetaEtapa3;

    bool arrastrando_ = false;
    double ultimoX_ = 0.0;
    double ultimoY_ = 0.0;
    bool dirty_ = true;
    double tPrev_ = 0.0;
};

void Demo::cbKey(GLFWwindow* w, int key, int /*scancode*/, int action, int mods) {
    if (auto* self = desdeVentana(w)) {
        self->manejarTecla(key, action, mods);
    }
}

void Demo::cbCursor(GLFWwindow* w, double x, double y) {
    if (auto* self = desdeVentana(w)) {
        self->moverCursor(x, y);
    }
}

void Demo::cbBoton(GLFWwindow* w, int boton, int accion, int /*mods*/) {
    auto* self = desdeVentana(w);
    if (!self || boton != GLFW_MOUSE_BUTTON_LEFT) {
        return;
    }
    if (accion == GLFW_PRESS) {
        double x = 0.0;
        double y = 0.0;
        glfwGetCursorPos(w, &x, &y);
        self->presionRaton(x, y);
    } else if (accion == GLFW_RELEASE) {
        self->soltarRaton();
    }
}

void Demo::cbResize(GLFWwindow* w, int ancho, int alto) {
    if (auto* self = desdeVentana(w)) {
        self->ventanaRedimensionada(ancho, alto);
    }
}

void Demo::manejarTecla(int key, int action, int mods) {
    const bool presion = action == GLFW_PRESS || action == GLFW_REPEAT;
    if (presion && (mods & GLFW_MOD_CONTROL) && (key == GLFW_KEY_Q || key == GLFW_KEY_C)) {
        glfwSetWindowShouldClose(ventana_.get(), GLFW_TRUE);
        return;
    }
    if (presion && (key == GLFW_KEY_SPACE || key == GLFW_KEY_ENTER || key == GLFW_KEY_KP_ENTER)) {
        accionBoton();  // equivalente al click del boton DOM
    }
}

void Demo::moverCursor(double x, double y) {
    if (arrastrando_ && secuencia_.etapa() == scene::Etapa::Cubo && !secuencia_.bloqueada()) {
        rotacion_.arrastrar(x - ultimoX_, y - ultimoY_);
        dirty_ = true;
    }
    ultimoX_ = x;
    ultimoY_ = y;
}

void Demo::presionRaton(double x, double y) {
    if (secuencia_.bloqueada()) {
        return;  // durante la transicion ni boton ni arrastre
    }
    if (render_.pildoraContiene(x, y)) {
        accionBoton();
    } else if (secuencia_.etapa() == scene::Etapa::Cubo) {
        arrastrando_ = true;
        ultimoX_ = x;
        ultimoY_ = y;
    }
}

void Demo::soltarRaton() {
    arrastrando_ = false;
}

void Demo::ventanaRedimensionada(int ancho, int alto) {
    conf_.anchoPx = ancho > 0 ? ancho : 1;
    conf_.altoPx = alto > 0 ? alto : 1;
    secuencia_.setConf(conf_);
    render_.setTamanoVentana(static_cast<int>(conf_.anchoPx), static_cast<int>(conf_.altoPx));
    dirty_ = true;
    // Las poses se recalculan solas al pintar (igual que la demo en resize,
    // y durante la transicion usan el H nuevo cuadro a cuadro).
}

void Demo::accionBoton() {
    if (secuencia_.bloqueada()) {
        return;
    }
    if (secuencia_.etapa() == scene::Etapa::Cubo) {
        rotacion_.reset();  // alResetearRotacion() del HTML
    }
    secuencia_.clic();
    refrescarUI();
    dirty_ = true;
}

void Demo::refrescarUI() {
    const auto etapa = secuencia_.etapa();
    const auto fase = secuencia_.fase();

    std::string etiqueta = etiqueta1_;
    const char* boton = kBotonSiguiente;
    if (etapa == scene::Etapa::Transicion) {
        if (fase == scene::FaseSecuencia::Giro) {
            etiqueta = etiquetaGiro_;
        } else if (fase == scene::FaseSecuencia::Extrusion) {
            etiqueta = etiquetaExtrusion_;
        } else {
            etiqueta = etiquetaTumbado_;
        }
        boton = kBotonPuntos;
    } else if (etapa == scene::Etapa::Cubo) {
        etiqueta = etiquetaEtapa3_;
        boton = kBotonReiniciar;
    }
    const std::string titulo = std::format("{} — [clic/Espacio] {}", etiqueta, boton);
    glfwSetWindowTitle(ventana_.get(), titulo.c_str());

    // grab/grabbing no existen como modos de cursor: una sola mano en etapa 3.
    glfwSetCursor(ventana_.get(), etapa == scene::Etapa::Cubo ? cursorMano_ : nullptr);
}

void Demo::pintar() {
    const scene::Pose cam = secuencia_.camara();
    const auto vista = scene::mirada(cam.ojo, cam.objetivo, {0.0, 1.0, 0.0});
    const auto vp = scene::mul(scene::proyeccion(conf_), vista);

    scene::EstadoEscena est = secuencia_.estado();
    if (secuencia_.etapa() == scene::Etapa::Cubo) {
        est.rotGrupoX = rotacion_.x();
        est.rotGrupoY = rotacion_.y();
    }
    // Orden 'XYZ' de Three.js (Rx*Ry*Rz), rz = 0 siempre en la demo.
    const auto grupo = scene::mul(scene::rotacionX(est.rotGrupoX), scene::rotacionY(est.rotGrupoY));

    const auto modeloPlano = scene::mul(grupo, scene::rotacionX(est.rotPlanoX));
    scene::Mat4 modeloCaja = scene::identidad();
    if (barras_) {
        // Opcion 2: las barras vienen construidas en coordenadas de mundo
        // (base clavada en y=0); el arrastre de etapa 3 gira alrededor del
        // centro del volumen (0, kAlturaCeldaMax/2, 0), como el cubo. Durante
        // la transicion G es identidad y las dos traslaciones se cancelan.
        const double piv = scene::kAlturaCeldaMax / 2.0;
        modeloCaja = scene::mul(
            scene::mul(scene::traslacion({0.0, piv, 0.0}), grupo),
            scene::traslacion({0.0, -piv, 0.0}));
        // Re-subida solo mientras cambie el progreso: en reposo cero GL.
        const double p = secuencia_.progresoExtrusion();
        if (est.cajaVisible && p != pBarraPrev_) {
            render_.setCaja(scene::aristasBarras(conf_.lado, estruct_, alturas_, p));
            pBarraPrev_ = p;
        }
    } else {
        // world = T(pos) * G * S(escala): desviacion deliberada del compose()
        // del HTML (G * T * S) para girar el cubo sobre su propio centro.
        // Durante la transicion G es identidad; T mantiene la base en y=0.
        modeloCaja = scene::mul(
            scene::traslacion({0.0, est.posCajaY, 0.0}),
            scene::mul(grupo, scene::escala(1.0, est.escalaCajaY, 1.0)));
    }

    render_.dibujar(vp, modeloPlano, modeloCaja, est);
    render_.dibujarPildora();
}

double Demo::gradosEjeX() const {
    const double rad = secuencia_.etapa() == scene::Etapa::Cubo
                           ? rotacion_.x()                        // pose heredada del giro
                           : secuencia_.estado().rotGrupoX;        // tumbado/extrusion/giro
    return rad * 180.0 / scene::kPi;
}

void Demo::emitirMedidor() {
    // Los espacios finales tapan restos de valores previos mas largos.
    std::cout << std::format("\rEje X: {:+6.1f}°   ", gradosEjeX()) << std::flush;
}

Demo::~Demo() {
    if (cursorMano_ != nullptr) {
        glfwDestroyCursor(cursorMano_);
    }
}

bool Demo::iniciar(const scene::SeleccionDemo& sel) {
    sel_ = sel;
    barras_ = (sel_.opcion == 2);
    if (barras_) {
        estruct_ = scene::estructuraCuadricula(sel_.celdas);
        alturas_ = scene::alturasCeldas(sel_.celdas);
        etiqueta1_ = std::format("Etapa 1: Mundo 2D — Cuadrícula de {} celdas ({}×{})",
                                 sel_.celdas, estruct_.cols, estruct_.rows);
        etiquetaTumbado_ = "Transición: la cuadrícula se tumba en el mundo 3D…";
        etiquetaExtrusion_ = std::format(
            "Extrusión automática: las {} celdas suben a alturas distintas…", sel_.celdas);
        etiquetaGiro_ = std::format(
            "Giro de corrección: las {} columnas se inclinan 60° sobre el eje X…", sel_.celdas);
        etiquetaEtapa3_ = std::format(
            "Etapa 3: Cuadrícula 3D — {} columnas inclinadas 60°", sel_.celdas);
    }

    if (!glfwInit()) {
        std::cerr << "Error: no se pudo inicializar GLFW (sesion grafica requerida).\n";
        return false;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
    glfwWindowHint(GLFW_SAMPLES, 4);  // antialias: true del WebGLRenderer
    glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);

    ventana_.reset(glfwCreateWindow(1280, 720, "ramview-3D-test", nullptr, nullptr));
    if (!ventana_) {
        std::cerr << "Error: no se pudo crear la ventana OpenGL 3.3 core.\n";
        glfwTerminate();
        return false;
    }
    cursorMano_ = glfwCreateStandardCursor(GLFW_POINTING_HAND_CURSOR);

    glfwSetWindowUserPointer(ventana_.get(), this);
    glfwMakeContextCurrent(ventana_.get());
    glfwSwapInterval(1);

    glewExperimental = GL_TRUE;
    if (glewInit() != GLEW_OK) {
        throw std::runtime_error("GLEW: no se pudo inicializar");
    }
    glGetError();  // posible error espurio tras glewInit (comportamiento conocido)

    glfwSetKeyCallback(ventana_.get(), cbKey);
    glfwSetCursorPosCallback(ventana_.get(), cbCursor);
    glfwSetMouseButtonCallback(ventana_.get(), cbBoton);
    glfwSetFramebufferSizeCallback(ventana_.get(), cbResize);

    // Opcion 1: cuadrado + caja 2x1x2 (el cubo). Opcion 2: la cuadrícula como
    // "plano" y las barras arrancando achatadas (p = 0) como "caja".
    const auto planoVerts = barras_ ? scene::aristasCuadricula(conf_.lado, estruct_)
                                    : scene::aristasPlano(conf_.lado);
    const auto cajaVerts = barras_
        ? scene::aristasBarras(conf_.lado, estruct_, alturas_, 0.0)
        : scene::aristasCaja(conf_.lado, 1.0, conf_.lado);
    render_.init(planoVerts, cajaVerts);
    // La pildora se sube con el buffer ya creado (setTamanoVentana hace
    // glBufferData sobre vboPildora_; si se llamara antes, subiria al buffer 0).
    int w = 1280;
    int h = 720;
    glfwGetFramebufferSize(ventana_.get(), &w, &h);
    ventanaRedimensionada(w, h);
    refrescarUI();
    tPrev_ = glfwGetTime();
    return true;
}

void Demo::bucle() {
    while (glfwWindowShouldClose(ventana_.get()) == GLFW_FALSE) {
        const bool enSecuencia = secuencia_.bloqueada();
        const bool enCubo = secuencia_.etapa() == scene::Etapa::Cubo;
        const bool animando =
            enSecuencia || (enCubo && (arrastrando_ || !rotacion_.converge()));
        // Como ramview: espera con timeout (el tick de 1/60 s anima la
        // secuencia; 0.25 s de reposo solo despierta para el chequeo final).
        glfwWaitEventsTimeout(animando ? 1.0 / 60.0 : 0.25);

        const double ahora = glfwGetTime();
        const double dt = ahora - tPrev_;
        tPrev_ = ahora;

        if (secuencia_.bloqueada()) {
            const auto faseAntes = secuencia_.fase();
            const auto etapaAntes = secuencia_.etapa();
            secuencia_.tick(dt);
            dirty_ = true;
            const bool cambioEtapa = secuencia_.etapa() != etapaAntes;
            if (cambioEtapa) {
                // Transicion -> Cubo: el arrastre HEREDA los 60° del giro como
                // pose neutra (pintar pasa a usar rotacion_.x() justo ahora;
                // sembrar evita el salto de 60° y el clamp ±pi/2 cuenta desde
                // aqui).
                rotacion_.sembrar(scene::Secuencia::kAnguloGiro);
            }
            if (secuencia_.fase() != faseAntes || cambioEtapa) {
                refrescarUI();
            }
        } else if (enCubo && (arrastrando_ || !rotacion_.converge())) {
            rotacion_.tick(dt);
            dirty_ = true;
        }

        if (dirty_) {
            pintar();
            dirty_ = false;
            glfwSwapBuffers(ventana_.get());
            emitirMedidor();  // el repaint es el reloj del medidor: sin frame, sin salida
        }
    }
    std::cout << "\n" << std::flush;  // cierra la linea viva antes de los mensajes de salida
}

void printHint(const scene::SeleccionDemo& sel) {
    if (sel.opcion == 2) {
        const auto e = scene::estructuraCuadricula(sel.celdas);
        std::cout << std::format("  - Demo elegida: cuadrícula de {} celdas ({}×{}).\n",
                                 sel.celdas, e.cols, e.rows);
    }
    std::cout << "  - Clic (o Espacio): siguiente etapa / reiniciar.\n"
                 "  - Tras la extrusión: giro automatico de 60° sobre el eje X.\n"
                 "  - Etapa 3: arrastra con el boton izquierdo para rotar el cubo\n"
                 "    desde esa pose inclinada (limite ±90° relativos al giro).\n"
                 "  - En esta consola: medidor en vivo del angulo del eje X.\n"
                 "  - Ctrl+C o Ctrl+Q: salir.\n";
}

} // namespace

int main() {
    // El menu va ANTES de tocar GLFW: sin stdin util no hay ventana.
    const auto sel = scene::preguntarMenu(std::cin, std::cout);
    if (!sel) {
        std::cerr << "ramview-3D-test: seleccion de demo incompleta (stdin cerrado).\n";
        return 1;
    }
    try {
        Demo demo;
        if (!demo.iniciar(*sel)) {
            return 1;
        }
        printHint(*sel);
        demo.bucle();
    } catch (const std::exception& e) {
        std::fprintf(stderr, "ramview-3D-test: %s\n", e.what());
        return 1;
    }
    glfwTerminate();
    return 0;
}
