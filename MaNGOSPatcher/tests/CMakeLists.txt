qt_add_executable(test_smoke test_smoke.cpp)
target_link_libraries(test_smoke PRIVATE Qt6::Test)
add_test(NAME test_smoke COMMAND test_smoke)

qt_add_executable(test_patchtable test_patchtable.cpp)
target_link_libraries(test_patchtable PRIVATE patchcore Qt6::Test)
add_test(NAME test_patchtable COMMAND test_patchtable)

qt_add_executable(test_engine test_engine.cpp)
target_link_libraries(test_engine PRIVATE patchcore Qt6::Test)
add_test(NAME test_engine COMMAND test_engine)

qt_add_executable(test_fileops test_fileops.cpp)
target_link_libraries(test_fileops PRIVATE patchcore Qt6::Test)
add_test(NAME test_fileops COMMAND test_fileops)

qt_add_executable(test_integration test_integration.cpp)
target_link_libraries(test_integration PRIVATE patchcore Qt6::Test)
add_test(NAME test_integration COMMAND test_integration)
