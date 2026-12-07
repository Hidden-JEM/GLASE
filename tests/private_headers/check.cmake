# Build each private-header misuse case and require it to fail with its
# diagnostic. Run by CTest as unit.private_headers.
#
#   cmake -DBUILD_DIR=<tests build dir> -DCONFIG=<config> -DCASES=<name=regex;...> -P check.cmake

cmake_minimum_required(VERSION 3.27)

set(failures 0)
foreach(entry IN LISTS CASES)
    string(FIND "${entry}" "=" split)
    string(SUBSTRING "${entry}" 0 ${split} name)
    math(EXPR start "${split} + 1")
    string(SUBSTRING "${entry}" ${start} -1 expected)
    set(config_args)
    if(CONFIG)
        set(config_args --config "${CONFIG}")
    endif()
    execute_process(
        COMMAND "${CMAKE_COMMAND}" --build "${BUILD_DIR}" ${config_args}
                --target glase_private_header_${name}
        RESULT_VARIABLE result
        OUTPUT_VARIABLE output
        ERROR_VARIABLE output)
    if(result EQUAL 0)
        message(SEND_ERROR "${name}: compiled, but it must fail")
        math(EXPR failures "${failures} + 1")
    elseif(NOT output MATCHES "${expected}")
        message(SEND_ERROR "${name}: failed without the diagnostic '${expected}'\n${output}")
        math(EXPR failures "${failures} + 1")
    else()
        message(STATUS "PASS ${name}: ${expected}")
    endif()
endforeach()
if(failures)
    message(FATAL_ERROR "${failures} private-header case(s) failed")
endif()
