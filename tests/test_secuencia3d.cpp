#include <cmath>
#include <cstdio>
#include <set>
#include <source_location>

#include "scene/Secuencia3D.h"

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

} // namespace

int main() {
    using namespace scene;

    // --- easeInOutQuad (port literal de la demo) ---
    check(cerca(easeInOutQuad(0.0), 0.0), "ease(0) = 0");
    check(cerca(easeInOutQuad(1.0), 1.0), "ease(1) = 1");
    check(cerca(easeInOutQuad(0.5), 0.5), "ease(0.5) = 0.5 (simetria)");
    check(cerca(easeInOutQuad(-3.0), 0.0) && cerca(easeInOutQuad(9.0), 1.0),
          "ease clampea la entrada");

    // --- estado inicial ---
    Secuencia3D s;
    check(s.etapa() == Etapa3D::DosD && !s.activa(), "arranca en 2D");
    check(cerca(s.anguloGrupoX(), 0.0) && cerca(s.progresoCamara(), 0.0) &&
              cerca(s.progresoExtrusion(), 0.0),
          "2D: angulo 0, camara frontal, sin extrusion");

    // --- IDA: tumbado (0,9 s) ---
    s.espacio();
    check(s.etapa() == Etapa3D::Transicion && s.fase() == Fase3D::Tumbado,
          "espacio: tumba la hoja");
    s.espacio();  // bloqueada durante la transicion (como la demo)
    s.tick(0.45);
    check(cerca(s.anguloGrupoX(), -kPi / 2.0 * 0.5), "tumbado medio: -pi/4 (ease 0.5)");
    check(cerca(s.progresoCamara(), 0.5) && cerca(s.progresoExtrusion(), 0.0),
          "tumbado: camara sube, extrusion aun 0");
    s.tick(0.45);
    check(s.fase() == Fase3D::Extrusion, "0,9 s: handoff a extrusion");
    check(cerca(s.anguloGrupoX(), -kPi / 2.0, 1e-12), "tumbado termina en -pi/2 exacto");

    // --- extrusion (1,2 s): las torres crecen, el grupo quieta ---
    s.tick(0.6);
    check(cerca(s.progresoExtrusion(), 0.5) && cerca(s.anguloGrupoX(), -kPi / 2.0),
          "extrusion media: p = 0.5, grupo fijo");
    s.tick(0.6);
    check(s.fase() == Fase3D::Giro && cerca(s.progresoExtrusion(), 1.0),
          "1,2 s: extrusion completa -> giro");

    // --- giro (0,9 s): +60° sobre X respecto al suelo -> reposo -pi/6 ---
    s.tick(0.45);
    check(cerca(s.anguloGrupoX(), -kPi / 2.0 + kPi / 3.0 * 0.5), "giro medio: -pi/4");
    s.tick(0.45);
    check(s.etapa() == Etapa3D::TresD && s.fase() == Fase3D::Ninguna,
          "3,0 s totales: etapa 3D");
    check(cerca(s.anguloGrupoX(), Secuencia3D::kAnguloReposo, 1e-12),
          "reposo -pi/6 exacto (sin residuo de easing)");
    check(cerca(s.progresoCamara(), 1.0) && cerca(s.progresoExtrusion(), 1.0),
          "pose final: camara 3D, extrusion al 100%");
    check(!s.activa(), "TresD: entrada desbloqueada (arrastre)");

    // --- VUELTA desde pose de arrastre (sin saltos) ---
    const double rxDragueado = Secuencia3D::kAnguloReposo + 0.5;
    s.espacio(rxDragueado, -0.4);
    check(s.etapa() == Etapa3D::Transicion && s.fase() == Fase3D::Regiro,
          "espacio en 3D: vuelta (regiro primero)");
    check(cerca(s.anguloGrupoX(), rxDragueado, 1e-12),
          "el regiro HEREDA la pose del arrastre (punto de partida exacto)");
    check(cerca(s.anguloGrupoY(), -0.4, 1e-12), "ry tambien se captura");
    s.espacio();  // bloqueada
    s.tick(0.45);
    check(cerca(s.anguloGrupoX(), rxDragueado + (-kPi / 2.0 - rxDragueado) * 0.5),
          "regiro medio: interpolacion hacia -pi/2");
    check(cerca(s.anguloGrupoY(), -0.2), "ry decae a 0 durante el regiro");
    s.tick(0.45);
    check(s.fase() == Fase3D::Pliegue && cerca(s.anguloGrupoX(), -kPi / 2.0, 1e-12),
          "regiro termina anclado a -pi/2 (continuidad con el pliegue)");
    s.tick(0.6);
    check(cerca(s.progresoExtrusion(), 0.5), "pliegue medio: p = 0.5");
    s.tick(0.6);
    check(s.fase() == Fase3D::Levantado && cerca(s.progresoExtrusion(), 0.0),
          "pliegue completo: prismas plegados");
    s.tick(0.45);
    check(cerca(s.anguloGrupoX(), -kPi / 4.0) && cerca(s.progresoCamara(), 0.5),
          "levantado medio: -pi/4, camara bajando");
    s.tick(0.45);
    check(s.etapa() == Etapa3D::DosD && s.fase() == Fase3D::Ninguna, "vuelta termina en 2D");
    check(cerca(s.anguloGrupoX(), 0.0, 1e-12) && cerca(s.progresoCamara(), 0.0) &&
              cerca(s.progresoExtrusion(), 0.0),
          "estado final == estado inicial (ida+vuelta es round-trip exacto)");

    // --- reentrada: una segunda ida arranca limpia ---
    s.espacio();
    check(s.fase() == Fase3D::Tumbado, "reentrada: la ida arranca desde 0 otra vez");
    s.tick(10.0);  // un dt enorme NO salta fases: un tick cierra una sola (la demo)
    check(s.fase() == Fase3D::Extrusion && s.etapa() == Etapa3D::Transicion,
          "dt grande: exactamente UNA fase por tick");
    s.tick(10.0);
    check(s.fase() == Fase3D::Giro, "segundo tick: sigue la cadena de fases");
    s.tick(10.0);
    check(s.etapa() == Etapa3D::TresD &&
              cerca(s.anguloGrupoX(), Secuencia3D::kAnguloReposo, 1e-12),
          "tercer tick: llega al reposo por la puerta grande");

    if (failures != 0) {
        std::printf("test_secuencia3d: %d fallo(s) (tras %d asserts)\n", failures,
                    static_cast<int>(assertSites.size()));
        return 1;
    }
    std::printf("test_secuencia3d: OK (%d asserts)\n", static_cast<int>(assertSites.size()));
    return 0;
}
