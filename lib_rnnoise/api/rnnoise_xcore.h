// Copyright 2026 XMOS LIMITED.
// This Software is subject to the terms of the XMOS Public Licence: Version 1.

#ifndef RNNOISE_XCORE_H_
#define RNNOISE_XCORE_H_

#include <stdint.h>
#include "rnnoise_xcore_conf.h"

/**
 * @defgroup rnnoise_xcore RNNoise noise suppression
 *
 * RNNoise removes noise from speech, one frame at a time. A frame is
 * #RNNOISE_XCORE_FRAME_SAMPLES samples of one channel at
 * #RNNOISE_XCORE_SAMPLE_RATE, and the output is later than the input by one
 * frame.
 *
 * The functions use buffers which are shared by every call, so no two calls
 * may run at once: call them from one thread, or one at a time. One thread
 * can process several channels in turn, each with a state of its own.
 *
 * A sample which is not a number, or is infinite, raises an exception.
 */

/** The sample rate of RNNoise, in Hz. @ingroup rnnoise_xcore */
#define RNNOISE_XCORE_SAMPLE_RATE 48000

/** The number of samples in a frame: 10 ms. @ingroup rnnoise_xcore */
#define RNNOISE_XCORE_FRAME_SAMPLES 480

/** The size of the state of one channel, in bytes. @ingroup rnnoise_xcore */
#if RNNOISE_LOW_MEMORY
#define RNNOISE_XCORE_STATE_BYTES 10336
#else
#define RNNOISE_XCORE_STATE_BYTES 19168
#endif

/**
 * The state of one channel. Allocate one for each, and give it to
 * rnnoise_xcore_init() before its first frame. Its content is private.
 *
 * @ingroup rnnoise_xcore
 */
typedef struct {
#ifdef __XC__
    unsigned storage[RNNOISE_XCORE_STATE_BYTES / 4];
#else
    uint64_t storage[RNNOISE_XCORE_STATE_BYTES / 8];
#endif
} rnnoise_xcore_state_t;

#ifdef __XC__
#define RNNOISE_XCORE_STATE_PARAM rnnoise_xcore_state_t &state
extern "C" {
#else
#define RNNOISE_XCORE_STATE_PARAM rnnoise_xcore_state_t *state
#endif

/**
 * Start, or start again, the state of a channel.
 *
 * @param state     The state of the channel
 *
 * @ingroup rnnoise_xcore
 */
void rnnoise_xcore_init(RNNOISE_XCORE_STATE_PARAM);

/**
 * Remove the noise from one frame of a channel.
 *
 * The samples are Q1.31. `output` and `input` may be the same array.
 *
 * @param state     The state of the channel
 * @param output    The frame with the noise removed
 * @param input     The frame
 *
 * @returns The probability that the frame has speech, from 0 for none to
 *          INT32_MAX for certain.
 *
 * @ingroup rnnoise_xcore
 */
int32_t rnnoise_xcore_process_frame(RNNOISE_XCORE_STATE_PARAM,
                                    int32_t output[RNNOISE_XCORE_FRAME_SAMPLES],
                                    const int32_t input[RNNOISE_XCORE_FRAME_SAMPLES]);

#ifdef __XC__
}
#else

/**
 * Remove the noise from one frame of a channel, as float.
 *
 * The samples are float with a full scale of 32768, as RNNoise itself takes
 * them. `output` and `input` may be the same array.
 *
 * @param state     The state of the channel
 * @param output    The frame with the noise removed
 * @param input     The frame
 *
 * @returns The probability that the frame has speech, from 0 to 1.
 *
 * @ingroup rnnoise_xcore
 */
float rnnoise_xcore_process_frame_f32(rnnoise_xcore_state_t *state,
                                      float output[RNNOISE_XCORE_FRAME_SAMPLES],
                                      const float input[RNNOISE_XCORE_FRAME_SAMPLES]);

#endif

#endif
