# Copyright 2026 XMOS LIMITED.
# This Software is subject to the terms of the XMOS Public Licence: Version 1.

"""Writes the weights of the RNNoise network in the layout of the xcore VPU.

    python python/gen_rnn_weights.py [<rnn_data.c of RNNoise> <output .c>]

With no arguments it reads third_party/rnnoise/src/rnn_data.c and writes
lib_rnnoise/src/rnn_weights_xcore.c, which is checked into the repository so
normal application builds do not require Python. It uses only the Python
standard library.

rnn_data.c holds each matrix of 8-bit weights with the outputs of one input
together. mat_mul_s8_x_s16_yield_s32() of lib_xcore_math needs the weights
of one output together, in rows of a multiple of 32 columns, with a multiple
of 16 rows. For a dense layer that is the transpose, padded with zeros. A
GRU has a matrix for its input and one for its state, each with the update,
reset and candidate gates of every input together. It becomes two matrices
whose columns are the input then the state: one with the rows of the update
gates then those of the reset gates, and one with the rows of the candidates,
which take the state scaled by the reset gates.
"""

from pathlib import Path
import re
import sys

ROW_MULTIPLE = 16
COL_MULTIPLE = 32


def pad(n, multiple):
    return (n + multiple - 1) // multiple * multiple


def parse(text):
    """The arrays and the layers of rnn_data.c"""
    arrays = {}
    for m in re.finditer(r"static const rnn_weight (\w+)\[(\d+)\] = \{(.*?)\};", text, re.S):
        values = [int(v) for v in m.group(3).split(",") if v.strip()]
        if len(values) != int(m.group(2)):
            raise ValueError(f"{m.group(1)}: {len(values)} values for a size of {m.group(2)}")
        arrays[m.group(1)] = values
    dense = {}
    for m in re.finditer(r"static const DenseLayer (\w+) = \{\s*(\w+),\s*(\w+),\s*(\d+),\s*(\d+),\s*(\w+)\s*\};", text):
        name, bias, weights, inputs, neurons, activation = m.groups()
        dense[name] = dict(bias=arrays[bias], weights=arrays[weights], inputs=int(inputs),
                           neurons=int(neurons), activation=activation)
    gru = {}
    for m in re.finditer(r"static const GRULayer (\w+) = \{\s*(\w+),\s*(\w+),\s*(\w+),\s*(\d+),\s*(\d+),\s*(\w+)\s*\};", text):
        name, bias, weights, recurrent, inputs, neurons, activation = m.groups()
        gru[name] = dict(bias=arrays[bias], weights=arrays[weights], recurrent=arrays[recurrent],
                         inputs=int(inputs), neurons=int(neurons), activation=activation)
    model = re.search(r"const struct RNNModel rnnoise_model_orig = \{(.*?)\};", text, re.S)
    if model is None:
        raise ValueError("rnnoise_model_orig not found")
    fields = [f.strip() for f in model.group(1).split(",") if f.strip()]
    return dense, gru, fields


def matrix(rows, cols):
    return [[0] * cols for _ in range(rows)]


def emit_weights(out, name, mat):
    flat = [v for row in mat for v in row]
    out.append(f"static const int8_t {name}[{len(flat)}] __attribute__((aligned(8))) = {{")
    for i in range(0, len(flat), COL_MULTIPLE):
        out.append("  " + ", ".join(str(v) for v in flat[i:i + COL_MULTIPLE]) + ",")
    out.append("};")
    return len(flat)


def emit_bias(out, name, values):
    out.append(f"static const float {name}[{len(values)}] = {{")
    for i in range(0, len(values), 12):
        out.append("  " + ", ".join(f"{v}.f" for v in values[i:i + 12]) + ",")
    out.append("};")


def main(src, dst):
    dense, gru, model = parse(open(src).read())
    for name in ("input_dense", "vad_output", "denoise_output"):
        if name not in dense:
            raise ValueError(f"dense layer {name} not found")
    for name in ("vad_gru", "noise_gru", "denoise_gru"):
        if name not in gru:
            raise ValueError(f"GRU {name} not found")
        if gru[name]["activation"] != "ACTIVATION_RELU":
            raise ValueError(f"{name}: only a GRU with ACTIVATION_RELU is supported")

    out = [
        "/* Copyright (c) 2017, Mozilla",
        "   Copyright (c) 2007-2017, Jean-Marc Valin",
        "   Copyright (c) 2005-2017, Xiph.Org Foundation",
        "   Copyright (c) 2003-2004, Mark Borgerding */",
        "/*",
        "   Redistribution and use in source and binary forms, with or without",
        "   modification, are permitted provided that the following conditions",
        "   are met:",
        "",
        "   - Redistributions of source code must retain the above copyright",
        "   notice, this list of conditions and the following disclaimer.",
        "",
        "   - Redistributions in binary form must reproduce the above copyright",
        "   notice, this list of conditions and the following disclaimer in the",
        "   documentation and/or other materials provided with the distribution.",
        "",
        "   - Neither the name of the Xiph.Org Foundation nor the names of its",
        "   contributors may be used to endorse or promote products derived from",
        "   this software without specific prior written permission.",
        "",
        "   THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS",
        "   ``AS IS'' AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT",
        "   LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR",
        "   A PARTICULAR PURPOSE ARE DISCLAIMED.  IN NO EVENT SHALL THE FOUNDATION",
        "   OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,",
        "   SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT",
        "   LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,",
        "   DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY",
        "   THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT",
        "   (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE",
        "   OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.",
        "*/",
        "",
        "/* Generated by python/gen_rnn_weights.py from third_party/rnnoise/src/rnn_data.c:",
        "   the weights of the RNNoise 0.1.1 network arranged for the xcore VPU. Do not edit. */",
        "",
        '#include <stddef.h>',
        '#include "rnn_xcore.h"',
        '#include "rnn_data.h"',
        "",
    ]
    total = 0
    max_rows = 0
    max_cols = 0
    max_neurons = 0

    for name, layer in dense.items():
        m, n = layer["inputs"], layer["neurons"]
        rows, cols = pad(n, ROW_MULTIPLE), pad(m, COL_MULTIPLE)
        mat = matrix(rows, cols)
        for j in range(m):
            for i in range(n):
                mat[i][j] = layer["weights"][j * n + i]
        total += emit_weights(out, f"{name}_w", mat)
        emit_bias(out, f"{name}_b", layer["bias"])
        out.append(f"const rnn_xcore_dense_t rnn_xcore_{name} = {{")
        out.append(f"  {name}_w, {name}_b, {m}, {n}, {rows}, {cols}, {layer['activation']}")
        out.append("};")
        out.append("")
        max_rows, max_cols, max_neurons = max(max_rows, rows), max(max_cols, cols), max(max_neurons, n)

    for name, layer in gru.items():
        m, n = layer["inputs"], layer["neurons"]
        stride = 3 * n
        cols = pad(m + n, COL_MULTIPLE)
        rows_zr, rows_h = pad(2 * n, ROW_MULTIPLE), pad(n, ROW_MULTIPLE)
        zr = matrix(rows_zr, cols)
        h = matrix(rows_h, cols)
        for j in range(m):
            for i in range(2 * n):
                zr[i][j] = layer["weights"][j * stride + i]
            for i in range(n):
                h[i][j] = layer["weights"][j * stride + 2 * n + i]
        for j in range(n):
            for i in range(2 * n):
                zr[i][m + j] = layer["recurrent"][j * stride + i]
            for i in range(n):
                h[i][m + j] = layer["recurrent"][j * stride + 2 * n + i]
        total += emit_weights(out, f"{name}_zr", zr)
        total += emit_weights(out, f"{name}_h", h)
        emit_bias(out, f"{name}_b", layer["bias"])
        out.append(f"const rnn_xcore_gru_t rnn_xcore_{name} = {{")
        out.append(f"  {name}_zr, {name}_h, {name}_b, {m}, {n}, {rows_zr}, {rows_h}, {cols}")
        out.append("};")
        out.append("")
        max_rows, max_cols, max_neurons = max(max_rows, rows_zr), max(max_cols, cols), max(max_neurons, n)

    out += [
        f"#if {max_rows} > RNN_XCORE_MAX_ROWS || {max_cols} > RNN_XCORE_MAX_COLS || {max_neurons} > RNN_XCORE_MAX_NEURONS",
        '#error "The network is larger than the buffers of rnn_xcore.c"',
        "#endif",
        "",
        "/* The sizes of the network for denoise.c of RNNoise, which does not use",
        "   the layers: compute_rnn() of rnn_xcore.c has those above. */",
        "const struct RNNModel rnnoise_model_orig = {",
    ]
    # The fields are a size then a pointer to a layer, for each layer
    for size, layer in zip(model[0::2], model[1::2]):
        out.append(f"  {size}, NULL, /* {layer.lstrip('&')} */")
    out += ["};", ""]

    with open(dst, "w") as f:
        f.write("\n".join(out))
    print(f"gen_rnn_weights: {total} weights in {dst}")


if __name__ == "__main__":
    root = Path(__file__).resolve().parent.parent
    if len(sys.argv) == 1:
        main(root / "third_party" / "rnnoise" / "src" / "rnn_data.c",
             root / "lib_rnnoise" / "src" / "rnn_weights_xcore.c")
    elif len(sys.argv) == 3:
        main(sys.argv[1], sys.argv[2])
    else:
        sys.exit(__doc__)
