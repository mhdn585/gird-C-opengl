#pragma once

#include <array>

namespace scene {

/// Cámara 2D ortográfica con pan (arrastrar) y zoom (scroll).
///
/// El estado minimalista es: un centro en coordenadas de mundo y un factor
/// `unitsPerPixel` (cuántas unidades del mundo ocupa un píxel de pantalla).
/// Zoom in => menos unidades por píxel.
///
/// Todo el estado es `double` (64 bits, ~16 dígitos): con cuadrículas de hasta
/// 2e12 celdas un `float` no distinguiría el centro actual del siguiente
/// (la separación representable en float a 2e12 es de ~131072 unidades), y el
/// pan se volvería a ciegas. La matriz resultante sí se entrega en `float`, que
/// es lo que consume GLSL.
///
/// Clase pura, sin dependencias de OpenGL: testeable de forma unitaria.
class Camera2D {
public:
    struct Vec2 {
        double x = 0.0;
        double y = 0.0;
    };

    /// Factor exponencial de zoom por cada paso de scroll de la rueda.
    static constexpr double kZoomBase = 1.15;

    Camera2D() = default;

    /// Ajusta la vista para que quepa `worldWidth` x `worldHeight` en el
    /// viewport dado, con un margen extra (fracción de la cuadrícula), y fija
    /// los límites de zoom: alejamiento hasta 100× el fit; acercamiento hasta
    /// 100× el fit PERO garantizando como mínimo 64 píxeles por celda (en
    /// cuadrículas enormes el límite absoluto manda: ver Camera2D.cpp).
    void fit(double worldWidth, double worldHeight, int viewportW, int viewportH,
             double margin = 0.10);

    /// Desplaza la cámara `dx`, `dy` píxeles (grab-and-move: el contenido
    /// sigue al cursor; la coordenada Y de pantalla crece hacia abajo).
    void panByPixels(double dx, double dy) noexcept;

    /// Zoom por scroll alrededor de una posición de cursor (en píxeles).
    /// `scrollOffset` > 0 acerca, < 0 aleja (convención de GLFW).
    void zoomByScroll(double scrollOffset, double mouseXPixels, double mouseYPixels,
                      int viewportW, int viewportH);

    /// Convierte una posición de pantalla (píxeles, Y hacia abajo) a mundo.
    [[nodiscard]] Vec2 screenToWorld(double px, double py, int viewportW, int viewportH) const;

    /// Matriz de proyección ortográfica (column-major, lista para glUniformMatrix4fv)
    /// con el centro de la cámara en el origen de las coordenadas de mundo.
    [[nodiscard]] std::array<float, 16> projectionMatrix(int viewportW, int viewportH) const;

    /// Igual que la anterior, pero para vértices expresados RELATIVOS a
    /// `origin` (el origen de rebasing de la geometría). La traslación se
    /// calcula en double como (origin - center), así que no se pierde precisión
    /// aunque el mundo mida 2e12 unidades.
    [[nodiscard]] std::array<float, 16> projectionMatrix(int viewportW, int viewportH,
                                                         Vec2 origin) const;

    [[nodiscard]] double unitsPerPixel() const noexcept { return unitsPerPixel_; }
    [[nodiscard]] Vec2 center() const noexcept { return center_; }

private:
    Vec2 center_{0.0, 0.0};
    double unitsPerPixel_ = 1.0;
    double baseUnitsPerPixel_ = 1.0;  // valor fijado por fit(); origen de los límites
    double minUnitsPerPixel_ = 0.01;  // máximo acercamiento
    double maxUnitsPerPixel_ = 100.0; // máximo alejamiento
};

} // namespace scene
