#include "scene/Cam3D.h"

#include <cmath>

namespace scene {

namespace {

/// Factor de altura de camara (relativo a la distancia frontal): 5/7.91 del
/// encuadre de la demo => elevacion ~27° sobre el objetivo en la pose final.
constexpr double kAlturaFactor = 0.632;

double dot(const Vec3& a, const Vec3& b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

Vec3 menos(const Vec3& a, const Vec3& b) {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}

Vec3 mas(const Vec3& a, const Vec3& b) {
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}

Vec3 escalaV(const Vec3& a, double k) {
    return {a.x * k, a.y * k, a.z * k};
}

} // namespace

double distanciaFit(const ConfEscena3D& conf) {
    const double aspect = conf.altoPx > 0.0 ? conf.anchoPx / conf.altoPx : 1.0;
    const double tanY = std::tan(conf.fovRad * 0.5);
    const double tanX = tanY * aspect;  // fov horizontal derivado del vertical
    const double dX = tanX > 0.0 ? (conf.cols * 0.5) / tanX : 1e300;
    const double dY = tanY > 0.0 ? (conf.rows * 0.5) / tanY : 1e300;
    return kMargenFit3D * std::max(dX, dY);
}

Vec3 pivoteEscena3D(const ConfEscena3D& conf) {
    return {0.0, 0.0, conf.hMax * 0.5};
}

Pose3D poseConProgreso(const ConfEscena3D& conf, double e, double dolly) {
    const double d = distanciaFit(conf) / (dolly > 0.0 ? dolly : 1.0);
    const double ec = e < 0.0 ? 0.0 : (e > 1.0 ? 1.0 : e);
    return {Vec3{0.0, kAlturaFactor * d * ec, d}, Vec3{0.0, 0.0, ec * conf.hMax * 0.5}};
}

Mat4 proyeccion3D(const ConfEscena3D& conf, double dolly) {
    const double aspect = conf.altoPx > 0.0 ? conf.anchoPx / conf.altoPx : 1.0;
    const double d = distanciaFit(conf) / (dolly > 0.0 ? dolly : 1.0);
    return perspectiva(conf.fovRad, aspect, d / 50.0, d * 8.0);
}

Mat4 modeloEscena3D(const Vec3& pivote, double anguloX, double anguloY) {
    const auto g = mul(rotacionX(anguloX), rotacionY(anguloY));  // Euler XYZ, rz = 0
    return mul(mul(traslacion(pivote), g), traslacion({-pivote.x, -pivote.y, -pivote.z}));
}

Mat4 modeloEscena3DInverso(const Vec3& pivote, double anguloX, double anguloY) {
    // Inverso exacto de un rigido: (T·Rx·Ry·T)⁻¹ = T·Ry⁻¹·Rx⁻¹·T.
    const auto gInv = mul(rotacionY(-anguloY), rotacionX(-anguloX));
    return mul(mul(traslacion(pivote), gInv), traslacion({-pivote.x, -pivote.y, -pivote.z}));
}

std::int64_t celdaBajoCursor3D(const Pose3D& pose, double fovRad, const Mat4& modelo,
                               const Mat4& modeloInv, double cursorX, double cursorYArriba,
                               int viewportW, int viewportH, const GridDims& dims,
                               const Origin& origin) {
    if (viewportW <= 0 || viewportH <= 0) {
        return -1;
    }
    // Cursor -> NDC (Y de pantalla hacia abajo).
    const double nx = 2.0 * cursorX / static_cast<double>(viewportW) - 1.0;
    const double ny = 1.0 - 2.0 * cursorYArriba / static_cast<double>(viewportH);

    // Direccion del rayo en espacio de camara (RH: mira por -Z). Con -Z_view = 1:
    // X = nx * anchoFrustumMedio, Y = ny * altoFrustumMedio.
    const double tanY = std::tan(fovRad * 0.5);
    const double aspect = static_cast<double>(viewportW) / static_cast<double>(viewportH);
    const Vec3 dirV{nx * aspect * tanY, ny * tanY, -1.0};

    // Camara -> mundo: las columnas 0..2 de la view guardan las bases x, y, z.
    const Mat4 v = mirada(pose.ojo, pose.objetivo, {0.0, 1.0, 0.0});
    const Vec3 bx{v.at(0, 0), v.at(0, 1), v.at(0, 2)};
    const Vec3 by{v.at(1, 0), v.at(1, 1), v.at(1, 2)};
    const Vec3 bz{v.at(2, 0), v.at(2, 1), v.at(2, 2)};
    const Vec3 dir = mas(escalaV(bx, dirV.x), mas(escalaV(by, dirV.y), escalaV(bz, dirV.z)));

    // Plano de la hoja en mundo: punto fijo = modelo·origen, normal = modelo·+Z
    // (menos el punto: el modelo es rigido, la traslacion cancela).
    const Vec3 p0 = aplicar(modelo, {0.0, 0.0, 0.0});
    const Vec3 n = menos(aplicar(modelo, {0.0, 0.0, 1.0}), p0);

    const double denom = dot(dir, n);
    if (std::fabs(denom) < 1e-12) {
        return -1;  // rayo paralela a la hoja
    }
    const double t = dot(menos(p0, pose.ojo), n) / denom;
    if (t <= 0.0) {
        return -1;  // golpea detras de la camara
    }

    // Impacto -> espacio local pre-tumbado -> coordenadas 2D de la grid.
    const Vec3 q = mas(pose.ojo, escalaV(dir, t));
    const Vec3 loc = aplicar(modeloInv, q);
    return cellIndexAtWorld(dims, loc.x + origin.x, loc.y + origin.y);
}

} // namespace scene
