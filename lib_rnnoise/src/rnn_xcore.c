// Copyright 2026 XMOS LIMITED.
// This Software is subject to the terms of the XMOS Public Licence: Version 1.

/* compute_rnn() of RNNoise on the xcore VPU, in place of rnn.c of RNNoise.

   The weights of RNNoise 0.1 are 8 bits and its values are float. Here the
   input of each layer becomes a block floating point vector of 16 bits, with
   one exponent for the vector, and is multiplied by the weights with
   mat_mul_s8_x_s16_yield_s32() of lib_xcore_math. The sums are exact in 32
   bits. They go back to float for the bias and the activation, which are
   those of RNNoise, so the rest of RNNoise is as it was. The 16 bits lose
   less than the 24 of a float mantissa would matter here: the output of
   RNNoise is the same to within the difference its other options make. */

/* The options of RNNoise, before any of its headers: they set the layout of
   RNNState */
#include "config.h"

#include <string.h>
#include "xmath/xmath.h"
#include "rnn.h"
#include "rnn_data.h"
#include "rnn_act.h"
#include "rnn_xcore.h"

/* Buffers for one call at a time: see rnnoise_xcore.h */
static float input_f32[RNN_XCORE_MAX_COLS] __attribute__((aligned(8)));
static int32_t input_s32[RNN_XCORE_MAX_COLS] __attribute__((aligned(8)));
static int16_t input_s16[RNN_XCORE_MAX_COLS] __attribute__((aligned(8)));
static int8_t scratch[RNN_XCORE_MAX_COLS] __attribute__((aligned(8)));
static int32_t sums_s32[RNN_XCORE_MAX_ROWS] __attribute__((aligned(8)));
static float sums_f32[RNN_XCORE_MAX_ROWS] __attribute__((aligned(8)));
static float gate_z[RNN_XCORE_MAX_NEURONS];
static float gate_r[RNN_XCORE_MAX_NEURONS];

/* sums_f32[0..rows) = weights x input_f32[0..cols) */
static void multiply(const int8_t *weights, unsigned rows, unsigned cols)
{
    /* The exponent with which the largest value fills 32 bits, then the top
       16 of them */
    const exponent_t exp = vect_f32_max_exponent(input_f32, cols);
    vect_f32_to_vect_s32(input_s32, input_f32, cols, exp);
    vect_s32_to_vect_s16(input_s16, input_s32, cols, 16);
    mat_mul_s8_x_s16_yield_s32(sums_s32, weights, input_s16, rows, cols, scratch);
    vect_s32_to_vect_f32(sums_f32, sums_s32, rows, exp + 16);
}

static void dense(const rnn_xcore_dense_t *layer, float *output, const float *input)
{
    memcpy(input_f32, input, layer->nb_inputs * sizeof(float));
    memset(&input_f32[layer->nb_inputs], 0, (layer->cols - layer->nb_inputs) * sizeof(float));
    multiply(layer->weights, layer->rows, layer->cols);
    for (int i = 0; i < layer->nb_neurons; i++) {
        const float sum = WEIGHTS_SCALE * (layer->bias[i] + sums_f32[i]);
        output[i] = layer->activation == ACTIVATION_SIGMOID ? sigmoid_approx(sum) :
                    layer->activation == ACTIVATION_TANH ? tansig_approx(sum) : relu(sum);
    }
}

/* The input of the GRU is the three parts given, one after another */
static void gru(const rnn_xcore_gru_t *layer, float *state,
                const float *in0, int len0, const float *in1, int len1, const float *in2, int len2)
{
    const int M = layer->nb_inputs;
    const int N = layer->nb_neurons;
    memcpy(input_f32, in0, len0 * sizeof(float));
    if (len1)
        memcpy(&input_f32[len0], in1, len1 * sizeof(float));
    if (len2)
        memcpy(&input_f32[len0 + len1], in2, len2 * sizeof(float));
    memcpy(&input_f32[M], state, N * sizeof(float));
    memset(&input_f32[M + N], 0, (layer->cols - M - N) * sizeof(float));
    multiply(layer->weights_zr, layer->rows_zr, layer->cols);
    for (int i = 0; i < N; i++) {
        gate_z[i] = sigmoid_approx(WEIGHTS_SCALE * (layer->bias[i] + sums_f32[i]));
        gate_r[i] = sigmoid_approx(WEIGHTS_SCALE * (layer->bias[N + i] + sums_f32[N + i]));
    }
    /* The candidates take the same input, with the state scaled by the reset
       gates */
    for (int i = 0; i < N; i++)
        input_f32[M + i] = state[i] * gate_r[i];
    multiply(layer->weights_h, layer->rows_h, layer->cols);
    for (int i = 0; i < N; i++) {
        const float candidate = relu(WEIGHTS_SCALE * (layer->bias[2 * N + i] + sums_f32[i]));
        state[i] = gate_z[i] * state[i] + (1 - gate_z[i]) * candidate;
    }
}

void compute_rnn(RNNState *rnn, float *gains, float *vad, const float *input)
{
    const rnn_xcore_dense_t *in = &rnn_xcore_input_dense;
    const rnn_xcore_gru_t *vad_gru = &rnn_xcore_vad_gru;
    const rnn_xcore_gru_t *noise_gru = &rnn_xcore_noise_gru;
    const rnn_xcore_gru_t *denoise_gru = &rnn_xcore_denoise_gru;
    float dense_out[RNN_XCORE_MAX_NEURONS];
    const int features = in->nb_inputs;

    dense(in, dense_out, input);
    gru(vad_gru, rnn->vad_gru_state, dense_out, in->nb_neurons, NULL, 0, NULL, 0);
    dense(&rnn_xcore_vad_output, vad, rnn->vad_gru_state);
    gru(noise_gru, rnn->noise_gru_state,
        dense_out, in->nb_neurons, rnn->vad_gru_state, vad_gru->nb_neurons, input, features);
    gru(denoise_gru, rnn->denoise_gru_state,
        rnn->vad_gru_state, vad_gru->nb_neurons, rnn->noise_gru_state, noise_gru->nb_neurons, input, features);
    dense(&rnn_xcore_denoise_output, gains, rnn->denoise_gru_state);
}
