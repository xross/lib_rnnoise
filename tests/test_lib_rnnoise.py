# Copyright 2026 XMOS LIMITED.
# This Software is subject to the terms of the XMOS Public Licence: Version 1.

"""Runs lib_rnnoise as it is built for xcore, in the simulator, and compares
its output with that of RNNoise as it was released, built on the host.

Build the applications first, in this directory, for xcore and for the host:

    cmake -G "Unix Makefiles" -B build
    xmake -C build
    cmake -G "Unix Makefiles" -B build_native -DBUILD_NATIVE=ON
    xmake -C build_native

The simulator takes about ten seconds for each frame, so the tests take some
minutes. LIB_RNNOISE_TEST_FRAMES sets the number of frames compared.
"""

import array
import math
import os
import re
import subprocess
import sys
from pathlib import Path

import pytest

TESTS = Path(__file__).parent
RNNOISE = TESTS.parent / "third_party" / "rnnoise"
FRAME = 480
FRAMES = int(os.environ.get("LIB_RNNOISE_TEST_FRAMES", "40"))

# RNNoise with none of the options of the fork, which its own test shows to be
# RNNoise 0.1.1
REFERENCE_SOURCES = ["denoise.c", "rnn.c", "rnn_data.c", "pitch.c", "kiss_fft.c", "celt_lpc.c"]


def run(cmd, cwd):
    result = subprocess.run([str(c) for c in cmd], cwd=cwd, capture_output=True, text=True)
    assert result.returncode == 0, f"{cmd[0]} failed:\n{result.stdout}\n{result.stderr}"
    return result.stdout


def read(path, typecode):
    values = array.array(typecode)
    with open(path, "rb") as f:
        values.frombytes(f.read())
    return values


def ratio_db(reference, test):
    """The ratio of the reference to its difference from the test, in dB"""
    assert len(reference) == len(test)
    signal = sum(float(r) * r for r in reference)
    error = sum((float(r) - t) ** 2 for r, t in zip(reference, test))
    assert signal > 0
    return 10 * math.log10(signal / error) if error else math.inf


@pytest.fixture(scope="module")
def signal(tmp_path_factory):
    """The test signal of the fork of RNNoise as Q1.31, and what RNNoise 0.1.1
    makes of it"""
    work = tmp_path_factory.mktemp("reference")
    sources = [RNNOISE / "src" / s for s in REFERENCE_SOURCES] + [RNNOISE / "tests" / "run_frames.c"]
    run(["cc", "-O2", "-w", f"-I{RNNOISE / 'include'}", f"-I{RNNOISE / 'src'}", *sources, "-lm",
         "-o", work / "reference"], work)
    run([work / "reference", "output.f32", "input.f32"], work)
    samples = FRAMES * FRAME
    # The float of RNNoise has a full scale of 32768
    signal_in = [v * 65536.0 for v in read(work / "input.f32", "f")[:samples]]
    reference = [v * 65536.0 for v in read(work / "output.f32", "f")[:samples]]
    with open(work / "input.bin", "wb") as f:
        array.array("i", [int(round(v)) for v in signal_in]).tofile(f)
    return work / "input.bin", reference


def process(binary, input_file, work, simulate):
    work.mkdir()
    (work / "input.bin").write_bytes(input_file.read_bytes())
    stdout = run((["xsim"] if simulate else []) + [binary], work)
    assert f"frames {FRAMES}" in stdout
    # No output for silence, and no exception or wrap for full scale
    assert "silence ok" in stdout
    assert "full scale ok" in stdout
    return list(read(work / "output.bin", "i")), list(read(work / "vad.bin", "i"))


def test_output(signal, tmp_path):
    """The output on xcore is that of the same sources on the host, and that
    of RNNoise as released but for the single precision of its options"""
    input_file, reference = signal
    xcore_binary = TESTS / "process_file" / "bin" / "process_file.xe"
    native_binary = TESTS / "process_file" / "bin" / "process_file"
    assert xcore_binary.exists(), f"Cannot find {xcore_binary}"
    assert native_binary.exists(), f"Cannot find {native_binary}"

    native, native_vad = process(native_binary, input_file, tmp_path / "native", simulate=False)
    xcore, xcore_vad = process(xcore_binary, input_file, tmp_path / "xcore", simulate=True)

    xcore_native = ratio_db(native, xcore)
    xcore_reference = ratio_db(reference, xcore)
    print(f"xcore to host: {xcore_native:.1f} dB, xcore to RNNoise 0.1.1: {xcore_reference:.1f} dB")
    # The kernels of lib_xcore_math for xcore round nearly as its C for the
    # host does. Over 60 frames the two are 88 dB apart, and xcore is 75 dB
    # from RNNoise 0.1.1.
    assert xcore_native > 70
    assert xcore_reference > 60
    # The probability of speech, of which full scale is INT32_MAX
    assert max(abs(a - b) for a, b in zip(native_vad, xcore_vad)) < 2 ** 31 / 1000
    assert max(xcore_vad) > 2 ** 30


def test_weights_up_to_date(tmp_path):
    """The checked-in VPU weights match what gen_rnn_weights.py produces from
    third_party/rnnoise/src/rnn_data.c"""
    repo = TESTS.parent
    generated = tmp_path / "rnn_weights_xcore.c"
    run([sys.executable, repo / "python" / "gen_rnn_weights.py",
         RNNOISE / "src" / "rnn_data.c", generated], tmp_path)
    checked_in = repo / "lib_rnnoise" / "src" / "rnn_weights_xcore.c"
    assert generated.read_text() == checked_in.read_text()


def test_realtime(tmp_path):
    """A frame takes less than its 10 ms in a thread which has an eighth of a
    tile at 600 MHz"""
    binary = TESTS / "realtime" / "bin" / "realtime.xe"
    assert binary.exists(), f"Cannot find {binary}"
    stdout = run(["xsim", binary], tmp_path)
    print(stdout)
    longest = int(re.search(r"longest (\d+) us", stdout).group(1))
    assert "PASS" in stdout
    assert longest < 10000
