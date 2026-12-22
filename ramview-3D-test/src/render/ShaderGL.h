#pragma once

#include <array>

#include <GL/glew.h>

namespace render {

/// Programa de shaders RAII (no copiable, movible). `build()` lanza
/// std::runtime_error con la log de OpenGL; el destructor requiere contexto
/// vivo (la app destruye el renderer antes de cerrar la ventana).
class ShaderGL {
public:
    ShaderGL() = default;
    ~ShaderGL();

    ShaderGL(const ShaderGL&) = delete;
    ShaderGL& operator=(const ShaderGL&) = delete;
    ShaderGL(ShaderGL&& other) noexcept;
    ShaderGL& operator=(ShaderGL&& other) noexcept;

    void build(const char* vertexSource, const char* fragmentSource);

    void use() const;
    void setMatrix4(const char* name, const std::array<float, 16>& columnaMayor) const;
    void setColor(const char* name, float r, float g, float b, float a) const;

private:
    [[nodiscard]] GLint uniform(const char* name) const;

    GLuint id_ = 0;
};

} // namespace render
