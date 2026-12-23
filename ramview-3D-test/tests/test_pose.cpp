#include <cmath>
#include <cstdio>
#include <set>
#include <source_location>

#include "scene/CamPose.h"

namespace {

int failures = 0;
std::set<int> assertSites;

void check(bool condition, const char* what,
           std::source_location loc = std::source_location::current()) {
    assertSites.insert(loc.line());
    if (!condition) {
        ++failures;
        std::printf("FALLO: %s\n", what);
    }
}

bool cerca(double a, double b, double tol = 1e-9) { return std::fabs(a - b) < tol; }

} // namespace

int main() {
    using namespace scene;

    ConfDemo conf{};  // 1280x720, LADO 2, TAM 220, fov 45

    const double d = distanciaFrontal(conf);
    const double ppu = pxPorUnidad(conf, d);

    // --- identidad fundamental de la demo: el lado de 2 u mide 220 px ---
    check(cerca(conf.lado * ppu, conf.tamCuadradoPx, 1e-9),
          "lado * pxPorUnidad == TAM_CUADRADO (220 px exactos)");

    // --- valores de referencia a 720p (calculados a mano) ---
    // d = 2*720 / (220*2*tan(22.5)) = 1440 / 182.25397 = 7.90105...
    check(cerca(d, 7.901045, 1e-4), "d(720p) ~= 7.9010");
    check(cerca(ppu, 110.0, 1e-9), "pxPorUnidad(720p) == 110");
    const double offY = offYMundo(conf, d);
    // offY = 40 / 110 = 40*LADO/TAM = 0.3636...
    check(cerca(offY, 40.0 * 2.0 / 220.0, 1e-12), "offY == 40*2/220");
    check(cerca(offY * ppu, conf.offsetYPx, 1e-9), "offY * ppu == 40 px (cuadrado subido)");

    // --- offY es invariante al tamano de ventana (forma cerrada 40*LADO/TAM) ---
    ConfDemo alta = conf;
    alta.altoPx = 1080.0;
    alta.anchoPx = 1920.0;
    const double d2 = distanciaFrontal(alta);
    check(cerca(d2, d * 1.5, 1e-9), "d escala con H (1080p = 1.5x)");
    check(cerca(offYMundo(alta, d2), offY, 1e-12), "offY no depende de H");
    check(cerca(alta.lado * pxPorUnidad(alta, d2), alta.tamCuadradoPx, 1e-9),
          "a 1080p el cuadrado sigue midiendo 220 px");

    // --- poses: frontal (e=0) y 3D (e=1), interpolacion lineal en Y ---
    const auto p0 = poseConProgreso(conf, 0.0);
    check(cerca(p0.ojo.x, 0.0) && cerca(p0.ojo.y, -offY, 1e-12) && cerca(p0.ojo.z, d, 1e-12),
          "pose frontal: ojo (0,-offY,d)");
    check(cerca(p0.objetivo.y, -offY, 1e-12) && cerca(p0.objetivo.z, 0.0),
          "pose frontal: objetivo (0,-offY,0)");
    const auto p1 = poseConProgreso(conf, 1.0);
    check(cerca(p1.ojo.y, 5.0 - offY, 1e-12), "pose 3D: ojo.y == 5 - offY");
    check(cerca(p1.ojo.z, d, 1e-12), "pose 3D: misma distancia d");
    check(cerca(p1.objetivo.y, conf.lado / 2.0, 1e-12),
          "pose 3D: objetivo en el centro del cubo (y = lado/2)");
    check(cerca(p1.objetivo.z, 0.0, 1e-12), "pose 3D: objetivo en z=0");
    const auto pm = poseConProgreso(conf, 0.5);
    check(cerca(pm.ojo.y, -offY + 2.5, 1e-12), "progreso 0.5: ojo.y sube 2.5 unidades");
    check(cerca(pm.objetivo.y, 0.5 - offY / 2.0, 1e-12),
          "progreso 0.5: objetivo a mitad de subida al centro del cubo");

    // --- la camara 3D mira al cubo desde arriba: pitch = (ojo - objetivo) ---
    const double pitch = std::atan2(p1.ojo.y - p1.objetivo.y, p1.ojo.z - p1.objetivo.z);
    check(cerca(pitch, 0.431335, 1e-4), "pitch de la pose 3D ~24.7 grados a 720p");

    // --- proyeccion: aspect correcta ---
    const auto proj = proyeccion(conf);
    const double f = 1.0 / std::tan(conf.fovRad * 0.5);
    check(cerca(proj.at(1, 1), f, 1e-12), "P11 = 1/tan(fov/2)");
    check(cerca(proj.at(0, 0), f / (conf.anchoPx / conf.altoPx), 1e-12), "P00 = P11/aspect");

    if (failures != 0) {
        std::printf("test_pose: %d fallo(s) (tras %d asserts)\n", failures,
                    static_cast<int>(assertSites.size()));
        return 1;
    }
    std::printf("test_pose: OK (%d asserts)\n", static_cast<int>(assertSites.size()));
    return 0;
}
