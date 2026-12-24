#pragma once

#include <cstdint>
#include <vector>

#include "scene/RamLayout.h"

namespace scene {

// ---------------------------------------------------------------------------
// Relieve 3D del layout RAM (logica pura, sin OpenGL).
//
// Espacio CANONICO "pre-tumbado": la hoja de la cuadrícula vive en XY con el
// centro de la grid en el origen (coordenadas RELATIVAS a `origin`, igual que
// la geometria 2D) y la extrusion crece hacia +Z. Todo el "acomodo 3D" lo
// hace despues UNA sola matriz de grupo rigida (Cam3D::modeloEscena3D): la
// hoja se tumba (Rx -pi/2), se extruye y gira 60°, pero prismas y lineas
// comparten el mismo espacio, asi que el bufer de lineas LOD del modo 2D se
// reutiliza tal cual (XY, z = 0 implicita).
//
// Regla de integracion pedida por el usuario: la extrusion es POR PROCESO,
// nunca por pagina: las <=3 celdas-rectangulo de un span (spanRects) suben a
// la MISMA altura, determinada por el mismo v normalizado (pss/max) que
// alimenta heatColor y por los MiB del proceso.
// ---------------------------------------------------------------------------

/// Fraccion del lado menor de la grid que mide la torre del proceso mas
/// pesado (hMax), y fraccion de hMax que marca el suelo del rango (hMin):
/// la horquilla 2,0 -> 0,25 de la demo llevada a esta base.
inline constexpr double kFraccionHMax = 0.25;
inline constexpr double kFraccionHorquilla = 0.125;

/// Altura maxima (hMax) en unidades de celda para unas dimensiones dadas.
[[nodiscard]] double alturaMaxima(const GridDims& dims) noexcept;

/// Altura final por span (mismo indice que layout.spans()): h = hMin +
/// v·(hMax - hMin) con v = pss/maxPss, la MISMA normalizacion lineal del
/// color del mapa de calor. Vacio si no hay spans o maxPss == 0.
[[nodiscard]] std::vector<double> alturasProcesos(const RamLayout& layout);

/// Quads del suelo coloreado (z = 0): mismos vertices intercalados que el
/// relleno 2D pero con Z: (x, y, z, r, g, b), 6 floats por vertice, relativos
/// a `origin`. SIN el clamp de 1 px: es un truco de ortografia 2D que en
/// perspectiva 3D no aplica. Dos triangulos CCW (normal +Z) por rect de
/// spanRects, del mas liviano al mas pesado (en 3D manda el depth test, el
/// orden solo mantiene la simetria con el builder 2D).
[[nodiscard]] std::vector<float> buildRamSuelo3D(const RamLayout& layout,
                                                 const Origin& origin);

/// Prismas de extrusion: por span y por rect de spanRects, cara superior a
/// z = alturas[i]·progreso (2 tri, normal +Z, color del span) y cuatro
/// laterales (z de 0 a h, color x kSombraLateral para dar volumen). Sin cara
/// inferior: la cubre el suelo. 30 vertices por rectangulo.
///
/// progreso <= 0 o alturas vacias -> geometria vacia (durante el tumbado el
/// mapa sigue leyendose en el suelo). `alturas` es indexable por el mismo
/// indice que layout.spans().
[[nodiscard]] std::vector<float> buildRamPrismas3D(const RamLayout& layout,
                                                   const std::vector<double>& alturas,
                                                   const Origin& origin,
                                                   double progreso);

/// Sombra de las caras laterales de los prismas (fraccion del color del top).
inline constexpr double kSombraLateral = 0.6;

} // namespace scene
