:orphan:

######################################
lib_rnnoise: RNNoise noise suppression
######################################

:vendor: xross
:version: 0.1.0
:scope: General use
:description: The RNNoise noise suppressor for XCORE
:category: Voice
:keywords:
:devices: xcore.ai

*******
Summary
*******

``lib_rnnoise`` removes noise from speech with `RNNoise <https://gitlab.xiph.org/xiph/rnnoise>`_,
a noise suppressor by Jean-Marc Valin which is part signal processing and part recurrent neural
network. It works on one channel at 48 kHz, in frames of 10 ms.

The library builds RNNoise for XCORE with the network and the correlations of the pitch
search on the VPU, through ``lib_xcore_math``, and gives it an interface which takes Q1.31 samples
and can be called from XC. A frame takes under 9 ms in a thread which has an eighth of a tile at
600 MHz, so RNNoise can run beside seven other threads.

RNNoise is a git submodule in ``third_party/rnnoise``, of a fork of RNNoise 0.1.1 which adds build
options for small targets: no dynamic memory, a stack which the tools can bound, no double
precision arithmetic for each frame, and less work and memory for each frame. Each option is off
by default in the fork, and its ``README`` describes them. The model and the algorithm are those
of RNNoise 0.1.1.

* Upstream: https://gitlab.xiph.org/xiph/rnnoise
* Upstream version: ``v0.1.1``
* XMOS downstream revision: ``v0.1.1+xmos.1``

RNNoise and the generated weights retain RNNoise's BSD licence in ``third_party/rnnoise/COPYING``.
The wrapper code is under the XMOS Public Licence in ``LICENSE.rst``.

********
Features
********

* Noise suppression of one channel at 48 kHz, in frames of 480 samples
* The probability that each frame has speech
* Q1.31 samples, or the float samples of RNNoise
* No dynamic memory: the application allocates the state of each channel, of 10.3 kB
* 16 kB of stack, which the tools calculate
* Under 9 ms for a frame in a thread which has 75 MIPS

************
Known issues
************

* The functions of the library share their buffers, so they must be called from one thread, or
  one at a time. One thread can process several channels in turn.
* The output is later than the input by one frame, 10 ms.
* A sample which is not a number, or is infinite, raises an exception. This can only be given to
  the float interface.
* The model is that of RNNoise 0.1. Later releases of RNNoise have a larger network, which removes
  more of the noise that changes quickly, such as typing: its weights of 1.4 MB or more do not fit
  in the memory of a tile.

****************
Development repo
****************

* `lib_rnnoise <https://www.github.com/xross/lib_rnnoise>`_ (https://www.github.com/xross/lib_rnnoise)

**************
Required tools
**************

* XMOS XTC Tools: 15.3.1

*********************************
Required libraries (dependencies)
*********************************

* `lib_xcore_math <https://www.xmos.com/libraries/lib_xcore_math>`_ (https://www.xmos.com/libraries/lib_xcore_math)

*************************
Related application notes
*************************

* None

*******
Support
*******

Issues can be raised against the software at https://www.github.com/xross/lib_rnnoise/issues
