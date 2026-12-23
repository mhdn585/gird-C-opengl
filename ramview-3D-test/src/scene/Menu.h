#pragma once

#include <cstdint>
#include <iosfwd>
#include <optional>
#include <string>

namespace scene {

/// Resultado del menu de terminal: 1 = cubo clasico (demo del HTML),
/// 2 = cuadrícula N celdas extruida en columnas decrecientes.
struct SeleccionDemo {
    int opcion = 1;
    std::int64_t celdas = 0;  // solo opcion 2 (2..100)
};

/// "1" / "2" (ignorando espacios) -> valor; cualquier otra cosa -> nullopt.
[[nodiscard]] std::optional<int> parseOpcion(const std::string& linea);

/// Entero positivo en [2, 100] (ignorando espacios) -> valor. Rechaza signs,
/// decimales, notación científica, texto y rango fuera de 2..100.
[[nodiscard]] std::optional<std::int64_t> parseCeldas(const std::string& linea);

/// Menu interactivo: pregunta opcion y (si hace falta) celdas, re-preguntando
/// todo lo invalido. Devuelve nullopt SOLO por EOF sin seleccion (stdin
/// cerrado), para que main salga con error en vez de colgarse o inventar.
/// Se teste con istringstream/ostringstream (logica pura, sin tty).
[[nodiscard]] std::optional<SeleccionDemo> preguntarMenu(std::istream& in, std::ostream& out);

} // namespace scene
