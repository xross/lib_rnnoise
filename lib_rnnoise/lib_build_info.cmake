set(LIB_NAME lib_rnnoise)
set(LIB_VERSION 0.1.0)
set(LIB_DEPENDENT_MODULES "lib_xcore_math(2.4.1)")

# RNNoise is a git submodule of this repository. Paths are relative to this
# directory.
set(LIB_RNNOISE ../third_party/rnnoise)
set(LIB_RNNOISE_ABS ${CMAKE_CURRENT_LIST_DIR}/${LIB_RNNOISE})
if(NOT EXISTS ${LIB_RNNOISE_ABS}/src/denoise.c)
    message(FATAL_ERROR "lib_rnnoise: RNNoise is missing from third_party/rnnoise. Run "
                        "\"git submodule update --init\" in the lib_rnnoise repository.")
endif()

# The application includes only the headers in api. The directories of
# RNNoise are not include directories: it has headers with names an
# application might use, such as common.h and arch.h.
set(LIB_INCLUDES api)

# The application's rnnoise_conf.h is an optional header by the name of the
# library: XCommon CMake defines __rnnoise_conf_h_exists__ where it is present.
set(LIB_OPTIONAL_HEADERS rnnoise_conf.h)

# The network (rnn.c and rnn_data.c of RNNoise) is replaced by rnn_xcore.c and
# the weights generated below. rnn_reader.c, which reads a model from a file,
# is not built.
set(LIB_C_SRCS src/rnnoise_xcore.c
               src/rnn_xcore.c
               src/pitch_xcore.c
               ${LIB_RNNOISE}/src/denoise.c
               ${LIB_RNNOISE}/src/pitch.c
               ${LIB_RNNOISE}/src/celt_lpc.c
               ${LIB_RNNOISE}/src/kiss_fft.c
               ${LIB_RNNOISE}/src/rnnoise_tables.c)

# The weights of the network in the layout of the VPU, written from rnn_data.c
# of RNNoise when the application is built
find_package(Python3 COMPONENTS Interpreter REQUIRED)
set(LIB_RNNOISE_GEN_DIR ${CMAKE_CURRENT_BINARY_DIR}/src.autogen/lib_rnnoise)
set(LIB_RNNOISE_WEIGHTS ${LIB_RNNOISE_GEN_DIR}/rnn_weights_xcore.c)
set(LIB_RNNOISE_GEN ${CMAKE_CURRENT_LIST_DIR}/../python/gen_rnn_weights.py)
file(MAKE_DIRECTORY ${LIB_RNNOISE_GEN_DIR})
add_custom_command(
    OUTPUT ${LIB_RNNOISE_WEIGHTS}
    COMMAND ${Python3_EXECUTABLE} ${LIB_RNNOISE_GEN} ${LIB_RNNOISE_ABS}/src/rnn_data.c ${LIB_RNNOISE_WEIGHTS}
    DEPENDS ${LIB_RNNOISE_GEN} ${LIB_RNNOISE_ABS}/src/rnn_data.c
    COMMENT "Generating the weights of RNNoise for the VPU"
)
file(RELATIVE_PATH LIB_RNNOISE_WEIGHTS_REL ${CMAKE_CURRENT_LIST_DIR} ${LIB_RNNOISE_WEIGHTS})
list(APPEND LIB_C_SRCS ${LIB_RNNOISE_WEIGHTS_REL})

# The sources of RNNoise include config.h where HAVE_CONFIG_H is defined: that
# of src/config, which sets the options of RNNoise for xcore. The directories
# are searched for the sources of this library only, and before any other, so
# that a header of the application with the same name is not found in place of
# one of them.
set(LIB_COMPILER_FLAGS -O3
                       -g
                       -DHAVE_CONFIG_H
                       -iquote${CMAKE_CURRENT_LIST_DIR}/src/config
                       -iquote${CMAKE_CURRENT_LIST_DIR}/src
                       -iquote${LIB_RNNOISE_ABS}/src
                       -iquote${LIB_RNNOISE_ABS}/include)

XMOS_REGISTER_MODULE()
