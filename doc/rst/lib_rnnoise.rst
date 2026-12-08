######################################
lib_rnnoise: RNNoise noise suppression
######################################

************
Introduction
************

``lib_rnnoise`` removes noise from speech with `RNNoise <https://gitlab.xiph.org/xiph/rnnoise>`_, a
noise suppressor by Jean-Marc Valin. RNNoise computes the energy of a frame across 22 bands and its
pitch, feeds these features to a small recurrent neural network, and applies the gain returned for
each band. It operates on one channel at 48 kHz in frames of 10 ms (480 samples).

The library adapts RNNoise 0.1.1 for XCORE using ``lib_xcore_math`` to run two parts of the
algorithm on the VPU:

* the recurrent neural network, using pre-generated 8-bit weights in
  ``lib_rnnoise/src/rnn_weights_xcore.c``
* the correlations of the pitch search

Normal application builds use the checked-in weights and do not require Python.

Accessing the library software
==============================

The software in this library can be accessed either automatically through ``XCommon CMake`` when
listed in an application's ``APP_DEPENDENT_MODULES``, or by cloning the Git repository from
`GitHub <https://github.com/xross/lib_rnnoise>`_ into a sandbox directory:

.. code-block:: console

    git clone --recurse-submodules https://github.com/xross/lib_rnnoise.git

In an existing clone made without ``--recurse-submodules``, initialise the ``third_party/rnnoise``
submodule before building:

.. code-block:: console

    git submodule update --init

The build stops with an error message if ``third_party/rnnoise`` is missing.

Third-party source
==================

The Git submodule in ``third_party/rnnoise`` points to a fork of RNNoise 0.1.1. The fork retains
the upstream noise suppression model and adds:

* Opt-in build options for single-precision frame arithmetic, bounded stack use, caller-allocated
  state, precomputed tables, a real-input FFT path using a 480-point complex FFT, and lower buffer
  memory use.
* Porting hooks to replace pitch correlations and shared network activation functions for
  alternate implementations.

The XCORE VPU implementations and weight conversion are part of ``lib_rnnoise``.

* Upstream: https://gitlab.xiph.org/xiph/rnnoise
* Upstream version: ``v0.1.1``
* XMOS downstream revision: ``v0.1.1+xmos.1``
  (`fork changelog <https://github.com/xross/rnnoise/blob/v0.1.1%2Bxmos.1/CHANGELOG.rst>`_)

RNNoise and the generated weights retain RNNoise's BSD licence, which is in
``third_party/rnnoise/COPYING``.

*****
Usage
*****

``lib_rnnoise`` is intended to be used with `XCommon CMake <https://www.xmos.com/file/xcommon-cmake-documentation/?version=latest>`_,
the XMOS application build and dependency management system.

To use this library in an application, add it to the application's ``APP_DEPENDENT_MODULES`` list
in ``CMakeLists.txt``:

.. code-block:: cmake

    set(APP_DEPENDENT_MODULES "xross/lib_rnnoise(develop)")

.. note:: This example follows ``develop`` because the wrapper has no release tag yet. For
   reproducible builds, pin a release tag when available or pin a commit as described in
   `XCommon CMake Dependency Management <https://www.xmos.com/documentation/XM-015090-PC/html/doc/dependency_management.html>`_.

All ``lib_rnnoise`` functions are accessed via the ``rnnoise_xcore.h`` header file, which can be
included from both C and XC:

.. code-block:: c

    #include "rnnoise_xcore.h"

Allocate one ``rnnoise_xcore_state_t`` instance per channel, initialise it with
``rnnoise_xcore_init()``, and pass 480-sample frames at 48 kHz in turn:

.. code-block:: c

    static rnnoise_xcore_state_t state;
    static int32_t frame[RNNOISE_XCORE_FRAME_SAMPLES];

    rnnoise_xcore_init(&state);
    while (1) {
        /* 480 Q1.31 samples at 48 kHz into frame */
        int32_t speech = rnnoise_xcore_process_frame(&state, frame, frame);
        /* frame now holds the denoised samples, delayed by one 10 ms frame */
    }

The output is delayed relative to the input by one frame (10 ms). The headers of RNNoise itself are
kept private to the library so names such as ``common.h`` and ``arch.h`` do not clash with
application headers.

Scratch buffers are shared across calls, so ``rnnoise_xcore_process_frame()`` and
``rnnoise_xcore_process_frame_f32()`` must be called from one thread at a time. A single thread may
process multiple channels sequentially using a separate ``rnnoise_xcore_state_t`` for each channel.

*************
Configuration
*************

Fixed XCORE build options
=========================

The RNNoise fork leaves its embedded build options off by default. ``lib_rnnoise`` always enables
four of them in its private ``lib_rnnoise/src/config/config.h``:

* ``RNNOISE_SINGLE_PRECISION`` uses single-precision frame arithmetic to avoid the cost of
  double-precision arithmetic on XCORE.
* ``RNNOISE_FIXED_STACK`` uses fixed-size buffers and avoids recursion so the XTC Tools can
  calculate stack usage at build time.
* ``RNNOISE_CONST_TABLES`` uses precomputed tables and FFT setup data instead of preparing them at
  run time.
* ``RNNOISE_STATIC_ALLOC`` puts state allocation in the caller's hands so the library uses no heap.

See the `RNNoise fork README <https://github.com/xross/rnnoise/blob/v0.1.1%2Bxmos.1/README>`_
for option dependencies and numerical differences.

Application overrides
=====================

Applications can override the following options in an optional ``rnnoise_conf.h`` header in one
of their ``APP_INCLUDES`` directories. XCommon CMake detects the header automatically.

.. list-table::
   :header-rows: 1
   :widths: 30 70

   * - Definition
     - Purpose
   * - ``RNNOISE_REAL_FFT``
     - ``1`` by default, performing each real-signal transform with a 480-point complex FFT. Define
       as ``0`` to use the original 960-point complex FFT for comparison (the output differs by
       rounding only, and a frame then exceeds a 75 MIPS single-thread budget).
   * - ``RNNOISE_LOW_MEMORY``
     - ``1`` by default when ``RNNOISE_REAL_FFT`` is ``1`` (which it requires). Define as ``0`` to
       use the original transform buffers (~2× the stack and a 19 kB state), with identical output.

Regenerating the VPU weights
============================

The XCORE VPU kernels expect the RNNoise weights in a different layout from the upstream model
data. Normal builds use the checked-in conversion in ``lib_rnnoise/src/rnn_weights_xcore.c`` and
do not need Python.

The ``lib_rnnoise`` CMake option ``RNNOISE_GEN_WEIGHTS`` defaults to ``OFF``. Enable it to test
changes to the model data or conversion script with freshly converted weights before updating
the checked-in file. This mode requires Python 3 but no additional packages. From the application's
directory, run:

.. code-block:: console

    cmake -G "Unix Makefiles" -B build_regen -DRNNOISE_GEN_WEIGHTS=ON
    xmake -C build_regen

The build generates ``rnn_weights_xcore.c`` from ``third_party/rnnoise/src/rnn_data.c`` in the
build directory and leaves the checked-in file unchanged. To update the checked-in file itself,
run ``python3 python/gen_rnn_weights.py`` from the ``lib_rnnoise`` repository root.

**************
Resource usage
**************

These figures are for the library at its defaults, built with XTC Tools 15.3.1. Frame timings are
from the simulator. The USB Audio integration was smoke-tested on the XK-EVK-XU316.

.. list-table::
   :header-rows: 1
   :widths: 40 60

   * - Resource
     - Use
   * - Time for a 10 ms frame
     - 8.7 ms mean and 8.9 ms worst-case in a thread with one eighth of a 600 MHz tile
       (75 MIPS): 65 MIPS mean, 67 MIPS worst-case
   * - Memory of the ``tests/realtime`` test application
     - 197 kB total: 152 kB data (98 kB weights), 29 kB code, 16 kB stack
   * - State per channel (``rnnoise_xcore_state_t``)
     - 10.3 kB

Stack usage is statically calculated by the XTC tools (no variable-length arrays, recursion or
function pointers). No heap allocation is used.

On the fork's test signal, the XCORE simulator output is within 75 dB of upstream RNNoise 0.1.1
built on a host (matching the 75 dB of the single-precision host build to within 88 dB).

*****
Tests
*****

``tests/test_lib_rnnoise.py`` verifies that the checked-in VPU weights match
``python/gen_rnn_weights.py``, compares the XCORE simulator output of ``process_file`` against both
the native host build and upstream RNNoise 0.1.1, and checks in ``realtime`` that every frame
completes within 10 ms on one of eight active hardware threads.

.. code-block:: console

    cd tests
    pip install -r requirements.txt
    cmake -G "Unix Makefiles" -B build
    xmake -C build
    cmake -G "Unix Makefiles" -B build_native -DBUILD_NATIVE=ON
    xmake -C build_native
    pytest

The RNNoise fork also provides a standalone host test checking each of its build options against
RNNoise 0.1.1:

.. code-block:: console

    sh third_party/rnnoise/tests/test_options.sh

*************
API Reference
*************

.. doxygengroup:: rnnoise_xcore
   :content-only:
