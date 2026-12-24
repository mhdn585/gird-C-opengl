cmake_minimum_required(VERSION 3.16)
project(ramview VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Tipo de build" FORCE)
endif()

# Dependencias del sistema (GLFW 3.x, GLEW, OpenGL) vía pkg-config.
find_package(PkgConfig REQUIRED)
pkg_check_modules(GLFW REQUIRED IMPORTED_TARGET glfw3)
pkg_check_modules(GLEW REQUIRED IMPORTED_TARGET glew)
pkg_check_modules(GL   REQUIRED IMPORTED_TARGET gl)

add_compile_options(-Wall -Wextra -Wpedantic -Werror)

# ---------------------------------------------------------------------------
# Núcleo sin OpenGL: lógica testeable con CTest (cuadrícula, cámara, LOD,
# layout RAM).
# ---------------------------------------------------------------------------
add_library(ramview_core STATIC
    src/scene/Grid.cpp
    src/scene/GridLod.cpp
    src/scene/Camera2D.cpp
    src/scene/RamLayout.cpp
    src/scene/Mat4.cpp
    src/scene/Rotacion.cpp
    src/scene/Ram3D.cpp
    src/scene/Cam3D.cpp
    src/scene/Secuencia3D.cpp
)
target_include_directories(ramview_core PUBLIC src)

# ---------------------------------------------------------------------------
# Lector de /proc: son las MISMAS fuentes del subproyecto ramview/ (fase 1 de
# consola), no una copia — una sola fuente de verdad. ramview/ sigue siendo
# construible y testeable por sí solo y nunca referencia a la raíz.
# ---------------------------------------------------------------------------
add_library(ramview_proc STATIC
    ramview/src/proc/Parse.cpp
    ramview/src/proc/ProcScanner.cpp
)
target_include_directories(ramview_proc PUBLIC ramview/src)

# ---------------------------------------------------------------------------
# Aplicación: ventana GLFW + pipeline de render OpenGL + sondeo de /proc.
# ---------------------------------------------------------------------------
add_executable(ramview
    src/main.cpp
    src/app/Application.cpp
    src/app/RamPoller.cpp
    src/app/SignalHandler.cpp
    src/render/Shader.cpp
    src/render/Renderer.cpp
)
target_link_libraries(ramview
    PRIVATE
        ramview_core
        ramview_proc
        PkgConfig::GLFW
        PkgConfig::GLEW
        PkgConfig::GL
)

enable_testing()
add_subdirectory(tests)
