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

/// Pipeline de dibujo de la cuadrícula: un par VAO/VBO por nivel (minor, major,
/// super), cada uno con su brillo. La jerarquia se expresa por COLOR porque en
/// core profile (Mesa) glLineWidth esta limitado a 1 px; el grosor de 1 px de
/// pantalla es "non-scaling" por construccion (los vertices son posiciones
/// relativas al origen de rebasing y solo la proyeccion escala).
///
/// El relleno RAM tiene su propio par VAO/VBO y su propio programa de shaders
/// (color por vertice): se dibuja PRIMERO con GL_TRIANGLES y blending, para que
/// las lineas de la cuadrícula queden encima.
class Renderer {
public:
    Renderer() = default;
    ~Renderer();

    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    /// Compila los shaders embebidos y crea los buffers. Requiere contexto GL
    /// activo. Lanza std::runtime_error si algo falla.
    void initialize();

    /// Reemplaza la geometría de los tres niveles (llamar solo cuando cambia
    /// el paso LOD o hace falta re-basear: glBufferData re-asigna el
    /// almacenamiento sin fragmentar).
    /// Lanza std::overflow_error si la geometría no cabe en un buffer GL.
    void uploadLevels(const scene::LodGeometry& geometry);

    /// Reemplaza los triangulos del relleno coloreado (vectores intercalados
    /// x,y,r,g,b con 5 floats por vertice: dos triángulos CCW por rectángulo).
    /// Vacío = sin relleno. Siempre Dynamic: se re-sube con cada snapshot de
    /// /proc y con cada re-base del origen.
    /// Lanza std::overflow_error si los vértices no caben en un buffer GL.
    void uploadFill(const std::vector<float>& coloredTriangles);

    /// Clear a negro + relleno (blend, si hay) + un draw call GL_LINES por
    /// nivel con su brillo (solo niveles con geometría). No hace swap.
    void draw(const std::array<float, 16>& viewProj, int viewportW, int viewportH);

    /// Brillo (blanco * b) por nivel: minor, major, super/bordes.
    static constexpr float kMinorBrightness = 0.35f;
    static constexpr float kMajorBrightness = 0.60f;
    static constexpr float kSuperBrightness = 1.00f;

    /// Alfa del relleno: el mapa de calor necesita saturación (0.45 se veía
    /// pálido sobre negro), pero las líneas de la grid se dibujan encima con
    /// alfa 1, así que siguen legibles dentro de las celdas pintadas.
    static constexpr float kFillAlpha = 0.9f;

    /// Tope duro de vértices indexables por un draw call (GLsizei, int32).
    static constexpr std::int64_t kMaxFillVertices = 2'147'483'647LL;

private:
    struct Level {
        GLuint vao = 0;
        GLuint vbo = 0;
        GLsizei vertexCount = 0;
    };

    static void uploadLevel(Level& level, const std::vector<float>& vertices);

    Shader shader_;
    Shader fillShader_;        ///< Programa del relleno (posición + color).
    Level levels_[3];
    Level fill_{};             ///< Triangulos de relleno (GL_TRIANGLES, 5 floats/vertice).
};

} // namespace render
