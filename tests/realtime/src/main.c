// Copyright 2026 XMOS LIMITED.
// This Software is subject to the terms of the XMOS Public Licence: Version 1.

/* Times rnnoise_xcore_process_frame() in one thread while the other seven
   threads of the tile are busy, so that it has an eighth of the tile: 75 MIPS
   at 600 MHz. A frame must take less than its 10 ms. The frames are voiced
   sound in noise, made here so that the test needs no file. */

#include <stdint.h>
#include <stdio.h>
#include <xcore/hwtimer.h>
#include <xcore/parallel.h>
#include "rnnoise_xcore.h"

#ifndef FRAMES
#define FRAMES 30
#endif

/* A quarter of a sine wave, for the harmonics of the voiced frames */
static const int16_t quarter_sine[65] = {
    0, 804, 1608, 2410, 3212, 4011, 4808, 5602, 6393, 7179, 7962, 8739, 9512, 10278, 11039, 11793,
    12539, 13279, 14010, 14732, 15446, 16151, 16846, 17530, 18204, 18868, 19519, 20159, 20787, 21403,
    22005, 22594, 23170, 23731, 24279, 24811, 25329, 25832, 26319, 26790, 27245, 27683, 28105, 28510,
    28898, 29268, 29621, 29956, 30273, 30571, 30852, 31113, 31356, 31580, 31785, 31971, 32137, 32285,
    32412, 32521, 32609, 32678, 32728, 32757, 32767
};

static int32_t sine(uint32_t phase)
{
    const unsigned index = (phase >> 24) & 63;
    const unsigned quadrant = phase >> 30;
    const int32_t value = quarter_sine[quadrant & 1 ? 64 - index : index];
    return quadrant & 2 ? -value : value;
}

static rnnoise_xcore_state_t state;
static int32_t frame[RNNOISE_XCORE_FRAME_SAMPLES];
static volatile int done;

DECLARE_JOB(busy, (unsigned));
void busy(unsigned seed)
{
    volatile unsigned value = seed;
    while (!done)
        value = value * 1664525u + 1013904223u;
}

DECLARE_JOB(denoise, (void));
void denoise(void)
{
    uint32_t seed = 12345, phase = 0;
    uint32_t longest = 0;
    uint64_t total = 0;
    rnnoise_xcore_init(&state);
    for (unsigned f = 0; f < FRAMES; f++) {
        /* Voiced for five frames in ten, with a pitch which moves */
        const int voiced = (f / 5) % 2;
        const uint32_t step = (uint32_t)(4294967296.0 * (110 + 17 * (f / 10)) / 48000);
        for (unsigned i = 0; i < RNNOISE_XCORE_FRAME_SAMPLES; i++) {
            seed = seed * 1664525u + 1013904223u;
            int32_t sample = ((int32_t)seed >> 16) * 2000;
            if (voiced) {
                phase += step;
                sample += (sine(phase) + sine(2 * phase) / 2 + sine(3 * phase) / 3) * 6000;
            }
            frame[i] = sample;
        }
        const uint32_t start = get_reference_time();
        rnnoise_xcore_process_frame(&state, frame, frame);
        const uint32_t ticks = get_reference_time() - start;
        if (ticks > longest)
            longest = ticks;
        total += ticks;
    }
    const unsigned mean = (unsigned)(total / FRAMES);
    /* The reference clock is 100 MHz */
    printf("frames %u\n", FRAMES);
    printf("mean %u us\n", mean / 100);
    printf("longest %u us\n", (unsigned)(longest / 100));
    printf("%s\n", longest < 1000000 ? "PASS" : "FAIL: a frame took longer than 10 ms");
    done = 1;
}

int main(void)
{
    PAR_JOBS(PJOB(denoise, ()), PJOB(busy, (1)), PJOB(busy, (2)), PJOB(busy, (3)),
             PJOB(busy, (4)), PJOB(busy, (5)), PJOB(busy, (6)), PJOB(busy, (7)));
    return 0;
}
