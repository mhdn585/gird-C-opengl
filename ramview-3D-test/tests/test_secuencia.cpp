#include <cmath>
#include <cstdio>
#include <set>
#include <source_location>

#include "scene/CamPose.h"
#include "scene/Secuencia.h"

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

    // --- easing de la demo: p<0.5 ? 2p^2 : 1-(-2p+2)^2/2 ---
    check(cerca(easeInOutQuad(0.0), 0.0), "ease(0)=0");
    check(cerca(easeInOutQuad(0.25), 0.125), "ease(0.25)=0.125");
    check(cerca(easeInOutQuad(0.5), 0.5), "ease(0.5)=0.5");
    check(cerca(easeInOutQuad(0.75), 0.875), "ease(0.75)=0.875");
    check(cerca(easeInOutQuad(1.0), 1.0), "ease(1)=1");
    check(cerca(easeInOutQuad(-0.3), 0.0) && cerca(easeInOutQuad(1.7), 1.0),
          "ease clampea fuera de [0,1]");
    bool monotono = true;
    double antes = 0.0;
    for (int i = 1; i <= 100; ++i) {
        const double e = easeInOutQuad(static_cast<double>(i) / 100.0);
        if (e < antes) {
            monotono = false;
        }
        antes = e;
    }
    check(monotono, "ease monotonamente creciente");

    // --- estado inicial == etapa 1 del HTML ---
    ConfDemo conf{};
    Secuencia s{conf};
    check(s.etapa() == Etapa::DosD && !s.bloqueada(), "arranca en etapa 1");
    check(s.estado().planoVisible && !s.estado().cajaVisible, "solo el plano visible");
    check(cerca(s.estado().escalaCajaY, 0.001), "caja pre-achatada a 0.001");
    check(cerca(s.progresoCamara(), 0.0), "camara en pose frontal");
    s.tick(0.5);  // tick sin secuencia: no-op
    check(s.etapa() == Etapa::DosD, "tick fuera de transicion no hace nada");

    // --- clic: arranca la secuencia ---
    s.clic();
    check(s.etapa() == Etapa::Transicion && s.fase() == FaseSecuencia::Tumbado,
          "clic inicia tumbado");
    check(s.bloqueada(), "bloqueada durante la transicion");
    s.clic();  // clic duplicado: ignorado
    check(s.fase() == FaseSecuencia::Tumbado, "clic ignorado durante la secuencia");

    // --- tumbado: mitad de los 0.9 s ---
    s.tick(0.45);
    check(cerca(s.progresoCamara(), 0.5), "p=0.5 -> e=0.5");
    check(cerca(s.estado().rotGrupoX, -kPi / 4.0), "grupo girando -pi/4");
    const Pose cam = s.camara();
    check(cerca(cam.ojo.y, -0.36363636363636365 + 2.5), "camara sube 2.5 unidades a e=0.5");
    check(cerca(cam.objetivo.y, 0.5 - 0.36363636363636365 / 2.0, 1e-12),
          "objetivo sube hacia el centro del cubo a e=0.5");

    // --- clic en el tumbado sigue bloqueado ---
    s.clic();
    check(s.fase() == FaseSecuencia::Tumbado, "el boton no interrumpe");

    // --- handoff exacto al completar 0.9 s (un tick no avanza dos fases) ---
    s.tick(0.45);
    check(s.fase() == FaseSecuencia::Extrusion, "handoff tumbado -> extrusion");
    check(cerca(s.progresoExtrusion(), 0.0), "progreso de extrusion arranca en 0");
    check(s.etapa() == Etapa::Transicion, "sigue en transicion");
    check(cerca(s.estado().rotGrupoX, 0.0), "grupo reseteado en el handoff");
    check(cerca(s.estado().rotPlanoX, -kPi / 2.0), "rotacion pasa al plano");
    check(s.estado().planoVisible && s.estado().cajaVisible, "plano y caja a la vez");
    check(cerca(s.estado().escalaCajaY, 0.001), "caja nace achatada (0.001)");
    check(cerca(s.estado().posCajaY, 0.0), "caja arranca en y=0");
    check(cerca(s.progresoCamara(), 1.0), "camara ya en pose 3D");
    s.tick(0.6);  // si un tick comiera dos fases, la extrusion habria avanzado
    check(cerca(s.estado().escalaCajaY, 1.0, 1e-6), "extrusion: e=0.5 -> escala 1");
    check(cerca(s.progresoExtrusion(), 0.5, 1e-6), "progreso extrusion a mitad = 0.5");
    check(cerca(s.estado().posCajaY, 0.5, 1e-6), "extrusion: crece hacia arriba");
    check(cerca(s.estado().posCajaY - s.estado().escalaCajaY / 2.0, 0.0, 1e-6),
          "la base de la caja queda pegada a y=0 (a mitad)");

    // --- final de extrusion -> fase de giro (la etapa 3 ya no es inmediata) ---
    s.tick(0.6);
    check(s.fase() == FaseSecuencia::Giro && s.etapa() == Etapa::Transicion,
          "handoff extrusion -> giro");
    check(s.bloqueada(), "el boton sigue bloqueado durante el giro");
    check(!s.estado().planoVisible, "el plano desaparece");
    check(cerca(s.progresoExtrusion(), 1.0), "progreso extrusion termina en 1");
    check(cerca(s.estado().escalaCajaY, 2.0), "cubo completo (2x2x2)");
    check(cerca(s.estado().posCajaY, 1.0), "cubo sobre el plano (y: 0..2)");
    check(cerca(s.estado().posCajaY - s.estado().escalaCajaY / 2.0, 0.0),
          "la base de la caja queda pegada a y=0 (final)");
    check(cerca(s.estado().rotGrupoX, 0.0), "el giro arranca en 0 (un tick, una fase)");
    check(cerca(s.progresoCamara(), 1.0), "camara fija en pose 3D al entrar al giro");
    s.clic();
    check(s.fase() == FaseSecuencia::Giro, "el boton no interrumpe el giro");

    // --- mitad del giro: ease(0.5) = 0.5 sobre los 20° ---
    s.tick(0.45);
    check(cerca(s.estado().rotGrupoX, Secuencia::kAnguloGiro * 0.5, 1e-12),
          "a mitad del giro: 10° exactos");
    check(cerca(s.progresoCamara(), 1.0), "camara sigue en pose 3D a mitad del giro");
    check(cerca(s.progresoExtrusion(), 1.0), "el progreso de extrusion no se toca en el giro");

    // --- cierre del giro -> etapa 3 ---
    s.tick(0.45);
    check(s.etapa() == Etapa::Cubo && !s.bloqueada(), "etapa 3 al acabar el giro");
    check(s.fase() == FaseSecuencia::Ninguna, "fase reposo");
    check(cerca(s.estado().rotGrupoX, Secuencia::kAnguloGiro), "inclinacion final 20° exactos");

    // --- dt enorme: un tick cierra la fase actual, no las tres ---
    Secuencia br{conf};
    br.clic();
    br.tick(3.0);
    check(br.fase() == FaseSecuencia::Extrusion && br.etapa() == Etapa::Transicion,
          "dt largo no salta a etapa 3");
    check(cerca(br.estado().escalaCajaY, 0.001), "la extrusion empieza de cero");
    br.tick(3.0);
    check(br.fase() == FaseSecuencia::Giro && br.etapa() == Etapa::Transicion,
          "el segundo tick cierra la extrusion pero no el giro");
    check(cerca(br.estado().rotGrupoX, 0.0), "el giro tambien empieza de cero");
    br.tick(3.0);
    check(br.etapa() == Etapa::Cubo, "y el tercero cierra el giro");

    // --- clic en etapa 3: reinicio total ---
    s.clic();
    check(s.etapa() == Etapa::DosD && !s.bloqueada(), "clic en etapa 3 reinicia");
    check(cerca(s.progresoExtrusion(), 0.0), "el reset deja el progreso de extrusion en 0");
    check(s.estado().planoVisible && !s.estado().cajaVisible, "plano de frente otra vez");
    check(cerca(s.estado().rotPlanoX, 0.0), "plano sin rotacion tras el reset");
    check(cerca(s.estado().rotGrupoX, 0.0), "el reset limpia los 20° del giro");
    check(cerca(s.progresoCamara(), 0.0), "camara vuelve a la pose frontal");
    const Pose reset = s.camara();
    check(cerca(reset.ojo.y, -offYMundo(conf, distanciaFrontal(conf)), 1e-12),
          "pose frontal exacta tras reiniciar");

    if (failures != 0) {
        std::printf("test_secuencia: %d fallo(s) (tras %d asserts)\n", failures,
                    static_cast<int>(assertSites.size()));
        return 1;
    }
    std::printf("test_secuencia: OK (%d asserts)\n", static_cast<int>(assertSites.size()));
    return 0;
}
