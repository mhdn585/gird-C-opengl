#include <array>
#include <cmath>
#include <cstdio>
#include <set>
#include <source_location>

#include "scene/Cam3D.h"

namespace {

int failures = 0;
std::set<int> assertSites;

void check(bool condition, const char* what,
           std::source_location loc = std::source_location::current()) {
    assertSites.insert(loc.line());
    if (!condition) {
        std::printf("FALLO: %s\n", what);
    }
}

bool cerca(double a, double b, double tol = 1e-9) { return std::fabs(a - b) < tol; }

bool vecIguales(const scene::Vec3& a, const scene::Vec3& b, double tol = 1e-9) {
    return cerca(a.x, b.x, tol) && cerca(a.y, b.y, tol) && cerca(a.z, b.z, tol);
}

bool matIguales(const scene::Mat4& a, const scene::Mat4& b, double tol = 1e-9) {
    for (std::size_t i = 0; i < 16; ++i) {
        if (!cerca(a.c[i], b.c[i], tol)) {
            return false;
        }
    }
    return true;
}

/// Punto -> NDC con la matriz completa (divide por w).
scene::Vec3 ndc(const scene::Mat4& m, const scene::Vec3& v) {
    const double w = m.at(0, 3) * v.x + m.at(1, 3) * v.y + m.at(2, 3) * v.z + m.at(3, 3);
    const scene::Vec3 p = scene::aplicar(m, v);
    return {p.x / w, p.y / w, p.z / w};
}

/// Celda (col, fila) -> pixel de pantalla bajo VP*M. `fila` 0 = abajo, como
/// la grid 2D; la hoja pre-tumbada lleva y = fila + 0.5 - origin.y.
std::array<double, 2> celdaAPantalla(const scene::Mat4& vpModelo, double colBorde,
                                     double filaBorde, const scene::Origin& org,
                                     int w, int h) {
    const scene::Vec3 p{colBorde - org.x, filaBorde - org.y, 0.0};
    const scene::Vec3 n = ndc(vpModelo, p);
    return {(n.x + 1.0) * 0.5 * w, (1.0 - n.y) * 0.5 * h};
}

} // namespace

int main() {
    using namespace scene;

    const ConfEscena3D conf{9.0, 5.0, 1.25, kPi / 4.0, 1280.0, 720.0};
    const Origin org{4.5, 2.5};

    // --- distancia de fit: la hoja entera cabe con margen (e = 0, frontal) ---
    const double d = distanciaFit(conf);
    check(d > 0.0, "distanciaFit positiva");
    const Pose3D frontal = poseConProgreso(conf, 0.0, 1.0);
    check(vecIguales(frontal.ojo, {0.0, 0.0, d}), "e=0: ojo frontal a distancia de fit");
    check(vecIguales(frontal.objetivo, {0.0, 0.0, 0.0}), "e=0: objetivo al centro de la hoja");
    const auto vp = mul(proyeccion3D(conf, 1.0), mirada(frontal.ojo, frontal.objetivo,
                                                        {0.0, 1.0, 0.0}));
    // Esquinas de la hoja: dentro del frustum con margen (|ndc| <= 1/1.15 ~ 0.87).
    const double margen = 1.0 / kMargenFit3D + 1e-9;
    bool encuadreOk = true;
    const double xs[2] = {0.0, conf.cols};
    const double ys[2] = {0.0, conf.rows};
    for (double x : xs) {
        for (double y : ys) {
            const auto n = ndc(vp, {x - org.x, y - org.y, 0.0});
            if (std::fabs(n.x) > margen || std::fabs(n.y) > margen) {
                encuadreOk = false;
            }
        }
    }
    check(encuadreOk, "las 4 esquinas caben con el margen del fit");

    // --- pose 3D y dolly ---
    const Pose3D pose3d = poseConProgreso(conf, 1.0, 1.0);
    check(cerca(pose3d.ojo.y, 0.632 * d), "e=1: altura = 0,632 d (~27° como la demo)");
    check(vecIguales(pose3d.objetivo, {0.0, 0.0, conf.hMax / 2.0}),
          "e=1: objetivo al centro del relieve (pivote)");
    const Pose3D cerca2 = poseConProgreso(conf, 1.0, 2.0);
    check(cerca(cerca2.ojo.z, d / 2.0), "dolly 2: la distancia efectiva se reduce");

    // --- modelo rigido e inverso exacto ---
    const Vec3 piv = pivoteEscena3D(conf);
    check(vecIguales(piv, {0.0, 0.0, 0.625}), "pivote (0, 0, hMax/2)");
    const auto m = modeloEscena3D(piv, -kPi / 6.0, 0.35);
    const auto mi = modeloEscena3DInverso(piv, -kPi / 6.0, 0.35);
    check(matIguales(mul(m, mi), identidad(), 1e-9), "M * M⁻¹ = I (rigido exacto)");
    const auto m0 = modeloEscena3D(piv, 0.0, 0.0);
    check(matIguales(m0, identidad(), 1e-12), "angulos 0: modelo identidad (sin saltos)");

    // --- raycast: identidad frontal, celdas concretas ---
    const GridDims dims{9, 5};
    const auto vpFront = mul(proyeccion3D(conf, 1.0),
                             mirada(frontal.ojo, frontal.objetivo, {0.0, 1.0, 0.0}));
    {
        const auto [px, py] = celdaAPantalla(vpFront, 3.5, 2.5, org, 1280, 720);
        const std::int64_t hit =
            celdaBajoCursor3D(frontal, conf.fovRad, m0, modeloEscena3DInverso(piv, 0.0, 0.0),
                              px, py, 1280, 720, dims, org);
        check(hit == cellIndexAtWorld(dims, 3.5, 2.5), "raycast frontal: celda exacta (3,2)");
        check(hit == 17, "coincide con el orden columna-mayor (17)");
    }

    // --- raycast en la pose final con arrastre Y: ida y vuelta de celdas ---
    {
        const auto modelo = modeloEscena3D(piv, -kPi / 6.0, 0.35);
        const auto modeloInv = modeloEscena3DInverso(piv, -kPi / 6.0, 0.35);
        const auto vp3 = mul(proyeccion3D(conf, 1.0),
                             mirada(pose3d.ojo, pose3d.objetivo, {0.0, 1.0, 0.0}));
        const auto vpm = mul(vp3, modelo);
        const double casos[3][2] = {{0.5, 4.5}, {4.5, 2.5}, {8.5, 0.5}};
        bool todas = true;
        for (const auto& [cx, cy] : casos) {
            const auto [px, py] = celdaAPantalla(vpm, cx, cy, org, 1280, 720);
            const std::int64_t hit = celdaBajoCursor3D(pose3d, conf.fovRad, modelo, modeloInv,
                                                       px, py, 1280, 720, dims, org);
            if (hit != cellIndexAtWorld(dims, cx, cy)) {
                todas = false;
            }
        }
        check(todas, "raycast en pose final: 3 celdas vuelven exactas (P*V*M invertido)");

        // Fuera de la hoja (esquina superior-izquierda del viewport, apuntando
        // al vacio detras del borde): -1.
        const std::int64_t fuera = celdaBajoCursor3D(pose3d, conf.fovRad, modelo, modeloInv,
                                                     1270.0, 5.0, 1280, 720, dims, org);
        check(fuera == -1, "cursor fuera de la hoja -> -1");
    }

    // --- viewport degenerado: nunca -2 ni UB ---
    check(celdaBajoCursor3D(frontal, conf.fovRad, m0, m0, 10.0, 10.0, 0, 0, dims, org) == -1,
          "viewport 0x0 -> -1");

    if (failures != 0) {
        std::printf("test_cam3d: %d fallo(s) (tras %d asserts)\n", failures,
                    static_cast<int>(assertSites.size()));
        return 1;
    }
    std::printf("test_cam3d: OK (%d asserts)\n", static_cast<int>(assertSites.size()));
    return 0;
}
