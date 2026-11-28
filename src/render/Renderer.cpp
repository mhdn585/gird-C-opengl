#include "render/Renderer.h"

#include <cstdio>
#include <cstdlib>
#include <stdexcept>
#include <string>

#include "render/BuiltinShaders.h"
#include "scene/GridLod.h"

namespace render {

Renderer::~Renderer() {
    for (const Level& level : levels_) {
        if (level.vao != 0) {
            glDeleteVertexArrays(1, &level.vao);
        }
        if (level.vbo != 0) {
            glDeleteBuffers(1, &level.vbo);
        }
    }
    // shader_ se destruye después (miembro declarado antes que levels_).
}

void Renderer::initialize(BufferUsage usage) {
    usage_ = usage;
    shader_.build(kGridVertexShader, kGridFragmentShader);
    for (Level& level : levels_) {
        glGenVertexArrays(1, &level.vao);
        glGenBuffers(1, &level.vbo);
    }
    if (std::getenv("GRID2D_GL_LIMITS") != nullptr) {
        GLint elements = 0;
        glGetIntegerv(GL_MAX_ELEMENTS_VERTICES, &elements);
        std::fprintf(stderr, "[GL] MAX_ELEMENTS_VERTICES=%d\n", elements);
    }
}

void Renderer::uploadLevel(Level& level, const std::vector<float>& vertices,
                           BufferUsage usage) {
    const std::size_t vertexCount = vertices.size() / 2u;
    if (vertexCount > static_cast<std::size_t>(scene::kMaxLinesPerBuffer)) {
        throw std::overflow_error("La cuadrícula necesita " + std::to_string(vertexCount) +
                                  " líneas; el máximo indexable por un buffer OpenGL es " +
                                  std::to_string(scene::kMaxLinesPerBuffer) +
                                  ". Reduce filas/columnas o activa el LOD.");
    }

    const GLenum glUsage = usage == BufferUsage::Static ? GL_STATIC_DRAW : GL_DYNAMIC_DRAW;

    glBindVertexArray(level.vao);
    glBindBuffer(GL_ARRAY_BUFFER, level.vbo);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vertices.size() * sizeof(float)),
                 vertices.empty() ? nullptr : vertices.data(), glUsage);

    if (vertices.empty()) {
        glDisableVertexAttribArray(0);
        level.vertexCount = 0;
    } else {
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, /*size=*/2, GL_FLOAT, GL_FALSE, /*stride=*/2 * sizeof(float),
                              nullptr);
        level.vertexCount = static_cast<GLsizei>(vertexCount);
    }
    glBindVertexArray(0);
}

void Renderer::uploadLevels(const scene::LodGeometry& geometry) {
    uploadLevel(levels_[0], geometry.minor, usage_);
    uploadLevel(levels_[1], geometry.major, usage_);
    uploadLevel(levels_[2], geometry.super, usage_);
}

void Renderer::draw(const std::array<float, 16>& viewProj, int viewportW, int viewportH) {
    glViewport(0, 0, viewportW, viewportH);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    shader_.use();
    shader_.setMatrix4("uViewProj", viewProj);

    const float brightness[3] = {kMinorBrightness, kMajorBrightness, kSuperBrightness};
    for (int i = 0; i < 3; ++i) {
        if (levels_[i].vertexCount == 0) {
            continue;
        }
        const float b = brightness[i];
        shader_.setVec4("uColor", b, b, b, 1.0f);
        glBindVertexArray(levels_[i].vao);
        glDrawArrays(GL_LINES, 0, levels_[i].vertexCount);
    }
    glBindVertexArray(0);
}

} // namespace render
