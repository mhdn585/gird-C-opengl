# ramview-3D-test: port a C++/OpenGL de la demo HTML '2d>3d/cubo2d-a-3d.html'
# (cuadrado 2D -> mundo 3D -> cubo). Subproyecto INDEPENDIENTE y autocontenido
# (patron de grid2d/ y ramview/): la raiz no lo ve ni el ve a la raiz.

cmake_minimum_required(VERSION 3.16)
project(ramview-3D-test VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Tipo de build" FORCE)
endif()

# Dependencias del sistema via pkg-config (mismas que la raiz).
find_package(PkgConfig REQUIRED)
pkg_check_modules(GLFW REQUIRED IMPORTED_TARGET glfw3)
pkg_check_modules(GLEW REQUIRED IMPORTED_TARGET glew)
pkg_check_modules(GL   REQUIRED IMPORTED_TARGET gl)

add_compile_options(-Wall -Wextra -Wpedantic -Werror)

# ---------------------------------------------------------------------------
# Logica pura (matematicas 3D, poses, secuencia, rotacion por arrastre,
# geometria de aristas): sin OpenGL ni GLFW => testeable headless.
# ---------------------------------------------------------------------------
add_library(cubo3d_scene STATIC
    src/scene/Mat4.cpp
    src/scene/CamPose.cpp
    src/scene/Geometria.cpp
    src/scene/Cuadricula.cpp
    src/scene/Menu.cpp
    src/scene/Secuencia.cpp
    src/scene/Rotacion.cpp
)
target_include_directories(cubo3d_scene PUBLIC src)

# ---------------------------------------------------------------------------
# Aplicacion: ventana GLFW + lineas GL_LINES + boton/pildora como quad.
# ---------------------------------------------------------------------------
add_executable(ramview-3D-test
    src/main.cpp
    src/render/ShaderGL.cpp
    src/render/RenderGL.cpp
)
target_link_libraries(ramview-3D-test
    PRIVATE
        cubo3d_scene
        PkgConfig::GLFW
        PkgConfig::GLEW
        PkgConfig::GL
)

enable_testing()
add_subdirectory(tests)
