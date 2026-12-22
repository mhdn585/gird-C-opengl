#include "scene/Mat4.h"

#include <cmath>

namespace scene {

Mat4 identidad() {
    Mat4 m;
    m.at(0, 0) = 1.0;
    m.at(1, 1) = 1.0;
    m.at(2, 2) = 1.0;
    m.at(3, 3) = 1.0;
    return m;
}

Mat4 mul(const Mat4& a, const Mat4& b) {
    Mat4 r;  // ceros por defecto
    for (std::size_t col = 0; col < 4; ++col) {
        for (std::size_t row = 0; row < 4; ++row) {
            double s = 0.0;
            for (std::size_t k = 0; k < 4; ++k) {
                s += a.at(k, row) * b.at(col, k);
            }
            r.at(col, row) = s;
        }
    }
    return r;
}

Vec3 aplicar(const Mat4& m, const Vec3& v) {
    return {m.at(0, 0) * v.x + m.at(1, 0) * v.y + m.at(2, 0) * v.z + m.at(3, 0),
            m.at(0, 1) * v.x + m.at(1, 1) * v.y + m.at(2, 1) * v.z + m.at(3, 1),
            m.at(0, 2) * v.x + m.at(1, 2) * v.y + m.at(2, 2) * v.z + m.at(3, 2)};
}

Mat4 rotacionX(double rad) {
    const double c = std::cos(rad);
    const double s = std::sin(rad);
    Mat4 m = identidad();
    m.at(1, 1) = c;   m.at(2, 1) = -s;
    m.at(1, 2) = s;   m.at(2, 2) = c;
    return m;
}

Mat4 rotacionY(double rad) {
    const double c = std::cos(rad);
    const double s = std::sin(rad);
    Mat4 m = identidad();
    m.at(0, 0) = c;    m.at(2, 0) = s;
    m.at(0, 2) = -s;   m.at(2, 2) = c;
    return m;
}

Mat4 rotacionZ(double rad) {
    const double c = std::cos(rad);
    const double s = std::sin(rad);
    Mat4 m = identidad();
    m.at(0, 0) = c;   m.at(1, 0) = -s;
    m.at(0, 1) = s;   m.at(1, 1) = c;
    return m;
}

Mat4 traslacion(const Vec3& t) {
    Mat4 m = identidad();
    m.at(3, 0) = t.x;
    m.at(3, 1) = t.y;
    m.at(3, 2) = t.z;
    return m;
}

Mat4 escala(double sx, double sy, double sz) {
    Mat4 m = identidad();
    m.at(0, 0) = sx;
    m.at(1, 1) = sy;
    m.at(2, 2) = sz;
    return m;
}

Mat4 eulerXYZ(double rx, double ry, double rz) {
    // Three.js orden 'XYZ' (default) con vectores columna: M = Rx * Ry * Rz.
    return mul(mul(rotacionX(rx), rotacionY(ry)), rotacionZ(rz));
}

Mat4 perspectiva(double fovRadY, double aspect, double cercano, double lejano) {
    const double f = 1.0 / std::tan(fovRadY * 0.5);
    Mat4 m;  // ceros
    m.at(0, 0) = f / aspect;
    m.at(1, 1) = f;
    m.at(2, 2) = -(lejano + cercano) / (lejano - cercano);
    m.at(2, 3) = -1.0;
    m.at(3, 2) = -2.0 * lejano * cercano / (lejano - cercano);
    return m;
}

Mat4 mirada(const Vec3& ojo, const Vec3& objetivo, const Vec3& arriba) {
    Vec3 z{ojo.x - objetivo.x, ojo.y - objetivo.y, ojo.z - objetivo.z};
    const double lz = std::sqrt(z.x * z.x + z.y * z.y + z.z * z.z);
    if (lz == 0.0) {
        return identidad();  // degenerada: ojo sobre el objetivo
    }
    z = {z.x / lz, z.y / lz, z.z / lz};

    Vec3 x{arriba.y * z.z - arriba.z * z.y,
           arriba.z * z.x - arriba.x * z.z,
           arriba.x * z.y - arriba.y * z.x};
    const double lx = std::sqrt(x.x * x.x + x.y * x.y + x.z * x.z);
    if (lx == 0.0) {
        return identidad();  // degenerada: arriba paralelo a la mirada
    }
    x = {x.x / lx, x.y / lx, x.z / lx};

    const Vec3 y{z.y * x.z - z.z * x.y,
                 z.z * x.x - z.x * x.z,
                 z.x * x.y - z.y * x.x};

    Mat4 m = identidad();
    m.at(0, 0) = x.x;  m.at(1, 0) = y.x;  m.at(2, 0) = z.x;
    m.at(0, 1) = x.y;  m.at(1, 1) = y.y;  m.at(2, 1) = z.y;
    m.at(0, 2) = x.z;  m.at(1, 2) = y.z;  m.at(2, 2) = z.z;
    m.at(3, 0) = -(x.x * ojo.x + x.y * ojo.y + x.z * ojo.z);
    m.at(3, 1) = -(y.x * ojo.x + y.y * ojo.y + y.z * ojo.z);
    m.at(3, 2) = -(z.x * ojo.x + z.y * ojo.y + z.z * ojo.z);
    return m;
}

Mat4 ortografica(double izquierda, double derecha, double abajo, double arriba,
                 double cercano, double lejano) {
    Mat4 m = identidad();
    m.at(0, 0) = 2.0 / (derecha - izquierda);
    m.at(1, 1) = 2.0 / (arriba - abajo);
    m.at(2, 2) = -2.0 / (lejano - cercano);
    m.at(3, 0) = -(derecha + izquierda) / (derecha - izquierda);
    m.at(3, 1) = -(arriba + abajo) / (arriba - abajo);
    m.at(3, 2) = -(lejano + cercano) / (lejano - cercano);
    return m;
}

std::array<float, 16> aFloat(const Mat4& m) {
    std::array<float, 16> out{};
    for (std::size_t i = 0; i < 16; ++i) {
        out[i] = static_cast<float>(m.c[i]);
    }
    return out;
}

} // namespace scene
