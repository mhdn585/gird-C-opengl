#pragma once

#include <array>
#include <cstdint>

namespace scene {

/// Convencion de angulos del proyecto (evita M_PI, no estandar en C++).
inline constexpr double kPi = 3.14159265358979323846;

struct Vec3 {
    double x = 0.0;
    double y = 0.0;
    double z = 0.0;
};

/// Matriz 4x4 en double, almacenada por COLUMNAS (orden GLSL: c[col*4+row]).
/// double hasta la subida a GPU: la regla de precision del repo (float solo
/// en vertices/uniformes, nunca en la logica). Port literal de
/// `ramview-3D-test/src/scene/Mat4.{h,cpp}` (la demo queda intacta y aislada).
struct Mat4 {
    std::array<double, 16> c{};

    double at(std::size_t col, std::size_t row) const noexcept { return c[col * 4 + row]; }
    double& at(std::size_t col, std::size_t row) noexcept { return c[col * 4 + row]; }
};

[[nodiscard]] Mat4 identidad();

/// a ∘ b (aplicar b primero a un vector columna).
[[nodiscard]] Mat4 mul(const Mat4& a, const Mat4& b);

/// Aplicar la transformacion afin a un punto (w = 1).
[[nodiscard]] Vec3 aplicar(const Mat4& m, const Vec3& v);

// --- transformaciones basicas ----------------------------------------------

[[nodiscard]] Mat4 rotacionX(double rad);
[[nodiscard]] Mat4 rotacionY(double rad);
[[nodiscard]] Mat4 rotacionZ(double rad);
[[nodiscard]] Mat4 traslacion(const Vec3& t);
[[nodiscard]] Mat4 escala(double sx, double sy, double sz);

/// Orden de Euler 'XYZ' de Three.js: M = Rx * Ry * Rz (vectores columna).
[[nodiscard]] Mat4 eulerXYZ(double rx, double ry, double rz);

// --- camara ----------------------------------------------------------------

/// Perspectiva RH tipo gluPerspective (fov vertical en radianes).
[[nodiscard]] Mat4 perspectiva(double fovRadY, double aspect, double cercano,
                               double lejano);

/// Matriz VISTA looking-at (handness de Three.js Matrix4.lookAt: z = ojo-objetivo).
[[nodiscard]] Mat4 mirada(const Vec3& ojo, const Vec3& objetivo, const Vec3& arriba);

/// Orto para dibujar 2D en coordenadas de pantalla (px, origen abajo-izq).
[[nodiscard]] Mat4 ortografica(double izquierda, double derecha, double abajo,
                               double arriba, double cercano, double lejano);

/// Estrechar a float SOLO para subir a la GPU (uniform mat4 columna-mayor).
[[nodiscard]] std::array<float, 16> aFloat(const Mat4& m);

} // namespace scene
