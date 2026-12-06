cmake_minimum_required(VERSION 3.27)

# Languages are enabled after the option checks below, so an unsupported
# system font request fails before any compiler or package is probed.
project(glase VERSION 0.1.0 LANGUAGES NONE)

include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/GlaseSystemFont.cmake")

option(GLASE_BUILD_EXAMPLES "Build the GLFW demo" ${PROJECT_IS_TOP_LEVEL})
option(GLASE_BUILD_SYSTEM_FONT_DEMO "Build the system font integration example" OFF)
option(GLASE_ENABLE_SYSTEM_FONTS "Add the glase::system_font target" OFF)

# The system font demo needs glase::system_font.
set(GLASE_SYSTEM_FONT_TARGET ${GLASE_ENABLE_SYSTEM_FONTS})
if(GLASE_BUILD_SYSTEM_FONT_DEMO)
    set(GLASE_SYSTEM_FONT_TARGET ON)
endif()
if(GLASE_SYSTEM_FONT_TARGET)
    glase_require_system_font_platform()
endif()

enable_language(C)

# Hosts can supply Clay and GLAD through their own targets or include paths.
# GLASE_CLAY_INCLUDE_DIR and GLASE_GLAD_INCLUDE_DIR are optional for library
# consumers; when set, glase::glase carries them. The examples require them.
if(GLASE_BUILD_EXAMPLES OR GLASE_BUILD_SYSTEM_FONT_DEMO)
    find_path(GLASE_CLAY_INCLUDE_DIR NAMES clay.h REQUIRED)
    find_path(GLASE_GLAD_INCLUDE_DIR NAMES glad/gl.h REQUIRED)
    find_package(OpenGL REQUIRED)
    find_package(glfw3 3.3 REQUIRED)
endif()

# ---- Library targets ---------------------------------------------------------
# glase::glase: public headers. Define GLASE_IMPLEMENTATION in exactly one
# source file of the consumer. The host supplies Clay, GLAD and OpenGL.
add_library(glase INTERFACE)
add_library(glase::glase ALIAS glase)
target_include_directories(glase INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_features(glase INTERFACE c_std_99)
foreach(dir IN ITEMS GLASE_CLAY_INCLUDE_DIR GLASE_GLAD_INCLUDE_DIR)
    if(${dir})
        target_include_directories(glase SYSTEM INTERFACE "${${dir}}")
    endif()
endforeach()

# glase::system_font: glase::glase plus GLASE_ENABLE_SYSTEM_FONTS and the
# platform font libraries. Opt in with -DGLASE_ENABLE_SYSTEM_FONTS=ON
# (GLASE_BUILD_SYSTEM_FONT_DEMO=ON implies it).
if(GLASE_SYSTEM_FONT_TARGET)
    add_library(glase_system_font INTERFACE)
    add_library(glase::system_font ALIAS glase_system_font)
    target_link_libraries(glase_system_font INTERFACE glase::glase)
    target_compile_definitions(glase_system_font INTERFACE GLASE_ENABLE_SYSTEM_FONTS)
    glase_link_system_font_libraries(glase_system_font INTERFACE)
endif()

# ---- Examples ----------------------------------------------------------------
function(glase_add_example name source standard)
    add_executable(${name} ${source})
    target_compile_features(${name} PRIVATE c_std_${standard})
    target_link_libraries(${name} PRIVATE ${ARGN} OpenGL::GL glfw)
    if(MSVC)
        target_compile_options(${name} PRIVATE /W4)
    else()
        target_compile_options(${name} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endfunction()

if(GLASE_BUILD_EXAMPLES)
    glase_add_example(glase_demo examples/glfw_demo.c 11 glase::glase)
endif()

if(GLASE_BUILD_SYSTEM_FONT_DEMO)
    glase_add_example(glase_system_font_demo examples/system_font_demo.c 99 glase::system_font)
endif()
