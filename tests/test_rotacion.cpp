#include <cmath>
#include <cstdio>
#include <set>
#include <source_location>

#include "scene/Rotacion.h"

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

    // --- sensibilidad 0.008 rad/px, X = dy (abajo positivo), Y = dx ---
    Rotacion r;
    check(r.converge(), "en reposo: converge");
    r.arrastrar(100.0, 50.0);
    check(cerca(r.objetivoY(), 0.8), "dx 100 px -> objY 0.8 rad");
    check(cerca(r.objetivoX(), 0.4), "dy 50 px -> objX 0.4 rad");
    check(!r.converge(), "tras arrastrar: aun no converge");

    // --- limite de X a +/-pi/2 (no dar la vuelta completa), Y libre ---
    r.arrastrar(0.0, 100000.0);
    check(cerca(r.objetivoX(), kPi / 2.0), "X clampeada a +pi/2");
    r.arrastrar(0.0, -100000.0);
    r.arrastrar(0.0, -100000.0);
    check(cerca(r.objetivoX(), -kPi / 2.0), "X clampeada a -pi/2");
    r.arrastrar(100000.0, 0.0);
    check(cerca(r.objetivoY(), 0.8 + 800.0), "Y sin limite");

    // --- sembrar(): pose neutra sembrada (aqui pi/3), limite +/-pi/2 RELATIVO a la base ---
    Rotacion g;
    g.sembrar(kPi / 3.0);
    check(cerca(g.x(), kPi / 3.0), "sembrar: el actual nace en la base (handoff sin saltos)");
    check(cerca(g.objetivoX(), kPi / 3.0), "sembrar: el objetivo nace en la base");
    check(g.converge(), "sembrar no anima: converge al instante");
    g.arrastrar(0.0, 100000.0);
    check(cerca(g.objetivoX(), kPi / 3.0 + kPi / 2.0, 1e-12), "techo relativo: base + 90°");
    g.arrastrar(0.0, -200000.0);
    check(cerca(g.objetivoX(), kPi / 3.0 - kPi / 2.0, 1e-12), "suelo relativo: base - 90°");
    g.reset();
    check(cerca(g.x(), 0.0) && cerca(g.objetivoX(), 0.0), "reset anula la base sembrada");
    g.arrastrar(0.0, 100000.0);
    check(cerca(g.objetivoX(), kPi / 2.0), "tras reset el limite vuelve a ser +/-pi/2 absoluto");

    // --- lerp: factor min(1, dt*12) ---
    r.reset();
    check(cerca(r.objetivoX(), 0.0) && cerca(r.x(), 0.0) && cerca(r.y(), 0.0),
          "reset a cero");
    r.arrastrar(0.0, 100.0);  // objX = 0.8
    const double obj = r.objetivoX();
    r.tick(1.0 / 60.0);  // f = 0.2
    check(cerca(r.x(), obj * 0.2, 1e-12), "un frame a 60fps: 20% del objetivo");
    r.tick(1.0 / 60.0);
    check(cerca(r.x(), obj * 0.2 + (obj - obj * 0.2) * 0.2, 1e-12), "segundo frame: lerp compuesto");
    r.tick(2.0);  // f = min(1, 24) = 1
    check(cerca(r.x(), obj), "dt grande: salto directo al objetivo");
    check(r.converge(), "converge tras el salto");

    // --- el Y tambien converge desde cero ---
    r.reset();
    r.arrastrar(200.0, 0.0);
    int frames = 0;
    while (!r.converge() && frames < 10000) {
        r.tick(1.0 / 60.0);
        ++frames;
    }
    check(frames > 20 && frames < 10000, "converge en <10000 frames (no diverge)");
    check(cerca(r.y(), 1.6, 1e-4), "y final ~= objetivo");

    // --- arrastrar no rota el cubo por si solo: sin tick, actual es 0 ---
    r.reset();
    r.arrastrar(50.0, 50.0);
    check(cerca(r.x(), 0.0) && cerca(r.y(), 0.0), "el objetivo no se aplica solo");

    if (failures != 0) {
        std::printf("test_rotacion: %d fallo(s) (tras %d asserts)\n", failures,
                    static_cast<int>(assertSites.size()));
        return 1;
    }
    std::printf("test_rotacion: OK (%d asserts)\n", static_cast<int>(assertSites.size()));
    return 0;
}
