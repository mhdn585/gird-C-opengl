# Tests de la lógica pura (ramview_core + ramview_proc): sin OpenGL, sin
# ventana, sin root. Se ejecutan con: ctest --test-dir build --output-on-failure

add_executable(test_grid test_grid.cpp)
target_link_libraries(test_grid PRIVATE ramview_core)
add_test(NAME grid COMMAND test_grid)

add_executable(test_gridlod test_gridlod.cpp)
target_link_libraries(test_gridlod PRIVATE ramview_core)
add_test(NAME gridlod COMMAND test_gridlod)

add_executable(test_camera test_camera.cpp)
target_link_libraries(test_camera PRIVATE ramview_core)
add_test(NAME camera COMMAND test_camera)

# --- ramview: layout RAM -> celdas (logica pura, fase GUI del proyecto) ---
add_executable(test_ramlayout test_ramlayout.cpp)
target_link_libraries(test_ramlayout PRIVATE ramview_core)
add_test(NAME ram_layout COMMAND test_ramlayout)

add_executable(test_units test_units.cpp)
target_link_libraries(test_units PRIVATE ramview_core)
add_test(NAME units COMMAND test_units)

add_executable(test_heatmap test_heatmap.cpp)
target_link_libraries(test_heatmap PRIVATE ramview_core)
add_test(NAME heatmap COMMAND test_heatmap)

add_executable(test_fillrects test_fillrects.cpp)
target_link_libraries(test_fillrects PRIVATE ramview_core)
add_test(NAME fillrects COMMAND test_fillrects)

add_executable(test_fillgeom test_fillgeom.cpp)
target_link_libraries(test_fillgeom PRIVATE ramview_core)
add_test(NAME fillgeom COMMAND test_fillgeom)

# --- 3D integrado: matematicas de matrices y rotacion por arrastre (ports de
#     las suites de ramview-3D-test, que sigue testeando aislado) ---
add_executable(test_mat test_mat.cpp)
target_link_libraries(test_mat PRIVATE ramview_core)
add_test(NAME mat4 COMMAND test_mat)

add_executable(test_rotacion test_rotacion.cpp)
target_link_libraries(test_rotacion PRIVATE ramview_core)
add_test(NAME rotacion COMMAND test_rotacion)

# --- relieve 3D del layout: alturas por proceso, suelo y prismas (pre-tumbado) ---
add_executable(test_ram3d test_ram3d.cpp)
target_link_libraries(test_ram3d PRIVATE ramview_core)
add_test(NAME ram3d COMMAND test_ram3d)

add_executable(test_cam3d test_cam3d.cpp)
target_link_libraries(test_cam3d PRIVATE ramview_core)
add_test(NAME cam3d COMMAND test_cam3d)

add_executable(test_secuencia3d test_secuencia3d.cpp)
target_link_libraries(test_secuencia3d PRIVATE ramview_core)
add_test(NAME secuencia3d COMMAND test_secuencia3d)

# --- pipeline completo sin GUI: /proc falso -> scan -> layout -> geometria ---
add_executable(test_pipeline test_pipeline.cpp ../src/app/RamPoller.cpp)
target_link_libraries(test_pipeline PRIVATE ramview_core ramview_proc)
add_test(NAME pipeline COMMAND test_pipeline)
