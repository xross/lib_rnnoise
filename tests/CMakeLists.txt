cmake_minimum_required(VERSION 3.21)
include($ENV{XMOS_CMAKE_PATH}/xcommon.cmake)
project(lib_rnnoise_tests)

add_subdirectory(process_file)
if(NOT BUILD_NATIVE)
    add_subdirectory(realtime)
endif()
