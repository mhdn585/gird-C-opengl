# Tests de la lógica pura (grid2d_core): sin OpenGL, sin ventana.
# Se ejecutan con: ctest --test-dir build --output-on-failure

add_executable(test_grid test_grid.cpp)
target_link_libraries(test_grid PRIVATE grid2d_core)
add_test(NAME grid COMMAND test_grid)

add_executable(test_gridlod test_gridlod.cpp)
target_link_libraries(test_gridlod PRIVATE grid2d_core)
add_test(NAME gridlod COMMAND test_gridlod)

add_executable(test_camera test_camera.cpp)
target_link_libraries(test_camera PRIVATE grid2d_core)
add_test(NAME camera COMMAND test_camera)

add_executable(test_menu_input test_menuinput.cpp)
target_link_libraries(test_menu_input PRIVATE grid2d_core)
add_test(NAME menu_input COMMAND test_menu_input)

add_executable(test_fill test_fill.cpp)
target_link_libraries(test_fill PRIVATE grid2d_core)
add_test(NAME fill COMMAND test_fill)
