// Copyright 2026 XMOS LIMITED.
// This Software is subject to the terms of the XMOS Public Licence: Version 1.

/* Runs each frame of input.bin through lib_rnnoise and writes it to
   output.bin: Q1.31 samples of 32 bits. The probability of speech of each
   frame goes to vad.bin. A second state takes digital silence and then one
   frame at full scale, which must come out as silence and without an
   exception. */

#include <stdint.h>
#include <stdio.h>
#include "rnnoise_xcore.h"

static rnnoise_xcore_state_t state;
static rnnoise_xcore_state_t state_edge;
static int32_t frame[RNNOISE_XCORE_FRAME_SAMPLES];

int main(void)
{
    FILE *in = fopen("input.bin", "rb");
    FILE *out = fopen("output.bin", "wb");
    FILE *vad_out = fopen("vad.bin", "wb");
    unsigned frames = 0;
    if (in == NULL || out == NULL || vad_out == NULL) {
        printf("cannot open the files\n");
        return 1;
    }
    rnnoise_xcore_init(&state);
    while (fread(frame, sizeof(int32_t), RNNOISE_XCORE_FRAME_SAMPLES, in) == RNNOISE_XCORE_FRAME_SAMPLES) {
        const int32_t vad = rnnoise_xcore_process_frame(&state, frame, frame);
        fwrite(frame, sizeof(int32_t), RNNOISE_XCORE_FRAME_SAMPLES, out);
        fwrite(&vad, sizeof(int32_t), 1, vad_out);
        frames++;
    }
    fclose(in);
    fclose(out);
    fclose(vad_out);

    /* Silence, then the largest and smallest values */
    rnnoise_xcore_init(&state_edge);
    int64_t silence = 0;
    for (unsigned f = 0; f < 3; f++) {
        for (unsigned i = 0; i < RNNOISE_XCORE_FRAME_SAMPLES; i++)
            frame[i] = 0;
        rnnoise_xcore_process_frame(&state_edge, frame, frame);
        for (unsigned i = 0; i < RNNOISE_XCORE_FRAME_SAMPLES; i++)
            silence += frame[i] < 0 ? -(int64_t)frame[i] : frame[i];
    }
    int32_t peak = 0;
    for (unsigned f = 0; f < 3; f++) {
        for (unsigned i = 0; i < RNNOISE_XCORE_FRAME_SAMPLES; i++)
            frame[i] = (i / 24) % 2 ? INT32_MAX : INT32_MIN;
        rnnoise_xcore_process_frame(&state_edge, frame, frame);
        for (unsigned i = 0; i < RNNOISE_XCORE_FRAME_SAMPLES; i++) {
            const int32_t mag = frame[i] == INT32_MIN ? INT32_MAX : frame[i] < 0 ? -frame[i] : frame[i];
            if (mag > peak)
                peak = mag;
        }
    }
    printf("frames %u\n", frames);
    printf("silence %s\n", silence == 0 ? "ok" : "not silent");
    printf("full scale %s\n", peak > INT32_MAX / 4 ? "ok" : "too small");
    return 0;
}
