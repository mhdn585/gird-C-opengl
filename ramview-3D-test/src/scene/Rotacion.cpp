#include "scene/Rotacion.h"

#include <algorithm>
#include <cmath>

namespace scene {

void Rotacion::arrastrar(double dxPx, double dyPx) {
    objetivoY_ += dxPx * kSensibilidad;
    objetivoX_ += dyPx * kSensibilidad;
    objetivoX_ = std::clamp(objetivoX_, -kLimiteX, kLimiteX);
}

void Rotacion::tick(double dt) {
    const double f = std::min(1.0, dt * kFactorPorSegundo);
    actualX_ += (objetivoX_ - actualX_) * f;
    actualY_ += (objetivoY_ - actualY_) * f;
}

void Rotacion::reset() noexcept {
    objetivoX_ = 0.0;
    objetivoY_ = 0.0;
    actualX_ = 0.0;
    actualY_ = 0.0;
}

bool Rotacion::converge() const noexcept {
    return std::fabs(objetivoX_ - actualX_) < kEpsConvergencia &&
           std::fabs(objetivoY_ - actualY_) < kEpsConvergencia;
}

} // namespace scene
