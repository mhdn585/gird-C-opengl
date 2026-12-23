#pragma once

#include "scene/Mat4.h"

namespace scene {

/// Configuracion de la demo, traduccion de las constantes del HTML:
/// LADO = 2, TAM_CUADRADO = 220 px, fov 45 deg, cy = H/2 - 40 (offsetYPx),
/// cercano/lejano 0.1/1000. La altura 3D de camara es 5, NO el 6 del HTML:
/// desviacion intencional acordada — junto con el objetivo al centro del
/// cubo (ver poseConProgreso) — para ver el cubo desde arriba y centrado.
/// anchoPx/altoPx son pixeles del FRAMEBUFFER (equivale a innerWidth/Height
/// en pantallas 1x; ver nota HiDPI en el README).
struct ConfDemo {
    double lado = 2.0;
    double tamCuadradoPx = 220.0;
    double fovRad = kPi / 4.0;  // 45 deg
    double offsetYPx = 40.0;
    double alturaCam3D = 5.0;
    double cercano = 0.1;
    double lejano = 1000.0;
    double anchoPx = 1280.0;
    double altoPx = 720.0;
};

/// Distancia para que el lado del cuadrado (lado unidades) mida
/// tamCuadradoPx pixels:  d = LADO * H / (TAM * 2 * tan(fov/2)).
[[nodiscard]] double distanciaFrontal(const ConfDemo& conf);

/// Pixels por unidad mundial a la distancia frontal.
[[nodiscard]] double pxPorUnidad(const ConfDemo& conf, double d);

/// OffY en unidades: los offsetYPx (40) convertidos a mundo a la dist d.
[[nodiscard]] double offYMundo(const ConfDemo& conf, double d);

struct Pose {
    Vec3 ojo{};
    Vec3 objetivo{};
};

/// Camara interpolada entre la pose frontal (e = 0) y la pose 3D (e = 1):
/// ojo = (0, alturaCam3D*e - offY, d) y
/// objetivo = (0, -offY + e*(lado/2 + offY), 0): a e=1 mira al centro
/// geometrico del cubo extruido (0, lado/2, 0), que lo centra exactamente
/// en pantalla (desviacion intencional del lookAt del HTML, que fijaba el
/// objetivo en el suelo). Con e = 0 es la pose frontal de siempre.
[[nodiscard]] Pose poseConProgreso(const ConfDemo& conf, double e);

/// Matriz de proyeccion perspectiva (aspect = ancho/alto del framebuffer).
[[nodiscard]] Mat4 proyeccion(const ConfDemo& conf);

} // namespace scene
