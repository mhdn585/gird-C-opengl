#pragma once

#include "scene/CamPose.h"

namespace scene {

/// Etapas de la demo: DosD = etapa 1, Transicion = etapa 2 (tumbado +
/// extrusion + giro automaticos), Cubo = etapa 3 (rotacion con el raton).
enum class Etapa { DosD, Transicion, Cubo };

enum class FaseSecuencia { Ninguna, Tumbado, Extrusion, Giro };

/// Curva de la demo: p < 0.5 ? 2p^2 : 1 - (-2p + 2)^2 / 2.
[[nodiscard]] double easeInOutQuad(double p);

/// Transformadas visibles derivadas del estado de la secuencia.
/// Escala/plano/box mapean 1:1 los objetos LineSegments del HTML.
struct EstadoEscena {
    double rotGrupoX = 0.0;   // giro del grupo: tumbado (-pi/2 * e), luego fase Giro (+60° * e)
    double rotGrupoY = 0.0;   // lo inyecta la app desde Rotacion en etapa 3
    double rotPlanoX = 0.0;   // el plano se tumba sobre si mismo tras el handoff
    double escalaCajaY = 0.001;  // caja BoxGeometry(2,1,2): alto base 1
    double posCajaY = 0.0;    // extrusion hacia arriba: +altura/2 (base fija en y=0)
    bool planoVisible = true;
    bool cajaVisible = false;
};

/// State machine de la secuencia automatica (iniciarSecuencia +
/// actualizarSecuencia del HTML), pura y sin reloj: la app pasa dt.
class Secuencia {
public:
    static constexpr double kDurTumbado = 0.9;    // s
    static constexpr double kDurExtrusion = 1.2;  // s
    static constexpr double kDurGiro = 0.9;       // s
    /// Inclinacion final de correccion sobre el eje X: 60° exactos (pi/3).
    /// Desviacion intencional pedida explicitamente: no existe en el HTML.
    static constexpr double kAnguloGiro = kPi / 3.0;

    explicit Secuencia(const ConfDemo& conf) : conf_(conf) {}

    /// config de ventana/resize.
    void setConf(const ConfDemo& conf) noexcept { conf_ = conf; }
    [[nodiscard]] const ConfDemo& conf() const noexcept { return conf_; }

    /// Click del boton (la app lo ignora si bloqueada(); igual que el HTML).
    /// Etapa 1 -> inicia secuencia; etapa 3 -> reinicia a etapa 1.
    void clic();

    /// Avanza la secuencia (no-op fuera de Transicion). Un tick solo puede
    /// completar UNA fase, como el bucle de la demo.
    void tick(double dt);

    [[nodiscard]] Etapa etapa() const noexcept { return etapa_; }
    [[nodiscard]] FaseSecuencia fase() const noexcept { return fase_; }
    /// Progreso [0,1] eased de la fase de extrusion: 0 hasta el handoff, la
    /// curva durante la extrusion, 1 al terminar (etapa 3). La opcion 2
    /// (cuadricula) lo usa para levantar sus columnas; el cubo de la opcion 1
    /// ya lo consume internamente como escalaCajaY/posCajaY.
    [[nodiscard]] double progresoExtrusion() const noexcept { return eExtrusion_; }
    /// Mientras dura la transicion el boton queda bloqueado y la rotacion por
    /// arrastre no se aplica (enTransicion || secuenciaActiva del HTML).
    [[nodiscard]] bool bloqueada() const noexcept { return etapa_ == Etapa::Transicion; }

    [[nodiscard]] const EstadoEscena& estado() const noexcept { return est_; }

    /// Progreso [0,1] de la camara (0 = pose frontal, 1 = pose 3D).
    [[nodiscard]] double progresoCamara() const noexcept;
    [[nodiscard]] Pose camara() const;

private:
    void configurarEtapa1() noexcept;

    ConfDemo conf_{};
    Etapa etapa_ = Etapa::DosD;
    FaseSecuencia fase_ = FaseSecuencia::Ninguna;
    double tTumbado_ = 0.0;
    double tExtrusion_ = 0.0;
    double tGiro_ = 0.0;
    double eExtrusion_ = 0.0;
    EstadoEscena est_{};
};

} // namespace scene
