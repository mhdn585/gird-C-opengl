# Tests de la logica pura del port: sin OpenGL, sin ventana.
# Ejecutar: ctest --test-dir ramview-3D-test/build --output-on-failure

add_executable(test_mat test_mat.cpp)
target_link_libraries(test_mat PRIVATE cubo3d_scene)
add_test(NAME mat4 COMMAND test_mat)

add_executable(test_pose test_pose.cpp)
target_link_libraries(test_pose PRIVATE cubo3d_scene)
add_test(NAME pose COMMAND test_pose)

add_executable(test_secuencia test_secuencia.cpp)
target_link_libraries(test_secuencia PRIVATE cubo3d_scene)
add_test(NAME secuencia COMMAND test_secuencia)

add_executable(test_rotacion test_rotacion.cpp)
target_link_libraries(test_rotacion PRIVATE cubo3d_scene)
add_test(NAME rotacion COMMAND test_rotacion)

add_executable(test_cuadricula test_cuadricula.cpp)
target_link_libraries(test_cuadricula PRIVATE cubo3d_scene)
add_test(NAME cuadricula COMMAND test_cuadricula)

add_executable(test_menu test_menu.cpp)
target_link_libraries(test_menu PRIVATE cubo3d_scene)
add_test(NAME menu COMMAND test_menu)
