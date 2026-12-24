#pragma once

#include "scene/Mat4.h"  // kPi

namespace scene {

/// Rotacion de la escena 3D por arrastre, port literal de
/// `ramview-3D-test/src/scene/Rotacion.{h,cpp}`: sensibilidad 0.008 rad/px,
/// limite de X a +/-pi/2 (no dar la vuelta completa) y suavizado exponencial
/// con factor min(1, dt * 12). La escena NO rota sola: solo sigue al objetivo
/// acumulado por el arrastre.
///
/// En ramview la pose neutra puede sembrarse con sembrar(): al terminar la
/// secuencia de entrada, la app inyecta el angulo final del grupo
/// (Secuencia3D::kAnguloReposo = -pi/6, el neto de tumbado + giro de 60) para
/// heredar el control sin saltos; el limite +/-pi/2 se mide RELATIVO a esa
/// base, y reset() la devuelve a 0.
class Rotacion {
public:
    static constexpr double kSensibilidad = 0.008;
    static constexpr double kFactorPorSegundo = 12.0;
    static constexpr double kLimiteX = kPi / 2.0;
    static constexpr double kEpsConvergencia = 1e-5;

    /// Movimiento del raton en pixeles (dx, dy) mientras se arrastra.
    void arrastrar(double dxPx, double dyPx);

    /// Fija la pose neutra X sin animar (handoff del giro -> arrastre sin
    /// saltos): base, objetivo y actual quedan en baseX.
    void sembrar(double baseX) noexcept;

    /// Paso del bucle de animacion: acerca la rotacion actual al objetivo.
    void tick(double dt);

    void reset() noexcept;

    /// Rotacion ACTUAL (la que se aplica al grupo al pintar).
    [[nodiscard]] double x() const noexcept { return actualX_; }
    [[nodiscard]] double y() const noexcept { return actualY_; }

    /// Solo para tests/inspeccion: objetivo acumulado.
    [[nodiscard]] double objetivoX() const noexcept { return objetivoX_; }
    [[nodiscard]] double objetivoY() const noexcept { return objetivoY_; }

    /// true cuando actual y objetivo son visualmente el mismo angulo: la app
    /// puede dejar de repintar (el lerp del RAF nunca se detiene en la demo).
    [[nodiscard]] bool converge() const noexcept;

private:
    double baseX_ = 0.0;      // pose neutra: 0, o el angulo sembrado por el giro
    double objetivoX_ = 0.0;
    double objetivoY_ = 0.0;
    double actualX_ = 0.0;
    double actualY_ = 0.0;
};

} // namespace scene
