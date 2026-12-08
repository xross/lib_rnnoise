// Copyright 2026 XMOS LIMITED.
// This Software is subject to the terms of the XMOS Public Licence: Version 1.

/* The configuration of RNNoise for XCORE. Each source of third_party/rnnoise
   includes it, as HAVE_CONFIG_H is defined for them, before anything else.

   It is in a directory of its own, which only the sources of this library
   search, and search first: an application may have a config.h too. */

#ifndef RNNOISE_XCORE_CONFIG_H_
#define RNNOISE_XCORE_CONFIG_H_

/* RNNOISE_REAL_FFT and RNNOISE_LOW_MEMORY, which an application can set */
#include "rnnoise_xcore_conf.h"

/* The options of the fork of RNNoise which xcore always needs: no double
   precision arithmetic for each frame, a stack which the tools can bound,
   no tables computed at run time and no heap. See its README. */
#define RNNOISE_SINGLE_PRECISION 1
#define RNNOISE_FIXED_STACK 1
#define RNNOISE_CONST_TABLES 1
#define RNNOISE_STATIC_ALLOC 1

/* The correlations of the pitch search are those of pitch_xcore.c */
#define OVERRIDE_PITCH_XCORR

#define OVERRIDE_CELT_INNER_PROD
float rnnoise_xcore_inner_prod(const float *x, const float *y, int N);
#define celt_inner_prod(x, y, N) rnnoise_xcore_inner_prod(x, y, N)

#define OVERRIDE_DUAL_INNER_PROD
void rnnoise_xcore_dual_inner_prod(const float *x, const float *y01, const float *y02,
                                   int N, float *xy1, float *xy2);
#define dual_inner_prod(x, y01, y02, N, xy1, xy2) rnnoise_xcore_dual_inner_prod(x, y01, y02, N, xy1, xy2)

void rnnoise_xcore_pitch_prepare(const float *buf, int len);
#define RNN_PITCH_PREPARE(buf, len) rnnoise_xcore_pitch_prepare(buf, len)

#endif
