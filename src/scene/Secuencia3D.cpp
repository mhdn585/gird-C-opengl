#include "scene/Secuencia3D.h"

#include <algorithm>

namespace scene {

double easeInOutQuad(double p) {
    const double x = std::clamp(p, 0.0, 1.0);
    return x < 0.5 ? 2.0 * x * x : 1.0 - (-2.0 * x + 2.0) * (-2.0 * x + 2.0) / 2.0;
}

namespace {

double duracionFase(Fase3D fase) noexcept {
    switch (fase) {
        case Fase3D::Tumbado: return Secuencia3D::kDurTumbado;
        case Fase3D::Extrusion: return Secuencia3D::kDurExtrusion;
        case Fase3D::Giro: return Secuencia3D::kDurGiro;
        case Fase3D::Regiro: return Secuencia3D::kDurGiro;
        case Fase3D::Pliegue: return Secuencia3D::kDurPliegue;
        case Fase3D::Levantado: return Secuencia3D::kDurLevantado;
        case Fase3D::Ninguna: return 1.0;
    }
    return 1.0;
}

} // namespace

void Secuencia3D::espacio(double arrastreX, double arrastreY) {
    if (etapa_ == Etapa3D::Transicion) {
        return;  // entrada bloqueada durante la secuencia (como la demo)
    }
    if (etapa_ == Etapa3D::DosD) {
        etapa_ = Etapa3D::Transicion;
        fase_ = Fase3D::Tumbado;
        tFase_ = 0.0;
        eExtrusion_ = 0.0;
        eCamara_ = 0.0;
        anguloX_ = 0.0;
        anguloY_ = 0.0;
        return;
    }
    // TresD: vuelta espejo. Se captura la pose del arrastre para que el
    // Regiro la herede sin saltos y la devuelva al suelo antes de plegar.
    rx0_ = arrastreX;
    ry0_ = arrastreY;
    etapa_ = Etapa3D::Transicion;
    fase_ = Fase3D::Regiro;
    tFase_ = 0.0;
    eExtrusion_ = 1.0;
    eCamara_ = 1.0;
    anguloX_ = rx0_;
    anguloY_ = ry0_;
}

void Secuencia3D::tick(double dt) {
    if (etapa_ != Etapa3D::Transicion) {
        return;
    }
    tFase_ += dt > 0.0 ? dt : 0.0;
    const double p = std::min(tFase_ / duracionFase(fase_), 1.0);
    const double e = easeInOutQuad(p);

    switch (fase_) {
        case Fase3D::Tumbado:
            anguloX_ = kAnguloTumbado * e;
            eCamara_ = e;
            if (p >= 1.0) {
                anguloX_ = kAnguloTumbado;  // -pi/2 exacto, sin residuo
                eCamara_ = 1.0;
                fase_ = Fase3D::Extrusion;
                tFase_ = 0.0;
            }
            return;
        case Fase3D::Extrusion:
            eExtrusion_ = e;
            if (p >= 1.0) {
                eExtrusion_ = 1.0;
                fase_ = Fase3D::Giro;
                tFase_ = 0.0;
            }
            return;
        case Fase3D::Giro:
            anguloX_ = kAnguloTumbado + kAnguloCorreccion * e;
            if (p >= 1.0) {
                anguloX_ = kAnguloReposo;  // -pi/6 exactos, sin residuo
                etapa_ = Etapa3D::TresD;
                fase_ = Fase3D::Ninguna;
            }
            return;
        case Fase3D::Regiro:
            anguloX_ = rx0_ + (kAnguloTumbado - rx0_) * e;
            anguloY_ = ry0_ * (1.0 - e);
            if (p >= 1.0) {
                anguloX_ = kAnguloTumbado;
                anguloY_ = 0.0;
                fase_ = Fase3D::Pliegue;
                tFase_ = 0.0;
            }
            return;
        case Fase3D::Pliegue:
            eExtrusion_ = 1.0 - e;
            if (p >= 1.0) {
                eExtrusion_ = 0.0;
                fase_ = Fase3D::Levantado;
                tFase_ = 0.0;
            }
            return;
        case Fase3D::Levantado:
            anguloX_ = kAnguloTumbado * (1.0 - e);
            eCamara_ = 1.0 - e;
            if (p >= 1.0) {
                anguloX_ = 0.0;
                eCamara_ = 0.0;
                etapa_ = Etapa3D::DosD;
                fase_ = Fase3D::Ninguna;
            }
            return;
        case Fase3D::Ninguna:
            return;
    }
}

double Secuencia3D::anguloGrupoX() const noexcept {
    if (etapa_ == Etapa3D::DosD) {
        return 0.0;
    }
    return anguloX_;
}

double Secuencia3D::anguloGrupoY() const noexcept {
    return etapa_ == Etapa3D::DosD ? 0.0 : anguloY_;
}

} // namespace scene
