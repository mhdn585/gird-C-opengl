#pragma once

#include <cstdint>

namespace scene {

/// Modelo de la cuadrícula pedida por el usuario: `rows` x `cols` celdas de
/// 1x1 unidad. El mundo que ocupa es el rectángulo (0,0)-(cols,rows).
///
/// No genera geometría: eso le corresponde a GridLod (vértices por nivel LOD),
/// manteniendo esta clase como descripción pura del pedido. Guarda exactamente
/// lo que se le pide (solo elimina negativos); una cuadrícula con 0 filas o 0
/// columnas no tiene celdas, y los generadores devuelven geometría vacía.
///
/// Las dimensiones son de 64 bits: el usuario puede pedir hasta
/// 2.000.000.000.000 celdas en total (ver cli::MenuInput), y las coordenadas de
/// mundo llegan a ese mismo orden de magnitud.
class Grid {
public:
    Grid(std::int64_t rows, std::int64_t cols);

    std::int64_t rows() const noexcept { return rows_; }
    std::int64_t cols() const noexcept { return cols_; }

    /// Hay celdas que dibujar (al menos 1 fila y 1 columna).
    bool empty() const noexcept { return rows_ == 0 || cols_ == 0; }

    /// Extensión del mundo que abarca la cuadrícula, en unidades (= celdas).
    /// `double` es exacto para enteros hasta 2^53 (~9e15), muy por encima del
    /// máximo de celdas por eje.
    double worldWidth() const noexcept { return static_cast<double>(cols_); }
    double worldHeight() const noexcept { return static_cast<double>(rows_); }

private:
    std::int64_t rows_;
    std::int64_t cols_;
};

} // namespace scene
