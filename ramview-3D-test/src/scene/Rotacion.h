#pragma once

#include "scene/Mat4.h"  // kPi

namespace scene {

/// Rotacion del cubo por arrastre (etapa 3), traduccion de los handlers de
/// puntero del HTML: sensibilidad 0.008 rad/px, limite de X a +/-pi/2 (no dar
/// la vuelta completa) y suavizado exponencial con factor min(1, dt * 12).
/// El cubo NO rota solo: solo sigue al objetivo acumulado por el arrastre.
/// La pose neutra puede sembrarse con sembrar() (la app inyecta los 60° del
/// giro automatico de correccion al heredar el control); el limite +/-pi/2 se
/// mide RELATIVA a esa base, y reset() la devuelve a 0.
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
    /// puede dejar de repintar (el lerp del RAF nunca se detiene en el HTML).
    [[nodiscard]] bool converge() const noexcept;

private:
    double baseX_ = 0.0;      // pose neutra: 0, o 60° si el giro la sembro
    double objetivoX_ = 0.0;
    double objetivoY_ = 0.0;
    double actualX_ = 0.0;
    double actualY_ = 0.0;
};

} // namespace scene
