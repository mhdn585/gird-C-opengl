#include <cmath>
#include <cstdint>
#include <cstdio>
#include <set>
#include <source_location>

#include "scene/Mat4.h"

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

bool cerca(double a, double b, double tol = 1e-12) { return std::fabs(a - b) < tol; }

bool vecIguales(const scene::Vec3& a, const scene::Vec3& b, double tol = 1e-9) {
    return cerca(a.x, b.x, tol) && cerca(a.y, b.y, tol) && cerca(a.z, b.z, tol);
}

bool matIguales(const scene::Mat4& a, const scene::Mat4& b, double tol = 1e-12) {
    for (std::size_t i = 0; i < 16; ++i) {
        if (!cerca(a.c[i], b.c[i], tol)) {
            return false;
        }
    }
    return true;
}

/// Divide por w (proyeccion perspectiva) sobre el punto (x,y,z).
scene::Vec3 ndc(const scene::Mat4& m, const scene::Vec3& v) {
    const double w = m.at(0, 3) * v.x + m.at(1, 3) * v.y + m.at(2, 3) * v.z + m.at(3, 3);
    const scene::Vec3 p = scene::aplicar(m, v);
    return {p.x / w, p.y / w, p.z / w};
}

} // namespace

int main() {
    using namespace scene;

    // --- identidad y mul ---
    check(matIguales(mul(identidad(), identidad()), identidad()), "I*I = I");
    const auto r = rotacionX(0.7);
    check(matIguales(mul(r, identidad()), r), "R*I = R");
    check(matIguales(mul(identidad(), r), r), "I*R = R");

    // --- rotaciones basicas mapean ejes como OpenGL RH ---
    check(vecIguales(aplicar(rotacionX(kPi / 2.0), {0, 1, 0}), {0, 0, 1}), "Rx(90): +Y -> +Z");
    check(vecIguales(aplicar(rotacionX(kPi / 2.0), {0, 0, 1}), {0, -1, 0}), "Rx(90): +Z -> -Y");
    check(vecIguales(aplicar(rotacionY(kPi / 2.0), {0, 0, 1}), {1, 0, 0}), "Ry(90): +Z -> +X");
    check(vecIguales(aplicar(rotacionZ(kPi / 2.0), {1, 0, 0}), {0, 1, 0}), "Rz(90): +X -> +Y");

    // --- eulerXYZ = Rx*Ry*Rz (convencion 'XYZ' de Three.js) ---
    check(matIguales(eulerXYZ(0.3, 0.4, 0.0), mul(rotacionX(0.3), rotacionY(0.4))),
          "euler(x,y,0) = Rx*Ry");
    check(matIguales(eulerXYZ(0.3, 0.4, 0.5),
                     mul(mul(rotacionX(0.3), rotacionY(0.4)), rotacionZ(0.5))),
          "euler(x,y,z) = Rx*Ry*Rz");

    // --- traslacion y escala ---
    check(vecIguales(aplicar(traslacion({1, 2, 3}), {10, 20, 30}), {11, 22, 33}), "T punteo");
    check(vecIguales(aplicar(escala(2, 0.5, 1), {3, 4, 5}), {6, 2, 5}), "S punteo");
    // compose de Object3D: M = T * R * S (la escala se aplica primero)
    const auto tse = mul(traslacion({0, 1, 0}), escala(1, 2, 1));
    check(vecIguales(aplicar(tse, {0, 0.5, 0}), {0, 2, 0}), "T*S: (0,0.5,0)->(0,2,0)");

    // --- perspectiva (fovY 90, aspect 1, n 1, f 3) ---
    const auto p = perspectiva(kPi / 2.0, 1.0, 1.0, 3.0);
    const auto nearPt = ndc(p, {0, 0, -1});
    check(cerca(nearPt.z, -1.0, 1e-9), "plano cercano -> ndc z -1");
    const auto farPt = ndc(p, {0, 0, -3});
    check(cerca(farPt.z, 1.0, 1e-9), "plano lejano -> ndc z +1");
    // fovY 90 + aspect 1: en z=-1 el borde superior (y=1) ndc y = 1; x=-1 -> -1
    const auto arista = ndc(p, {-1, 1, -1});
    check(cerca(arista.x, -1.0, 1e-9) && cerca(arista.y, 1.0, 1e-9), "esquinas del frustum");
    // punto central -> origen
    const auto centro = ndc(p, {0, 0, -2});
    check(cerca(centro.x, 0.0) && cerca(centro.y, 0.0), "eje central -> (0,0)");

    // --- mirada (view RH estilo Three.js) ---
    const auto v1 = mirada({0, 0, 5}, {0, 0, 0}, {0, 1, 0});
    check(vecIguales(aplicar(v1, {1, 2, 0}), {1, 2, -5}), "mirada: punto al frente z=-dist");
    check(vecIguales(aplicar(v1, {0, 0, 0}), {0, 0, -5}), "mirada: objetivo a -5");
    const auto v2 = mirada({0, 5, 0}, {0, 0, 0}, {0, 1, 0});  // vertical: z x arriba degenera
    check(matIguales(v2, identidad()), "mirada degenerada -> I (guarda)");
    const auto v3 = mirada({0, -1, 4}, {0, 0, 0}, {0, 1, 0});
    const auto arribaMundo = aplicar(v3, {0, 1, 0});
    check(arribaMundo.y > 0.0, "Y del mundo queda hacia arriba en camara");

    // --- ortografica px ---
    const auto o = ortografica(0, 800, 0, 600, -1, 1);
    const auto esquina = aplicar(o, {0, 0, 0});
    check(cerca(esquina.x, -1.0) && cerca(esquina.y, -1.0), "0,0 -> -1,-1");
    const auto opuesta = aplicar(o, {800, 600, 0});
    check(cerca(opuesta.x, 1.0) && cerca(opuesta.y, 1.0), "800,600 -> 1,1");

    // --- aFloat: mismo orden columna-mayor, estrecho directo ---
    const auto f = aFloat(r);
    bool floatOk = true;
    for (std::size_t i = 0; i < 16; ++i) {
        if (f[i] != static_cast<float>(r.c[i])) {
            floatOk = false;
        }
    }
    check(floatOk, "aFloat conserva orden y valores estrechados");

    if (failures != 0) {
        std::printf("test_mat: %d fallo(s) (tras %d asserts)\n", failures,
                    static_cast<int>(assertSites.size()));
        return 1;
    }
    std::printf("test_mat: OK (%d asserts)\n", static_cast<int>(assertSites.size()));
    return 0;
}
