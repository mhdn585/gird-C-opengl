#pragma once

#include <string_view>

namespace scene {

/// Como se genera la geometria de la cuadrícula durante una sesión.
///
/// Se decide en el menu, ANTES de crear la ventana, y no cambia mientras la
/// sesion dura.
enum class LodMode {
    Flat,     ///< Sin LOD: una linea por celda, geometria estatica (todo blanco).
    Adaptive, ///< LOD: decimacion por paso "bonito" y 3 niveles de brillo.
};

/// Nombre largo, para mensajes de terminal.
constexpr std::string_view displayName(LodMode mode) noexcept {
    return mode == LodMode::Adaptive ? "adaptativo (LOD)" : "plana (sin LOD)";
}

/// Nombre corto, para el titulo de la ventana.
constexpr std::string_view titleName(LodMode mode) noexcept {
    return mode == LodMode::Adaptive ? "on" : "off";
}

} // namespace scene
