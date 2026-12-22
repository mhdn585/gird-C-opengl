#include "render/RenderGL.h"

#include <algorithm>
#include <cmath>

#include "scene/Mat4.h"
#include "render/Shaders.h"

namespace render {

namespace {

/// VAO + VBO (pos vec3) para una malla estatica de vertices planos.
struct Malla {
    GLuint vao = 0;
    GLuint vbo = 0;
};

Malla crearMalla(const std::vector<float>& verts, bool dinamica) {
    Malla m;
    glGenVertexArrays(1, &m.vao);
    glGenBuffers(1, &m.vbo);
    glBindVertexArray(m.vao);
    glBindBuffer(GL_ARRAY_BUFFER, m.vbo);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(verts.size() * sizeof(float)),
                 verts.data(), dinamica ? GL_DYNAMIC_DRAW : GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), nullptr);
    glBindVertexArray(0);
    return m;
}

void borrarMalla(const Malla& m) {
    if (m.vbo != 0) {
        glDeleteBuffers(1, &m.vbo);
    }
    if (m.vao != 0) {
        glDeleteVertexArrays(1, &m.vao);
    }
}

} // namespace

RenderGL::~RenderGL() {
    // Mismo aviso que ShaderGL: destruir antes de cerrar el contexto GL.
    borrarMalla({vaoPlano_, vboPlano_});
    borrarMalla({vaoCaja_, vboCaja_});
    borrarMalla({vaoPildora_, vboPildora_});
}

void RenderGL::init(const std::vector<float>& planoVerts, const std::vector<float>& cajaVerts) {
    shader_.build(kPlanoVS, kPlanoFS);

    const Malla plano = crearMalla(planoVerts, /*dinamica=*/false);
    vaoPlano_ = plano.vao;
    vboPlano_ = plano.vbo;
    nPlano_ = static_cast<GLsizei>(planoVerts.size() / 3);

    const Malla caja = crearMalla(cajaVerts, /*dinamica=*/false);
    vaoCaja_ = caja.vao;
    vboCaja_ = caja.vbo;
    nCaja_ = static_cast<GLsizei>(cajaVerts.size() / 3);

    const Malla pildora = crearMalla({}, /*dinamica=*/true);
    vaoPildora_ = pildora.vao;
    vboPildora_ = pildora.vbo;
    // Rellena la pildora ya con el tamano actual (por si hubo un resize antes).
    setTamanoVentana(ancho_, alto_);
}

void RenderGL::setTamanoVentana(int anchoPx, int altoPx) {
    ancho_ = std::max(anchoPx, 1);
    alto_ = std::max(altoPx, 1);

    const double cx = ancho_ * 0.5;
    const double hw = kAnchoPildora * 0.5;
    px0_ = cx - hw;
    px1_ = cx + hw;
    py0_ = kMargenAbajo;
    py1_ = kMargenAbajo + kAltoPildora;

    const std::vector<float> verts = geometriaPildora();
    if (vboPildora_ == 0) {
        nPildora_ = 0;  // todavia sin buffers: init() pendra la pildora despues
        return;
    }
    glBindBuffer(GL_ARRAY_BUFFER, vboPildora_);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(verts.size() * sizeof(float)),
                 verts.data(), GL_DYNAMIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    nPildora_ = static_cast<GLsizei>(verts.size() / 3);
}

std::vector<float> RenderGL::geometriaPildora() const {
    // Estadio = rectangulo central + dos circulos llenos (el CSS radius 50
    // sobre 52 px de alto son semiesferas exactas). Todo blanco opaco, sin
    // blending: las superposiciones no se notan.
    const double r = kAltoPildora * 0.5;
    const double cy = (py0_ + py1_) * 0.5;
    std::vector<float> v;
    v.reserve(1024);

    // Rectangulo central (dos triangulos).
    const double rx0 = px0_ + r;
    const double rx1 = px1_ - r;
    const auto push = [&v](double x, double y) {
        v.insert(v.end(), {static_cast<float>(x), static_cast<float>(y), 0.0f});
    };
    push(rx0, py0_); push(rx1, py0_); push(rx1, py1_);
    push(rx0, py0_); push(rx1, py1_); push(rx0, py1_);

    // Dos circulos como abanicos de 32 segmentos.
    constexpr int kSegs = 32;
    for (const double ccx : {rx0, rx1}) {
        for (int i = 0; i < kSegs; ++i) {
            const double a0 = scene::kPi * 2.0 * static_cast<double>(i) / kSegs;
            const double a1 = scene::kPi * 2.0 * static_cast<double>(i + 1) / kSegs;
            push(ccx, cy);
            push(ccx + r * std::cos(a0), cy + r * std::sin(a0));
            push(ccx + r * std::cos(a1), cy + r * std::sin(a1));
        }
    }
    return v;
}

void RenderGL::dibujar(const scene::Mat4& vp, const scene::Mat4& grupo,
                       const scene::EstadoEscena& est) {
    glViewport(0, 0, ancho_, alto_);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);  // fondo negro total (scene.background)
    glClear(GL_COLOR_BUFFER_BIT);
    // GL_LINES a 1 px: coincide con WebGL (ambos con el tope de 1 px de Mesa
    // core), asi el grosor de las aristas es identico al de la demo.
    glLineWidth(1.0f);

    shader_.use();
    shader_.setMatrix4("uVP", scene::aFloat(vp));
    shader_.setColor("uColor", 1.0f, 1.0f, 1.0f, 1.0f);

    if (est.planoVisible) {
        const auto modelo = scene::mul(grupo, scene::rotacionX(est.rotPlanoX));
        shader_.setMatrix4("uModel", scene::aFloat(modelo));
        glBindVertexArray(vaoPlano_);
        glDrawArrays(GL_LINES, 0, nPlano_);
        glBindVertexArray(0);
    }
    if (est.cajaVisible) {
        // world = T(pos) * G * S(escala): desviacion deliberada del compose()
        // del HTML (G * T * S) para que el arrastre de etapa 3 gire el cubo
        // sobre su propio centro geometrico. Durante la transicion G es
        // identidad (rotaciones 0), asi que el tumbado y la extrusion se
        // dibujan igual; T mantiene la base pegada a y=0 (posCajaY=+altura/2).
        const auto modelo = scene::mul(
            scene::traslacion({0.0, est.posCajaY, 0.0}),
            scene::mul(grupo, scene::escala(1.0, est.escalaCajaY, 1.0)));
        shader_.setMatrix4("uModel", scene::aFloat(modelo));
        glBindVertexArray(vaoCaja_);
        glDrawArrays(GL_LINES, 0, nCaja_);
        glBindVertexArray(0);
    }
}

void RenderGL::dibujarPildora() const {
    if (nPildora_ == 0) {
        return;
    }
    shader_.use();
    const auto vp = scene::ortografica(0.0, static_cast<double>(ancho_), 0.0,
                                       static_cast<double>(alto_), -1.0, 1.0);
    shader_.setMatrix4("uVP", scene::aFloat(vp));
    shader_.setMatrix4("uModel", scene::aFloat(scene::identidad()));
    shader_.setColor("uColor", 1.0f, 1.0f, 1.0f, 1.0f);
    glBindVertexArray(vaoPildora_);
    glDrawArrays(GL_TRIANGLES, 0, nPildora_);
    glBindVertexArray(0);
}

bool RenderGL::pildoraContiene(double cursorX, double cursorYArriba) const {
    const double pyGl = static_cast<double>(alto_) - cursorYArriba;  // GLFW: y hacia abajo
    return cursorX >= px0_ && cursorX <= px1_ && pyGl >= py0_ && pyGl <= py1_;
}

} // namespace render
