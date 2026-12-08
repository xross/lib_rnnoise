// Copyright 2026 XMOS LIMITED.
// This Software is subject to the terms of the XMOS Public Licence: Version 1.

/* The functions of rnnoise_xcore.h. The state which an application allocates
   is the DenoiseState of RNNoise, whose type the application does not see. */

/* The options of RNNoise, before any of its headers: they set the layout of
   DenoiseState */
#include "config.h"

#include <limits.h>
#include <string.h>
#include "xmath/xmath.h"
#include "denoise.h"
#include "rnnoise_xcore.h"

_Static_assert(RNNOISE_XCORE_FRAME_SAMPLES == FRAME_SIZE, "The frame of rnnoise_xcore.h is not that of RNNoise");
_Static_assert(sizeof(DenoiseState) <= sizeof(rnnoise_xcore_state_t),
               "RNNOISE_XCORE_STATE_BYTES is too small for the state of RNNoise");

/* Q1.31 as the float of RNNoise, whose full scale is 32768 */
#define SAMPLE_EXP (-16)

/* Buffers for one call at a time: see rnnoise_xcore.h. The conversions of
   lib_xcore_math need them at a double word. */
static float frame_f32[FRAME_SIZE] __attribute__((aligned(8)));
static int32_t frame_s32[FRAME_SIZE] __attribute__((aligned(8)));

void rnnoise_xcore_init(rnnoise_xcore_state_t *state)
{
    rnnoise_init((DenoiseState *)state, NULL);
}

int32_t rnnoise_xcore_process_frame(rnnoise_xcore_state_t *state, int32_t output[], const int32_t input[])
{
    memcpy(frame_s32, input, sizeof frame_s32);
    vect_s32_to_vect_f32(frame_f32, frame_s32, FRAME_SIZE, SAMPLE_EXP);
    const float vad = rnnoise_process_frame((DenoiseState *)state, frame_f32, frame_f32);
    /* The output of RNNoise can be a little over full scale. It is converted
       with a bit to spare, and the shift up then saturates. */
    vect_f32_to_vect_s32(frame_s32, frame_f32, FRAME_SIZE, SAMPLE_EXP + 1);
    vect_s32_shl(frame_s32, frame_s32, FRAME_SIZE, 1);
    memcpy(output, frame_s32, sizeof frame_s32);
    return vad >= 1 ? INT32_MAX : vad <= 0 ? 0 : (int32_t)(vad * 2147483648.0f);
}

float rnnoise_xcore_process_frame_f32(rnnoise_xcore_state_t *state, float output[], const float input[])
{
    return rnnoise_process_frame((DenoiseState *)state, output, input);
}
