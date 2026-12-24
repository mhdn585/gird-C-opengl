#include "render/Renderer.h"

#include <cstdio>
#include <cstdlib>
#include <stdexcept>
#include <string>

#include "render/BuiltinShaders.h"
#include "scene/GridLod.h"

namespace render {

Renderer::~Renderer() {
    for (Level* level : {&levels_[0], &levels_[1], &levels_[2], &fill_, &suelo3d_,
                         &prismas3d_}) {
        if (level->vao != 0) {
            glDeleteVertexArrays(1, &level->vao);
        }
        if (level->vbo != 0) {
            glDeleteBuffers(1, &level->vbo);
        }
    }
    // shader_, fillShader_ y relleno3d_ se destruyen después (miembros
    // declarados antes que los buffers).
}

void Renderer::initialize() {
    shader_.build(kGridVertexShader, kGridFragmentShader);
    fillShader_.build(kFillVertexShader, kFillFragmentShader);
    relleno3d_.build(kFill3DVertexShader, kFill3DFragmentShader);
    for (Level& level : levels_) {
        glGenVertexArrays(1, &level.vao);
        glGenBuffers(1, &level.vbo);
    }
    for (Level* level : {&fill_, &suelo3d_, &prismas3d_}) {
        glGenVertexArrays(1, &level->vao);
        glGenBuffers(1, &level->vbo);
    }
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

void Renderer::uploadSuelo3D(const std::vector<float>& triangulos) {
    uploadRelleno3D(suelo3d_, triangulos);
}

void Renderer::uploadPrismas3D(const std::vector<float>& triangulos) {
    uploadRelleno3D(prismas3d_, triangulos);
}

void Renderer::uploadRelleno3D(Level& level, const std::vector<float>& vertices) {
    // 6 floats por vertice (x, y, z, r, g, b): dos triangulos CCW por quad,
    // igual que el relleno 2D pero con la tercera coordenada (espacio
    // pre-tumbado de scene::Ram3D). Siempre Dynamic.
    const std::size_t vertexCount = vertices.size() / 6u;
    if (vertexCount > static_cast<std::size_t>(kMaxFillVertices)) {
        throw std::overflow_error("El relieve 3D necesita " + std::to_string(vertexCount) +
                                  " vértices; un draw call OpenGL indexa como máximo " +
                                  std::to_string(kMaxFillVertices) + ".");
    }

    glBindVertexArray(level.vao);
    glBindBuffer(GL_ARRAY_BUFFER, level.vbo);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vertices.size() * sizeof(float)),
                 vertices.empty() ? nullptr : vertices.data(), GL_DYNAMIC_DRAW);

    if (vertices.empty()) {
        glDisableVertexAttribArray(0);
        glDisableVertexAttribArray(1);
        level.vertexCount = 0;
    } else {
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, /*size=*/3, GL_FLOAT, GL_FALSE, /*stride=*/6 * sizeof(float),
                              nullptr);
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, /*size=*/3, GL_FLOAT, GL_FALSE, /*stride=*/6 * sizeof(float),
                              reinterpret_cast<const void*>(3 * sizeof(float)));
        level.vertexCount = static_cast<GLsizei>(vertexCount);
    }
    glBindVertexArray(0);
}

void Renderer::draw(const std::array<float, 16>& viewProj, int viewportW, int viewportH) {
    glViewport(0, 0, viewportW, viewportH);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    // Estado explicito del 2D: el modo 3D puede haber dejado profundidad y
    // polygon offset activos (los motivos de salida no reinician el GL).
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_POLYGON_OFFSET_FILL);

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
    static const std::array<float, 16> kIdentidad = {1, 0, 0, 0, 0, 1, 0, 0,
                                                     0, 0, 1, 0, 0, 0, 0, 1};
    shader_.setMatrix4("uModel", kIdentidad);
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

void Renderer::draw3d(const std::array<float, 16>& viewProj,
                     const std::array<float, 16>& model, int viewportW, int viewportH) {
    glViewport(0, 0, viewportW, viewportH);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);

    relleno3d_.use();
    relleno3d_.setMatrix4("uViewProj", viewProj);
    relleno3d_.setMatrix4("uModel", model);

    // 1) Suelo coloreado: con polygon offset empujado atras para que las
    //    lineas LOD (coplanares, z = 0) ganen siempre el depth test.
    if (suelo3d_.vertexCount > 0) {
        glEnable(GL_POLYGON_OFFSET_FILL);
        glPolygonOffset(2.0f, 2.0f);
        glBindVertexArray(suelo3d_.vao);
        glDrawArrays(GL_TRIANGLES, 0, suelo3d_.vertexCount);
        glDisable(GL_POLYGON_OFFSET_FILL);
    }

    // 2) Prismas: opacos, sin offset (la altura los separa del suelo).
    if (prismas3d_.vertexCount > 0) {
        glBindVertexArray(prismas3d_.vao);
        glDrawArrays(GL_TRIANGLES, 0, prismas3d_.vertexCount);
    }

    // 3) Lineas LOD por nivel, con el MISMO bufer y shader del modo 2D: el
    //    modelo tumba la hoja XY y aplica el angulo del grupo. Sin blending:
    //    alfas 1 y depth test resuelven el orden.
    shader_.use();
    shader_.setMatrix4("uViewProj", viewProj);
    shader_.setMatrix4("uModel", model);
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
    glDisable(GL_DEPTH_TEST);
}

} // namespace render
