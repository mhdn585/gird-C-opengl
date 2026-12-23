#include "scene/CamPose.h"

#include <cmath>

namespace scene {

double distanciaFrontal(const ConfDemo& conf) {
    return conf.lado * conf.altoPx /
           (conf.tamCuadradoPx * 2.0 * std::tan(conf.fovRad * 0.5));
}

double pxPorUnidad(const ConfDemo& conf, double d) {
    return conf.altoPx / (2.0 * std::tan(conf.fovRad * 0.5) * d);
}

double offYMundo(const ConfDemo& conf, double d) {
    return conf.offsetYPx / pxPorUnidad(conf, d);
}

Pose poseConProgreso(const ConfDemo& conf, double e) {
    const double d = distanciaFrontal(conf);
    const double offY = offYMundo(conf, d);
    // El objetivo sube del punto del suelo (-offY) al centro geometrico del
    // cubo (lado/2): el encuadre final centra el cubo exacto en pantalla.
    const double objetivoY = -offY + e * (conf.lado / 2.0 + offY);
    return {Vec3{0.0, conf.alturaCam3D * e - offY, d}, Vec3{0.0, objetivoY, 0.0}};
}

Mat4 proyeccion(const ConfDemo& conf) {
    const double aspect =
        conf.altoPx > 0.0 ? conf.anchoPx / conf.altoPx : 1.0;
    return perspectiva(conf.fovRad, aspect, conf.cercano, conf.lejano);
}

} // namespace scene
