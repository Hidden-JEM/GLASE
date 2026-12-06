cmake_minimum_required(VERSION 3.27)

project(glase VERSION 0.1.0 LANGUAGES C)

find_package(OpenGL REQUIRED)
find_package(glfw3 3.3 REQUIRED)
find_path(GLASE_CLAY_INCLUDE_DIR NAMES clay.h
    HINTS "${CMAKE_CURRENT_SOURCE_DIR}/include/third_party/clay/v0.14"
    REQUIRED
)
find_path(GLASE_GLAD_INCLUDE_DIR NAMES glad/gl.h REQUIRED)

add_executable(glase_demo examples/glfw_demo.c)
target_compile_features(glase_demo PRIVATE c_std_11)
target_include_directories(glase_demo PRIVATE include)
target_include_directories(glase_demo SYSTEM PRIVATE
    "${GLASE_CLAY_INCLUDE_DIR}"
    "${GLASE_GLAD_INCLUDE_DIR}"
)
target_link_libraries(glase_demo PRIVATE OpenGL::GL glfw)

if(MSVC)
    target_compile_options(glase_demo PRIVATE /W4)
else()
    target_compile_options(glase_demo PRIVATE -Wall -Wextra -Wpedantic)
endif()
