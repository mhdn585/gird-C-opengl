# ramview: monitor de consumo de RAM por proceso (PSS) leyendo /proc.
# Subproyecto INDEPENDIENTE: el CMakeLists de la raíz (grid2d) no lo ve ni él
# ve la raíz. Sin OpenGL, sin GLFW, sin dependencias externas.

cmake_minimum_required(VERSION 3.16)
project(ramview VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Tipo de build" FORCE)
endif()

add_compile_options(-Wall -Wextra -Wpedantic -Werror)

# ---------------------------------------------------------------------------
# Núcleo: parseo puro de textos de /proc + escáner + informe de consola.
# Todo testeable sin root: los tests alimentan fixtures de string en memoria.
# ---------------------------------------------------------------------------
add_library(ramview_core STATIC
    src/proc/Parse.cpp
    src/proc/ProcScanner.cpp
    src/report/ConsoleReport.cpp
)
target_include_directories(ramview_core PUBLIC src)

# ---------------------------------------------------------------------------
# Ejecutable: check de root + escaneo de /proc real + informe.
# ---------------------------------------------------------------------------
add_executable(ramview src/main.cpp)
target_link_libraries(ramview PRIVATE ramview_core)

enable_testing()
add_subdirectory(tests)
