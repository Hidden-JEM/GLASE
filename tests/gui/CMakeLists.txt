cmake_minimum_required(VERSION 3.27)
# The workbench always uses system fonts. Check the platform before
# enabling languages so an unsupported one fails before any probing.
project(glase_gui_tests LANGUAGES NONE)
include("${CMAKE_CURRENT_SOURCE_DIR}/../../cmake/GlaseSystemFont.cmake")
glase_require_system_font_platform()
enable_language(C)
enable_language(CXX)

find_package(OpenGL REQUIRED)
find_package(glfw3 3.3 REQUIRED)
find_path(GLASE_CLAY_INCLUDE_DIR NAMES clay.h REQUIRED)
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
glase_link_system_font_libraries(glase_gui_tests PRIVATE)
if(MSVC)
    target_compile_options(glase_gui_tests PRIVATE /W4)
else()
    target_compile_options(glase_gui_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()
