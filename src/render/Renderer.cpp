#include "render/Renderer.h"

#include <cstdio>
#include <cstdlib>
#include <stdexcept>
#include <string>

#include "render/BuiltinShaders.h"
#include "scene/GridLod.h"

namespace render {

Renderer::~Renderer() {
    for (Level* level : {&levels_[0], &levels_[1], &levels_[2], &fill_}) {
        if (level->vao != 0) {
            glDeleteVertexArrays(1, &level->vao);
        }
        if (level->vbo != 0) {
            glDeleteBuffers(1, &level->vbo);
        }
    }
    // shader_ y fillShader_ se destruyen después (miembros declarados antes que
    // los buffers).
}

void Renderer::initialize() {
    shader_.build(kGridVertexShader, kGridFragmentShader);
    fillShader_.build(kFillVertexShader, kFillFragmentShader);
    for (Level& level : levels_) {
        glGenVertexArrays(1, &level.vao);
        glGenBuffers(1, &level.vbo);
    }
    glGenVertexArrays(1, &fill_.vao);
    glGenBuffers(1, &fill_.vbo);
    if (std::getenv("RAMVIEW_GL_LIMITS") != nullptr) {
        GLint elements = 0;
        glGetIntegerv(GL_MAX_ELEMENTS_VERTICES, &elements);
        std::fprintf(stderr, "[GL] MAX_ELEMENTS_VERTICES=%d\n", elements);
    }
}

void Renderer::uploadLevel(Level& level, const std::vector<float>& vertices) {
    const std::size_t vertexCount = vertices.size() / 2u;
    if (vertexCount > static_cast<std::size_t>(scene::kMaxLinesPerBuffer)) {
        throw std::overflow_error("La cuadrícula necesita " + std::to_string(vertexCount) +
                                  " líneas; el máximo indexable por un buffer OpenGL es " +
                                  std::to_string(scene::kMaxLinesPerBuffer) + ".");
    }

    glBindVertexArray(level.vao);
    glBindBuffer(GL_ARRAY_BUFFER, level.vbo);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vertices.size() * sizeof(float)),
                 vertices.empty() ? nullptr : vertices.data(), GL_DYNAMIC_DRAW);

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
    uploadLevel(levels_[0], geometry.minor);
    uploadLevel(levels_[1], geometry.major);
    uploadLevel(levels_[2], geometry.super);
}

void Renderer::uploadFill(const std::vector<float>& coloredTriangles) {
    // 5 floats por vertice (x, y, r, g, b): dos triangulos CCW por rectangulo.
    // GL_QUADS no existe en core profile 3.3, (v0,v1,v2 + v0,v2,v3) es el mismo
    // quad. Siempre Dynamic: cambia con cada snapshot de /proc.
    const std::size_t vertexCount = coloredTriangles.size() / 5u;
    if (vertexCount > static_cast<std::size_t>(kMaxFillVertices)) {
        throw std::overflow_error("El relleno necesita " + std::to_string(vertexCount) +
                                  " vértices; un draw call OpenGL indexa como máximo " +
                                  std::to_string(kMaxFillVertices) + ".");
    }

    glBindVertexArray(fill_.vao);
    glBindBuffer(GL_ARRAY_BUFFER, fill_.vbo);
    glBufferData(GL_ARRAY_BUFFER,
                 static_cast<GLsizeiptr>(coloredTriangles.size() * sizeof(float)),
                 coloredTriangles.empty() ? nullptr : coloredTriangles.data(),
                 GL_DYNAMIC_DRAW);

    if (coloredTriangles.empty()) {
        glDisableVertexAttribArray(0);
        glDisableVertexAttribArray(1);
        fill_.vertexCount = 0;
    } else {
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, /*size=*/2, GL_FLOAT, GL_FALSE, /*stride=*/5 * sizeof(float),
                              reinterpret_cast<const void*>(0));
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, /*size=*/3, GL_FLOAT, GL_FALSE, /*stride=*/5 * sizeof(float),
                              reinterpret_cast<const void*>(2 * sizeof(float)));
        fill_.vertexCount = static_cast<GLsizei>(vertexCount);
    }
    glBindVertexArray(0);
}

void Renderer::draw(const std::array<float, 16>& viewProj, int viewportW, int viewportH) {
    glViewport(0, 0, viewportW, viewportH);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    // 1) Relleno RAM PRIMERO, con blending: cada vertice trae su color de mapa
    //    de calor; uColor.a fija la semitransparencia global.
    if (fill_.vertexCount > 0) {
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        fillShader_.use();
        fillShader_.setMatrix4("uViewProj", viewProj);
        fillShader_.setVec4("uColor", 1.0f, 1.0f, 1.0f, kFillAlpha);
        glBindVertexArray(fill_.vao);
        glDrawArrays(GL_TRIANGLES, 0, fill_.vertexCount);
        glDisable(GL_BLEND);
    }

    // 2) Lineas de la cuadrícula encima: lo que se dibuja despues pinta sobre
    //    lo anterior (sin depth buffer en 2D), asi las lineas quedan visibles.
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
