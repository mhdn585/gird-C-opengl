#include "scene/Secuencia.h"

#include <algorithm>

namespace scene {

double easeInOutQuad(double p) {
    const double x = std::clamp(p, 0.0, 1.0);
    return x < 0.5 ? 2.0 * x * x : 1.0 - (-2.0 * x + 2.0) * (-2.0 * x + 2.0) / 2.0;
}

void Secuencia::configurarEtapa1() noexcept {
    etapa_ = Etapa::DosD;
    fase_ = FaseSecuencia::Ninguna;
    tTumbado_ = 0.0;
    tExtrusion_ = 0.0;
    tGiro_ = 0.0;
    eExtrusion_ = 0.0;
    est_ = EstadoEscena{};  // defaults: plano de frente visible, caja oculta
}

void Secuencia::clic() {
    if (bloqueada()) {
        return;  // el boton DOM estaba bloqueado durante la transicion
    }
    if (etapa_ == Etapa::DosD) {
        configurarEtapa1();  // iniciarSecuencia vuelve a dejar todo en pose 1
        etapa_ = Etapa::Transicion;
        fase_ = FaseSecuencia::Tumbado;
    } else if (etapa_ == Etapa::Cubo) {
        configurarEtapa1();  // el reset de Rotacion lo hace la app (etapa 3)
    }
}

void Secuencia::tick(double dt) {
    if (etapa_ != Etapa::Transicion) {
        return;
    }

    if (fase_ == FaseSecuencia::Tumbado) {
        tTumbado_ += dt;
        const double p = std::min(tTumbado_ / kDurTumbado, 1.0);
        const double e = easeInOutQuad(p);
        est_.rotGrupoX = -kPi / 2.0 * e;  // el cuadrado se tumba
        if (p >= 1.0) {
            // Handoff (mismo frame, como la demo): el grupo se resetea y la
            // rotacion pasa al plano; la caja aparece achatada a escala 0.001.
            est_.rotGrupoX = 0.0;
            est_.rotPlanoX = -kPi / 2.0;
            est_.planoVisible = true;
            est_.cajaVisible = true;
            est_.escalaCajaY = 0.001;
            est_.posCajaY = 0.0;
            fase_ = FaseSecuencia::Extrusion;
            tExtrusion_ = 0.0;
        }
        return;
    }

    if (fase_ == FaseSecuencia::Extrusion) {
        tExtrusion_ += dt;
        const double p = std::min(tExtrusion_ / kDurExtrusion, 1.0);
        const double e = easeInOutQuad(p);
        eExtrusion_ = e;
        const double altura = conf_.lado * e;  // de 0 a 2: cuboide -> cubo
        est_.escalaCajaY = altura > 0.001 ? altura : 0.001;
        est_.posCajaY = altura / 2.0;          // crece hacia arriba, base fija en y=0
        if (p >= 1.0) {
            est_.planoVisible = false;
            // Handoff a la fase de giro (desviacion intencional, no existe en
            // el HTML): la etapa 3 no llega hasta completar los 20°. Un tick
            // sigue cerrando UNA sola fase.
            fase_ = FaseSecuencia::Giro;
            tGiro_ = 0.0;
        }
        return;
    }

    if (fase_ == FaseSecuencia::Giro) {
        tGiro_ += dt;
        const double p = std::min(tGiro_ / kDurGiro, 1.0);
        // Mismo rotGrupoX que consume pintar(): pivote en el propio centro de
        // la caja (op. 1, modelo T·G·S) o del volumen (op. 2, T(piv)·G·T(-piv)).
        est_.rotGrupoX = kAnguloGiro * easeInOutQuad(p);
        if (p >= 1.0) {
            est_.rotGrupoX = kAnguloGiro;  // 20° exactos, sin residuo de easing
            etapa_ = Etapa::Cubo;
            fase_ = FaseSecuencia::Ninguna;
        }
    }
}

double Secuencia::progresoCamara() const noexcept {
    if (etapa_ == Etapa::Cubo) {
        return 1.0;
    }
    if (fase_ == FaseSecuencia::Tumbado) {
        return easeInOutQuad(tTumbado_ / kDurTumbado);
    }
    if (fase_ == FaseSecuencia::Extrusion || fase_ == FaseSecuencia::Giro) {
        return 1.0;  // camara en pose 3D hasta el final de la secuencia
    }
    return 0.0;  // etapa 1: pose frontal
}

Pose Secuencia::camara() const {
    return poseConProgreso(conf_, progresoCamara());
}

} // namespace scene
