#include <cmath>
#include <cstdint>
#include <cstdio>
#include <set>
#include <source_location>
#include <string>
#include <string_view>
#include <vector>

#include "cli/MenuInput.h"
#include "scene/Camera2D.h"
#include "scene/CellFill.h"

namespace {

int failures = 0;

/// Aserciones ejecutadas, deduplicadas por linea de codigo (un check() en un bucle
/// cuenta 1, no por iteracion).
std::set<int> assertSites;

void check(bool condition, const char* what,
           std::source_location loc = std::source_location::current()) {
    assertSites.insert(loc.line());
    if (!condition) {
        ++failures;
        std::printf("FALLO: %s\n", what);
    }
}

void checkFillAnswer(std::string_view text, cli::FillAnswer expected, const char* what,
                     std::source_location loc = std::source_location::current()) {
    assertSites.insert(loc.line());
    if (cli::parseFillAnswer(text) != expected) {
        ++failures;
        std::printf("FALLO: parseFillAnswer(\"%s\") != %s\n", std::string(text).c_str(), what);
    }
}

void checkMethod(std::string_view text, cli::FillMethodAnswer expected, const char* what,
                 std::source_location loc = std::source_location::current()) {
    assertSites.insert(loc.line());
    if (cli::parseFillMethod(text) != expected) {
        ++failures;
        std::printf("FALLO: parseFillMethod(\"%s\") != %s\n", std::string(text).c_str(), what);
    }
}

} // namespace

int main() {
    using cli::MenuInput;

    // --- parseFillAnswer: s/n igual que el LOD ---
    checkFillAnswer("s", cli::FillAnswer::On, "'s' rellena");
    checkFillAnswer("Sí", cli::FillAnswer::On, "'Sí' (lowered solo toca ASCII, como LOD)");
    checkFillAnswer("  yes ", cli::FillAnswer::On, "'yes' con espacios");
    checkFillAnswer("n", cli::FillAnswer::Off, "'n' sin relleno");
    checkFillAnswer("NO", cli::FillAnswer::Off, "'NO' mayusculas");
    checkFillAnswer("q", cli::FillAnswer::Quit, "'q' sale");
    checkFillAnswer("salir", cli::FillAnswer::Quit, "'salir' sale");
    checkFillAnswer("", cli::FillAnswer::Invalid, "vacio re-pregunta");
    checkFillAnswer("quiza", cli::FillAnswer::Invalid, "ambiguo re-pregunta");
    checkFillAnswer("1", cli::FillAnswer::Invalid, "numeros no: solo s/n");

    // --- parseFillMethod: 1/2 ---
    checkMethod("1", cli::FillMethodAnswer::Click, "'1' metodo clic");
    checkMethod(" 2", cli::FillMethodAnswer::Random, "'2' metodo aleatorio");
    checkMethod("q", cli::FillMethodAnswer::Quit, "'q' sale");
    checkMethod("SALIR", cli::FillMethodAnswer::Quit, "'SALIR' sale");
    checkMethod("3", cli::FillMethodAnswer::Invalid, "'3' no es un metodo");
    checkMethod("clic", cli::FillMethodAnswer::Invalid, "texto no: solo 1/2");
    checkMethod("", cli::FillMethodAnswer::Invalid, "vacio re-pregunta");

    // --- porcentaje aceptable: 1..100 ---
    check(MenuInput::acceptablePercent(1), "1 es aceptable");
    check(MenuInput::acceptablePercent(50), "50 es aceptable");
    check(MenuInput::acceptablePercent(100), "100 es aceptable");
    check(!MenuInput::acceptablePercent(0), "0 rechazado");
    check(!MenuInput::acceptablePercent(101), "101 rechazado");
    check(!MenuInput::acceptablePercent(-7), "negativo rechazado");

    // --- ClickFillState: toggle ---
    scene::ClickFillState state;
    check(state.empty(), "estado inicial vacio");
    check(state.toggle(3, 2), "primer toggle rellena");
    check(state.filled(3, 2), "la celda queda rellena");
    check(state.size() == 1, "una celda marcada");
    check(!state.toggle(3, 2), "segundo toggle des-rellena");
    check(state.empty(), "vacio tras des-rellenar");
    check(state.toggle(1, 2) && state.toggle(2, 1), "dos celdas distintas");
    check(state.filled(1, 2) && state.filled(2, 1), "ambas rellenas");
    check(!state.filled(2, 2), "la no marcada no aparece (no se confunden pares)");
    (void)state.toggle(1, 2);
    check(!state.filled(1, 2) && state.filled(2, 1), "deshacer no afecta a las demas");
    state.clear();
    check(state.empty(), "clear vacia todo");
    check(state.toggle(0, 0), "esquina (0,0)");
    check(state.toggle(1'999'999'999'999LL, 1), "coordenada extrema 2e12-1");

    // --- randomFilled: propiedades ---
    constexpr std::uint64_t kSeed = 0x1234'5678'9ABC'DEF0ULL;
    check(scene::randomFilled(7, 9, kSeed, 100), "p=100 rellena todo");
    check(!scene::randomFilled(7, 9, kSeed, 0), "p=0 no rellena nada (defensivo)");
    check(scene::randomFilled(7, 9, kSeed, 42) == scene::randomFilled(7, 9, kSeed, 42),
          "determinismo: misma entrada, misma decision");

    // monotonia: si una celda se rellena con p, se rellena con cualquier p' > p
    bool monotona = true;
    for (std::int64_t i = 0; i < 200 && monotona; ++i) {
        bool prev = false;
        for (int p = 1; p <= 100 && monotona; ++p) {
            const bool now = scene::randomFilled(i * 37 + 5, i * 11 + 2, kSeed, p);
            monotona = monotona && (!prev || now);
            prev = now;
        }
    }
    check(monotona, "filled(p) implica filled(p+1) (umbral sobre el mismo hash)");

    // densidad: 20000 celdas al 50 % dan ~la mitad (sigma=70.7, margen ~7 sigma)
    int relleno50 = 0;
    for (std::int64_t c = 0; c < 200; ++c) {
        for (std::int64_t f = 0; f < 100; ++f) {
            if (scene::randomFilled(c, f, kSeed, 50)) {
                ++relleno50;
            }
        }
    }
    check(relleno50 > 9000 && relleno50 < 11000, "p=50 sobre 20000 cae en [9000,11000]");

    int relleno1 = 0;
    for (std::int64_t c = 0; c < 100; ++c) {
        for (std::int64_t f = 0; f < 100; ++f) {
            if (scene::randomFilled(c, f, kSeed, 1)) {
                ++relleno1;
            }
        }
    }
    check(relleno1 >= 10 && relleno1 <= 400, "p=1 es escaso (~100/10000)");

    int rellenoCerca = 0;
    for (std::int64_t c = 1'999'999'999'000LL; c < 1'999'999'999'999LL; ++c) {
        if (scene::randomFilled(c, 1, kSeed, 50)) {
            ++rellenoCerca;
        }
    }
    check(rellenoCerca > 100 && rellenoCerca < 900, "densidad tambien cerca del techo 2e12");

    // semilla distinta => patron distinto (agregado)
    int difs = 0;
    for (std::int64_t c = 0; c < 1000; ++c) {
        if (scene::randomFilled(c, 0, kSeed, 50) != scene::randomFilled(c, 0, kSeed + 1, 50)) {
            ++difs;
        }
    }
    check(difs > 100, "cambiar la semilla cambia el patron");

    // --- cellRangeFor ---
    const scene::Grid grid{5, 8}; // 5 filas, 8 columnas
    {
        const auto r = scene::cellRangeFor(grid, 0.0, 0.0, 8.0, 5.0);
        check(r.col0 == 0 && r.col1 == 7 && r.fila0 == 0 && r.fila1 == 4, "view completa");
    }
    {
        const auto r = scene::cellRangeFor(grid, 8.0, 5.0, 0.0, 0.0);
        check(r.col0 == 0 && r.col1 == 7 && r.fila0 == 0 && r.fila1 == 4, "esquinas sin ordenar");
    }
    {
        const auto r = scene::cellRangeFor(grid, 2.3, 1.1, 2.3, 1.1);
        check(r.col0 == 2 && r.col1 == 2 && r.fila0 == 1 && r.fila1 == 1, "rect angosto");
    }
    {
        const auto r = scene::cellRangeFor(grid, -3.0, -2.0, 1.0, 1.0);
        check(r.col0 == 0 && r.col1 == 0 && r.fila0 == 0 && r.fila1 == 0, "clamp esquina -inf");
    }
    {
        const auto r = scene::cellRangeFor(grid, 8.5, 0.0, 9.0, 5.0);
        check(scene::isEmpty(r), "totalmente a la derecha => vacio");
    }
    {
        const auto r = scene::cellRangeFor(grid, 8.0, 0.0, 9.0, 1.0);
        check(scene::isEmpty(r), "tocando el borde derecho exacto => vacio");
    }
    {
        const auto r = scene::cellRangeFor(grid, 0.0, 6.0, 1.0, 7.0);
        check(scene::isEmpty(r), "totalmente por encima => vacio");
    }
    {
        const scene::Grid deg{0, 0};
        check(scene::isEmpty(scene::cellRangeFor(deg, 0, 0, 10, 10)), "grid 0x0 => vacio");
    }
    {
        const scene::Grid enorme{1, 2'000'000'000'000LL};
        const auto r = scene::cellRangeFor(enorme, 1'999'999'999'996.3, 0.2,
                                           1'999'999'999'999.5, 1.0);
        check(r.col0 == 1'999'999'999'996LL && r.col1 == 1'999'999'999'999LL && r.fila0 == 0 &&
                  r.fila1 == 0,
              "indices exactos a escala 2e12");
    }

    // --- buildFillGeometry ---
    const scene::Origin origen{0.0, 0.0};

    // Click: una celda (3,2) emite exactamente dos triangulos CCW.
    scene::ClickFillState clicks;
    (void)clicks.toggle(3, 2);
    scene::FillChoice clic;
    clic.mode = scene::FillMode::Click;
    const scene::CellRange todo{0, 7, 0, 4};
    const std::vector<float> esperado = {3, 2, 4, 2, 4, 3, // v0 v1 v2
                                         3, 2, 4, 3, 3, 3}; // v0 v2 v3
    check(scene::buildFillGeometry(grid, origen, clic, clicks, todo, 1, 1.0) == esperado,
          "celda clickeada: 12 floats exactos (dos triangulos)");

    scene::ClickFillState vacioState;
    check(scene::buildFillGeometry(grid, origen, clic, vacioState, todo, 1, 1.0).empty(),
          "sin clics => sin geometria");

    {
        const scene::CellRange otraZona{0, 1, 0, 1};
        check(scene::buildFillGeometry(grid, origen, clic, clicks, otraZona, 1, 1.0).empty(),
              "culling: celda fuera del rango visible no se dibuja");
    }
    {
        const scene::Origin rebase{3.0, 2.0};
        const auto v = scene::buildFillGeometry(grid, rebase, clic, clicks, todo, 1, 1.0);
        check(v.size() == 12 && v[0] == 0.0f && v[1] == 0.0f && v[4] == 1.0f && v[5] == 1.0f,
              "rebasing: vertices relativos al origin");
    }
    {
        // Clic con stride > 1 (celda sub-pixel, upx 4.5): el quad mide upx
        // celdas == 1 px (no stride: aqui stride 5 solo españa anclas), con el
        // alto clampeado al borde de la grid (rows=5 => alto 3).
        const auto v = scene::buildFillGeometry(grid, origen, clic, clicks, todo, 5, 4.5);
        check(v.size() == 12 && v[0] == 3.0f && v[1] == 2.0f && std::fabs(v[4] - 7.5f) < 1e-4 &&
                  v[5] == 5.0f,
              "clic alejado: punto de upx celdas clampeado al borde");
    }

    // Random: con p=100 se rellena TODO el rango visible, p=0 nada, determinismo.
    scene::FillChoice rnd;
    rnd.mode = scene::FillMode::Random;
    rnd.seed = kSeed;
    {
        rnd.percent = 100;
        const scene::CellRange quad{0, 1, 0, 1}; // 2x2 = 4 celdas
        const auto v = scene::buildFillGeometry(grid, origen, rnd, vacioState, quad, 1, 1.0);
        check(v.size() == 4u * 12u, "p=100: las 4 celdas del rango, 12 floats cada una");
    }
    {
        rnd.percent = 1;
        // El estado de clics no interviene en modo random.
        const scene::CellRange celda{3, 3, 2, 2};
        const auto v = scene::buildFillGeometry(grid, origen, rnd, clicks, celda, 1, 1.0);
        const bool esperadoCelda = scene::randomFilled(3, 2, kSeed, 1);
        check(v.size() == (esperadoCelda ? 12u : 0u), "p chico: coherente con randomFilled");
    }
    {
        rnd.percent = 50;
        const scene::CellRange zona{0, 49, 0, 39};
        const auto a = scene::buildFillGeometry(grid, origen, rnd, vacioState, zona, 1, 1.0);
        const auto b = scene::buildFillGeometry(grid, origen, rnd, vacioState, zona, 1, 1.0);
        check(a == b, "misma semilla/rango => geometria identica");
        check(a.size() % 12u == 0, "multiple de triangulos completos");

        int rellenas = 0;
        for (std::int64_t c = 0; c <= 49; ++c) {
            for (std::int64_t f = 0; f <= 39; ++f) {
                rellenas += scene::randomFilled(c, f, kSeed, 50) ? 1 : 0;
            }
        }
        check(a.size() == static_cast<std::size_t>(rellenas) * 12u,
              "la geometria coincide con la decision celda a celda (stride 1)");
    }
    {
        // Antes: rango por encima del tope => "mejor nada" (pantallazo negro).
        // Ahora: el stride sube hasta que los bloques caben y se pinta TODO.
        rnd.percent = 50;
        const scene::Grid grande{2000, 2000}; // 4M celdas visibles > tope
        const scene::CellRange enorme{0, 1999, 0, 1999};
        const std::int64_t s = scene::computeFillStride(1.0, enorme, scene::FillMode::Random);
        const auto v = scene::buildFillGeometry(grande, origen, rnd, vacioState, enorme, s, 1.0);
        check(s == 2, "rango sobre el tope: el presupuesto dobla el stride (4M celdas -> 2)");
        check(!v.empty(), "rango sobre el tope: sigue pintando (no hay niebla a medias)");
        check(v.size() / 12u <= static_cast<std::size_t>(scene::kMaxFillCellsPerUpload),
              "y nunca pasa del presupuesto de la subida");
    }

    {
        scene::FillChoice ninguno;
        ninguno.mode = scene::FillMode::None;
        check(scene::buildFillGeometry(grid, origen, ninguno, clicks, todo, 1, 1.0).empty(),
              "mode None nunca genera geometria");
    }

    // --- computeFillStride: ceil continuo + doblado por presupuesto ---
    {
        const scene::CellRange chico{0, 99, 0, 49};
        check(scene::computeFillStride(0.2, chico, scene::FillMode::Random) == 1,
              "upx < 1 => stride 1 (camino exacto de siempre)");
        check(scene::computeFillStride(1.0, chico, scene::FillMode::Random) == 1,
              "upx = 1 => stride 1 (la celda ya mide 1 px)");
        check(scene::computeFillStride(1.5, chico, scene::FillMode::Random) == 2,
              "upx = 1.5 => ceil 2 ( minimo 1 px en pantalla)");
        check(scene::computeFillStride(3.0, chico, scene::FillMode::Random) == 3,
              "upx = 3 => ceil 3 exacto (no niceStep: no seria 5)");
        check(scene::computeFillStride(12.0, chico, scene::FillMode::Random) == 12,
              "upx = 12 => ceil 12 (cada punto, 1 px)");
        check(scene::computeFillStride(0.0, chico, scene::FillMode::Random) == 1,
              "upx basura => 1 (defensivo, nunca agrega sin necesidad)");
    }
    {
        // Click: coste O(clics), el presupuesto no lo limita nunca.
        const scene::CellRange enorme{0, 1'999'999'999'999LL, 0, 0};
        check(scene::computeFillStride(1.0, enorme, scene::FillMode::Click) == 1,
              "click ignora el presupuesto: solo la regla de pixeles");
        check(scene::computeFillStride(40.0, enorme, scene::FillMode::Click) == 40,
              "click con celdas sub-pixel: ceil(40) = 40 (spacing 1 px)");
    }
    {
        // Presupuesto: franja de 2e12 celdas a upx=1 => stride forzosamente
        // >= 2e12/2e6 = 1e6 para que las anclas quepan en la subida (doblado
        // puro: potencia de 2 a partir de ceil).
        const scene::CellRange franjaGigante{0, 0, 0, 1'999'999'999'999LL};
        const std::int64_t s =
            scene::computeFillStride(1.0, franjaGigante, scene::FillMode::Random);
        check(s >= 1'000'000, "franja de 2e12 celdas: stride >= 1e6 (cabida garantizada)");
        // Monotonia: alejarse nunca baja el stride.
        check(scene::computeFillStride(2.0, franjaGigante, scene::FillMode::Random) >= s,
              "stride monotono con el zoom-out");
    }
    {
        // fillQuadWidth: el ancho del punto (fuente unica de verdad, la app lo
        // usa tambien para decidir re-subidas).
        check(scene::fillQuadWidth(2.1, 3) == 2.1, "ancho == upx (1 px exactos)");
        check(scene::fillQuadWidth(0.2, 1) == 1.0,
              "celda > 1 px: se pinta la celda entera");
        check(scene::fillQuadWidth(1.0, 1) == 1.0, "upx = 1: celda exacta");
        check(scene::fillQuadWidth(5.0, 3) == 3.0,
              "stride de presupuesto > upx: ancho <= stride (nunca solapa)");
    }
    {
        scene::FillChoice d;
        d.mode = scene::FillMode::Random;
        d.seed = kSeed;
        d.percent = 100;
        const scene::Grid g12{12, 12};
        const scene::CellRange rango{0, 9, 0, 9}; // anclas 0,3,6,9 (sin clamps de borde)
        const auto v = scene::buildFillGeometry(g12, origen, d, vacioState, rango, 3, 2.1);
        check(v.size() == 16u * 12u, "p=100: un quad por ancla");
        bool anchoExacto = true;
        for (std::size_t i = 0; i + 11 < v.size(); i += 12) { // primer triangulo de cada quad
            anchoExacto = anchoExacto && std::fabs((v[i + 4] - v[i]) - 2.1f) < 1e-4;
        }
        check(anchoExacto, "cada quad mide upx celdas (1 px), no stride");

        // Clic alejado: punto de upx celdas (no bloque de stride).
        d.mode = scene::FillMode::Click;
        scene::ClickFillState unClic;
        (void)unClic.toggle(3, 2);
        const auto c = scene::buildFillGeometry(g12, origen, d, unClic, rango, 5, 2.1);
        check(c.size() == 12u && std::fabs(c[4] - 5.1f) < 1e-4 && std::fabs(c[5] - 4.1f) < 1e-4,
              "clic alejado: quad de upx x upx en la celda (3,2)");

        // Ancho fraccionario junto al borde: se clampa al mundo (grid 9x9, ancla 6).
        d.mode = scene::FillMode::Random;
        const scene::Grid g9{9, 9};
        const scene::CellRange rango9{0, 8, 0, 8};
        const auto e = scene::buildFillGeometry(g9, origen, d, vacioState, rango9, 3, 2.1);
        bool dentro = true;
        for (const float f : e) {
            dentro = dentro && f <= 9.0f + 1e-5f;
        }
        check(dentro && !e.empty(), "el ancho fraccionario se clampa al borde de la grid");
    }

    // --- Random agregado: anclas absolutas, cobertura y ancho ---
    {
        scene::FillChoice r;
        r.mode = scene::FillMode::Random;
        r.seed = kSeed;
        r.percent = 100;
        const scene::Grid g10{10, 10};
        const scene::CellRange todo10{0, 9, 0, 9};
        const auto v = scene::buildFillGeometry(g10, origen, r, vacioState, todo10, 5, 4.5);
        check(v.size() == 4u * 12u, "p=100 stride 5: 4 anclas 2x2 cubren la grid");
        bool dentro = true;
        for (const float f : v) {
            dentro = dentro && f >= 0.0f && f <= 10.0f;
        }
        check(dentro, "ningun vertice sale del mundo (clamp al borde)");
    }
    {
        scene::FillChoice r;
        r.mode = scene::FillMode::Random;
        r.seed = kSeed;
        r.percent = 100;
        const scene::Grid g10{10, 10};
        // Franja angosta DENTRO del área de una ancla lejana: con stride =
        // ceil(upx) el offset de la ancla <= stride-1 < upx, asi que el punto
        // SIEMPRE alcanza la vista: nada de huecos negros al alejar.
        const scene::CellRange franja{6, 7, 6, 7};
        const auto v = scene::buildFillGeometry(g10, origen, r, vacioState, franja, 5, 4.2);
        check(v.size() == 12u, "franja dentro de un bloque: se pinta su ancla");
        check(v[0] == 5.0f && v[1] == 5.0f && std::fabs(v[4] - 9.2f) < 1e-4,
              "ancla absoluta (5,5) con ancho upx, no dependiente del rango");
    }
    {
        scene::FillChoice r;
        r.mode = scene::FillMode::Random;
        r.seed = kSeed;
        r.percent = 50;
        const scene::Grid g100{100, 100};
        const scene::CellRange todo100{0, 99, 0, 99};
        const auto v = scene::buildFillGeometry(g100, origen, r, vacioState, todo100, 2, 1.8);
        std::size_t anclas = 0;
        for (std::int64_t c = 0; c < 100; c += 2) {
            for (std::int64_t f = 0; f < 100; f += 2) {
                anclas += scene::randomFilled(c, f, kSeed, 50) ? 1u : 0u;
            }
        }
        check(v.size() == anclas * 12u,
              "stride 2: la geometria es la decision de las anclas (densidad conservada)");

        // Estabilidad bajo pan: con stride fijo, el bloque ancla es un
        // multiple ABSOLUTO y aparece igual en rangos desplazados: el patron
        // no "baila" al arrastrar la vista.
        const auto contieneBloque = [](const std::vector<float>& v, std::int64_t col,
                                       std::int64_t fila, std::int64_t lado) {
            for (std::size_t i = 0; i + 5 < v.size(); i += 6) {
                if (v[i] == static_cast<float>(col) && v[i + 1] == static_cast<float>(fila) &&
                    v[i + 4] == static_cast<float>(col + lado)) {
                    return true;
                }
            }
            return false;
        };
        const scene::CellRange panA{0, 29, 0, 29};
        const scene::CellRange panB{4, 33, 0, 29};
        const auto a = scene::buildFillGeometry(g100, origen, r, vacioState, panA, 2, 2.0);
        const auto b = scene::buildFillGeometry(g100, origen, r, vacioState, panB, 2, 2.0);
        const bool anclaRellena = scene::randomFilled(4, 0, kSeed, 50);
        check(contieneBloque(a, 4, 0, 2) == anclaRellena &&
                  contieneBloque(b, 4, 0, 2) == anclaRellena,
              "pan con stride fijo: el ancla absoluta (4,0) sale en ambos rangos");
    }

    // --- screenToWorld: mapeo clic -> celda (el que usa el boton derecho) ---
    {
        scene::Camera2D cam;
        cam.fit(grid.worldWidth(), grid.worldHeight(), 800, 500);
        const auto centro = cam.screenToWorld(400.0, 250.0, 800, 500);
        check(centro.x == grid.worldWidth() * 0.5 && centro.y == grid.worldHeight() * 0.5,
              "centro del viewport = centro del mundo");
        const auto arriba = cam.screenToWorld(400.0, 0.0, 800, 500);
        check(arriba.y > centro.y, "Y invertida: parte de arriba = mas Y de mundo");

        // Punto concreto: fila de celda conocida bajo el cursor.
        const auto p = cam.screenToWorld(400.0, 250.0, 800, 500);
        const auto celdaCol = static_cast<std::int64_t>(std::floor(p.x));
        const auto celdaFila = static_cast<std::int64_t>(std::floor(p.y));
        check(celdaCol == 4 && celdaFila == 2, "celda bajo el centro de una 5x8 es (4,2)");
    }
    {
        // Precision a escala 1e12: el double debe devolver el mundo sin deriva.
        scene::Camera2D cam;
        const scene::Grid lejana{1, 1'000'000'000'000LL};
        cam.fit(lejana.worldWidth(), lejana.worldHeight(), 1000, 1000);
        // Zoom al maximo acercamiento posible (fit/100) para que 1 px ~ 1e7 unidades.
        for (int i = 0; i < 100; ++i) {
            cam.zoomByScroll(1.0, 500.0, 500.0, 1000, 1000);
        }
        const auto w = cam.screenToWorld(500.0, 400.0, 1000, 1000);
        const auto w2 = cam.screenToWorld(500.0, 400.0, 1000, 1000);
        check(w.x == w2.x && w.y == w2.y, "screenToWorld es determinista a escala 1e12");
        const auto c = cam.center();
        check(std::abs((w.x - c.x)) <= 200.0 * cam.unitsPerPixel() &&
                  std::abs((c.y - w.y)) <= 200.0 * cam.unitsPerPixel(),
              "screenToWorld sigue a la camara lejos del origen del mundo");
    }

    // --- semilla de sesion ---
    check(scene::makeFillSeed() != scene::makeFillSeed(), "makeFillSeed varia entre llamadas");

    if (failures != 0) {
        std::printf("test_fill: %d fallo(s) (tras %d asserts)\n", failures,
                    static_cast<int>(assertSites.size()));
        return 1;
    }
    std::printf("test_fill: OK (%d asserts)\n", static_cast<int>(assertSites.size()));
    return 0;
}
