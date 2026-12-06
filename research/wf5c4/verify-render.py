#!/usr/bin/env python3
"""Measure float render repeatability, shared cabinet response and switch behavior."""
from hashlib import sha256
from pathlib import Path
import sys

import numpy as np
from scipy.io import wavfile
from scipy.signal import fftconvolve

root, cabinet = map(Path, sys.argv[1:3])
rate, ir = wavfile.read(cabinet)
assert rate == 48000 and ir.ndim == 1
tap_count = min(8192, len(ir))
window = ir[:tap_count].astype(float) / (1 << (ir.dtype.itemsize * 8 - 1))
window *= min(1, 1 / np.max(np.abs(window)), 1 / np.linalg.norm(window))
if len(ir) > tap_count:
    window[-240:] *= 1 - np.arange(240) / 240

def read(name):
    return np.fromfile(root / (name + '.f32'), dtype='<f4')

dry = read('sample')
activity = np.abs(dry[128:-128]) > .005 * np.max(np.abs(dry))
def db(value):
    return 20 * np.log10(value)

for name in ('full', 'lite', 'a1', 'plexi', 'switch'):
    path = root / (name + '.f32')
    rendered = read(name)
    assert len(rendered) == len(dry) and np.isfinite(rendered).all()
    assert path.read_bytes() == (root / (name + '.repeat.f32')).read_bytes()
    shift = 4 if name == 'plexi' else 0
    output = fftconvolve(rendered, window)[128 + shift:len(rendered) - 128 + shift]
    rms = np.sqrt(np.mean(output[activity] ** 2))
    print(f'{name}: SHA-256 {sha256(path.read_bytes()).hexdigest()}; cabinet active RMS {db(rms):.2f} dBFS; '
          f'trim to -20 dBFS {db(.1 / rms):+.2f} dB; peak after trim {db(np.max(np.abs(output)) * .1 / rms):.2f} dBFS')

a, b, switched = map(read, ('full', 'lite', 'switch'))
start, end = 60000, 61680
assert np.any(np.abs(dry[start:end]) > .1)
assert np.array_equal(switched[:start], a[:start]) and np.array_equal(switched[end:], b[end:])
alpha = np.clip((np.arange(len(a)) - start) / (end - start), 0, 1)
error = np.max(np.abs(switched - (1 - alpha) * a - alpha * b))
assert error < 1e-6
step = np.max(np.abs(np.diff(switched[start:end + 1])))
print(f'active switch maximum error versus expected 35 ms blend {error:.9g}')
print(f'active switch maximum adjacent-sample change including input waveform slope {step:.9g}')
