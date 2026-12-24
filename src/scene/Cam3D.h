#pragma once

#include <cstdint>

#include "scene/Mat4.h"
#include "scene/RamLayout.h"  // GridDims, Origin

namespace scene {

// ---------------------------------------------------------------------------
// Camara y transformaciones de la escena 3D del monitor RAM (logica pura).
//
// Escala: 1 celda = 1 unidad (la del modo 2D); no se re-escala a "lado 2"
// como la demo: las formulas de encuadre se expresan en funcion de la
// extension real de la grid. Desviaciones intencionales respecto a
// ramview-3D-test (documentadas en README/AGENTS.md al integrar):
//  - distancia de fit en vez de cuadrado de 220 px fijos (la cuadrícula RAM
//    es la que manda, como Camera2D::fit);
//  - sin offsetYPx (los 40 px del layout CSS de la demo no tienen sentido
//    aqui);
//  - el pivote de rotacion es el centro del relieve (0, 0, hMax/2) y toda la
//    escena (suelo + prismas + lineas) es RIGIDA: comparten un unico modelo.
// El factor de altura de camara (0,632 = 5/7,91) reproduce el angulo de
// camara de ~27° de la demo con cualquier encuadre.
// ---------------------------------------------------------------------------

struct ConfEscena3D {
    double cols = 1;
    double rows = 1;
    double hMax = 0.0;       ///< Altura de la torre mas alta (Ram3D::alturaMaxima).
    double fovRad = kPi / 4.0;
    double anchoPx = 1280.0;
    double altoPx = 720.0;
};

/// Margen del fit 3D (mismo espiritu que el margen 0.10 de Camera2D::fit,
/// ampliado a 0.15 para que los prismas del giro quepan al inclinar).
inline constexpr double kMargenFit3D = 1.15;

/// Distancia frontal que hace caber la hoja completa (cols x rows) en el
/// viewport, con margen: max(ejeX/tan(fovX/2), ejeY/tan(fovY/2)) * margen.
[[nodiscard]] double distanciaFit(const ConfEscena3D& conf);

/// Pivote del relieve en el espacio pre-tumbado (Ram3D): centro del volumen.
[[nodiscard]] Vec3 pivoteEscena3D(const ConfEscena3D& conf);

struct Pose3D {
    Vec3 ojo{};
    Vec3 objetivo{};
};

/// Camara interpolada entre la pose frontal (e = 0, la hoja de cara) y la
/// pose 3D (e = 1): ojo = (0, 0,632·d·e, d) y objetivo = (0, 0, e·hMax/2),
/// con d = distanciaFit/dolly. dolly = 1 es el fit; < 1 acerca (rueda).
[[nodiscard]] Pose3D poseConProgreso(const ConfEscena3D& conf, double e, double dolly);

/// Proyeccion perspectiva con near/far anclados a la distancia efectiva
/// (ratio fijo 400x: precision de profundidad constante bajo el dolly).
[[nodiscard]] Mat4 proyeccion3D(const ConfEscena3D& conf, double dolly);

/// Modelo rigido del grupo: T(P) * Rx(a) * Ry(b) * T(-P) (Euler XYZ de
/// Three.js con rz = 0, igual que la demo: el grupo rota sobre el eje X, el
/// arrastre anade Y alrededor del pivote).
[[nodiscard]] Mat4 modeloEscena3D(const Vec3& pivote, double anguloX, double anguloY);

/// Inverso EXACTO del modelo rigido (sin invertir la matriz):
/// T(P) * Ry(-b) * Rx(-a) * T(-P). Lo consume el raycast del hover.
[[nodiscard]] Mat4 modeloEscena3DInverso(const Vec3& pivote, double anguloX, double anguloY);

/// Hover en 3D: rayo desde el cursor (px GLFW, origen arriba-izquierda) al
/// plano de la hoja, devuelto a indice de celda (orden columna-mayor) con las
/// MISMAS funciones del modo 2D (cellIndexAtWorld). -1 si el rayo no alcanza
/// la hoja (fuera de la grid, mira al cielo, o golpea por detras de la
/// camara). Es el inverso exacto del pipeline de dibujo P*V*M: un punto de
/// la hoja proyectado a pantalla tiene que regresar a su celda.
///
/// Nota honesta: los prismas tapan el suelo a la vista, pero el raycast
/// golpea el SUELO (el proceso "bajo el cursor" del mapa), no la torre.
[[nodiscard]] std::int64_t celdaBajoCursor3D(const Pose3D& pose, double fovRad,
                                             const Mat4& modelo, const Mat4& modeloInv,
                                             double cursorX, double cursorYArriba,
                                             int viewportW, int viewportH,
                                             const GridDims& dims, const Origin& origin);

} // namespace scene
