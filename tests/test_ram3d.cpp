#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <set>
#include <source_location>
#include <vector>

#include "scene/Ram3D.h"
#include "scene/RamLayout.h"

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

bool cerca(double a, double b, double tol = 1e-6) { return std::fabs(a - b) < tol; }

/// Layout de prueba: capacidad 40 paginas (160 KiB) -> grid 9x5. Tres
/// procesos: 24 celdas (2 rects: bloque + columna parcial), 8 celdas
/// (3 rects: izquierda parcial + bloque + derecha parcial) y 1 pagina
/// (1 rect unitario). maxPss = 96 KiB.
scene::RamLayout layoutDemo() {
    std::vector<scene::RamProcess> procs = {
        {100, "pesado", 96}, {200, "medio", 32}, {300, "ligero", 4},
    };
    return scene::RamLayout::build(std::move(procs), 160);
}

/// Normal dominante (eje y signo) del triangulo formado por los floats de
/// `v` en el formato (x,y,z,r,g,b)x3; 0=x,1=y,2=z; devuelve eje*signo.
int normalEje(const float* v) {
    const double ax = v[6] - v[0], ay = v[7] - v[1], az = v[8] - v[2];
    const double bx = v[12] - v[0], by = v[13] - v[1], bz = v[14] - v[2];
    const double nx = ay * bz - az * by;
    const double ny = az * bx - ax * bz;
    const double nz = ax * by - ay * bx;
    if (std::fabs(nx) >= std::fabs(ny) && std::fabs(nx) >= std::fabs(nz)) {
        return nx > 0.0 ? 1 : -1;
    }
    if (std::fabs(ny) >= std::fabs(nz)) {
        return ny > 0.0 ? 2 : -2;
    }
    return nz > 0.0 ? 3 : -3;
}

} // namespace

int main() {
    using namespace scene;

    const auto layout = layoutDemo();
    check(layout.spans().size() == 3, "tres spans colocados");
    check(layout.dims().cols == 9 && layout.dims().rows == 5, "grid 9x5");
    check(spanRects(layout.spans()[0], layout.dims()).size() == 2, "span 1: 2 rects");
    check(spanRects(layout.spans()[1], layout.dims()).size() == 3, "span 2: 3 rects");
    check(spanRects(layout.spans()[2], layout.dims()).size() == 1, "span 3: 1 rect");

    // --- alturas: hMax = 0.25 del lado menor; v lineal = pss/max ---
    check(cerca(alturaMaxima(layout.dims()), 1.25), "hMax = 0.25*min(9,5) = 1.25");
    const auto alturas = alturasProcesos(layout);
    check(alturas.size() == 3, "una altura por span (no por pagina)");
    check(cerca(alturas[0], 1.25, 1e-9), "v=1 (el maximo) -> hMax exacto");
    // h = hMin + v*(hMax-hMin), hMin = 0.125*hMax = 0.15625
    check(cerca(alturas[1], 0.15625 + (1.0 / 3.0) * (1.25 - 0.15625), 1e-9),
          "v=1/3 -> interpolacion lineal");
    check(cerca(alturas[2], 0.15625 + (1.0 / 24.0) * (1.25 - 0.15625), 1e-9),
          "v=1/24 -> cerca de hMin (nunca 0: todo proceso visible)");
    check(alturasProcesos(RamLayout{}).empty(), "layout vacio -> sin alturas");

    // --- suelo 3D: quads z=0 sin clamp, 6 floats/vertice ---
    const Origin org{4.5, 2.5};  // centro de la grid
    const auto suelo = buildRamSuelo3D(layout, org);
    check(suelo.size() == 6u * 6u * 6u, "6 rects x 6 verts x 6 floats de suelo");
    bool sueloZ0 = true;
    for (std::size_t i = 2; i < suelo.size(); i += 6) {
        if (suelo[i] != 0.0f) {
            sueloZ0 = false;
        }
    }
    check(sueloZ0, "todo vertice de suelo en z = 0");
    // Emision liviano->pesado: los primeros 6 verts son el span de 1 pagina
    // (celda 32 = col 6, fila 2): x en [1.5, 2.5], ANCHO EXACTO 1.0 (sin el
    // clamp de 1 px del modo 2D).
    bool xOk = true, anchoExacto = false;
    double minX = 1e9, maxX = -1e9;
    for (std::size_t v = 0; v < 6; ++v) {
        const float x = suelo[v * 6];
        minX = std::min(minX, static_cast<double>(x));
        maxX = std::max(maxX, static_cast<double>(x));
        if (x < 1.5f || x > 2.5f) {
            xOk = false;
        }
    }
    anchoExacto = cerca(maxX - minX, 1.0, 1e-6);
    check(xOk, "rect unitario centrado (col 6 - origin.x = 1.5..)");
    check(anchoExacto, "sin clamp: lado de 1 celda mide 1.0 exacto");
    // Colores = los del mapa de calor (span ligero v=1/24 -> banda azul).
    const auto& ligero = layout.spans()[2];
    check(cerca(suelo[3], static_cast<float>(ligero.color.r) / 255.0f, 1e-6) &&
              cerca(suelo[5], static_cast<float>(ligero.color.b) / 255.0f, 1e-6),
          "color del suelo == color del span (heatmap intacto en 3D)");

    // --- prismas: progreso 0 = vacio; 1 = 30 verts por rect ---
    check(buildRamPrismas3D(layout, alturas, org, 0.0).empty(),
          "progreso 0: sin prismas (el mapa se ve plano)");
    check(buildRamPrismas3D(layout, {}, org, 1.0).empty(),
          "sin alturas: sin prismas");
    const auto prismas = buildRamPrismas3D(layout, alturas, org, 1.0);
    check(prismas.size() == 6u * 30u * 6u, "6 rects x 30 verts x 6 floats");

    // Emision pesado->liviano en prismas: el primer rect (30 verts) es del
    // span de 96 KiB: top (6 verts) a z = hMax = 1.25 y ningun otro z. El
    // recuento 20/10 (altos/bajos) fija las 5 caras: 6 del top + 14 de los
    // laterales (los triangulos compartidos de pushQuad duplican v0 y v2).
    bool topOk = true;
    int altos = 0, bajos = 0;
    for (std::size_t v = 0; v < 30; ++v) {
        const float z = prismas[v * 6 + 2];
        if (z == 1.25f) {
            ++altos;
        } else if (z == 0.0f) {
            ++bajos;
        } else {
            topOk = false;  // ningun vertice fuera de {0, h}
        }
    }
    for (std::size_t v = 0; v < 6; ++v) {
        if (prismas[v * 6 + 2] != 1.25f) {
            topOk = false;  // el top se emite primero y entero a z = h
        }
    }
    check(topOk && altos == 20 && bajos == 10, "rect del maximo: top a z=hMax, laterales 0..h");

    // Normales de las 10 tri de un rect: exactamente 2 por cara exterior
    // (+Z top, ±X, ±Y laterales) y ninguna -Z (sin cara inferior).
    int ejes[7] = {0};  // [-3..3] desplazado
    for (std::size_t q = 0; q < 5; ++q) {
        const float* quad = prismas.data() + q * 36;
        const int n1 = normalEje(quad);
        const int n2 = normalEje(quad + 18);
        ++ejes[n1 + 3];
        ++ejes[n2 + 3];
    }
    check(ejes[3 + 3] == 2, "2 triangulos con normal +Z (top)");
    check(ejes[0] == 0, "normal -Z ausente: sin cara inferior");
    check(ejes[1] == 2 && ejes[5] == 2 && ejes[2] == 2 && ejes[4] == 2,
          "laterales: 2+ cada normal ±X/±Y (CCW hacia fuera)");

    // Sombra lateral: los verts con z=0 llevan color = rgb x 0.6.
    const auto& pesado = layout.spans()[0];
    bool sombraOk = true;
    for (std::size_t v = 0; v < 30; ++v) {
        if (prismas[v * 6 + 2] == 0.0f) {
            const float esperado = static_cast<float>(pesado.color.r) / 255.0f *
                                   static_cast<float>(kSombraLateral);
            if (!cerca(prismas[v * 6 + 3], esperado, 1e-6)) {
                sombraOk = false;
            }
        }
    }
    check(sombraOk, "laterales oscurecidos x0.6 (volumen sin iluminacion)");

    // --- progreso 0.5: todo sube la mitad, proporcional ---
    const auto mitad = buildRamPrismas3D(layout, alturas, org, 0.5);
    check(mitad.size() == prismas.size(), "progreso 0.5: misma topologia");
    bool mitadOk = true;
    for (std::size_t v = 0; v < 30; ++v) {  // primer rect: span de hMax
        const float z = mitad[v * 6 + 2];
        if (z != 0.0f && !cerca(z, 0.625, 1e-6)) {
            mitadOk = false;
        }
    }
    check(mitadOk, "progreso 0.5: tops a z = h*0.5");

    if (failures != 0) {
        std::printf("test_ram3d: %d fallo(s) (tras %d asserts)\n", failures,
                    static_cast<int>(assertSites.size()));
        return 1;
    }
    std::printf("test_ram3d: OK (%d asserts)\n", static_cast<int>(assertSites.size()));
    return 0;
}
