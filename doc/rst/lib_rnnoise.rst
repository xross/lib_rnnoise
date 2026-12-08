######################################
lib_rnnoise: RNNoise noise suppression
######################################

************
Introduction
************

This library removes noise from speech with `RNNoise <https://gitlab.xiph.org/xiph/rnnoise>`_, a
noise suppressor by Jean-Marc Valin. RNNoise finds the energy of a frame in 22 bands and its
pitch, gives these to a small recurrent neural network, and applies the gain which the network
returns for each band. It works on one channel at 48 kHz, in frames of 10 ms.

RNNoise is a git submodule of the library's repository, in ``third_party/rnnoise``. It is a fork of
RNNoise 0.1.1 which adds build options for small targets, each off by default: its ``README``
describes them. The library turns them on, and replaces two parts of RNNoise with code for the VPU
of xcore.ai which uses ``lib_xcore_math``:

* the network, using pre-generated 8-bit weights in ``lib_rnnoise/src/rnn_weights_xcore.c``
* the correlations of the pitch search

The model and the algorithm are those of RNNoise 0.1.1.

* Upstream: https://gitlab.xiph.org/xiph/rnnoise
* Upstream version: ``v0.1.1``
* XMOS downstream revision: ``v0.1.1+xmos.1``

``lib_rnnoise`` is intended to be used with `XCommon CMake <https://www.xmos.com/file/xcommon-cmake-documentation/?version=latest>`_,
the `XMOS` application build and dependency management system.

*****
Usage
*****

To use this module, include ``lib_rnnoise`` in the application's ``APP_DEPENDENT_MODULES`` list in
``CMakeLists.txt``. Until the library is under the `xmos` organisation, prefix it with the GitHub
organisation (``xross/lib_rnnoise``).

`XCommon CMake` fetches RNNoise along with the library. In a copy of the repository made by hand,
run ``git submodule update --init``: the build stops with a message if RNNoise is missing.

Normal builds use the checked-in weights and do not need Python. To regenerate the weights at
build time, configure with ``-DRNNOISE_GEN_WEIGHTS=ON`` and Python 3 available.

An application includes ``rnnoise_xcore.h``, allocates a state for each channel, and gives it each
frame in turn:

.. code-block:: c

    #include "rnnoise_xcore.h"

    static rnnoise_xcore_state_t state;
    static int32_t frame[RNNOISE_XCORE_FRAME_SAMPLES];

    rnnoise_xcore_init(&state);
    while (1) {
        /* 480 samples at 48 kHz, as Q1.31, into frame */
        int32_t speech = rnnoise_xcore_process_frame(&state, frame, frame);
        /* frame now has the samples of 10 ms before, with their noise removed */
    }

The output is later than the input by one frame. ``rnnoise_xcore.h`` can be included in XC. The
headers of RNNoise itself are not on the include path of the application: it has headers with
names an application might use, such as ``common.h``.

The functions share their buffers, so no two calls may run at once. Call them from one thread. A
thread can process several channels in turn, each with a state of its own.

*************
Configuration
*************

An application which needs other than the defaults has a file named ``rnnoise_conf.h`` in one of
its include directories, which `XCommon CMake` detects.

.. list-table::
   :header-rows: 1
   :widths: 30 70

   * - Definition
     - Purpose
   * - ``RNNOISE_REAL_FFT``
     - 1 by default, with which each transform of a frame is an FFT of 480 points. Define as 0 for
       the FFT of 960 points of RNNoise as it was released, to compare: the output differs by
       rounding only. A frame then takes longer than a thread with an eighth of a tile has.
   * - ``RNNOISE_LOW_MEMORY``
     - 1 by default where ``RNNOISE_REAL_FFT`` is, which it needs. Define as 0 for the buffers of
       RNNoise as it was released: about twice the stack, and a state of 19 kB. The output is the
       same.

**************
Resource usage
**************

These figures are for the library at its defaults, built with XTC Tools 15.3.1 and run in the
simulator. The USB Audio integration has also been smoke-tested on the XK-EVK-XU316.

.. list-table::
   :header-rows: 1
   :widths: 40 60

   * - Resource
     - Use
   * - Time for a frame of 10 ms
     - 8.7 ms on average and 8.9 ms at most, in a thread with an eighth of a tile at 600 MHz
       (75 MIPS): 65 MIPS on average and 67 MIPS at most
   * - Memory of the test application ``tests/realtime``, which is little but the library
     - 197 kB: 152 kB of data, of which 98 kB are the weights, 29 kB of code and 16 kB of stack
   * - State of each channel
     - 10.3 kB

The stack is calculated by the tools: RNNoise is built with no variable length array, recursion or
function pointer.

The output of the library on xcore is within 75 dB of that of RNNoise 0.1.1 built on a host, on the
test signal of the fork. The difference is that of the single precision arithmetic which the
library turns on, not of the VPU: the same sources built for the host give 75 dB too, and the two
are 88 dB apart.

*****
Tests
*****

``tests/test_lib_rnnoise.py`` runs two applications in the simulator. ``process_file`` puts a test
signal through the library, and the test compares the output with that of the same sources built
for the host and with that of RNNoise as released. ``realtime`` times each frame in a thread while
the other seven of the tile are busy.

.. code-block:: console

    cd tests
    pip install -r requirements.txt
    cmake -G "Unix Makefiles" -B build
    xmake -C build
    cmake -G "Unix Makefiles" -B build_native -DBUILD_NATIVE=ON
    xmake -C build_native
    pytest

The fork of RNNoise has a test of its own, which runs on a host and checks each of its options
against RNNoise 0.1.1: ``sh third_party/rnnoise/tests/test_options.sh``.

*************
API reference
*************

.. doxygengroup:: rnnoise_xcore
   :content-only:
