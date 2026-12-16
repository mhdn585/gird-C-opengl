# Tests de ramview: sin root y sin tocar /proc real (fixtures en memoria y
# un árbol /proc falso bajo /tmp). Patrón del repo: exe standalone + check().

add_executable(test_parse test_parse.cpp)
target_link_libraries(test_parse PRIVATE ramview_core)
add_test(NAME parse COMMAND test_parse)

add_executable(test_scan test_scan.cpp)
target_link_libraries(test_scan PRIVATE ramview_core)
add_test(NAME scan COMMAND test_scan)

add_executable(test_report test_report.cpp)
target_link_libraries(test_report PRIVATE ramview_core)
add_test(NAME report COMMAND test_report)
