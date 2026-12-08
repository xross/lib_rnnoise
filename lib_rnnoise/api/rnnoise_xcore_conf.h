// Copyright 2026 XMOS LIMITED.
// This Software is subject to the terms of the XMOS Public Licence: Version 1.

#ifndef RNNOISE_XCORE_CONF_H_
#define RNNOISE_XCORE_CONF_H_

/* An application can set the options below in an optional rnnoise_conf.h */
#ifdef __rnnoise_conf_h_exists__
#include "rnnoise_conf.h"
#endif

/**
 * Do each transform of a frame with an FFT of 480 points in place of one of
 * 960, for about half the work. The output differs by rounding only. Set to 0
 * to compare with the transforms of RNNoise as it was released: the frame then
 * takes longer than a thread which shares a tile with seven others has.
 */
#ifndef RNNOISE_REAL_FFT
#define RNNOISE_REAL_FFT 1
#endif

/**
 * Use about half the stack for each frame, and a smaller state. The output is
 * the same. It needs RNNOISE_REAL_FFT, and is on with it by default.
 */
#ifndef RNNOISE_LOW_MEMORY
#define RNNOISE_LOW_MEMORY RNNOISE_REAL_FFT
#endif

#endif
