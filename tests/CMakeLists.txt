# Qt runtime directory (derived from the Qt6 package location: <prefix>/lib/cmake/Qt6).
get_filename_component(MS_QT_BIN_DIR "${Qt6_DIR}/../../../bin" ABSOLUTE)

# Test binaries must NOT live next to ModelShots.exe: windeployqt deploys a trimmed Qt runtime
# there (Qt6*.dll + platforms/qwindows.dll only). Windows loads DLLs from the exe folder first,
# so a test in that folder picks up the deployed Qt6Core.dll, whose plugin path is
# <build>/platforms, and fails to find qoffscreen. A separate folder makes tests use the full
# Qt from MS_QT_BIN_DIR (prepended to the inherited PATH below).
set(MS_TEST_BIN_DIR "${CMAKE_BINARY_DIR}/tests/bin")

add_executable(fake_f3d fake_f3d/main.cpp)
target_link_libraries(fake_f3d PRIVATE Qt6::Core Qt6::Gui)
set_target_properties(fake_f3d PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${MS_TEST_BIN_DIR}")

function(ms_add_test name)
    cmake_parse_arguments(ARG "" "TIMEOUT" "" ${ARGN})
    if(NOT ARG_TIMEOUT)
        set(ARG_TIMEOUT 120)
    endif()
    # resources.qrc carries the built-in help page that HelpDialog loads from ":/help/help_ru.html".
    add_executable(${name} ${name}.cpp testmodels.h ${CMAKE_SOURCE_DIR}/res/resources.qrc)
    target_link_libraries(${name} PRIVATE modelshots_core Qt6::Test)
    target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_compile_definitions(${name} PRIVATE "FAKE_F3D_PATH=\"$<TARGET_FILE:fake_f3d>\"")
    add_dependencies(${name} fake_f3d)
    set_target_properties(${name} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${MS_TEST_BIN_DIR}")
    add_test(NAME ${name} COMMAND ${name})
    set_tests_properties(${name} PROPERTIES
        TIMEOUT ${ARG_TIMEOUT}
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:${MS_QT_BIN_DIR};QT_QPA_PLATFORM=set:offscreen")
endfunction()

ms_add_test(test_viewpresets)
ms_add_test(test_modelformats)
ms_add_test(test_camerastate)
ms_add_test(test_modelbounds)
ms_add_test(test_config)
target_compile_definitions(test_config PRIVATE
    "MS_CONFIG_EXAMPLE=\"${CMAKE_SOURCE_DIR}/config.ini.example\"")
ms_add_test(test_f3dlocator)
ms_add_test(test_renderjob)
ms_add_test(test_mainwindow)
ms_add_test(test_language)
target_compile_definitions(test_language PRIVATE
    "MS_TS_FILE=\"${CMAKE_SOURCE_DIR}/translations/modelshots_en.ts\""
    "MS_SRC_DIR=\"${CMAKE_SOURCE_DIR}/src\""
    "MS_LUPDATE=\"$<TARGET_FILE:Qt6::lupdate>\"")
ms_add_test(test_real_f3d TIMEOUT 600)
# test_real_f3d exits with 77 when MODELSHOTS_F3D is not set: ctest shows it as skipped.
set_tests_properties(test_real_f3d PROPERTIES SKIP_RETURN_CODE 77)

# Geometry/scale measurement of the real renders (needs Python + Pillow, MODELSHOTS_F3D).
find_package(Python3 COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
    set(MS_REAL_RENDER_DIR "${CMAKE_BINARY_DIR}/real_renders")
    set_tests_properties(test_real_f3d PROPERTIES
        ENVIRONMENT "MODELSHOTS_KEEP_DIR=${MS_REAL_RENDER_DIR}"
        FIXTURES_SETUP real_renders)
    add_test(NAME check_real_renders
        COMMAND ${Python3_EXECUTABLE} "${CMAKE_SOURCE_DIR}/tools/run_real_checks.py"
                "${MS_REAL_RENDER_DIR}")
    set_tests_properties(check_real_renders PROPERTIES
        FIXTURES_REQUIRED real_renders
        SKIP_RETURN_CODE 77
        TIMEOUT 300)
endif()
