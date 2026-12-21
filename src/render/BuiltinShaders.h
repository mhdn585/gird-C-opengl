#pragma once

namespace render {

/// Vertex shader de la cuadrícula: posición 2D transformada por la matriz de
/// la cámara (proyección ortográfica).
inline constexpr const char* kGridVertexShader = R"GLSL(#version 330 core

layout (location = 0) in vec2 aPosition;

uniform mat4 uViewProj;

void main() {
    gl_Position = uViewProj * vec4(aPosition, 0.0, 1.0);
}
)GLSL";

/// Fragment shader: color uniforme plano (blanco para las líneas).
inline constexpr const char* kGridFragmentShader = R"GLSL(#version 330 core

uniform vec4 uColor;

out vec4 fragColor;

void main() {
    fragColor = uColor;
}
)GLSL";

/// Vertex shader del relleno RAM: posición + COLOR por vértice (mapa de
/// calor). Los vértices llegan intercalados (x, y, r, g, b), relativos al
/// origen de rebasing igual que las líneas.
inline constexpr const char* kFillVertexShader = R"GLSL(#version 330 core

layout (location = 0) in vec2 aPosition;
layout (location = 1) in vec3 aColor;

uniform mat4 uViewProj;

out vec3 vColor;

void main() {
    gl_Position = uViewProj * vec4(aPosition, 0.0, 1.0);
    vColor = aColor;
}
)GLSL";

/// Fragment shader del relleno: el RGB viene del vértice; de uColor solo se
/// usa el alfa (semitransparencia global para que las líneas de la grid,
/// dibujadas despues, se lean sobre el color).
inline constexpr const char* kFillFragmentShader = R"GLSL(#version 330 core

in vec3 vColor;

uniform vec4 uColor;

out vec4 fragColor;

void main() {
    fragColor = vec4(vColor, uColor.a);
}
)GLSL";

} // namespace render
