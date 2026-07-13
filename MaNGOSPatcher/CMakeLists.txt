cmake_minimum_required(VERSION 3.21)
project(MaNGOSPatcher LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(MANGOSPATCHER_BUILD_TESTS "Build the Qt Test suites" OFF)

set(_mp_qt_components Widgets)
if(MANGOSPATCHER_BUILD_TESTS)
    list(APPEND _mp_qt_components Test)
endif()
find_package(Qt6 REQUIRED COMPONENTS ${_mp_qt_components})
qt_standard_project_setup()

add_library(patchcore STATIC src/PatchEngine.cpp src/PatchEngine.h src/PatchTable.h)
target_include_directories(patchcore PUBLIC src)
target_link_libraries(patchcore PUBLIC Qt6::Core)

add_library(patchgui STATIC src/MainWindow.cpp src/MainWindow.h)
target_include_directories(patchgui PUBLIC src)
target_link_libraries(patchgui PUBLIC patchcore Qt6::Widgets)

qt_add_executable(MaNGOSPatcher WIN32 src/main.cpp)
target_link_libraries(MaNGOSPatcher PRIVATE patchgui)

if(MANGOSPATCHER_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

# Stage the Qt runtime next to the built exe so it runs straight from the build
# tree (developer convenience, before installing).
find_program(WINDEPLOYQT_EXE windeployqt
    HINTS "${CMAKE_PREFIX_PATH}/bin" "${Qt6_DIR}/../../../bin")
if(WINDEPLOYQT_EXE)
    add_custom_command(TARGET MaNGOSPatcher POST_BUILD
        COMMAND "${WINDEPLOYQT_EXE}" --no-translations --no-compiler-runtime
                "$<TARGET_FILE:MaNGOSPatcher>"
        COMMENT "Deploying Qt runtime next to MaNGOSPatcher.exe")
endif()

# --- Install ---------------------------------------------------------------
# Like the mangos server cores' install step. After building, run
#   cmake --install <build-dir> --config RelWithDebInfo --prefix <install-dir>
# (or build the INSTALL target) to drop MaNGOSPatcher.exe plus its full Qt
# runtime (Qt6*.dll + platforms/ and the other plugin folders) into the prefix,
# e.g. E:/Mangos/WIP/Four/Patcher/MaNGOSPatcher_install. Copy that folder as-is
# into your WoW directory to run the patcher. The prefix is supplied at install
# time, so no local path is baked into the project.
install(TARGETS MaNGOSPatcher RUNTIME DESTINATION .)

qt_generate_deploy_app_script(
    TARGET MaNGOSPatcher
    OUTPUT_SCRIPT deploy_script
    NO_TRANSLATIONS
    NO_UNSUPPORTED_PLATFORM_ERROR)
install(SCRIPT "${deploy_script}")
