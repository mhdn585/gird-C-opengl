#include <cmath>
#include <cstdint>
#include <cstdio>
#include <initializer_list>
#include <limits>
#include <set>
#include <source_location>
#include <string>
#include <vector>

#include "scene/Grid.h"
#include "scene/GridLod.h"

namespace {

int failures = 0;

/// Aserciones ejecutadas, deduplicadas por linea de codigo: un check() dentro de un
/// bucle cuenta 1, no una vez por iteracion (las iteraciones dependen del caso y no
/// son una metrica estable).
std::set<int> assertSites;

void check(bool condition, const char* what,
           std::source_location loc = std::source_location::current()) {
    assertSites.insert(loc.line());
    if (!condition) {
        ++failures;
        std::printf("FALLO: %s\n", what);
    }
}

void checkStep(double minCells, std::int64_t expected, const char* what,
               std::source_location loc = std::source_location::current()) {
    assertSites.insert(loc.line());
    const std::int64_t got = scene::niceStep(minCells);
    if (got != expected) {
        ++failures;
        std::printf("FALLO: niceStep(%g) == %lld, esperado %lld (%s)\n", minCells,
                    static_cast<long long>(got), static_cast<long long>(expected), what);
    }
}

/// Una linea vertical cumple x0 == x1 y y0 != y1 (lo contrario, horizontal).
/// Devuelve las lineas con su posicion Y EXTREMOS reconstruidos en coordenadas
/// de mundo (los vertices se guardan relativos al origen de rebasing).
struct Line {
    bool vertical = true;
    double at = 0.0;    ///< x (vertical) o y (horizontal) de la linea.
    double from = 0.0;  ///< extremo del otro eje.
    double to = 0.0;
};

/// Veces que readLines encontro un par de vertices indistinguibles (linea
/// degenerada). Se comprueba como invariante, no dentro del bucle de lectura.
long long degenerateLines = 0;

std::vector<Line> readLines(const std::vector<float>& v, const scene::Origin& o) {
    std::vector<Line> out;
    for (std::size_t i = 0; i + 3 < v.size(); i += 4) {
        const double ox0 = v[i] + o.x;
        const double oy0 = v[i + 1] + o.y;
        const double ox1 = v[i + 2] + o.x;
        const double oy1 = v[i + 3] + o.y;
        Line line;
        if (ox0 == ox1 && oy0 != oy1) {
            line = {/*vertical=*/true, ox0, oy0, oy1};
        } else if (oy0 == oy1 && ox0 != ox1) {
            line = {/*vertical=*/false, oy0, ox0, ox1};
        } else {
            ++degenerateLines;
            continue;
        }
        out.push_back(line);
    }
    return out;
}

/// Posiciones fijas de un nivel, en coordenadas de mundo (orden: verticales,
/// luego horizontales, como agrega el generador).
std::vector<double> positions(const std::vector<float>& v, const scene::Origin& o) {
    std::vector<double> out;
    for (const Line& line : readLines(v, o)) {
        out.push_back(line.at);
    }
    return out;
}

/// Homologado de std::vector<float> del test original, pero en double.
std::vector<double> d(const std::initializer_list<double>& values) {
    return std::vector<double>(values);
}

/// Posiciones fijas TAL CUAL se almacenan, es decir RELATIVAS al origen.
std::vector<double> localPositions(const std::vector<float>& v) {
    std::vector<double> out;
    for (std::size_t i = 0; i + 3 < v.size(); i += 4) {
        out.push_back(v[i] == v[i + 2] ? v[i] : v[i + 1]);
    }
    return out;
}

/// Tolera el redondeo a float de coordenadas locales enormes (~2^-24 de la
/// magnitud).
double tolerance(std::int64_t extent) {
    return std::max(1.0, 2e-7 * static_cast<double>(extent));
}

/// Comprueba el invariante global: cada linea aparece una sola vez, ninguna cae
/// fuera del rectangulo de la cuadricula, los 4 bordes estan siempre, y el total
/// respeta la cota de decimacion.
void checkInvariants(const scene::Grid& grid, double upp, const scene::Origin& origin,
                     const char* what) {
    const auto geo = scene::buildLodGeometry(grid, upp, origin);
    const double tolX = tolerance(grid.cols());
    const double tolY = tolerance(grid.rows());

    std::set<std::pair<int, long long>> seen; // (axis, pos redondeada) sin duplicados
    long long totalLines = 0;
    long long duplicates = 0;
    long long outOfRange = 0;
    long long outOfOwnAxis = 0;
    bool hasLeft = false;
    bool hasRight = false;
    bool hasBottom = false;
    bool hasTop = false;

    auto scan = [&](const std::vector<float>& v) {
        for (const Line& line : readLines(v, origin)) {
            ++totalLines;
            const int axis = line.vertical ? 0 : 1;
            const double extent = line.vertical ? static_cast<double>(grid.cols())
                                                : static_cast<double>(grid.rows());
            const double tol = line.vertical ? tolX : tolY;
            if (!seen.insert({axis, static_cast<long long>(std::llround(line.at))}).second) {
                ++duplicates;
            }
            if (line.at < -tol || line.at > extent + tol) {
                ++outOfRange;
            }
            // La linea debe recorrer el otro eje de parte a parte (0..length).
            const double otherExtent = line.vertical ? static_cast<double>(grid.rows())
                                                     : static_cast<double>(grid.cols());
            const double otherTol = line.vertical ? tolY : tolX;
            if (std::min(line.from, line.to) < -otherTol ||
                std::max(line.from, line.to) > otherExtent + otherTol) {
                ++outOfOwnAxis;
            }
            if (line.vertical) {
                hasLeft = hasLeft || std::fabs(line.at) <= tol;
                hasRight = hasRight || std::fabs(line.at - extent) <= tol;
            } else {
                hasBottom = hasBottom || std::fabs(line.at) <= tol;
                hasTop = hasTop || std::fabs(line.at - extent) <= tol;
            }
        }
    };
    degenerateLines = 0;
    scan(geo.minor);
    scan(geo.major);
    scan(geo.super);

    // Una asercion por invariante, no por linea recorrida: el contador del suite
    // no depende de cuantas lineas genere cada caso.
    check(degenerateLines == 0, ("vértices bien formados (vertical/horizontal): " + std::string(what)).c_str());
    check(duplicates == 0, ("sin lineas duplicadas: " + std::string(what)).c_str());
    check(outOfRange == 0, ("ninguna linea fuera de [0, extent]: " + std::string(what)).c_str());
    check(outOfOwnAxis == 0,
          ("cada linea recorre 0..length en su propio eje: " + std::string(what)).c_str());
    check(hasLeft && hasRight && hasBottom && hasTop,
          ("los 4 bordes siempre presentes: " + std::string(what)).c_str());

    const long long maxLines = (grid.cols() / geo.step + 1) + (grid.rows() / geo.step + 1) + 4;
    check(totalLines <= maxLines, ("cota de lineas decimadas: " + std::string(what)).c_str());
}

} // namespace

int main() {
    using namespace scene;

    constexpr std::int64_t k1e12 = 1'000'000'000'000LL;

    // --- niceStep: secuencia 1,2,5 x 10^n, piso en 1 ---
    checkStep(0.3, 1, "por debajo de 1 se sostiene en 1");
    checkStep(1.0, 1, "1 exacto");
    checkStep(1.1, 2, "justo por encima de 1");
    checkStep(2.1, 5, "justo por encima de 2");
    checkStep(5.1, 10, "justo por encima de 5");
    checkStep(12.0, 20, "12 -> 20");
    checkStep(46.0, 50, "46 -> 50");
    checkStep(97.0, 100, "97 -> 100");
    checkStep(100.0, 100, "100 exacto no sube a 200");
    checkStep(999.0, 1000, "999 -> 1000");
    // --- Los 4 casos limite del nuevo techo de celdas (antes niceStep moria en 1e9) ---
    checkStep(1e9, 1'000'000'000LL, "limite 1: 1e9 exacto (el techo antiguo)");
    checkStep(1.2e10, 2e10, "limite 2: 12000 MP -> 2e10, un paso de 11 digitos");
    checkStep(2e12, 2'000'000'000'000LL, "limite 3: 2e12 -> techo nuevo");
    checkStep(9e12, 2'000'000'000'000LL, "limite 4: por encima del techo se corta");

    // --- computeStep = max(1, niceStep(minPx*upp)) ---
    check(computeStep(0.05) == 1, "upp 0.05 (20 px/celda) -> paso 1");
    check(computeStep(1.0 / 12.0) == 1, "exactamente 12 px/celda -> paso 1");
    check(computeStep(0.2) == 5, "upp 0.2 -> 12*0.2=2.4 -> paso 5");
    check(computeStep(1.0) == 20, "upp 1 -> 12 -> paso 20");
    check(computeStep(20.0) == 500, "upp 20 -> 240 -> paso 500");
    check(computeStep(0.0) == 1, "upp 0 no rompe");
    check(computeStep(std::numeric_limits<double>::infinity()) == 1, "upp inf no rompe");
    check(computeStep(1e9) == 2e10, "upp 1e9 (cuadricula de 1e12) -> paso 2e10");
    check(computeStep(1e11) == 2'000'000'000'000LL, "upp 1e11 -> paso techo 2e12");

    // Monotonia: al alejarse (upp crece) el paso nunca baja, tambien a gran escala.
    std::int64_t prev = 0;
    bool monotonic = true;
    for (double upp = 0.001; upp <= 1e12; upp *= 1.05) {
        const std::int64_t step = computeStep(upp);
        if (step < prev) {
            monotonic = false;
        }
        prev = step;
    }
    check(monotonic, "computeStep monotono no decreciente hasta 1e12");

    // --- stepFor / minStepForBudget: suelo de presupuesto de lineas ---
    // La camara ya permite zooms profundos en cualquier grid (suelo absoluto
    // de 64 px/celda en Camera2D), y la geometria LOD se construye ENTERA (no
    // se culla a la vista): sin este suelo, un eje de miles de millones de
    // celdas pediria miles de millones de lineas al acercar de mas.
    {
        check(minStepForBudget(Grid{5, 8}) == 1, "grid normal: suelo 1 (nunca manda)");
        check(minStepForBudget(Grid{1'414'214, 1'414'214}) == 1,
              "cuadrada maxima legal (~2e12 totales): el suelo no entra nunca");
        check(minStepForBudget(Grid{1, 2'000'000'000'000LL}) == 1'000'000,
              "eje 2e12: ceilDiv(2e12, presupuesto 2e6) = 1e6");
        check(stepFor(Grid{1, 2'000'000'000'000LL}, 0.0001) == 1'000'000,
              "zoom profundo alargada: el paso no baja del suelo (no hay OOM)");
        check(stepFor(Grid{1, 2'000'000'000'000LL}, 20.0) == 1'000'000,
              "a 20 upp el suelo (1e6) sigue mandando sobre computeStep (500)");
        check(stepFor(Grid{5, 8}, 0.0001) == 1, "grid normal: stepFor == computeStep");

        // buildLodGeometry respeta el suelo aunque el upx pida paso 1:
        const Grid alargada{1, 2'000'000'000'000LL};
        const auto geo = buildLodGeometry(alargada, 0.0001, Origin{1'000'000'000'000.0, 0.5});
        check(geo.step == 1'000'000, "la geometria usa stepFor, no computeStep a secas");
        const auto porNivel = [](const std::vector<float>& v) { return v.size() / 4u; };
        check(porNivel(geo.minor) + porNivel(geo.major) + porNivel(geo.super) <=
                  static_cast<std::size_t>(kMaxLodLinesPerAxis) * 4u,
              "lineas totales dentro del presupuesto: sin reventar la memoria");
    }

    // --- 5x8 con paso 1: descomposicion exacta en niveles ---
    const Grid g{5, 8};
    const Origin none{0.0, 0.0};
    {
        const auto geo = buildLodGeometry(g, 0.05, none);
        check(geo.step == 1, "step=1 con 20 px/celda");
        check(geo.origin.x == 0.0 && geo.origin.y == 0.0, "la geometria recuerda su origen");
        // Orden: verticales (x) primero, luego horizontales (y).
        check(positions(geo.minor, geo.origin) == d({1, 2, 3, 4, 6, 7, 1, 2, 3, 4}),
              "minor: X{1,2,3,4,6,7} + Y{1,2,3,4}");
        check(positions(geo.major, geo.origin) == d({5}), "major X (multiplo de 5)");
        check(positions(geo.super, geo.origin) == d({0, 8, 0, 5}),
              "super = {0,8} X + {0,5} Y (bordes, con prioridad sobre multiplos)");
        const long long total =
            (static_cast<long long>(geo.minor.size()) + static_cast<long long>(geo.major.size()) +
             static_cast<long long>(geo.super.size())) /
            4;
        check(total == 15, "paso 1 = malla unitaria completa (15 lineas)");
    }

    // --- 5x8 con paso gigante: solo los 4 bordes ---
    {
        const auto geo = buildLodGeometry(g, 20.0, none);
        check(geo.step == 500, "step=500 con upp=20");
        check(geo.minor.empty() && geo.major.empty(), "minor/major vacios al alejar");
        check(positions(geo.super, geo.origin) == d({0, 8, 0, 5}), "super conserva los 4 bordes");
    }

    // --- REBASING: los vertices son (mundo - origen), no coordenadas absolutas ---
    {
        const Origin shifted{4.0, 2.0};
        const auto geo = buildLodGeometry(g, 0.05, shifted);
        check(geo.step == 1, "step=1 con origen desplazado");
        // X = 0..8 menos 4  ->  -4..4 ; Y = 0..5 menos 2  ->  -2..3
        check(localPositions(geo.minor) == d({-3, -2, -1, 0, 2, 3, -1, 0, 1, 2}),
              "minor almacenado en coordenadas locales respecto al origen");
        check(positions(geo.minor, geo.origin) == d({1, 2, 3, 4, 6, 7, 1, 2, 3, 4}),
              "round-trip mundo <-> local exacto (mismas celdas que sin rebase)");
        check(geo.minor[1] == -2.0f && geo.minor[3] == 3.0f,
              "los extremos tambien se desplazan: la vertical recorre y=-2..3 local");
        const auto lines = readLines(geo.minor, geo.origin);
        check(lines.size() == 10 && lines.front().vertical && lines.front().at == 1.0 &&
                  lines.front().from == 0.0 && lines.front().to == 5.0,
              "en el mundo la primera vertical sigue siendo x=1, de y=0 a y=rows");
        checkInvariants(g, 0.05, shifted, "5x8 con origen (4,2)");
    }

    // --- borde no alieneado: 100 celdas con paso 20 ---
    {
        const Grid big{100, 100};
        const auto geo = buildLodGeometry(big, 1.0, none); // upp=1 -> step 20
        check(geo.step == 20, "grid 100x100 upp=1 -> step 20");
        const auto superX = positions(geo.super, geo.origin);
        check(!superX.empty() && superX[0] == 0.0, "super empieza en x=0");
        const long long totalLines =
            (static_cast<long long>(geo.minor.size()) + static_cast<long long>(geo.major.size()) +
             static_cast<long long>(geo.super.size())) /
            4;
        check(totalLines == 12, "100x100 step 20 -> 12 lineas exactas");
    }

    // --- CUADRÍCULA PLANA (LOD desactivado): una linea por celda, siempre igual ---
    {
        const auto flat = buildFlatGeometry(g, none);
        check(flat.step == 1, "plano: paso fijo 1");
        check(flat.minor.empty() && flat.major.empty(),
              "plano: sin jerarquia de niveles (todo en super => blanco)");
        const long long total = static_cast<long long>(flat.super.size()) / 4;
        check(total == flatLineCount(g), "plano: lineas = filas+columnas+2");
        check(total == 15, "plano 5x8: 9 verticales + 6 horizontales = 15");
        check(positions(flat.super, none) == d({0, 1, 2, 3, 4, 5, 6, 7, 8, 0, 1, 2, 3, 4, 5}),
              "plano: todas las lineas, sin decimar ninguna");
        // No depende del zoom: la misma cuadrícula sea cual sea el acercamiento.
        check(buildFlatGeometry(g, none).super == flat.super, "plano: determinista");
        check(flatLineCount(g) == 15, "flatLineCount(5x8) = 15");
        check(flatGeometryBytes(1) == 16, "16 bytes por linea (2 vertices x 2 float)");
        checkInvariants(g, 0.05, none, "5x8 con paso 1 (las mismas 15 lineas que el plano)");
    }

    // --- CUADRÍCULA VACÍA: las 4 combinaciones (0x0, 0xn, nx0, nxn) ---
    {
        const Grid zeroZero{0, 0};
        const Grid zeroRows{0, 12};  // 0 filas
        const Grid zeroCols{12, 0};  // 0 columnas
        const Grid normal{12, 12};

        // LOD: ni una línea, paso 0 (no se inventa una celda).
        const auto lod00 = buildLodGeometry(zeroZero, 0.05, none);
        check(lod00.step == 0 && lod00.minor.empty() && lod00.major.empty() &&
                  lod00.super.empty(), "LOD 0x0 -> geometría vacía (paso 0)");
        const auto lod0n = buildLodGeometry(zeroRows, 0.05, none);
        const auto lodn0 = buildLodGeometry(zeroCols, 0.05, none);
        check(lod0n.step == 0 && lod0n.super.empty() && lodn0.step == 0 && lodn0.super.empty(),
              "LOD 0xn y nx0 -> también vacías");
        const auto lodNN = buildLodGeometry(normal, 0.05, none);
        const long long lodLines = static_cast<long long>(lodNN.minor.size() +
                                                          lodNN.major.size() + lodNN.super.size()) /
                                   4;
        check(lodNN.step == 1 && lodLines == 26, "LOD nxn (12x12) -> 26 líneas (13+13)");

        // Plano: la misma regla para las cuatro combinaciones.
        const auto flat00 = buildFlatGeometry(zeroZero, none);
        const auto flat0n = buildFlatGeometry(zeroRows, none);
        const auto flatn0 = buildFlatGeometry(zeroCols, none);
        check(flat00.step == 0 && flat00.super.empty() && flat0n.super.empty() &&
                  flatn0.super.empty(), "plano 0x0, 0xn y nx0 -> geometría vacía");
        const auto flatNN = buildFlatGeometry(normal, none);
        check(flatNN.step == 1 && static_cast<long long>(flatNN.super.size()) / 4 ==
                                     flatLineCount(normal),
              "plano nxn -> (filas+1)+(columnas+1) líneas");

        // Contadores que usa el aviso de memoria.
        check(flatLineCount(zeroZero) == 0 && flatLineCount(zeroRows) == 0 &&
                  flatLineCount(zeroCols) == 0, "flatLineCount = 0 si falta alguna dimensión");
        check(flatLineCount(normal) == 26, "flatLineCount(12x12) = 26");
    }

    // --- CUADRÍCULAS GIGANTES (hasta el tope de 2e12 celdas) ---
    {
        // 1 fila x 1e12 columnas, alejada: el paso debe crecer sin techo viejo.
        const Grid strip{1, k1e12};
        const Origin atCenter{static_cast<double>(k1e12) * 0.5, 0.5};
        const auto geo = buildLodGeometry(strip, 1e9, atCenter);
        check(geo.step == 2e10, "1x1e12 con upp=1e9 -> paso 2e10 (sin cortarse en 1e9)");
        const long long lines =
            (static_cast<long long>(geo.minor.size()) + static_cast<long long>(geo.major.size()) +
             static_cast<long long>(geo.super.size())) /
            4;
        check(lines <= 70, "1x1e12 decimada: ~52 lineas, no billones");
        checkInvariants(strip, 1e9, atCenter, "strip 1x1e12 alejado");
        checkInvariants(strip, 1e7, atCenter, "strip 1x1e12 mas cerca (paso 2e8)");

        // En modo plano esa misma franja tendria 1e12 lineas: es lo que avisa la app.
        check(flatLineCount(strip) == k1e12 + 3, "plano 1x1e12 = 1e12+3 lineas (=> aviso)");
        check(flatLineCount(strip) > kFlatWarnLines, "y por tanto supera el umbral de aviso");
    }

    // --- invariantes globales en un barrido de zoom y origenes ---
    checkInvariants(Grid{1, 1}, 0.02, none, "1x1");
    checkInvariants(Grid{5, 8}, 1.0, none, "5x8 medio zoom");
    checkInvariants(Grid{37, 51}, 3.33, none, "37x51 alejado");
    checkInvariants(Grid{1000, 1500}, 0.01, none, "grande acercado");
    checkInvariants(Grid{1000, 1500}, 0.01, Origin{500.0, 700.0}, "grande con origen en la camara");
    checkInvariants(Grid{100, 100}, 1e6, Origin{50.0, 50.0}, "100x100 ultra alejado (paso 2e7)");

    if (failures != 0) {
        std::printf("test_gridlod: %d fallo(s) (tras %d asserts)\n", failures,
                    static_cast<int>(assertSites.size()));
        return 1;
    }
    std::printf("test_gridlod: OK (%d asserts)\n", static_cast<int>(assertSites.size()));
    return 0;
}
