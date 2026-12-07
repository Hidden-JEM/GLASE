cmake_minimum_required(VERSION 3.27)
project(glase_consumer LANGUAGES C)

# A host project that adds GLASE with add_subdirectory and supplies its own
# Clay and GLAD through targets, as an application would. It needs no GLFW,
# OpenGL library or font package unless CONSUMER_SYSTEM_FONT is ON.
#
#   cmake -S tests/cmake/consumer -B build/consumer \
#     -DCONSUMER_CLAY_DIR=/path/to/clay-include \
#     -DCONSUMER_GLAD_DIR=/path/to/glad-include
#   cmake --build build/consumer
#   ctest --test-dir build/consumer --output-on-failure

option(CONSUMER_SYSTEM_FONT "Link glase::system_font instead of glase::glase" OFF)
set(CONSUMER_CLAY_DIR "" CACHE PATH "Directory containing clay.h")
set(CONSUMER_GLAD_DIR "" CACHE PATH "Directory containing glad/gl.h")
foreach(header IN ITEMS "${CONSUMER_CLAY_DIR}/clay.h" "${CONSUMER_GLAD_DIR}/glad/gl.h")
    if(NOT EXISTS "${header}")
        message(FATAL_ERROR "Missing ${header}. Set CONSUMER_CLAY_DIR and CONSUMER_GLAD_DIR.")
    endif()
endforeach()

add_library(host_clay INTERFACE)
target_include_directories(host_clay SYSTEM INTERFACE "${CONSUMER_CLAY_DIR}")
add_library(host_glad INTERFACE)
target_include_directories(host_glad SYSTEM INTERFACE "${CONSUMER_GLAD_DIR}")

set(GLASE_ENABLE_SYSTEM_FONTS ${CONSUMER_SYSTEM_FONT})
add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/../../.." glase)

if(GLASE_BUILD_EXAMPLES)
    message(FATAL_ERROR "GLASE_BUILD_EXAMPLES must default to OFF in a subproject.")
endif()
if(CONSUMER_SYSTEM_FONT)
    set(glase_target glase::system_font)
else()
    set(glase_target glase::glase)
    if(TARGET glase::system_font)
        message(FATAL_ERROR "glase::system_font must be opt-in.")
    endif()
endif()

# main.c includes only the public API; glase_impl.c is the single
# implementation translation unit for GLASE, Clay and GLAD.
add_executable(glase_consumer main.c glase_impl.c)
set_target_properties(glase_consumer PROPERTIES
    C_STANDARD 99 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)
target_link_libraries(glase_consumer PRIVATE ${glase_target} host_clay host_glad)
if(MSVC)
    target_compile_options(glase_consumer PRIVATE /W4)
else()
    target_compile_options(glase_consumer PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()

enable_testing()
add_test(NAME cmake.consumer COMMAND glase_consumer)
