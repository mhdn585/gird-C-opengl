#include <cmath>
#include <cstdio>
#include <set>
#include <source_location>

#include "scene/Camera2D.h"

namespace {

int failures = 0;

/// Aserciones ejecutadas, deduplicadas por linea de codigo (un check() en un bucle
/// cuenta 1, no por iteracion).
std::set<int> assertSites;

void check(bool condition, const char* what,
           std::source_location loc = std::source_location::current()) {
    assertSites.insert(loc.line());
    if (!condition) {
        ++failures;
        std::printf("FALLO: %s\n", what);
    }
}

bool near(double a, double b, double eps = 1e-4) {
    return std::fabs(a - b) <= eps * (1.0 + std::fabs(a) + std::fabs(b));
}

using Matrix = std::array<float, 16>;

/// Aplica la parte 2D de la matriz (column-major) a un punto del espacio de vertices.
scene::Camera2D::Vec2 project(const Matrix& m, double x, double y) {
    return {m[0] * x + m[4] * y + m[12], m[1] * x + m[5] * y + m[13]};
}

} // namespace

int main() {
    using scene::Camera2D;

    // --- fit: mundo 10x10 en viewport 800x600, margen 10% -> upp = 11/600
    Camera2D cam;
    cam.fit(10.0, 10.0, 800, 600, 0.10);
    check(near(cam.unitsPerPixel(), 11.0 / 600.0), "fit: unitsPerPixel = max(11/800, 11/600)");
    check(near(cam.center().x, 5.0) && near(cam.center().y, 5.0), "fit: centrada en (5,5)");

    // --- pan: arrastrar 100 px a la derecha => el centro del mundo baja 100*upp
    const double upp = cam.unitsPerPixel();
    cam.panByPixels(100.0, 0.0);
    check(near(cam.center().x, 5.0 - 100.0 * upp), "pan dx=+100 => center.x -= 100*upp");

    cam.fit(10.0, 10.0, 800, 600, 0.10);
    cam.panByPixels(0.0, 100.0);
    check(near(cam.center().y, 5.0 + 100.0 * upp), "pan dy=+100 => center.y += 100*upp");

    // --- zoom hacia el cursor: el punto del mundo bajo el cursor no se mueve
    Camera2D zoom;
    zoom.fit(10.0, 10.0, 800, 600, 0.10);
    const double mx = 200.0;
    const double my = 150.0;
    const auto before = zoom.screenToWorld(mx, my, 800, 600);
    const double uppBefore = zoom.unitsPerPixel();
    zoom.zoomByScroll(1.0, mx, my, 800, 600); // scroll arriba = acercar
    const auto after = zoom.screenToWorld(mx, my, 800, 600);
    check(zoom.unitsPerPixel() < uppBefore, "scroll arriba acerca (menos unidades/pixel)");
    check(near(before.x, after.x) && near(before.y, after.y), "zoom ancla el punto bajo el cursor");

    zoom.zoomByScroll(-1.0, mx, my, 800, 600); // alejar
    check(near(zoom.unitsPerPixel(), uppBefore, 1e-3), "scroll abajo revierte el zoom");

    // --- limites de zoom relativos al fit
    Camera2D clamp;
    clamp.fit(10.0, 10.0, 800, 600, 0.10);
    const double fitUpp = clamp.unitsPerPixel();
    for (int i = 0; i < 600; ++i) {
        clamp.zoomByScroll(1.0, 400.0, 300.0, 800, 600);
    }
    check(near(clamp.unitsPerPixel(), fitUpp * 0.01, 1e-3), "zoom in limitado a fit/100");
    for (int i = 0; i < 600; ++i) {
        clamp.zoomByScroll(-1.0, 400.0, 300.0, 800, 600);
    }
    check(near(clamp.unitsPerPixel(), fitUpp * 100.0, 1e-3), "zoom out limitado a fit*100");

    // --- Suelo ABSOLUTO de acercamiento: en grids grandes el limite relativo
    // fit/100 se queda lejos (con ~153 celdas/pixel en el fit de una 100k^2,
    // fit/100 jamas deja ver una celda). El zoom minimo garantiza 64 px/celda.
    {
        Camera2D deep;
        deep.fit(100'000.0, 100'000.0, 1280, 720, 0.10);
        const double baseUpp = deep.unitsPerPixel();
        check(near(baseUpp, 100'000.0 * 1.1 / 720.0, 1e-12), "fit 100k^2: upp = 110000/720");
        for (int i = 0; i < 3000; ++i) {
            deep.zoomByScroll(1.0, 640.0, 360.0, 1280, 720);
        }
        check(near(deep.unitsPerPixel(), 1.0 / 64.0, 1e-12),
              "100k^2: zoom in hasta 64 px/celda (el suelo absoluto manda)");
        for (int i = 0; i < 3000; ++i) {
            deep.zoomByScroll(-1.0, 640.0, 360.0, 1280, 720);
        }
        check(near(deep.unitsPerPixel(), baseUpp * 100.0, 1e-6),
              "100k^2: el limite de alejamiento no cambia (fit*100)");
    }
    {
        // Grids pequenas: exactamente igual que antes (manda la cota relativa:
        // fit/100 es mas profundo que 64 px/celda).
        Camera2D small;
        small.fit(10.0, 10.0, 800, 600, 0.10);
        const double fitUpp = small.unitsPerPixel();
        for (int i = 0; i < 3000; ++i) {
            small.zoomByScroll(1.0, 400.0, 300.0, 800, 600);
        }
        check(near(small.unitsPerPixel(), fitUpp * 0.01, 1e-3),
              "10x10: minimo sigue siendo fit/100 (sin regresiones)");
    }

    // --- matriz de proyeccion (vertices absolutos): centro -> NDC (0,0)
    Camera2D proj;
    proj.fit(10.0, 10.0, 800, 600, 0.10);
    const auto m = proj.projectionMatrix(800, 600);
    const auto c = proj.center();
    const auto originNdc = project(m, c.x, c.y);
    check(near(originNdc.x, 0.0) && near(originNdc.y, 0.0), "proyeccion: centro de camara -> (0,0)");
    const double halfViewW = 0.5 * 800.0 * proj.unitsPerPixel();
    const double halfViewH = 0.5 * 600.0 * proj.unitsPerPixel();
    check(near(project(m, c.x + halfViewW, c.y).x, 1.0), "proyeccion: borde derecho -> x_ndc = 1");
    check(near(project(m, c.x, c.y + halfViewH).y, 1.0), "proyeccion: borde superior -> y_ndc = 1");

    // --- Aspect: viewport apaisado debe mantener unidades de mundo iguales por pixel
    // en X e Y (un cuadrado del mundo se proyecta como cuadrado en pantalla).
    Camera2D aspect;
    aspect.fit(20.0, 10.0, 1000, 500, 0.0);
    const auto mA = aspect.projectionMatrix(1000, 500);
    check(near(mA[0] * 1000.0, mA[5] * 500.0), "aspect: unidades de mundo/pixel iguales en X e Y");

    // --- guards: viewport degenerado no rompe nada
    Camera2D guard;
    guard.fit(10.0, 10.0, 800, 600);
    guard.fit(10.0, 10.0, 0, 0); // no debe modificar el estado
    check(guard.unitsPerPixel() > 0.0 && std::isfinite(guard.unitsPerPixel()),
          "fit con viewport 0x0 no degrada la camara");

    // --- fit con las 4 combinaciones de dimensiones (0x0, 0xn, nx0, nxn) ---
    Camera2D combo;
    combo.fit(12.0, 12.0, 800, 600, 0.10);
    const double goodUpp = combo.unitsPerPixel();
    const auto goodCenter = combo.center();
    combo.fit(0.0, 0.0, 800, 600);   // 0x0: no hay mundo que ajustar
    combo.fit(0.0, 12.0, 800, 600);  // 0 filas
    combo.fit(12.0, 0.0, 800, 600);  // 0 columnas
    check(combo.unitsPerPixel() == goodUpp && combo.center().x == goodCenter.x &&
              combo.center().y == goodCenter.y,
          "fit deja la vista intacta con cuadrículas sin celdas (0x0, 0xn, nx0)");
    combo.fit(12.0, 12.0, 800, 600, 0.10); // nxn: si ajusta
    check(near(combo.unitsPerPixel(), 13.2 / 600.0, 1e-12),
          "fit 12x12 -> upp = max(13.2/800, 13.2/600)");
    check(near(combo.center().x, 6.0) && near(combo.center().y, 6.0), "fit 12x12 centrada en (6,6)");

    // --- 64 bits: el centro sobrevive al borde de una cuadricula de 2e12 celdas
    // (un float a 1e12 solo distingue saltos de ~65536 unidades: el pan y el ancla
    // de zoom se volverian locos).
    Camera2D huge;
    huge.fit(2'000'000'000'000.0, 1.0, 1280, 720, 0.10);
    check(huge.center().x == 1'000'000'000'000.0, "fit 2e12: centro exacto (1e12)");
    check(huge.center().y == 0.5, "fit 2e12: centro Y exacto (media celda)");
    const double hugeUpp = huge.unitsPerPixel();
    check(near(hugeUpp, 2'200'000'000'000.0 / 1280.0, 1e-12), "fit 2e12: upp exacto en double");
    huge.panByPixels(1.0, 0.0);
    check(std::fabs((1'000'000'000'000.0 - huge.center().x) - hugeUpp) < hugeUpp * 1e-12,
          "pan de 1 px a 1e12 de distancia = exactamente upp (imposible en float)");
    huge.panByPixels(0.0, -1.0);
    check(near(huge.center().y, 0.5 - hugeUpp, 1e-12), "pan vertical exacto a escala gigante");

    // Ancla de zoom a escala gigante: el punto bajo el cursor no debe derivar mas
    // de una fraccion minima de celda.
    const auto anchorBefore = huge.screenToWorld(300.0, 200.0, 1280, 720);
    huge.zoomByScroll(-3.0, 300.0, 200.0, 1280, 720);
    const auto anchorAfter = huge.screenToWorld(300.0, 200.0, 1280, 720);
    check(std::fabs(anchorBefore.x - anchorAfter.x) < huge.unitsPerPixel() * 1e-9 &&
              std::fabs(anchorBefore.y - anchorAfter.y) < huge.unitsPerPixel() * 1e-9,
          "zoom anclado al cursor con mundo de 2e12 (sin deriva de miles de celdas)");

    // --- proyeccion con ORIGEN DE REBASING: proyectar (mundo - origin) con la
    // matriz "relativa" debe dar exactamente el mismo NDC que la matriz absoluta.
    Camera2D rel;
    rel.fit(10.0, 10.0, 800, 600, 0.10);
    const Camera2D::Vec2 shift{7.5, -3.25}; // origen fuera del mundo, caso adverso
    const auto mAbs = rel.projectionMatrix(800, 600);
    const auto mRel = rel.projectionMatrix(800, 600, {shift.x, shift.y});
    bool same = true;
    for (double wx : {0.0, 3.7, 5.0, 10.0, -12.0}) {
        for (double wy : {0.0, 2.5, 5.0, 10.0, 40.0}) {
            const auto a = project(mAbs, wx, wy);
            const auto b = project(mRel, wx - shift.x, wy - shift.y);
            if (std::fabs(a.x - b.x) > 1e-5 || std::fabs(a.y - b.y) > 1e-5) {
                same = false;
            }
        }
    }
    check(same, "projectionMatrix(w,h,origin) == equivalente con vertices desplazados");

    // Con el origen puesto en la camara, la matriz relativa tiene la traslacion
    // anulada (es el caso normal de la app tras un rebase).
    const auto mOnCam = rel.projectionMatrix(800, 600, rel.center());
    check(near(mOnCam[12], 0.0, 1e-6) && near(mOnCam[13], 0.0, 1e-6),
          "origen = centro de camara -> traslacion nula (coordenadas locales centradas)");

    if (failures != 0) {
        std::printf("test_camera: %d fallo(s) (tras %d asserts)\n", failures,
                    static_cast<int>(assertSites.size()));
        return 1;
    }
    std::printf("test_camera: OK (%d asserts)\n", static_cast<int>(assertSites.size()));
    return 0;
}
