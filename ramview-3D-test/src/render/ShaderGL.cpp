#include "render/ShaderGL.h"

#include <stdexcept>
#include <string>
#include <utility>

namespace render {

ShaderGL::~ShaderGL() {
    if (id_ != 0) {
        glDeleteProgram(id_);
    }
}

ShaderGL::ShaderGL(ShaderGL&& other) noexcept : id_(std::exchange(other.id_, 0)) {}

ShaderGL& ShaderGL::operator=(ShaderGL&& other) noexcept {
    if (this != &other) {
        if (id_ != 0) {
            glDeleteProgram(id_);
        }
        id_ = std::exchange(other.id_, 0);
    }
    return *this;
}

void ShaderGL::build(const char* vertexSource, const char* fragmentSource) {
    const GLuint vs = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(vs, 1, &vertexSource, nullptr);
    glCompileShader(vs);
    GLint ok = GL_FALSE;
    glGetShaderiv(vs, GL_COMPILE_STATUS, &ok);
    if (ok != GL_TRUE) {
        GLint len = 0;
        glGetShaderiv(vs, GL_INFO_LOG_LENGTH, &len);
        std::string log(len > 0 ? static_cast<std::size_t>(len) : 1u, '\0');
        if (len > 0) {
            glGetShaderInfoLog(vs, len, nullptr, log.data());
        }
        glDeleteShader(vs);
        throw std::runtime_error(std::string("shader de vertex: ") + log);
    }

    const GLuint fs = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(fs, 1, &fragmentSource, nullptr);
    glCompileShader(fs);
    glGetShaderiv(fs, GL_COMPILE_STATUS, &ok);
    if (ok != GL_TRUE) {
        GLint len = 0;
        glGetShaderiv(fs, GL_INFO_LOG_LENGTH, &len);
        std::string log(len > 0 ? static_cast<std::size_t>(len) : 1u, '\0');
        if (len > 0) {
            glGetShaderInfoLog(fs, len, nullptr, log.data());
        }
        glDeleteShader(vs);
        glDeleteShader(fs);
        throw std::runtime_error(std::string("shader de fragmento: ") + log);
    }

    const GLuint program = glCreateProgram();
    glAttachShader(program, vs);
    glAttachShader(program, fs);
    glLinkProgram(program);
    glDeleteShader(vs);
    glDeleteShader(fs);

    glGetProgramiv(program, GL_LINK_STATUS, &ok);
    if (ok != GL_TRUE) {
        GLint len = 0;
        glGetProgramiv(program, GL_INFO_LOG_LENGTH, &len);
        std::string log(len > 0 ? static_cast<std::size_t>(len) : 1u, '\0');
        if (len > 0) {
            glGetProgramInfoLog(program, len, nullptr, log.data());
        }
        glDeleteProgram(program);
        throw std::runtime_error(std::string("enlace de programa: ") + log);
    }

    if (id_ != 0) {
        glDeleteProgram(id_);
    }
    id_ = program;
}

void ShaderGL::use() const {
    glUseProgram(id_);
}

GLint ShaderGL::uniform(const char* name) const {
    return glGetUniformLocation(id_, name);
}

void ShaderGL::setMatrix4(const char* name, const std::array<float, 16>& columnaMayor) const {
    glUniformMatrix4fv(uniform(name), 1, GL_FALSE, columnaMayor.data());
}

void ShaderGL::setColor(const char* name, float r, float g, float b, float a) const {
    glUniform4f(uniform(name), r, g, b, a);
}

} // namespace render
