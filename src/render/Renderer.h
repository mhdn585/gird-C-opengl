#pragma once

#include <array>
#include <cstdint>
#include <limits>
#include <vector>

#include <GL/glew.h>

#include "render/Shader.h"

namespace scene {
struct LodGeometry;
}

namespace render {

/// Cómo se sube la geometría: el modo plano se construye una sola vez y no
/// cambia con el zoom (estático); el LOD se re-sube cuando cambia el paso.
enum class BufferUsage {
    Static,
    Dynamic,
};

/// Pipeline de dibujo de la cuadrícula: un par VAO/VBO por nivel (minor, major,
/// super), cada uno con su brillo. La jerarquia se expresa por COLOR porque en
/// core profile (Mesa) glLineWidth esta limitado a 1 px; el grosor de 1 px de
/// pantalla es "non-scaling" por construccion (los vertices son posiciones
/// relativas al origen de rebasing y solo la proyeccion escala).
///
/// En modo plano solo se usa `super` (todas las líneas al mismo brillo); los
/// otros dos buffers quedan vacíos y no generan draw call.
///
/// El relleno de celdas tiene su propio par VAO/VBO y se dibuja PRIMERO con
/// GL_TRIANGLES (dos triangulos por celda o bloque: GL_QUADS no existe en core
/// 3.3) y blending, para que las lineas de la cuadrícula queden encima.
class Renderer {
public:
    Renderer() = default;
    ~Renderer();

    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    /// Compila los shaders embebidos y crea los buffers. Requiere contexto GL
    /// activo. Lanza std::runtime_error si algo falla.
    void initialize(BufferUsage usage);

    /// Reemplaza la geometría de los tres niveles (llamar solo cuando cambia
    /// el paso LOD o hace falta re-basear: glBufferData re-asigna el
    /// almacenamiento sin fragmentar).
    /// Lanza std::overflow_error si la geometría no cabe en un buffer GL.
    void uploadLevels(const scene::LodGeometry& geometry);

    /// Reemplaza los triangulos del relleno (vectores x0,y0,x1,y1,...). Vacío
    /// = sin relleno. Siempre se sube como Dynamic: cambia con cada clic y con
    /// el rango visible durante el pan.
    /// Lanza std::overflow_error si los vertices no caben en un buffer GL.
    void uploadFill(const std::vector<float>& triangles);

    /// Clear a negro + relleno (blend, si hay) + un draw call GL_LINES por
    /// nivel con su brillo (solo niveles con geometría). No hace swap.
    void draw(const std::array<float, 16>& viewProj, int viewportW, int viewportH);

    /// Brillo (blanco * b) por nivel: minor, major, super/bordes.
    static constexpr float kMinorBrightness = 0.35f;
    static constexpr float kMajorBrightness = 0.60f;
    static constexpr float kSuperBrightness = 1.00f;

    /// Alfa del relleno: blanco puro (1,1,1) pero semitransparente para que
    /// las lineas de la cuadrícula sigan visibles dentro de las celdas pintadas.
    static constexpr float kFillAlpha = 0.45f;

private:
    struct Level {
        GLuint vao = 0;
        GLuint vbo = 0;
        GLsizei vertexCount = 0;
    };

    static void uploadLevel(Level& level, const std::vector<float>& vertices,
                            BufferUsage usage);

    Shader shader_;
    Level levels_[3];
    Level fill_{};              ///< Triangulos de relleno (GL_TRIANGLES).
    BufferUsage usage_ = BufferUsage::Dynamic;
};

} // namespace render
