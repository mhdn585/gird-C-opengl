#include "scene/Menu.h"

#include <istream>
#include <ostream>

namespace scene {
namespace {

std::string recortar(const std::string& s) {
    constexpr std::string_view ws = " \t\r\n";
    const auto b = s.find_first_not_of(ws);
    if (b == std::string::npos) {
        return {};
    }
    return s.substr(b, s.find_last_not_of(ws) - b + 1);
}

/// Entero decimal sin signo (longitud topada: no desborda int64 con <= 18).
bool enteroDecimal(const std::string& s, std::int64_t& out) {
    if (s.empty() || s.size() > 18) {
        return false;
    }
    std::int64_t v = 0;
    for (const char c : s) {
        if (c < '0' || c > '9') {
            return false;
        }
        v = v * 10 + (c - '0');
    }
    out = v;
    return true;
}

} // namespace

std::optional<int> parseOpcion(const std::string& linea) {
    const std::string s = recortar(linea);
    if (s == "1") {
        return 1;
    }
    if (s == "2") {
        return 2;
    }
    return std::nullopt;
}

std::optional<std::int64_t> parseCeldas(const std::string& linea) {
    std::int64_t v = 0;
    if (!enteroDecimal(recortar(linea), v)) {
        return std::nullopt;
    }
    if (v < 2 || v > 100) {
        return std::nullopt;
    }
    return v;
}

std::optional<SeleccionDemo> preguntarMenu(std::istream& in, std::ostream& out) {
    for (;;) {
        out << "ramview-3D-test — elige la demo:\n"
               "  1) Cubo clasico: un cuadrado 2D se extruye en un cubo\n"
               "  2) Cuadricula: N celdas 2D se extruyen en columnas de mayor a menor\n"
               "Opcion [1/2]: "
            << std::flush;
        std::string linea;
        if (!std::getline(in, linea)) {
            out << "(stdin cerrado: sin opcion)\n";
            return std::nullopt;
        }
        const auto opcion = parseOpcion(linea);
        if (!opcion) {
            out << "Entrada no valida: escribe 1 o 2.\n";
            continue;
        }
        SeleccionDemo sel;
        sel.opcion = *opcion;
        if (*opcion == 1) {
            return sel;
        }
        for (;;) {
            out << "Celdas de la cuadricula (entero entre 2 y 100): " << std::flush;
            if (!std::getline(in, linea)) {
                out << "(stdin cerrado: sin numero de celdas)\n";
                return std::nullopt;
            }
            const auto celdas = parseCeldas(linea);
            if (celdas) {
                sel.celdas = *celdas;
                return sel;
            }
            out << "Valor invalido: se pide un entero de 2 a 100.\n";
        }
    }
}

} // namespace scene
