cmake_minimum_required(VERSION 3.27)
project(glase_gui_tests LANGUAGES C CXX)

find_package(OpenGL REQUIRED)
find_package(glfw3 3.3 REQUIRED)
find_path(GLASE_CLAY_INCLUDE_DIR NAMES clay.h
    HINTS "${CMAKE_CURRENT_SOURCE_DIR}/../../include/third_party/clay/v0.14" REQUIRED)
find_path(GLASE_GLAD_INCLUDE_DIR NAMES glad/gl.h REQUIRED)

add_executable(glase_gui_tests workbench.c model.cpp)
set_target_properties(glase_gui_tests PROPERTIES
    C_STANDARD 99 C_STANDARD_REQUIRED YES C_EXTENSIONS NO
    CXX_STANDARD 11 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO)
target_include_directories(glase_gui_tests PRIVATE ../../include)
target_include_directories(glase_gui_tests SYSTEM PRIVATE
    "${GLASE_CLAY_INCLUDE_DIR}" "${GLASE_GLAD_INCLUDE_DIR}")
target_link_libraries(glase_gui_tests PRIVATE OpenGL::GL glfw)
target_compile_definitions(glase_gui_tests PRIVATE GLASE_ENABLE_SYSTEM_FONTS)
if(WIN32)
    target_link_libraries(glase_gui_tests PRIVATE user32 gdi32)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    find_package(Fontconfig REQUIRED)
    find_package(Freetype REQUIRED)
    target_link_libraries(glase_gui_tests PRIVATE Fontconfig::Fontconfig Freetype::Freetype)
else()
    message(FATAL_ERROR "Workbench system fonts are supported on Windows and Linux.")
endif()
if(MSVC)
    target_compile_options(glase_gui_tests PRIVATE /W4)
else()
    target_compile_options(glase_gui_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()
