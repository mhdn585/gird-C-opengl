#pragma once

#include <vector>

namespace scene {

/// Aristas del plano 2D (cuadrado lado x lado en XY, z = 0, centrado):
/// 4 lados = 8 vertices xyz planos. Equivale a EdgesGeometry(PlaneGeometry).
[[nodiscard]] std::vector<float> aristasPlano(double lado);

/// Aristas de la caja (ancho x alto x prof centrada en el origen):
/// 12 aristas = 24 vertices. Equivale a EdgesGeometry(BoxGeometry(2,1,2)).
[[nodiscard]] std::vector<float> aristasCaja(double ancho, double alto,
                                             double prof);

} // namespace scene
