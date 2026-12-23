#include "scene/Cuadricula.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace scene {

EstructuraGrid estructuraCuadricula(std::int64_t celdas) {
    const std::int64_t n = std::max(celdas, std::int64_t{1});
    // floor(sqrt(n)) bajando: el primer divisor es el mayor <= sqrt, asi que
    // rows <= cols y la pareja es la mas cuadrada posible. Con n <= 100 el
    // double sqrt es exacto tras floor.
    auto r = static_cast<std::int64_t>(std::sqrt(static_cast<double>(n)));
    for (; r >= 1; --r) {
        if (n % r == 0) {
            return {n / r, r};
        }
    }
    return {n, 1};
}

std::vector<double> alturasCeldas(std::int64_t celdas) {
    std::vector<double> h;
    if (celdas < 1) {
        return h;
    }
    h.resize(static_cast<std::size_t>(celdas));
    if (celdas == 1) {
        h[0] = kAlturaCeldaMax;
        return h;
    }
    const double paso =
        (kAlturaCeldaMax - kAlturaCeldaMin) / static_cast<double>(celdas - 1);
    for (std::int64_t i = 0; i < celdas; ++i) {
        h[static_cast<std::size_t>(i)] = kAlturaCeldaMax - paso * static_cast<double>(i);
    }
    return h;
}

std::vector<float> aristasCuadricula(double lado, const EstructuraGrid& e) {
    const double h = lado / 2.0;
    const double cw = lado / static_cast<double>(e.cols);
    const double ch = lado / static_cast<double>(e.rows);
    std::vector<float> v;
    v.reserve(static_cast<std::size_t>(2 * (e.cols + e.rows + 2)) * 3);
    const auto push = [&v](double x0, double y0, double x1, double y1) {
        v.insert(v.end(),
                 {static_cast<float>(x0), static_cast<float>(y0), 0.0f,
                  static_cast<float>(x1), static_cast<float>(y1), 0.0f});
    };
    // Contorno (4 lineas).
    push(-h, -h, h, -h);
    push(h, -h, h, h);
    push(h, h, -h, h);
    push(-h, h, -h, -h);
    // Divisiones internas: cols-1 verticales + rows-1 horizontales.
    for (std::int64_t c = 1; c < e.cols; ++c) {
        const double x = -h + cw * static_cast<double>(c);
        push(x, -h, x, h);
    }
    for (std::int64_t f = 1; f < e.rows; ++f) {
        const double y = -h + ch * static_cast<double>(f);
        push(-h, y, h, y);
    }
    return v;
}

std::vector<float> aristasBarras(double lado, const EstructuraGrid& e,
                                 const std::vector<double>& alturas,
                                 double progreso) {
    const double h2 = lado / 2.0;
    const double cw = lado / static_cast<double>(e.cols);
    const double ch = lado / static_cast<double>(e.rows);
    const double p = std::clamp(progreso, 0.0, 1.0);
    std::vector<float> v;
    v.reserve(alturas.size() * 24 * 3);
    const auto push = [&v](double x, double y, double z) {
        v.insert(v.end(), {static_cast<float>(x), static_cast<float>(y), static_cast<float>(z)});
    };
    for (std::size_t i = 0; i < alturas.size(); ++i) {
        const std::int64_t col = static_cast<std::int64_t>(i) % e.cols;
        const std::int64_t fila = static_cast<std::int64_t>(i) / e.cols;
        const double x0 = -h2 + cw * static_cast<double>(col);
        const double x1 = x0 + cw;
        // Fila 0 = franja de arriba del plano 2D (yTop = +h2); tras el
        // tumbado esa y se convierte en z = -y, la lejana para la camara.
        const double yTop = h2 - ch * static_cast<double>(fila);
        const double za = -yTop;
        const double zb = za + ch;
        const double a = alturas[i] * p;
        // 8 esquinas: base 0..3, techo 4..7 (mismo patron que aristasCaja).
        const double pts[8][3] = {
            {x0, 0.0, za}, {x1, 0.0, za}, {x1, 0.0, zb}, {x0, 0.0, zb},
            {x0, a, za},   {x1, a, za},   {x1, a, zb},   {x0, a, zb},
        };
        constexpr int pares[12][2] = {{0, 1}, {1, 2}, {2, 3}, {3, 0},
                                      {4, 5}, {5, 6}, {6, 7}, {7, 4},
                                      {0, 4}, {1, 5}, {2, 6}, {3, 7}};
        for (const auto& q : pares) {
            const auto& pa = pts[q[0]];
            const auto& pb = pts[q[1]];
            push(pa[0], pa[1], pa[2]);
            push(pb[0], pb[1], pb[2]);
        }
    }
    return v;
}

} // namespace scene
