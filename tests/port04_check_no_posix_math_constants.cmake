# PORT-04 guard: src/ must not use POSIX math constants (M_PI, M_PI_2, M_E, ...).
# Under -std=c++20 with CMAKE_CXX_EXTENSIONS OFF, MinGW-w64 <math.h> hides them
# unless _USE_MATH_DEFINES is set; use std::numbers::pi from <numbers> instead.
# Usage: cmake -DSRC_DIR=<src> -P port04_check_no_posix_math_constants.cmake
if(NOT SRC_DIR)
    message(FATAL_ERROR "SRC_DIR not set")
endif()
file(GLOB_RECURSE _files "${SRC_DIR}/*.h" "${SRC_DIR}/*.hpp" "${SRC_DIR}/*.cpp")
if(NOT _files)
    message(FATAL_ERROR "no files found under ${SRC_DIR}")
endif()
set(_bad "")
foreach(_f IN LISTS _files)
    file(STRINGS "${_f}" _hits REGEX "(^|[^A-Za-z0-9_])M_(PI|PI_2|PI_4|1_PI|2_PI|2_SQRTPI|E|LOG2E|LOG10E|LN2|LN10|SQRT2|SQRT1_2)([^A-Za-z0-9_]|$)")
    foreach(_h IN LISTS _hits)
        string(APPEND _bad "${_f}: ${_h}\n")
    endforeach()
endforeach()
if(_bad)
    message(FATAL_ERROR "PORT-04 violation: POSIX math constant in src/ (use std::numbers):\n${_bad}")
endif()
message(STATUS "PORT-04: src/ uses no POSIX math constants")
