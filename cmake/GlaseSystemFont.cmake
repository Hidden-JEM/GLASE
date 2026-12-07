# Shared system font requirements for the GLASE CMake projects.
#
# GLASE's optional system font backend supports Windows (GDI) and Linux
# (Fontconfig and FreeType). Call glase_require_system_font_platform() before
# probing any platform package, so an unsupported platform fails with one
# message at configure time.

include_guard(GLOBAL)

set(GLASE_SYSTEM_FONT_UNSUPPORTED_MESSAGE
    "GLASE system fonts are supported on Windows and Linux. Forks are welcome to add support for other platforms.")

function(glase_system_font_platform_supported out_var)
    if(CMAKE_SYSTEM_NAME STREQUAL "Windows" OR CMAKE_SYSTEM_NAME STREQUAL "Linux")
        set(${out_var} TRUE PARENT_SCOPE)
    else()
        set(${out_var} FALSE PARENT_SCOPE)
    endif()
endfunction()

function(glase_require_system_font_platform)
    glase_system_font_platform_supported(supported)
    if(NOT supported)
        message(FATAL_ERROR "${GLASE_SYSTEM_FONT_UNSUPPORTED_MESSAGE}")
    endif()
endfunction()

# Link the platform font libraries to <target> with the given scope
# (PRIVATE, PUBLIC or INTERFACE).
function(glase_link_system_font_libraries target scope)
    glase_require_system_font_platform()
    if(CMAKE_SYSTEM_NAME STREQUAL "Windows")
        target_link_libraries(${target} ${scope} user32 gdi32)
    else()
        find_package(Fontconfig REQUIRED)
        find_package(Freetype REQUIRED)
        target_link_libraries(${target} ${scope} Fontconfig::Fontconfig Freetype::Freetype)
    endif()
endfunction()
