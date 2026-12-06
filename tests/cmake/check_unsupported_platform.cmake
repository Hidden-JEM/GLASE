# Configure GLASE for macOS from any host with system fonts enabled and check
# that it fails with the documented message before probing a compiler or
# platform package. Needs no Mac or Apple SDK.
#
#   cmake -DBINARY_DIR=build/darwin-check -P tests/cmake/check_unsupported_platform.cmake
#
# Optional: -DGENERATOR=Ninja

cmake_minimum_required(VERSION 3.27)

get_filename_component(source_dir "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
if(NOT BINARY_DIR)
    set(BINARY_DIR "${CMAKE_CURRENT_BINARY_DIR}/glase-darwin-check")
endif()
set(expected "GLASE system fonts are supported on Windows and Linux. Forks are welcome to add support for other platforms.")

# Each case is a project and the options that explicitly enable system fonts.
# The GUI workbench always uses system fonts.
set(case_names library demo workbench)
set(case_library_source "${source_dir}")
set(case_library -DGLASE_ENABLE_SYSTEM_FONTS=ON -DGLASE_BUILD_EXAMPLES=OFF)
set(case_demo_source "${source_dir}")
set(case_demo -DGLASE_BUILD_SYSTEM_FONT_DEMO=ON)
set(case_workbench_source "${source_dir}/tests/gui")
set(case_workbench)

set(generator_args)
if(GENERATOR)
    set(generator_args -G "${GENERATOR}")
endif()

set(failures 0)
foreach(name IN LISTS case_names)
    set(binary "${BINARY_DIR}/${name}")
    file(REMOVE_RECURSE "${binary}")
    execute_process(
        COMMAND "${CMAKE_COMMAND}" -S "${case_${name}_source}" -B "${binary}" ${generator_args}
                -DCMAKE_SYSTEM_NAME=Darwin ${case_${name}}
        RESULT_VARIABLE result
        OUTPUT_VARIABLE output
        ERROR_VARIABLE output)
    # CMake wraps long messages; compare with whitespace collapsed.
    string(REGEX REPLACE "[ \t\r\n]+" " " flat "${output}")
    set(problems)
    if(result EQUAL 0)
        list(APPEND problems "configure succeeded")
    endif()
    string(FIND "${flat}" "${expected}" at)
    if(at EQUAL -1)
        list(APPEND problems "missing the expected diagnostic")
    endif()
    foreach(probe IN ITEMS "compiler identification" "Check for working"
                           "Fontconfig" "Freetype" "OpenGL" "glfw")
        string(FIND "${flat}" "${probe}" at)
        if(NOT at EQUAL -1)
            list(APPEND problems "probed '${probe}' before failing")
        endif()
    endforeach()
    if(problems)
        math(EXPR failures "${failures} + 1")
        list(JOIN problems "; " problems)
        message(SEND_ERROR "Darwin ${name}: ${problems}\n--- cmake output ---\n${output}")
    else()
        message(STATUS "Darwin ${name}: failed at configure with the expected diagnostic")
    endif()
endforeach()
if(failures)
    message(FATAL_ERROR "${failures} unsupported-platform case(s) failed.")
endif()
