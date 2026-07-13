qt_add_executable(test_smoke test_smoke.cpp)
target_link_libraries(test_smoke PRIVATE Qt6::Test)
add_test(NAME test_smoke COMMAND test_smoke)

qt_add_executable(test_patchtable test_patchtable.cpp)
target_link_libraries(test_patchtable PRIVATE patchcore Qt6::Test)
add_test(NAME test_patchtable COMMAND test_patchtable)
