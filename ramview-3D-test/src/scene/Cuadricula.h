#pragma once

#include <cstdint>
#include <vector>

namespace scene {

/// Estructura casi cuadrada de la cuadrícula: cols*rows == celdas exacto.
struct EstructuraGrid {
    std::int64_t cols = 1;
    std::int64_t rows = 1;
};

/// Pareja (cols, rows) con cols >= rows, producto exactamente N y la mas
/// cuadrada posible: 12 -> 4x3, 100 -> 10x10; primos -> franja Nx1.
/// N < 2 se degrada a 1x1 (el menu ya garantiza 2..100).
[[nodiscard]] EstructuraGrid estructuraCuadricula(std::int64_t celdas);

/// Horquilla de alturas finales: la celda mas alta mide lo mismo que el cubo
/// de la opcion 1 (lado = 2) y la mas baja, un cuarto de eso.
inline constexpr double kAlturaCeldaMax = 2.0;
inline constexpr double kAlturaCeldaMin = 0.25;

/// Altura final de cada celda, estrictamente decreciente en el orden de la
/// cuadrícula: h_i = max - (max - min) * i / (N - 1); celda 0 la mas alta.
/// N == 1 -> {max}; N < 1 -> vacío.
[[nodiscard]] std::vector<double> alturasCeldas(std::int64_t celdas);

/// Aristas de la cuadrícula 2D (contorno + divisiones internas) en XY,
/// centrada, z = 0: misma huella que aristasPlano(lado) subdividida en
/// cols*rows celdas. (cols + rows + 2) lineas = 2*(cols + rows + 2) vertices.
[[nodiscard]] std::vector<float> aristasCuadricula(double lado,
                                                   const EstructuraGrid& e);

/// N prismas verticales como aristas (24 vertices por celda, mismo patron de
/// pares que aristasCaja): la base de la celda i queda en y = 0 del mundo en
/// el rectangulo que le toca tras el tumbado (plano XY -> rotX(-pi/2) lleva
/// (x, y, 0) a (x, 0, -y)) y sube hasta alturas[i] * progreso. Recorrido de
/// indices: fila-mayor desde arriba-izquierda del plano 2D.
[[nodiscard]] std::vector<float> aristasBarras(double lado, const EstructuraGrid& e,
                                               const std::vector<double>& alturas,
                                               double progreso);

} // namespace scene
