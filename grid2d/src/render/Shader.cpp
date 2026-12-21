#include "render/Shader.h"

#include <stdexcept>
#include <string>
#include <utility>

namespace render {

namespace {

std::string readInfoLog(GLuint object, GLenum nameParam,
                        void (*getiv)(GLuint, GLenum, GLint*), void (*getLog)(GLuint, GLsizei,
                                                                              GLsizei*, char*)) {
    GLint length = 0;
    getiv(object, nameParam, &length);
    if (length <= 1) {
        return {};
    }
    std::string log(static_cast<std::size_t>(length), '\0');
    getLog(object, length, nullptr, log.data());
    log.resize(log.size() - 1); // quitamos el '\0' del string devuelto por GL
    return log;
}

} // namespace

Shader::~Shader() {
    if (program_ != 0) {
        glDeleteProgram(program_);
    }
}

Shader::Shader(Shader&& other) noexcept : program_{std::exchange(other.program_, 0)} {}

Shader& Shader::operator=(Shader&& other) noexcept {
    if (this != &other) {
        if (program_ != 0) {
            glDeleteProgram(program_);
        }
        program_ = std::exchange(other.program_, 0);
    }
    return *this;
}

GLuint Shader::compileStage(GLenum type, const char* source, const char* label) {
    const GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);

    GLint ok = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (ok != GL_TRUE) {
        const std::string log = readInfoLog(shader, GL_INFO_LOG_LENGTH, glGetShaderiv,
                                           glGetShaderInfoLog);
        glDeleteShader(shader);
        throw std::runtime_error(std::string{"No se pudo compilar el shader "} + label +
                                 ":\n" + log);
    }
    return shader;
}

void Shader::build(const char* vertexSource, const char* fragmentSource) {
    const GLuint vertexShader = compileStage(GL_VERTEX_SHADER, vertexSource, "vertex");
    const GLuint fragmentShader = compileStage(GL_FRAGMENT_SHADER, fragmentSource, "fragmento");

    program_ = glCreateProgram();
    glAttachShader(program_, vertexShader);
    glAttachShader(program_, fragmentShader);
    glLinkProgram(program_);

    // Los shaders individuales ya no hacen falta tras el enlace.
    glDeleteShader(vertexShader);
    glDeleteShader(fragmentShader);

    GLint ok = GL_FALSE;
    glGetProgramiv(program_, GL_LINK_STATUS, &ok);
    if (ok != GL_TRUE) {
        const std::string log = readInfoLog(program_, GL_INFO_LOG_LENGTH, glGetProgramiv,
                                           glGetProgramInfoLog);
        glDeleteProgram(program_);
        program_ = 0;
        throw std::runtime_error("No se pudo enlazar el programa de shaders:\n" + log);
    }
}

void Shader::use() const {
    glUseProgram(program_);
}

GLint Shader::location(const char* name) const {
    return glGetUniformLocation(program_, name);
}

void Shader::setMatrix4(const char* name, const std::array<float, 16>& columnMajor) const {
    if (const GLint loc = location(name); loc != -1) {
        glUniformMatrix4fv(loc, 1, GL_FALSE, columnMajor.data());
    }
}

void Shader::setVec4(const char* name, float x, float y, float z, float w) const {
    if (const GLint loc = location(name); loc != -1) {
        glUniform4f(loc, x, y, z, w);
    }
}

} // namespace render
