cmake_minimum_required(VERSION 3.21)
project(ModelShots VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Qt6 6.8 REQUIRED COMPONENTS Widgets Concurrent Test)
qt_standard_project_setup()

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
    src/MainWindow.cpp
    src/MainWindow.h
    src/Theme.cpp
    src/Theme.h
)
target_include_directories(modelshots_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(modelshots_core PUBLIC Qt6::Widgets Qt6::Concurrent)

qt_add_executable(ModelShots WIN32 src/main.cpp)
target_link_libraries(ModelShots PRIVATE modelshots_core)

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
