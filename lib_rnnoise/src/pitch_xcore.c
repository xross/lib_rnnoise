// Copyright 2026 XMOS LIMITED.
// This Software is subject to the terms of the XMOS Public Licence: Version 1.

/* The correlations of the pitch search of RNNoise on the xcore VPU, through
   the hooks of pitch.h of RNNoise which config.h sets.

   The pitch search correlates parts of one buffer of float samples with each
   other, a few hundred times a frame. The buffer is converted once a frame
   to block floating point of 32 bits, and each correlation is then
   vect_s32_dot() of lib_xcore_math on two parts of that copy. */

#include <math.h>
#include <string.h>
#include "xmath/xmath.h"
#include "config.h"

/* PITCH_BUF_SIZE/2 of RNNoise, the length of its down-sampled buffer */
#define BUFFER_MAX 864
/* Headroom of the values, so that the sums of vect_s32_dot() are far from
   their limit of 40 bits */
#define HEADROOM 2

/* Buffers for one call at a time: see rnnoise_xcore.h */
static float aligned[BUFFER_MAX] __attribute__((aligned(8)));
static int32_t buffer_s32[BUFFER_MAX] __attribute__((aligned(8)));
static int32_t x_s32[BUFFER_MAX] __attribute__((aligned(8)));
static int32_t y_s32[BUFFER_MAX] __attribute__((aligned(8)));
static const float *buffer;
static int buffer_len;
static exponent_t buffer_exp;

/* dst = src as block floating point, and its exponent. The conversions of
   lib_xcore_math need src at a double word. */
static exponent_t to_s32(int32_t *dst, const float *src, int n)
{
    if (((uintptr_t)src & 7) != 0) {
        memcpy(aligned, src, n * sizeof(float));
        src = aligned;
    }
    const exponent_t exp = vect_f32_max_exponent(src, n) + HEADROOM;
    vect_f32_to_vect_s32(dst, src, n, exp);
    return exp;
}

/* The sum of the products, each of which vect_s32_dot() shifts down by 30
   bits, as a float. exp is the sum of the exponents of a and b. */
static float dot(const int32_t *a, const int32_t *b, int n, exponent_t exp)
{
    return ldexpf((float)vect_s32_dot(a, b, n, 0, 0), exp + 30);
}

void rnnoise_xcore_pitch_prepare(const float *buf, int len)
{
    if (len > BUFFER_MAX) {
        buffer = NULL;
        return;
    }
    buffer = buf;
    buffer_len = len;
    buffer_exp = to_s32(buffer_s32, buf, len);
}

float rnnoise_xcore_inner_prod(const float *x, const float *y, int N)
{
    if (buffer != NULL && x >= buffer && x + N <= buffer + buffer_len &&
        y >= buffer && y + N <= buffer + buffer_len)
        return dot(&buffer_s32[x - buffer], &buffer_s32[y - buffer], N, 2 * buffer_exp);
    /* Not within the prepared buffer. RNNoise has no such call: this keeps
       the function correct for any other. */
    float xy = 0;
    for (int i = 0; i < N; i++)
        xy += x[i] * y[i];
    return xy;
}

void rnnoise_xcore_dual_inner_prod(const float *x, const float *y01, const float *y02,
                                   int N, float *xy1, float *xy2)
{
    *xy1 = rnnoise_xcore_inner_prod(x, y01, N);
    *xy2 = rnnoise_xcore_inner_prod(x, y02, N);
}

/* xcorr[i] is the correlation of x[0..len) and y[i..i+len), for the first
   max_pitch lags. RNNoise calls this for the autocorrelation of the buffer
   before it is filtered and for the coarse search, on copies of the buffer
   with every other sample. */
void rnn_pitch_xcorr(const float *x, const float *y, float *xcorr, int len, int max_pitch)
{
    const int y_len = len + max_pitch - 1;
    if (y_len > BUFFER_MAX) {
        for (int i = 0; i < max_pitch; i++) {
            float sum = 0;
            for (int j = 0; j < len; j++)
                sum += x[j] * y[i + j];
            xcorr[i] = sum;
        }
        return;
    }
    exponent_t x_exp, y_exp;
    const int32_t *ys;
    if (y == x) {
        x_exp = y_exp = to_s32(x_s32, x, y_len);
        ys = x_s32;
    } else {
        x_exp = to_s32(x_s32, x, len);
        y_exp = to_s32(y_s32, y, y_len);
        ys = y_s32;
    }
    for (int i = 0; i < max_pitch; i++)
        xcorr[i] = dot(x_s32, &ys[i], len, x_exp + y_exp);
}
