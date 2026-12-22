#include "scene/Geometria.h"

namespace scene {

std::vector<float> aristasPlano(double lado) {
    const double h = lado / 2.0;
    const double pts[4][2] = {{-h, -h}, {h, -h}, {h, h}, {-h, h}};
    std::vector<float> v;
    v.reserve(8 * 3);
    for (int i = 0; i < 4; ++i) {
        const auto& a = pts[i];
        const auto& b = pts[(i + 1) % 4];
        v.insert(v.end(), {static_cast<float>(a[0]), static_cast<float>(a[1]), 0.0f,
                           static_cast<float>(b[0]), static_cast<float>(b[1]), 0.0f});
    }
    return v;
}

std::vector<float> aristasCaja(double ancho, double alto, double prof) {
    const double hx = ancho / 2.0;
    const double hy = alto / 2.0;
    const double hz = prof / 2.0;
    const double e[8][3] = {{-hx, -hy, -hz}, {hx, -hy, -hz}, {hx, hy, -hz},  {-hx, hy, -hz},
                            {-hx, -hy, hz},  {hx, -hy, hz},  {hx, hy, hz},   {-hx, hy, hz}};
    // Las 12 aristas del cuboide como pares de indices.
    const int pares[12][2] = {{0, 1}, {1, 2}, {2, 3}, {3, 0},   // cara trasera
                              {4, 5}, {5, 6}, {6, 7}, {7, 4},   // cara delantera
                              {0, 4}, {1, 5}, {2, 6}, {3, 7}};  // conectores
    std::vector<float> v;
    v.reserve(24 * 3);
    for (const auto& p : pares) {
        const auto& a = e[p[0]];
        const auto& b = e[p[1]];
        v.insert(v.end(), {static_cast<float>(a[0]), static_cast<float>(a[1]), static_cast<float>(a[2]),
                           static_cast<float>(b[0]), static_cast<float>(b[1]), static_cast<float>(b[2])});
    }
    return v;
}

} // namespace scene
