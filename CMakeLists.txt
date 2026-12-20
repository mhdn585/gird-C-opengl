cmake_minimum_required(VERSION 3.16)
project(grid2d VERSION 1.0 LANGUAGES CXX)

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
# Núcleo sin OpenGL: lógica testeable con CTest (cuadrícula, cámara, CLI).
# ---------------------------------------------------------------------------
add_library(grid2d_core STATIC
    src/scene/Grid.cpp
    src/scene/GridLod.cpp
    src/scene/Camera2D.cpp
    src/scene/CellFill.cpp
    src/scene/RamLayout.cpp
    src/cli/MenuInput.cpp
)
target_include_directories(grid2d_core PUBLIC src)

# ---------------------------------------------------------------------------
# Aplicación: ventana GLFW + pipeline de render OpenGL.
# ---------------------------------------------------------------------------
add_executable(grid2d
    src/main.cpp
    src/app/Application.cpp
    src/app/SignalHandler.cpp
    src/render/Shader.cpp
    src/render/Renderer.cpp
)
target_link_libraries(grid2d
    PRIVATE
        grid2d_core
        PkgConfig::GLFW
        PkgConfig::GLEW
        PkgConfig::GL
)

enable_testing()
add_subdirectory(tests)
