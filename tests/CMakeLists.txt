cmake_minimum_required(VERSION 3.27)
project(glase_tests LANGUAGES C)

# Standalone test project. The root CMakeLists.txt is unchanged.
#
#   cmake -S tests -B build/tests \
#     -DGLASE_CLAY_INCLUDE_DIR=/path/to/clay-include \
#     -DGLASE_GLAD_INCLUDE_DIR=/path/to/glad-include
#   cmake --build build/tests
#   ctest --test-dir build/tests --output-on-failure
#
# Unit tests need only Clay and the GLAD header: they replace GLAD's function
# pointers with a recording fake and run without a GPU or window. Render and
# system font tests need GLFW and an OpenGL 3.3 core context; on a headless
# Linux machine run ctest under xvfb-run. Without a display they report as
# skipped.

option(GLASE_TEST_RENDER "Build the OpenGL pixel and state tests (needs GLFW)" ON)
option(GLASE_TEST_SYSTEM_FONT "Build the system font tests (Linux: Fontconfig and FreeType; Windows: GDI)" ON)
option(GLASE_TEST_SANITIZE "Build unit tests with AddressSanitizer and UndefinedBehaviorSanitizer" ON)

find_path(GLASE_CLAY_INCLUDE_DIR NAMES clay.h
    HINTS "${CMAKE_CURRENT_SOURCE_DIR}/../include/third_party/clay/v0.14" REQUIRED)
find_path(GLASE_GLAD_INCLUDE_DIR NAMES glad/gl.h REQUIRED)

enable_testing()

function(glase_test_target name source)
    add_executable(${name} ${source})
    set_target_properties(${name} PROPERTIES
        C_STANDARD 99 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)
    target_include_directories(${name} PRIVATE ../include)
    target_include_directories(${name} SYSTEM PRIVATE
        "${GLASE_CLAY_INCLUDE_DIR}" "${GLASE_GLAD_INCLUDE_DIR}")
    if(MSVC)
        target_compile_options(${name} PRIVATE /W4)
    else()
        target_compile_options(${name} PRIVATE -Wall -Wextra -Wpedantic)
        target_link_libraries(${name} PRIVATE m)
    endif()
endfunction()

# ---- Unit tests (no GPU) ------------------------------------------------------
foreach(test utf8 measure api draw)
    glase_test_target(glase_test_${test} unit/test_${test}.c)
    if(GLASE_TEST_SANITIZE AND NOT MSVC)
        target_compile_options(glase_test_${test} PRIVATE
            -fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer)
        target_link_options(glase_test_${test} PRIVATE -fsanitize=address,undefined)
    endif()
    add_test(NAME unit.${test} COMMAND glase_test_${test})
    set_tests_properties(unit.${test} PROPERTIES LABELS unit)
endforeach()

# System font glyph extraction runs each platform's font backend without a GPU.
if(GLASE_TEST_SYSTEM_FONT AND (WIN32 OR CMAKE_SYSTEM_NAME STREQUAL "Linux"))
    glase_test_target(glase_test_system_glyphs unit/test_system_glyphs.c)
    if(WIN32)
        target_link_libraries(glase_test_system_glyphs PRIVATE user32 gdi32)
    else()
        find_package(Fontconfig REQUIRED)
        find_package(Freetype REQUIRED)
        target_link_libraries(glase_test_system_glyphs PRIVATE
            Fontconfig::Fontconfig Freetype::Freetype)
    endif()
    add_test(NAME unit.system_glyphs COMMAND glase_test_system_glyphs)
    set_tests_properties(unit.system_glyphs PROPERTIES LABELS unit SKIP_RETURN_CODE 77)
endif()

# ---- OpenGL tests -------------------------------------------------------------
if(GLASE_TEST_RENDER OR GLASE_TEST_SYSTEM_FONT)
    find_package(OpenGL REQUIRED)
    find_package(glfw3 3.3 REQUIRED)
endif()

if(GLASE_TEST_RENDER)
    glase_test_target(glase_test_render render/test_render.c)
    target_link_libraries(glase_test_render PRIVATE OpenGL::GL glfw)
    add_test(NAME render.pixels COMMAND glase_test_render)
    set_tests_properties(render.pixels PROPERTIES LABELS render SKIP_RETURN_CODE 77)
endif()

if(GLASE_TEST_SYSTEM_FONT AND (WIN32 OR CMAKE_SYSTEM_NAME STREQUAL "Linux"))
    glase_test_target(glase_test_system_font system_font/test_system_font.c)
    target_link_libraries(glase_test_system_font PRIVATE OpenGL::GL glfw)
    if(WIN32)
        target_link_libraries(glase_test_system_font PRIVATE user32 gdi32)
    else()
        find_package(Fontconfig REQUIRED)
        find_package(Freetype REQUIRED)
        target_compile_definitions(glase_test_system_font PRIVATE _POSIX_C_SOURCE=200809L)
        target_link_libraries(glase_test_system_font PRIVATE
            Fontconfig::Fontconfig Freetype::Freetype)
    endif()
    add_test(NAME render.system_font COMMAND glase_test_system_font)
    set_tests_properties(render.system_font PROPERTIES LABELS render SKIP_RETURN_CODE 77)
endif()
