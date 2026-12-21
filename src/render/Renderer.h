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

    /// Brillo (blanco * b) por nivel: minor, major, super/bordes.
    static constexpr float kMinorBrightness = 0.35f;
    static constexpr float kMajorBrightness = 0.60f;
    static constexpr float kSuperBrightness = 1.00f;

    /// Clear a negro + un draw call GL_LINES por nivel con su brillo (solo
    /// niveles con geometría). No hace swap.
    void draw(const std::array<float, 16>& viewProj, int viewportW, int viewportH);

private:
    struct Level {
        GLuint vao = 0;
        GLuint vbo = 0;
        GLsizei vertexCount = 0;
    };

    static void uploadLevel(Level& level, const std::vector<float>& vertices);

    Shader shader_;
    Level levels_[3];
};

} // namespace render
