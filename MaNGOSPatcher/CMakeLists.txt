cmake_minimum_required(VERSION 3.21)
project(MaNGOSPatcher LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Test)
qt_standard_project_setup()

add_library(patchcore STATIC src/PatchEngine.cpp src/PatchEngine.h src/PatchTable.h)
target_include_directories(patchcore PUBLIC src)
target_link_libraries(patchcore PUBLIC Qt6::Core)

qt_add_executable(MaNGOSPatcher WIN32 src/main.cpp)
target_link_libraries(MaNGOSPatcher PRIVATE patchcore Qt6::Widgets)

enable_testing()
add_subdirectory(tests)
