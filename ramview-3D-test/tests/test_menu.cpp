#include <cstdio>
#include <set>
#include <source_location>
#include <sstream>
#include <string>

#include "scene/Menu.h"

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

} // namespace

int main() {
    using namespace scene;

    // --- parseOpcion: solo 1 y 2, espacios tolerados ---
    check(parseOpcion("1") == 1 && parseOpcion("2") == 2, "opciones validas");
    check(parseOpcion(" 2 ") == 2, "espacios tolerados");
    check(!parseOpcion("0") && !parseOpcion("3") && !parseOpcion("x") &&
              !parseOpcion("") && !parseOpcion("una") && !parseOpcion("1 2"),
          "basura rechazada");

    // --- parseCeldas: entero exacto en [2,100] ---
    check(parseCeldas("2") == 2 && parseCeldas("100") == 100 && parseCeldas(" 55 ") == 55,
          "extremos del rango validos");
    check(!parseCeldas("1") && !parseCeldas("0") && !parseCeldas("101") &&
              !parseCeldas("200"), "fuera de rango rechazado");
    check(!parseCeldas("-5") && !parseCeldas("+3") && !parseCeldas("12.5") &&
              !parseCeldas("1e2") && !parseCeldas("0x10") && !parseCeldas("12c") &&
              !parseCeldas("") && !parseCeldas("  "), "no-enteros rechazados");

    // --- bucle del menu con streams (sin tty) ---
    {
        std::istringstream in("1\n");
        std::ostringstream out;
        const auto sel = preguntarMenu(in, out);
        check(sel && sel->opcion == 1 && sel->celdas == 0, "opcion 1 no pide celdas");
        check(out.str().find("Celdas") == std::string::npos, "sin pregunta de celdas");
    }
    {
        std::istringstream in("2\n9\n");
        std::ostringstream out;
        const auto sel = preguntarMenu(in, out);
        check(sel && sel->opcion == 2 && sel->celdas == 9, "opcion 2 con celdas");
    }
    {
        // opcion invalida, luego 2; celdas invalidas (1, 101, 'x'), luego 42
        std::istringstream in("3\n2\n1\n101\nx\n42\n");
        std::ostringstream out;
        const auto sel = preguntarMenu(in, out);
        check(sel && sel->opcion == 2 && sel->celdas == 42, "re-pregunta hasta valores validos");
        check(out.str().find("Entrada no valida") != std::string::npos &&
                  out.str().find("Valor invalido") != std::string::npos,
              "mensajes de error visibles");
    }
    {
        std::istringstream in("");
        std::ostringstream out;
        check(!preguntarMenu(in, out), "EOF sin opcion -> nullopt");
    }
    {
        std::istringstream in("2\n");  // EOF justo al pedir celdas
        std::ostringstream out;
        check(!preguntarMenu(in, out), "EOF sin celdas -> nullopt");
    }

    if (failures != 0) {
        std::printf("test_menu: %d fallo(s) (tras %d asserts)\n", failures,
                    static_cast<int>(assertSites.size()));
        return 1;
    }
    std::printf("test_menu: OK (%d asserts)\n", static_cast<int>(assertSites.size()));
    return 0;
}
