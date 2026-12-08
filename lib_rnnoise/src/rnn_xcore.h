// Copyright 2026 XMOS LIMITED.
// This Software is subject to the terms of the XMOS Public Licence: Version 1.

/* The layers of the RNNoise network as rnn_xcore.c uses them. The weights are
   written at build time by python/gen_rnn_weights.py. */

#ifndef RNN_XCORE_H_
#define RNN_XCORE_H_

#include <stdint.h>

/* The largest matrix and layer which the buffers of rnn_xcore.c hold. The
   generated weights fail to build if the network needs more. */
#define RNN_XCORE_MAX_ROWS 192
#define RNN_XCORE_MAX_COLS 224
#define RNN_XCORE_MAX_NEURONS 96

typedef struct {
    const int8_t *weights;  /* rows x cols, a row for each output */
    const float *bias;      /* nb_neurons, in the units of the weights */
    int nb_inputs;
    int nb_neurons;
    int rows;               /* nb_neurons, up to a multiple of 16 */
    int cols;               /* nb_inputs, up to a multiple of 32 */
    int activation;
} rnn_xcore_dense_t;

/* The columns of both matrices are the input, then the state */
typedef struct {
    const int8_t *weights_zr;   /* rows_zr x cols: update gates, then reset gates */
    const int8_t *weights_h;    /* rows_h x cols: candidates */
    const float *bias;          /* 3 * nb_neurons: update, reset, candidate */
    int nb_inputs;
    int nb_neurons;
    int rows_zr;
    int rows_h;
    int cols;
} rnn_xcore_gru_t;

extern const rnn_xcore_dense_t rnn_xcore_input_dense;
extern const rnn_xcore_dense_t rnn_xcore_vad_output;
extern const rnn_xcore_dense_t rnn_xcore_denoise_output;
extern const rnn_xcore_gru_t rnn_xcore_vad_gru;
extern const rnn_xcore_gru_t rnn_xcore_noise_gru;
extern const rnn_xcore_gru_t rnn_xcore_denoise_gru;

#endif
