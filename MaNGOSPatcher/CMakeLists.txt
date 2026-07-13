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
#   cmake --install <build-dir> --config RelWithDebInfo
# (or build the INSTALL target) to drop MaNGOSPatcher.exe plus its full Qt
# runtime (Qt6*.dll + platforms/ and the other plugin folders) into the install
# prefix. Copy that folder as-is into your WoW directory to run the patcher.
#
# Default prefix: "MaNGOSPatcher_install" alongside the build folder, e.g. a
# build dir at .../MaNGOSPatcher_build installs to .../MaNGOSPatcher_install, so
# no --prefix is needed. Override with -DCMAKE_INSTALL_PREFIX=<dir> at configure
# time, or --prefix <dir> at install time.
if(CMAKE_INSTALL_PREFIX_INITIALIZED_TO_DEFAULT)
    get_filename_component(_mp_build_parent "${CMAKE_BINARY_DIR}" DIRECTORY)
    set(CMAKE_INSTALL_PREFIX "${_mp_build_parent}/MaNGOSPatcher_install"
        CACHE PATH "Where 'cmake --install' deploys the app" FORCE)
endif()

install(TARGETS MaNGOSPatcher RUNTIME DESTINATION .)

# Deploy the Qt runtime FLAT next to the installed exe -- Qt6*.dll plus the
# platforms/ and other plugin folders directly under the prefix -- so the
# install folder matches the build-tree layout and can be dropped straight into
# the WoW directory and run. (qt_generate_deploy_app_script uses Qt's bin/ +
# plugins/ install layout, which assumes the exe lives in bin/; our exe is at
# the prefix root, so we run windeployqt on it directly instead.)
# This is a plain Fusion-styled Widgets app: no OpenGL, no Direct3D/RHI, no
# networking, no SVG or image loading. Trim windeployqt to the minimal runtime
# so the install folder stays small and flat:
#   --no-opengl-sw           drop opengl32sw.dll (~20 MB software GL fallback)
#   --no-system-d3d-compiler drop D3Dcompiler_47.dll
#   --skip-plugin-types ...  drop every plugin folder except platforms/, which
#                            also stops Qt6Network/Qt6Svg being pulled in
# The D3D12 RHI shader compilers (dxcompiler.dll/dxil.dll) have no skip flag, so
# they are deleted afterwards. Net result: MaNGOSPatcher.exe, Qt6Core/Gui/
# Widgets.dll, icuuc.dll, and platforms/qwindows.dll.
if(WINDEPLOYQT_EXE)
    install(CODE "
        message(STATUS \"Deploying Qt runtime into \${CMAKE_INSTALL_PREFIX}\")
        execute_process(
            COMMAND \"${WINDEPLOYQT_EXE}\"
                    --no-translations --no-compiler-runtime
                    --no-opengl-sw --no-system-d3d-compiler
                    --skip-plugin-types generic,iconengines,imageformats,networkinformation,tls,styles
                    \"\${CMAKE_INSTALL_PREFIX}/MaNGOSPatcher.exe\"
            RESULT_VARIABLE _mp_deploy_result)
        if(NOT _mp_deploy_result EQUAL 0)
            message(FATAL_ERROR \"windeployqt failed with exit code \${_mp_deploy_result}\")
        endif()
        file(REMOVE
            \"\${CMAKE_INSTALL_PREFIX}/dxcompiler.dll\"
            \"\${CMAKE_INSTALL_PREFIX}/dxil.dll\"
            \"\${CMAKE_INSTALL_PREFIX}/opengl32sw.dll\"
            \"\${CMAKE_INSTALL_PREFIX}/D3Dcompiler_47.dll\")
    ")
endif()

# Run the install automatically at the end of every build of the app, so the
# deployable folder (CMAKE_INSTALL_PREFIX, default .../MaNGOSPatcher_install) is
# always refreshed without a separate step — the same net effect as the server
# cores' INSTALL step running as part of the build. You can still install
# manually with `cmake --install <build>` or by building the INSTALL project.
# --config is only meaningful for multi-config generators (Visual Studio, which
# is what we ship with). On a single-config generator (e.g. Ninja) $<CONFIG> is
# empty and `cmake --install --config` with no value fails, so add the flag only
# when the generator is multi-config.
set(_mp_install_cmd "${CMAKE_COMMAND}" --install "${CMAKE_BINARY_DIR}")
if(CMAKE_CONFIGURATION_TYPES)
    list(APPEND _mp_install_cmd --config $<CONFIG>)
endif()
add_custom_command(TARGET MaNGOSPatcher POST_BUILD
    COMMAND ${_mp_install_cmd}
    COMMENT "Installing MaNGOSPatcher to ${CMAKE_INSTALL_PREFIX}")
