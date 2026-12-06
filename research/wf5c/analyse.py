# SPDX-License-Identifier: AGPL-3.0-only
"""Offline cabinet length proxy and RMS-matched synthetic amplifier examples."""
import csv
import hashlib
import json
import platform
import sys
import time
from pathlib import Path

import numpy as np
import scipy
from scipy.fft import irfft, rfft
from scipy.io import wavfile
from scipy.signal import fftconvolve, resample_poly

source, cabinets, output = (Path(argument) for argument in sys.argv[1:])
output.mkdir(exist_ok=True, parents=True)
manifest = json.loads((cabinets / "manifest.json").read_text())
irs = {}
for asset in manifest["irs"]:
    path = cabinets / asset["file"]
    assert hashlib.sha256(path.read_bytes()).hexdigest() == asset["sha256"]
    rate, pcm = wavfile.read(path)
    assert rate == 48000 and pcm.ndim == 1
    irs[path.stem] = pcm.astype(np.float64) / 2**31

with (output / "cabinet-tail.csv").open("w") as file:
    writer = csv.writer(file, lineterminator="\n")
    writer.writerow(["model", "frames", "energy_after_42_67ms_percent"])
    for model, ir in irs.items():
        writer.writerow([model, len(ir), f"{100 * np.sum(ir[2048:]**2) / np.sum(ir**2):.8f}"])

def rms(signal):
    return np.sqrt(np.mean(signal**2))

def amplitude(signal, frequency):
    angle = 2 * np.pi * frequency / 48000 * np.arange(len(signal))
    return 2 * abs(np.mean(signal * np.exp(-1j * angle)))

with (output / "responses.csv").open("w") as file:
    writer = csv.writer(file, lineterminator="\n")
    writer.writerow(["processor", "output_rms_increase_for_20dB_input", "high_level_h2_dbc", "high_level_h3_dbc"])
    for raw in sorted(source.glob("*.f32")):
        signal = np.fromfile(raw, np.float32).astype(np.float64)
        low = signal[4800:24000]
        high = signal[28800:48000]
        fundamental = amplitude(high, 250)
        writer.writerow([raw.stem, f"{20*np.log10(rms(high)/rms(low)):.2f}",
                         f"{20*np.log10(amplitude(high,500)/fundamental):.2f}",
                         f"{20*np.log10(amplitude(high,750)/fundamental):.2f}"])
        phrase = signal[48000:]
        matched = phrase * (.035 / rms(phrase))
        assert np.max(np.abs(matched)) < 1
        if raw.stem in {"FireAmp", "GrindAmp", "MidAmp", "BassAmp", "Tube"}:
            wavfile.write(output / f"{raw.stem}-matched.wav", 48000, np.round(32767 * matched).astype(np.int16))

def partitioned(ir, frames):
    """Uniform-partition stereo overlap add; output starts in the input block."""
    partitions = (len(ir) + frames - 1) // frames
    padded = np.pad(ir, (0, partitions * frames - len(ir)))
    response = rfft(padded.reshape(partitions, frames), 2 * frames)
    history = np.zeros((partitions, 2, frames + 1), np.complex128)
    overlap = np.zeros((2, frames))
    order = np.arange(partitions)
    step = 0

    def process(block):
        nonlocal step, overlap
        history[step] = rfft(block, 2 * frames)
        spectrum = np.einsum("pf,pcf->cf", response, history[(step - order) % partitions])
        combined = irfft(spectrum)
        current = combined[:, :frames] + overlap
        overlap = combined[:, frames:]
        step = (step + 1) % partitions
        return current
    return process

rng = np.random.default_rng(311)
with (output / "cabinet-proxy.csv").open("w") as file:
    writer = csv.writer(file, lineterminator="\n")
    writer.writerow(["rate", "frames", "target_ms", "ir_frames", "p95_us", "max_us", "oracle_abs_error"])
    for rate in (44100, 48000, 96000):
        for frames in (64, 128, 256):
            for target_ms in (43, 85, 170, 341):
                count = round(rate * target_ms / 1000)
                ir = resample_poly(irs["modelled_4x12_ceramic_room"], rate, 48000)
                # Longer cases deliberately retain a finite decaying stress tail.
                tail = rng.normal(0, 1e-4, max(0, count - len(ir)))
                ir = np.concatenate((ir[:count], tail))
                data = rng.normal(size=(96, 2, frames)) * .05
                process = partitioned(ir, frames)
                measured = []
                result = []
                for block in data:
                    start = time.perf_counter_ns()
                    current = process(block)
                    measured.append((time.perf_counter_ns() - start) / 1000)
                    result.append(current)
                linear = data.transpose(1, 0, 2).reshape(2, -1)
                expected = np.array([fftconvolve(ch, ir)[:len(ch)] for ch in linear])
                observed = np.array(result).transpose(1, 0, 2).reshape(2, -1)
                error = np.max(np.abs(expected - observed))
                assert error < 1e-10
                writer.writerow([rate, frames, target_ms, count, f"{np.percentile(measured,95):.2f}",
                                 f"{max(measured):.2f}", f"{error:.3g}"])
print(platform.platform(), np.__version__, scipy.__version__)
