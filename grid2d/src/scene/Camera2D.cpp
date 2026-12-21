#include "scene/Camera2D.h"

#include <algorithm>
#include <cmath>

namespace scene {

namespace {
constexpr double kMinZoomFactor = 0.01;  // hasta 100x de acercamiento sobre el fit
constexpr double kMaxZoomFactor = 100.0; // hasta 100x de alejamiento sobre el fit

/// Suelo ABSOLUTO de acercamiento, en pixels por celda. La cota relativa
/// (fit/100) esta anclada al tamano de la cuadricula: con grids enormes
/// (millones de celdas por pixel en el fit) deja la celda por debajo de 1 px
/// y la rueda se bloqueaba sin haber visto nunca una celda entera. Con este
/// suelo el minimo es el mas generoso de los dos (nunca se puede acercar MENOS
/// que antes; las grids pequenas conservan exactamente su rango actual).
/// 64 px por celda es holgado: el LOD y el relleno ya no subdividen la celda
/// (es la unidad definida por el usuario), asi que mas alla no hay nada que
/// ver. El presupuesto de lineas de grids extremadamente alargadas lo acota
/// scene::stepFor, no la camara.
constexpr double kCellDeepPx = 64.0;

constexpr float kNearZ = -1.0f;
constexpr float kFarZ = 1.0f;

/// Matriz ortográfica centrada en (cx, cy) con semienvergaduras dadas. El cálculo
/// es en double y sólo la conversión final es en float: con coordenadas de mundo
/// enormes, restar en float destruiría la traslación.
std::array<float, 16> orthoAt(double cx, double cy, double halfW, double halfH) {
    const double depth = static_cast<double>(kNearZ) - kFarZ;
    std::array<float, 16> matrix{}; // columna-major, como espera OpenGL
    matrix[0] = static_cast<float>(1.0 / halfW);
    matrix[5] = static_cast<float>(1.0 / halfH);
    matrix[10] = static_cast<float>(2.0 / depth);
    matrix[12] = static_cast<float>(-cx / halfW);
    matrix[13] = static_cast<float>(-cy / halfH);
    matrix[14] = static_cast<float>(-(static_cast<double>(kFarZ) + kNearZ) / depth);
    matrix[15] = 1.0f;
    return matrix;
}
} // namespace

void Camera2D::fit(double worldWidth, double worldHeight, int viewportW, int viewportH,
                   double margin) {
    if (worldWidth <= 0.0 || worldHeight <= 0.0 || viewportW <= 0 || viewportH <= 0) {
        return;
    }

    const double fittedWidth = worldWidth * (1.0 + margin);
    const double fittedHeight = worldHeight * (1.0 + margin);

    baseUnitsPerPixel_ = std::max(fittedWidth / static_cast<double>(viewportW),
                                  fittedHeight / static_cast<double>(viewportH));
    // Acercarse: hasta 100x el fit O hasta 64 px por celda, lo que se alcance
    // ANTES (el minimo de cotas = el maximo zoom-in). Alejarse: 100x el fit.
    minUnitsPerPixel_ = std::min(baseUnitsPerPixel_ * kMinZoomFactor, 1.0 / kCellDeepPx);
    maxUnitsPerPixel_ = baseUnitsPerPixel_ * kMaxZoomFactor;
    unitsPerPixel_ = baseUnitsPerPixel_;

    center_ = {worldWidth * 0.5, worldHeight * 0.5};
}

void Camera2D::panByPixels(double dx, double dy) noexcept {
    center_.x -= dx * unitsPerPixel_;
    center_.y += dy * unitsPerPixel_; // Y de pantalla va hacia abajo; el mundo, hacia arriba
}

void Camera2D::zoomByScroll(double scrollOffset, double mouseXPixels, double mouseYPixels,
                            int viewportW, int viewportH) {
    if (scrollOffset == 0.0 || viewportW <= 0 || viewportH <= 0) {
        return;
    }

    // Mundo bajo el cursor ANTES del zoom.
    const Vec2 anchor = screenToWorld(mouseXPixels, mouseYPixels, viewportW, viewportH);

    const double target = unitsPerPixel_ / std::pow(kZoomBase, scrollOffset);
    unitsPerPixel_ = std::clamp(target, minUnitsPerPixel_, maxUnitsPerPixel_);

    // Corregimos el centro para que el cursor siga sobre el mismo punto del mundo.
    const Vec2 anchorAfter = screenToWorld(mouseXPixels, mouseYPixels, viewportW, viewportH);
    center_.x += anchor.x - anchorAfter.x;
    center_.y += anchor.y - anchorAfter.y;
}

Camera2D::Vec2 Camera2D::screenToWorld(double px, double py, int viewportW,
                                       int viewportH) const {
    const double cx = static_cast<double>(viewportW) * 0.5;
    const double cy = static_cast<double>(viewportH) * 0.5;
    return {center_.x + (px - cx) * unitsPerPixel_,
            center_.y - (py - cy) * unitsPerPixel_};
}

std::array<float, 16> Camera2D::projectionMatrix(int viewportW, int viewportH) const {
    const int vw = std::max(viewportW, 1);
    const int vh = std::max(viewportH, 1);
    const double halfW = static_cast<double>(vw) * 0.5 * unitsPerPixel_;
    const double halfH = static_cast<double>(vh) * 0.5 * unitsPerPixel_;
    // Vertices en coordenadas ABSOLUTAS de mundo: la caja se centra en la camara.
    return orthoAt(center_.x, center_.y, halfW, halfH);
}

std::array<float, 16> Camera2D::projectionMatrix(int viewportW, int viewportH,
                                                 Vec2 origin) const {
    const int vw = std::max(viewportW, 1);
    const int vh = std::max(viewportH, 1);
    const double halfW = static_cast<double>(vw) * 0.5 * unitsPerPixel_;
    const double halfH = static_cast<double>(vh) * 0.5 * unitsPerPixel_;

    // Los vertices llegan medidos desde `origin` (v = mundo - origin), asi que el
    // punto del mundo `origin` debe proyectarse donde le corresponda: la caja se
    // centra en (center - origin) en espacio de vertices. Todo en double: restar
    // 1e12 - 1e12 en float no daria ni un pixel de exactitud.
    return orthoAt(center_.x - origin.x, center_.y - origin.y, halfW, halfH);
}

} // namespace scene
