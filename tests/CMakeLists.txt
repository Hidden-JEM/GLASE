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

find_path(GLASE_CLAY_INCLUDE_DIR NAMES clay.h REQUIRED)
find_path(GLASE_GLAD_INCLUDE_DIR NAMES glad/gl.h REQUIRED)

include("${CMAKE_CURRENT_SOURCE_DIR}/../cmake/GlaseSystemFont.cmake")
glase_system_font_platform_supported(GLASE_SYSTEM_FONT_PLATFORM)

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

# unit.api checks glase.h's version macros against the root project version.
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/../CMakeLists.txt" GLASE_PROJECT_LINE
    REGEX "^project\\(glase VERSION [0-9]+\\.[0-9]+\\.[0-9]+")
if(NOT GLASE_PROJECT_LINE MATCHES "VERSION ([0-9]+)\\.([0-9]+)\\.([0-9]+)")
    message(FATAL_ERROR "Could not read the GLASE project version from CMakeLists.txt")
endif()
target_compile_definitions(glase_test_api PRIVATE
    GLASE_EXPECTED_VERSION_MAJOR=${CMAKE_MATCH_1}
    GLASE_EXPECTED_VERSION_MINOR=${CMAKE_MATCH_2}
    GLASE_EXPECTED_VERSION_PATCH=${CMAKE_MATCH_3})

# Private headers: including one directly, or out of order, must fail at
# compile time with a clear diagnostic. Each case is a compile-only target
# outside ALL that unit.private_headers builds and expects to fail.
set(GLASE_PRIVATE_HEADER_CASES)
function(glase_private_header_case name source expected)
    set(file "${CMAKE_CURRENT_BINARY_DIR}/private_headers/${name}.c")
    file(WRITE "${file}" "${source}")
    add_library(glase_private_header_${name} OBJECT EXCLUDE_FROM_ALL "${file}")
    target_include_directories(glase_private_header_${name} PRIVATE ../include)
    target_include_directories(glase_private_header_${name} SYSTEM PRIVATE
        "${GLASE_CLAY_INCLUDE_DIR}" "${GLASE_GLAD_INCLUDE_DIR}")
    set(GLASE_PRIVATE_HEADER_CASES ${GLASE_PRIVATE_HEADER_CASES} "${name}=${expected}" PARENT_SCOPE)
endfunction()
foreach(header renderer text draw system_font system_font_linux system_font_windows)
    glase_private_header_case(direct_${header}
        "#include <glase/detail/${header}.h>\n"
        "glase/detail/${header}\\.h is private")
endforeach()
glase_private_header_case(text_before_renderer
    "#define GLASE_IMPLEMENTATION_INCLUDED\n#include <glase/detail/text.h>\n"
    "glase/detail/text\\.h requires glase/detail/renderer\\.h")
glase_private_header_case(draw_before_text
    "#define GLASE_IMPLEMENTATION_INCLUDED\n#include <glase/detail/draw.h>\n"
    "glase/detail/draw\\.h requires glase/detail/renderer\\.h and text\\.h")
glase_private_header_case(system_font_before_text
    "#define GLASE_IMPLEMENTATION_INCLUDED\n#include <glase/detail/system_font.h>\n"
    "glase/detail/system_font\\.h requires glase/detail/text\\.h")
add_test(NAME unit.private_headers
    COMMAND "${CMAKE_COMMAND}" -DBUILD_DIR=${CMAKE_CURRENT_BINARY_DIR} -DCONFIG=$<CONFIG>
            "-DCASES=${GLASE_PRIVATE_HEADER_CASES}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/private_headers/check.cmake")
set_tests_properties(unit.private_headers PROPERTIES LABELS unit)

# System font glyph extraction runs each platform's font backend without a GPU.
if(GLASE_TEST_SYSTEM_FONT AND GLASE_SYSTEM_FONT_PLATFORM)
    glase_test_target(glase_test_system_glyphs unit/test_system_glyphs.c)
    glase_link_system_font_libraries(glase_test_system_glyphs PRIVATE)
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

if(GLASE_TEST_SYSTEM_FONT AND GLASE_SYSTEM_FONT_PLATFORM)
    glase_test_target(glase_test_system_font system_font/test_system_font.c)
    target_link_libraries(glase_test_system_font PRIVATE OpenGL::GL glfw)
    glase_link_system_font_libraries(glase_test_system_font PRIVATE)
    if(NOT WIN32)
        target_compile_definitions(glase_test_system_font PRIVATE _POSIX_C_SOURCE=200809L)
    endif()
    add_test(NAME render.system_font COMMAND glase_test_system_font)
    set_tests_properties(render.system_font PROPERTIES LABELS render SKIP_RETURN_CODE 77)
endif()
