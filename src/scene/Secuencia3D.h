#pragma once

#include "scene/Mat4.h"  // kPi

namespace scene {

/// Etapas del modo 3D integrado (analogas a la demo, con vuelta explicita):
/// DosD = mapa ortografico normal; Transicion = secuencia en curso (ida o
/// vuelta, entrada bloqueada); TresD = relieve en pose final, orbitable.
enum class Etapa3D { DosD, Transicion, TresD };

/// Fases: ida = Tumbado -> Extrusion -> Giro; vuelta = Regiro -> Pliegue ->
/// Levantado (espejo exacto, capturando la pose del arrastre al empezar).
enum class Fase3D {
    Ninguna,
    Tumbado,   ///< Rx: 0 -> -pi/2; camara frontal -> 3D; extrusion 0.
    Extrusion, ///< progreso 0 -> 1; grupo fijo en -pi/2.
    Giro,      ///< Rx: -pi/2 -> -pi/6 (la correccion de 60° de la demo).
    Regiro,    ///< Vuelta: Rx: pose actual -> -pi/2 (y Ry -> 0).
    Pliegue,   ///< Vuelta: progreso 1 -> 0.
    Levantado, ///< Vuelta: Rx: -pi/2 -> 0; camara 3D -> frontal.
};

/// Curva de la demo, port literal: p < 0.5 ? 2p^2 : 1 - (-2p + 2)^2 / 2.
[[nodiscard]] double easeInOutQuad(double p);

/// State machine de la secuencia 2D<->3D, pura y sin reloj (la app pasa dt),
/// como la Secuencia de la demo. Duraciones identicas en ida y vuelta:
/// tumbado 0,9 s -> extrusion 1,2 s -> giro 0,9 s (3,0 s ida; 3,0 s vuelta).
///
/// Angulo del grupo en el espacio pre-tumbado (Ram3D): 0 = hoja de cara al
/// usuario (continuidad visual con el 2D), -pi/2 = hoja tumbada como suelo,
/// y +60° de giro de correccion sobre el eje X respecto al suelo -> reposo
/// final en kAnguloReposo = -pi/6 (columnas 60° sobre la normal del suelo,
/// el look del cubo de la demo). La escena es RIGIDA: suelo, prismas y
/// lineas comparten este angulo (desviacion documentada de la demo, donde
/// el plano se ocultaba y la caja pivotaba aparte).
class Secuencia3D {
public:
    static constexpr double kDurTumbado = 0.9;
    static constexpr double kDurExtrusion = 1.2;
    static constexpr double kDurGiro = 0.9;
    static constexpr double kDurPliegue = 1.2;
    static constexpr double kDurLevantado = 0.9;
    static constexpr double kAnguloTumbado = -kPi / 2.0;
    static constexpr double kAnguloCorreccion = kPi / 3.0;  // 60° de la demo
    /// Pose final del grupo tras la ida: -pi/2 + pi/3 = -pi/6.
    static constexpr double kAnguloReposo = kAnguloTumbado + kAnguloCorreccion;

    /// Espacio: DosD inicia la ida. TresD inicia la vuelta DESDE la pose de
    /// arrastre actual (la secuencia la hereda y la devuelve a -pi/2 antes de
    /// plegar: sin saltos). Durante Transicion se ignora (como bloqueada()).
    void espacio() { espacio(0.0, 0.0); }
    void espacio(double arrastreX, double arrastreY);

    /// Avanza la secuencia; no-op fuera de Transicion.
    void tick(double dt);

    [[nodiscard]] Etapa3D etapa() const noexcept { return etapa_; }
    [[nodiscard]] Fase3D fase() const noexcept { return fase_; }
    [[nodiscard]] bool activa() const noexcept { return etapa_ == Etapa3D::Transicion; }

    /// Angulos del grupo rigido. En TresD devuelven el reposo: es la app
    /// quien pasa entonces el arrastre (Rotacion sembrada en kAnguloReposo).
    [[nodiscard]] double anguloGrupoX() const noexcept;
    [[nodiscard]] double anguloGrupoY() const noexcept;

    /// Progreso [0,1] (ya con easing) de la extrusion: 0 durante tumbado, la
    /// curva durante extrusion, 1 desde el giro hasta que el pliegue lo
    /// devuelva a 0.
    [[nodiscard]] double progresoExtrusion() const noexcept { return eExtrusion_; }

    /// Progreso [0,1] de la camara (0 = pose frontal, 1 = pose 3D). Solo se
    /// mueve durante tumbado/levantado, como el progresoCamara de la demo.
    [[nodiscard]] double progresoCamara() const noexcept { return eCamara_; }

private:
    Etapa3D etapa_ = Etapa3D::DosD;
    Fase3D fase_ = Fase3D::Ninguna;
    double tFase_ = 0.0;
    double eExtrusion_ = 0.0;
    double eCamara_ = 0.0;
    double anguloX_ = 0.0;
    double anguloY_ = 0.0;
    // Captura de la pose de arrastre al iniciar la vuelta.
    double rx0_ = kAnguloReposo;
    double ry0_ = 0.0;
};

} // namespace scene
