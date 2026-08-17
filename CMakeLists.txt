cmake_minimum_required(VERSION 3.27)

project(gui
    VERSION 0.1.0
    LANGUAGES C
)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(OpenGL REQUIRED)
find_package(glfw3 REQUIRED)

add_executable(gui
    src/logger.c
    src/main.c
    src/renderer.c
)

target_include_directories(gui
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_include_directories(gui
    SYSTEM PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include/third_party/clay/v0.14
        ${CMAKE_CURRENT_SOURCE_DIR}/include/third_party/glfw/v3.6
        ${CMAKE_CURRENT_SOURCE_DIR}/include/third_party/glfw/v3.6/deps
)

target_compile_features(gui PRIVATE c_std_11)

target_compile_options(gui PRIVATE
    -Wall
    -Wextra
    -Wpedantic
)

target_link_libraries(gui
    PRIVATE
        OpenGL::GL
        glfw
)
