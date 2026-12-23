#pragma once

#include <vector>

#include <GL/glew.h>

#include "render/ShaderGL.h"
#include "scene/Mat4.h"
#include "scene/Secuencia.h"

namespace render {

/// Todo lo que toca OpenGL de la demo: buffers de aristas (plano y caja), la
/// pildora del boton como triángulos en coords de pantalla y los draw calls.
/// Los matrices ya vienen compuestos por la capa de aplicacion (doble, pura).
class RenderGL {
public:
    /// Tamano de la pildora del boton (px, equivalencia visual del CSS).
    static constexpr int kAnchoPildora = 250;
    static constexpr int kAltoPildora = 52;
    static constexpr int kMargenAbajo = 40;

    RenderGL() = default;
    ~RenderGL();

    RenderGL(const RenderGL&) = delete;
    RenderGL& operator=(const RenderGL&) = delete;

    void init(const std::vector<float>& planoVerts, const std::vector<float>& cajaVerts);

    /// Reemplaza la malla de la caja (opcion 2: se reconstruye durante la
    /// extrusion con las alturas de las barras al progreso actual).
    void setCaja(const std::vector<float>& cajaVerts);

    /// Reconstruye la pildora al cambiar el tamano de ventana (px reales).
    void setTamanoVentana(int anchoPx, int altoPx);

    /// Lineas blancas 1 px con las matrices de modelo YA compuestas por la
    /// app (Demo::pintar; la visibilidad la decide est). vp = P * V.
    void dibujar(const scene::Mat4& vp, const scene::Mat4& modeloPlano,
                 const scene::Mat4& modeloCaja, const scene::EstadoEscena& est);

    /// La pildora blanca del boton (solo color, sin texto: la etiqueta de la
    /// etapa vive en el titulo de la ventana).
    void dibujarPildora() const;

    /// Hit-test del boton en coordenadas GLFW (origen ARRIBA-izq, py hacia
    /// abajo): lo que entrega glfwGetCursorPos tras el resize.
    [[nodiscard]] bool pildoraContiene(double cursorX, double cursorYArriba) const;

private:
    [[nodiscard]] std::vector<float> geometriaPildora() const;

    ShaderGL shader_;
    GLuint vaoPlano_ = 0;
    GLuint vboPlano_ = 0;
    GLuint vaoCaja_ = 0;
    GLuint vboCaja_ = 0;
    GLuint vaoPildora_ = 0;
    GLuint vboPildora_ = 0;
    GLsizei nPlano_ = 0;
    GLsizei nCaja_ = 0;
    GLsizei nPildora_ = 0;
    int ancho_ = 1280;
    int alto_ = 720;
    // Rect de la pildora en px GL (origen abajo-izq): x0 < x1, y0 < y1.
    double px0_ = 0.0;
    double px1_ = 0.0;
    double py0_ = 0.0;
    double py1_ = 0.0;
};

} // namespace render
