#include <cmath>
#include <cstdint>
#include <cstdio>
#include <set>
#include <source_location>
#include <string>
#include <vector>

#include "scene/RamLayout.h"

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

scene::RamProcess proc(std::int64_t pid, std::string name, std::uint64_t pssKib) {
    return {pid, std::move(name), pssKib};
}

/// Devuelve (x,y) del vertice i-esimo.
void vertice(const std::vector<float>& v, std::size_t i, double& x, double& y) {
    x = v[i * 5u];
    y = v[i * 5u + 1u];
}

bool colorIs(const std::vector<float>& v, std::size_t i, int r, int g, int b) {
    const auto near = [](float a, float target) {
        return std::fabs(a - target) < 0.004f;  // tolerancia de 1/255
    };
    return near(v[i * 5u + 2u], static_cast<float>(r) / 255.0f) &&
           near(v[i * 5u + 3u], static_cast<float>(g) / 255.0f) &&
           near(v[i * 5u + 4u], static_cast<float>(b) / 255.0f);
}

/// Alto y ancho del rectangulo del triangulo `tri` (v0=(x0,y0), v1=(x1,y0),
/// v2=(x1,y1)).
void sizeRect(const std::vector<float>& v, std::size_t tri, double& w, double& h) {
    double x0, y0, x1, y1, dummyX, dummyY;
    vertice(v, tri * 6u + 0u, x0, y0);
    vertice(v, tri * 6u + 1u, x1, dummyY);
    vertice(v, tri * 6u + 2u, dummyX, y1);
    w = x1 - x0;
    h = y1 - y0;
}

} // namespace

int main() {
    using namespace scene;

    // Capacidad 144 paginas (memTotal 576 KiB) -> grid 16x9 exacta.
    const std::uint64_t memKiB = 576;

    // --- span que llena TODA la grid: un rectangulo, rojo, [0,16] x [0,9] ---
    {
        std::vector<RamProcess> ps{proc(1, "unico", memKiB)};  // 576 KiB = 144 paginas
        const auto layout = RamLayout::build(ps, memKiB);
        check(layout.dims().cols == 16 && layout.dims().rows == 9, "144 paginas -> 16x9");
        const auto geo = buildRamFillGeometry(layout, Origin{0.0, 0.0}, 0.05);
        check(geo.size() == 30, "grid llena -> un quad (6 verts x 5 floats)");
        double x0, y0, x2, y2;
        vertice(geo, 0, x0, y0);
        vertice(geo, 2, x2, y2);  // v2 = (x1,y1) en el orden (v0,v1,v2 + v0,v2,v3)
        check(x0 == 0.0 && y0 == 0.0, "primer vertice en (0,0) con origin 0");
        check(std::fabs(x2 - 16.0) < 1e-3 && std::fabs(y2 - 9.0) < 1e-3,
              "rect cubre [0,16] x [0,9] del mundo");
        check(colorIs(geo, 0, 255, 0, 0) && colorIs(geo, 5, 255, 0, 0),
              "proceso maximo -> rojo en todos los vertices");
    }

    // --- vertices siempre multiplo de 6; como mucho 3 rects por span ---
    {
        std::vector<RamProcess> ps{proc(1, "a", 400'000), proc(2, "b", 100'000),
                                   proc(3, "c", 20'000)};
        const auto layout = RamLayout::build(ps, 16ULL * 1'048'576);
        const auto geo = buildRamFillGeometry(layout, Origin{0.0, 0.0}, 0.1);
        check(geo.size() % 30u == 0, "tamano multiple de 6 vertices x 5 floats");
        check(geo.size() / 30u <= 3u * layout.spans().size(),
              "como maximo 3 rects por span");
    }

    // --- clamp a 1 px: rect sub-pixel se extiende hasta unitsPerPixel ---
    {
        // Proceso de UNA pagina en la grid de 144.
        std::vector<RamProcess> ps{proc(1, "unapagina", 4)};
        const auto layout = RamLayout::build(ps, memKiB);
        const double upp = 8.0;  // 8 unidades = 1 px: el quad debe medir 8x8
        const auto geo = buildRamFillGeometry(layout, Origin{0.0, 0.0}, upp);
        check(geo.size() == 30, "una pagina -> un quad");
        double w = 0.0;
        double h = 0.0;
        sizeRect(geo, 0, w, h);
        check(std::fabs(w - upp) < 1e-3 && std::fabs(h - upp) < 1e-3,
              "rect de 1x1 celda se extiende a upp x upp (1 px exacto)");
    }

    // --- apilado: el span PESADO se emite el ultimo (gana al solapar) ---
    {
        // Capacidad 8 paginas (memTotal 32 KiB): pesado=4, liviano=1.
        std::vector<RamProcess> ps{proc(9, "pesado", 16), proc(2, "liviano", 4)};
        const auto layout = RamLayout::build(ps, 32);
        const auto geo = buildRamFillGeometry(layout, Origin{0.0, 0.0}, 0.01);
        const std::size_t quads = geo.size() / 30u;
        check(quads == 2, "dos spans -> dos quads");
        check(colorIs(geo, quads * 6u - 6u, 255, 0, 0),
              "el ultimo quad emitido es del proceso maximo (rojo queda arriba)");
    }

    // --- rebasing: todo relativo al origin ---
    {
        std::vector<RamProcess> ps{proc(1, "x", memKiB)};
        const auto layout = RamLayout::build(ps, memKiB);
        const Origin o{100.0, 50.0};
        const auto geo = buildRamFillGeometry(layout, o, 0.05);
        double x0, y0;
        vertice(geo, 0, x0, y0);
        check(std::fabs(x0 + 100.0) < 1e-3 && std::fabs(y0 + 50.0) < 1e-3,
              "con origin (100,50) la esquina (0,0) del mundo sale (-100,-50)");
    }

    // --- colores intermedios: el ratio pss/max decide la banda ---
    {
        // max = 1'000'000 KiB -> rojo; 250'000 -> ratio .25 -> cian.
        std::vector<RamProcess> ps{proc(1, "max", 1'000'000), proc(2, "cuarto", 250'000),
                                   proc(3, "veinticinco", 50'000)};
        const auto layout = RamLayout::build(ps, 16ULL * 1'048'576);
        check(layout.spans()[1].color.r == 0 && layout.spans()[1].color.g == 255 &&
                  layout.spans()[1].color.b == 255,
              "ratio 0.25 -> cian");
        check(layout.spans()[2].color.b == 255 && layout.spans()[2].color.g < 130,
              "ratio 0.05 -> azul con algo de verde");
    }

    if (failures != 0) {
        std::printf("test_fillgeom: %d fallo(s) (tras %d asserts)\n", failures,
                    static_cast<int>(assertSites.size()));
        return 1;
    }
    std::printf("test_fillgeom: OK (%d asserts)\n", static_cast<int>(assertSites.size()));
    return 0;
}
