#pragma once

namespace render {

/// Sombreador de color plano: mismo programa para las aristas (GL_LINES) y
/// para la pildora del boton (GL_TRIANGLES con matriz 2D). Embebido como raw
/// string, patron del repo (no hay .glsl en disco).
inline constexpr const char* kPlanoVS = R"GLSL(#version 330 core
layout(location = 0) in vec3 aPos;
uniform mat4 uVP;
uniform mat4 uModel;
void main() {
    gl_Position = uVP * uModel * vec4(aPos, 1.0);
}
)GLSL";

inline constexpr const char* kPlanoFS = R"GLSL(#version 330 core
uniform vec4 uColor;
out vec4 FragColor;
void main() {
    FragColor = uColor;
}
)GLSL";

} // namespace render
