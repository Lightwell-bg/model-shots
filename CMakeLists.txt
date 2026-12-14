cmake_minimum_required(VERSION 3.21)
project(ModelShots VERSION 1.0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Qt location: the preset only knows the author's default; QT_ROOT_DIR (set by CI and
# jurplel/install-qt-action, or by the user) takes priority when defined.
if(DEFINED ENV{QT_ROOT_DIR})
    list(PREPEND CMAKE_PREFIX_PATH "$ENV{QT_ROOT_DIR}")
endif()

find_package(Qt6 6.8 REQUIRED COMPONENTS Widgets Concurrent Test)
qt_standard_project_setup()
# qt_standard_project_setup() does not enable AUTORCC: res/resources.qrc (window icon, built-in help
# page) is only compiled into the exe and the tests when this is ON.
set(CMAKE_AUTORCC ON)

if(MSVC)
    add_compile_options(/utf-8 /W4 /permissive-)
endif()

add_library(modelshots_core STATIC
    src/ViewPresets.cpp
    src/ViewPresets.h
    src/CameraState.cpp
    src/CameraState.h
    src/ModelBounds.cpp
    src/ModelBounds.h
    src/ModelFormats.cpp
    src/ModelFormats.h
    src/RenderJob.cpp
    src/RenderJob.h
    src/AppConfig.cpp
    src/AppConfig.h
    src/F3dLocator.cpp
    src/F3dLocator.h
    src/HelpDialog.cpp
    src/HelpDialog.h
    src/HelpBadge.cpp
    src/HelpBadge.h
    src/MainWindow.cpp
    src/MainWindow.h
    src/Theme.cpp
    src/Theme.h
)
target_include_directories(modelshots_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(modelshots_core PUBLIC Qt6::Widgets Qt6::Concurrent)

# Window icon (Qt resource) and, on Windows, the exe icon + version info (VERSIONINFO).
set(MS_EXTRA_SOURCES res/resources.qrc)
if(WIN32)
    enable_language(RC)
    set(MS_ICON_PATH "${CMAKE_CURRENT_SOURCE_DIR}/res/app.ico")
    configure_file(res/app.rc.in ${CMAKE_BINARY_DIR}/app.rc @ONLY)
    list(APPEND MS_EXTRA_SOURCES ${CMAKE_BINARY_DIR}/app.rc)
endif()

qt_add_executable(ModelShots WIN32 src/main.cpp ${MS_EXTRA_SOURCES})
target_link_libraries(ModelShots PRIVATE modelshots_core)
target_compile_definitions(ModelShots PRIVATE MODELSHOTS_VERSION="${PROJECT_VERSION}")

# Copy the Qt runtime (DLLs, platform plugins) next to the exe so it starts without Qt on PATH.
option(MODELSHOTS_DEPLOY_ON_BUILD "Run windeployqt after building ModelShots (Windows)" ON)
if(WIN32 AND MODELSHOTS_DEPLOY_ON_BUILD)
    get_filename_component(MS_QT_ROOT_BIN "${Qt6_DIR}/../../../bin" ABSOLUTE)
    find_program(WINDEPLOYQT_EXECUTABLE windeployqt
        HINTS "${QT6_INSTALL_PREFIX}/bin" "${MS_QT_ROOT_BIN}")
    if(WINDEPLOYQT_EXECUTABLE)
        add_custom_command(TARGET ModelShots POST_BUILD
            COMMAND "${WINDEPLOYQT_EXECUTABLE}" --release --no-translations
                    "$<TARGET_FILE:ModelShots>"
            COMMENT "Deploying Qt runtime next to ModelShots.exe"
            VERBATIM)
    else()
        message(WARNING "windeployqt not found: ModelShots.exe will need Qt on PATH to start")
    endif()
endif()

# The exe looks for config.ini next to itself. Never overwrite the user's settings.
if(NOT EXISTS ${CMAKE_BINARY_DIR}/config.ini)
    configure_file(config.ini.example ${CMAKE_BINARY_DIR}/config.ini COPYONLY)
endif()

install(TARGETS ModelShots RUNTIME DESTINATION .)
install(FILES config.ini.example DESTINATION . RENAME config.ini)

enable_testing()
add_subdirectory(tests)
