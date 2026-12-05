#!/usr/bin/env python3
"""Render a user-supplied amp-only capture and native Plexi through the same IR."""
import argparse
from hashlib import sha256
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

import numpy as np
from scipy.io import wavfile
from scipy.signal import fftconvolve

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('executable', type=Path)
parser.add_argument('model', type=Path)
parser.add_argument('dry_wav', type=Path)
parser.add_argument('cabinet_wav', type=Path)
parser.add_argument('output_dir', type=Path)
parser.add_argument('--kind', choices=['full', 'a1'], default='full')
parser.add_argument('--compare-lite', action='store_true')
parser.add_argument('--nam-input-db', type=float, default=0)
args = parser.parse_args()

def read(path):
    rate, data = wavfile.read(path)
    if rate != 48000 or data.ndim != 1:
        raise ValueError(f'{path} must be mono 48 kHz')
    if data.dtype.kind == 'i':
        data = data.astype(np.float64) / (1 << (data.dtype.itemsize * 8 - 1))
    return data.astype(np.float32)

source = read(args.dry_wav)
if not np.isfinite(source).all() or not np.any(source):
    raise ValueError('DI must be finite and nonzero')
impulse = read(args.cabinet_wav)
limited = impulse.size > 8192
impulse = impulse[:8192].copy()
impulse *= min(1, 1 / np.max(np.abs(impulse)), 1 / np.linalg.norm(impulse))
if limited:
    impulse[-240:] *= 1 - np.arange(240) / 240
args.output_dir.mkdir(parents=True, exist_ok=True)
dry = source * (10 ** (args.nam_input_db / 20))
if not np.isfinite(dry).all() or np.max(np.abs(dry)) > 1:
    raise ValueError('Capture calibration would exceed full scale')
length = len(source)
with TemporaryDirectory() as scratch:
    def render(kind, data):
        in_file = Path(scratch) / 'in.f32'
        out_file = Path(scratch) / 'out.f32'
        np.pad(data, (128, (-length) % 128 + 128)).astype('<f4').tofile(in_file)
        subprocess.run([args.executable.resolve(), 'render', kind, args.model, args.model, in_file, out_file],
                       check=True)
        return out_file.read_bytes()

    targets = [(args.kind, dry), ('plexi', source)]
    if args.compare_lite:
        targets.append(('lite', dry))
    wet = []
    for kind, data in targets:
        first = render(kind, data)
        repeat = render(kind, data)
        if first != repeat:
            raise ValueError(f'{kind} repeat is not byte-identical')
        latency = 4 if kind == 'plexi' else 0
        samples = np.frombuffer(first, dtype='<f4')
        convolved = fftconvolve(samples, impulse)[128 + latency:128 + latency + length]
        wet.append((kind, np.float64(convolved)))
        print(kind, 'raw_sha256', sha256(first).hexdigest())

mask = np.abs(source) > .005 * np.max(np.abs(source))
def rms(samples):
    return np.sqrt(np.mean(samples[mask] ** 2))
gains = [0.1 / rms(samples) for _, samples in wet]
shared_attenuation = min(1, *(.88 / np.max(np.abs(samples * gain)) for (_, samples), gain in zip(wet, gains)))
for (kind, samples), gain in zip(wet, gains):
    matched = samples * gain * shared_attenuation
    wavfile.write(args.output_dir / f'{kind}-marshall-1960ax.wav', 48000, matched.astype(np.float32))
    print(kind, 'active_rms_dbfs', round(20 * np.log10(rms(matched)), 3),
          'output_trim_db', round(20 * np.log10(gain * shared_attenuation), 3))
