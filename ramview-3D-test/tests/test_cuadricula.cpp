#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>
#include <source_location>
#include <vector>

#include "scene/Cuadricula.h"

namespace {

int failures = 0;
std::set<int> assertSites;

void check(bool condition, const char* what,
           std::source_location loc = std::source_location::current()) {
    assertSites.insert(loc.line());
    if (!condition) {
        ++failures;
        std::printf("FALLO: %s\n", what);
    }
}

bool cerca(double a, double b, double tol = 1e-9) { return std::fabs(a - b) < tol; }

// --- utilidades sobre los listas de vertices (xyz planos) ---
double ymaxDel(const std::vector<float>& v, std::size_t desde, std::size_t hasta) {
    double m = -1e30;
    for (std::size_t k = desde; k < hasta; ++k) {
        m = std::max(m, static_cast<double>(v[k * 3 + 1]));
    }
    return m;
}

bool bboxXZ(const std::vector<float>& v, std::size_t desde, std::size_t hasta,
            double& x0, double& x1, double& z0, double& z1) {
    x0 = z0 = 1e30;
    x1 = z1 = -1e30;
    for (std::size_t k = desde; k < hasta; ++k) {
        x0 = std::min(x0, static_cast<double>(v[k * 3]));
        x1 = std::max(x1, static_cast<double>(v[k * 3]));
        z0 = std::min(z0, static_cast<double>(v[k * 3 + 2]));
        z1 = std::max(z1, static_cast<double>(v[k * 3 + 2]));
    }
    return true;
}

} // namespace

int main() {
    using namespace scene;

    // --- factorizacion exacta casi cuadrada ---
    struct Caso {
        std::int64_t n;
        std::int64_t cols;
        std::int64_t rows;
    };
    const Caso casos[] = {
        {2, 2, 1}, {3, 3, 1}, {4, 2, 2}, {6, 3, 2}, {7, 7, 1},
        {8, 4, 2}, {9, 3, 3}, {12, 4, 3}, {16, 4, 4}, {97, 97, 1}, {100, 10, 10},
    };
    for (const auto& c : casos) {
        const auto e = estructuraCuadricula(c.n);
        check(e.cols == c.cols && e.rows == c.rows, "estructuraCuadricula tabla");
    }
    bool propiedades = true;
    for (std::int64_t n = 2; n <= 100; ++n) {
        const auto e = estructuraCuadricula(n);
        if (e.cols * e.rows != n || e.cols < e.rows || e.rows < 1) {
            propiedades = false;
        }
    }
    check(propiedades, "2..100: cols*rows==N y cols>=rows siempre");
    check(estructuraCuadricula(1).cols == 1 && estructuraCuadricula(1).rows == 1,
          "degradado N=1 -> 1x1");

    // --- alturas: lineales 2.0 -> 0.25, estrictamente decrecientes ---
    const auto h9 = alturasCeldas(9);
    check(h9.size() == 9, "N=9 -> 9 alturas");
    check(cerca(h9.front(), kAlturaCeldaMax), "primera = 2.0");
    check(cerca(h9.back(), kAlturaCeldaMin), "ultima = 0.25");
    bool decrece = true;
    bool uniforme = true;
    const double paso = (kAlturaCeldaMax - kAlturaCeldaMin) / 8.0;
    for (std::size_t i = 1; i < h9.size(); ++i) {
        if (h9[i] >= h9[i - 1]) {
            decrece = false;
        }
        if (!cerca(h9[i - 1] - h9[i], paso)) {
            uniforme = false;
        }
    }
    check(decrece, "estrictamente decreciente");
    check(uniforme, "paso uniforme 0.21875");
    const auto h2 = alturasCeldas(2);
    check(h2.size() == 2 && cerca(h2[0], 2.0) && cerca(h2[1], 0.25), "N=2 -> {2, 0.25}");
    const auto h1 = alturasCeldas(1);
    check(h1.size() == 1 && cerca(h1[0], kAlturaCeldaMax), "N=1 -> {2}");
    check(alturasCeldas(0).empty() && alturasCeldas(-3).empty(), "N<=0 -> vacio");

    // --- cuadricula 2D: 3x3 = contorno + 2 + 2 divisiones = 8 lineas ---
    const auto g = estructuraCuadricula(9);
    const auto q = aristasCuadricula(2.0, g);
    check(q.size() == 8 * 2 * 3, "3x3: 8 lineas = 48 floats");
    bool plano = true;
    bool dentro = true;
    for (std::size_t k = 0; k < q.size() / 3; ++k) {
        if (q[k * 3 + 2] != 0.0f) {
            plano = false;
        }
        if (std::fabs(q[k * 3]) > 1.001 || std::fabs(q[k * 3 + 1]) > 1.001) {
            dentro = false;
        }
    }
    check(plano, "todas las lineas en z=0");
    check(dentro, "huella contenida en +/-1 (mismo sitio que el cuadrado)");
    const auto q7 = aristasCuadricula(2.0, estructuraCuadricula(7));
    check(q7.size() == (7 + 1 + 2) * 2 * 3, "franja 7x1: 10 lineas");

    // --- barras: 24 vertices por celda, base en y=0, orden celda->rect ---
    const auto b = aristasBarras(2.0, g, h9, 1.0);
    check(b.size() == 9 * 24 * 3, "9 barras = 9*24 vertices");
    // Celda 0: fila 0 col 0 del plano (arriba-izq) -> x[-1,-2/3], z[-1,-1/3],
    // alto 2.0. Celda 8: abajo-dcha -> x[0,2/3]... con cols=3: x1=+1, z[+1/3,+1],
    // alto 0.25.
    double x0;
    double x1;
    double z0;
    double z1;
    bboxXZ(b, 0, 24, x0, x1, z0, z1);
    check(cerca(x0, -1.0, 1e-5) && cerca(x1, -1.0 / 3.0, 1e-5), "celda 0: primera columna");
    check(cerca(z0, -1.0, 1e-5) && cerca(z1, -1.0 / 3.0, 1e-5),
          "celda 0: fila de arriba del plano = z lejana");
    check(cerca(ymaxDel(b, 0, 24), 2.0, 1e-5), "celda 0: la mas alta");
    bboxXZ(b, 8 * 24, 9 * 24, x0, x1, z0, z1);
    check(cerca(x1, 1.0, 1e-5) && cerca(z1, 1.0, 1e-5), "celda 8: esquina cercana-dcha");
    check(cerca(ymaxDel(b, 8 * 24, 9 * 24), 0.25, 1e-5), "celda 8: la mas baja");
    bool monotonicaE = true;
    for (std::size_t i = 1; i < 9; ++i) {
        if (ymaxDel(b, i * 24, (i + 1) * 24) >= ymaxDel(b, (i - 1) * 24, i * 24)) {
            monotonicaE = false;
        }
    }
    check(monotonicaE, "alturas estrictamente decrecientes celda a celda");
    bool baseSuelo = true;
    for (std::size_t k = 0; k < b.size() / 3; ++k) {
        const double y = b[k * 3 + 1];
        if (y < -1e-6) {
            baseSuelo = false;  // ninguna linea por debajo del suelo
        }
    }
    check(baseSuelo, "bases clavadas en y=0 (nada cuelga bajo el suelo)");

    // --- progreso: a e=0 todo plano, a e=0.5 mitad de cada altura ---
    const auto b0 = aristasBarras(2.0, g, h9, 0.0);
    bool achatadas = true;
    for (std::size_t k = 0; k < b0.size() / 3; ++k) {
        if (b0[k * 3 + 1] != 0.0f) {
            achatadas = false;
        }
    }
    check(achatadas, "progreso 0: barras achatadas en el suelo");
    const auto bm = aristasBarras(2.0, g, h9, 0.5);
    check(cerca(ymaxDel(bm, 0, 24), 1.0, 1e-5) && cerca(ymaxDel(bm, 8 * 24, 9 * 24), 0.125, 1e-4),
          "progreso 0.5: cada barra a mitad de su altura final");
    // progreso fuera de rango clampea (igual que el easing de la secuencia)
    check(aristasBarras(2.0, g, h9, 3.0).size() == b.size() &&
              cerca(ymaxDel(aristasBarras(2.0, g, h9, -1.0), 0, 24), 0.0, 1e-6),
          "progreso clampeado a [0,1]");

    if (failures != 0) {
        std::printf("test_cuadricula: %d fallo(s) (tras %d asserts)\n", failures,
                    static_cast<int>(assertSites.size()));
        return 1;
    }
    std::printf("test_cuadricula: OK (%d asserts)\n", static_cast<int>(assertSites.size()));
    return 0;
}
