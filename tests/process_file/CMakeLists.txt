cmake_minimum_required(VERSION 3.21)
include($ENV{XMOS_CMAKE_PATH}/xcommon.cmake)
project(process_file)

# Runs the frames of input.bin through lib_rnnoise and writes output.bin, on
# xcore in the simulator or on the host (-DBUILD_NATIVE=ON)

set(APP_HW_TARGET XK-EVK-XU316)
set(APP_DEPENDENT_MODULES "lib_rnnoise")
# An application can configure the library with a rnnoise_conf.h in src
set(APP_INCLUDES src)
if(BUILD_NATIVE)
    set(APP_COMPILER_FLAGS -O2 -g -Wall)
else()
    set(APP_COMPILER_FLAGS -O2 -g -Wall -report)
endif()

set(XMOS_SANDBOX_DIR ${CMAKE_CURRENT_LIST_DIR}/../../..)

XMOS_REGISTER_APP()
