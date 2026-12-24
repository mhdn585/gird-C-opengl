#pragma once

namespace render {

/// Vertex shader de la cuadrícula: posición 2D transformada por la matriz de
/// la cámara (proyección ortográfica). En el modo 3D se reutiliza con
/// `uModel = modeloEscena3D` (las líneas del suelo son el mismo búfer LOD
/// tumbado por la matriz de grupo); en 2D la app pasa identidad.
inline constexpr const char* kGridVertexShader = R"GLSL(#version 330 core

layout (location = 0) in vec2 aPosition;

uniform mat4 uViewProj;
uniform mat4 uModel;

void main() {
    gl_Position = uViewProj * uModel * vec4(aPosition, 0.0, 1.0);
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

/// Vertex shader del relieve 3D (suelo y prismas): posición + color por
/// vértice en el espacio pre-tumbado de scene::Ram3D, transformado por la
/// misma pareja uViewProj/uModel que las líneas. Vértices intercalados
/// (x, y, z, r, g, b), 6 floats, relativos al origen de la grid (sin
/// rebasing: a escala de celda el mundo 3D cabe en float con holgura).
inline constexpr const char* kFill3DVertexShader = R"GLSL(#version 330 core

layout (location = 0) in vec3 aPosition;
layout (location = 1) in vec3 aColor;

uniform mat4 uViewProj;
uniform mat4 uModel;

out vec3 vColor;

void main() {
    gl_Position = uViewProj * uModel * vec4(aPosition, 1.0);
    vColor = aColor;
}
)GLSL";

/// Fragment shader del relieve 3D: OPACO (a diferencia del relleno 2D, la
/// visibilidad la resuelve el depth buffer, no el orden de emision, y el
/// blending con profundidad ordenaria los triángulos).
inline constexpr const char* kFill3DFragmentShader = R"GLSL(#version 330 core

in vec3 vColor;

out vec4 fragColor;

void main() {
    fragColor = vec4(vColor, 1.0);
}
)GLSL";

} // namespace render
