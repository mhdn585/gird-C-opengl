#pragma once

#include <array>

#include <GL/glew.h>

namespace render {

/// Programa de shaders OpenGL (RAII, no copiable).
///
/// `build()` lanza std::runtime_error con la log de OpenGL si la compilación
/// o el enlace fallan. El programa se elimina en el destructor (requiere que
/// el contexto OpenGL siga vivo; la aplicación lo garantiza destruyendo el
/// renderer antes de la ventana GLFW).
class Shader {
public:
    Shader() = default;
    ~Shader();

    Shader(const Shader&) = delete;
    Shader& operator=(const Shader&) = delete;
    Shader(Shader&& other) noexcept;
    Shader& operator=(Shader&& other) noexcept;

    /// Compila y enlaza un programa vertex+fragment.
    void build(const char* vertexSource, const char* fragmentSource);

    void use() const;
    void setMatrix4(const char* name, const std::array<float, 16>& columnMajor) const;
    void setVec4(const char* name, float x, float y, float z, float w) const;

private:
    [[nodiscard]] static GLuint compileStage(GLenum type, const char* source,
                                             const char* label);
    [[nodiscard]] GLint location(const char* name) const;

    GLuint program_ = 0;
};

} // namespace render
