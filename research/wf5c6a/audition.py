#!/usr/bin/env python3
"""Reproduce the level-matched audition and core response probes."""
import csv
from hashlib import sha256
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

import numpy as np
from scipy.io import wavfile
from scipy.signal import fftconvolve

exe, inputs, cabinets, output = map(Path, sys.argv[1:])
output.mkdir(parents=True, exist_ok=True)
rate = 48000

def read(path):
    sr, samples = wavfile.read(path)
    assert sr == rate and samples.ndim == 1 and samples.dtype.kind == 'i'
    samples = samples.astype(np.float64) / (1 << (samples.dtype.itemsize * 8 - 1))
    assert np.isfinite(samples).all() and np.any(samples)
    return samples

def riff():
    data = np.zeros(rate * 6)
    def put(name, start, length, gain=1):
        sound = read(inputs / (name + '.wav'))[:round(length * rate)].copy()
        fade = min(len(sound), 400)
        sound[-fade:] *= np.linspace(1, 0, fade, endpoint=False)
        frame = round(start * rate)
        data[frame:frame + len(sound)] += gain * sound
    put('E2_s1_soft_01', .1, .68)
    put('E2_s1_01', .9, .7)
    for i, name in enumerate(['E2_s1_01', 'A2_s2_01', 'D3_s3_01', 'G3_s4_01', 'B3_s5_01']):
        put(name, 1.8 + .018 * i, 1.6, .61)
    for i in range(6):
        put('E2_s1_01', 3.55 + .16 * i, .10, .65)
    put('D3_s3_01', 4.7, 1.12)
    return data * (.4 / np.max(np.abs(data)))

def ir(name):
    taps = read(cabinets / name)
    shortened = len(taps) > 8192
    taps = taps[:8192].copy()
    taps *= min(1, 1 / np.max(np.abs(taps)), 1 / np.linalg.norm(taps))
    if shortened:
        taps[-240:] *= 1 - np.arange(240) / 240
    return taps

def db(amplitude):
    return 20 * np.log10(max(1e-15, amplitude))

def rms(samples):
    return np.sqrt(np.mean(np.square(samples)))

with TemporaryDirectory(dir=output) as temp:
    temp = Path(temp)
    def render(data, kind, drive, tone, stage, amp='none'):
        prefix = 4096
        inp, out = temp / 'input.f32', temp / 'result.f32'
        np.pad(data, (prefix, 128 + (-len(data)) % 128)).astype('<f4').tofile(inp)
        latency = float(subprocess.check_output(
            [str(exe), 'render', kind, str(drive), str(tone), str(stage), amp, str(inp), str(out)],
            text=True))
        signal = np.fromfile(out, dtype='<f4').astype(np.float64)
        assert len(signal) >= prefix + len(data) and np.isfinite(signal).all()
        return signal, prefix + round(latency)

    with (output / 'response.csv').open('w', newline='') as stream:
        writer = csv.writer(stream, lineterminator="\n")
        writer.writerow(['kind','normalized_drive','normalized_tone','oversampling_factor','small_93.75Hz_db',
                         'small_375Hz_db','small_3000Hz_db','375Hz_output_step_for_18.06dB_input_db',
                         'h2_dbc','h3_dbc','21000_fold_dbc','peak_step_at_burst'])
        time = np.arange(16384) / rate
        def sine(hz, peak):
            return peak * np.sin(2 * np.pi * hz * time)
        def spectrum(samples, frequency):
            return abs(np.dot(samples[8192:], np.exp(-2j * np.pi * frequency * time[8192:])))
        for kind in ['ts', 'native-mid', 'rat', 'native-hard']:
            stages = (0,1,2) if kind in ('ts','rat') else (1,)
            for stage in stages:
                for drive,tone in ((.2,.25),(.55,.5),(.85,.75)):
                    def run(x):
                        y, start = render(x, kind, drive, tone, stage)
                        return y[start:start + len(x)]
                    response = [db(rms(run(sine(f,.025))[-8192:]) / rms(sine(f,.025)[-8192:]))
                                for f in (93.75,375,3000)]
                    loud = run(sine(375,.2))
                    quiet = run(sine(375,.025))
                    fundamental = spectrum(loud,375)
                    folded = run(sine(9000,.4))
                    burst = sine(375,.2)
                    burst[:4096] = 0
                    limited = run(burst)
                    values = [*response,db(rms(loud[-8192:])/rms(quiet[-8192:])),
                              db(spectrum(loud,750)/fundamental),db(spectrum(loud,1125)/fundamental),
                              db(spectrum(folded,21000)/spectrum(folded,9000)),np.max(np.abs(np.diff(limited)))]
                    writer.writerow([kind,drive,tone,1 if kind == "native-mid" else 1 << stage,*(f'{value:.5f}' for value in values)])

    guitar = riff()
    bass = read(inputs / 'bass-E.wav')[:rate * 3]
    bass = bass * (.35 / np.max(np.abs(bass)))
    bass[-480:] *= np.linspace(1, 0, 480)
    with (output / 'audio-matches.csv').open('w', newline='') as stream:
        writer = csv.writer(stream, lineterminator="\n")
        writer.writerow(['input','amp','setting','kind','active_rms_dbfs','output_trim_db','wav_sha256'])
        fixtures = [
            ('guitar', guitar, 'clean', ir('modelled_1x12_combo_cone.wav')),
            ('guitar', guitar, 'plexi', ir('captured/emerald_01.wav')),
            ('bass', bass, 'clean', ir('modelled_1x12_combo_cone.wav'))
        ]
        for instrument, source, amp, cabinet in fixtures:
            wavfile.write(output / f'{instrument}-dry.wav', rate, np.int16(source * 32767))
            active = np.abs(source) > np.max(np.abs(source)) * .008
            for setting, drive, tone in [('low', .2, .25), ('high', .85, .75)]:
                variants = []
                for kind in ('ts', 'rat', 'native-mid', 'native-hard'):
                    data, offset = render(source, kind, drive, tone, 1, amp)
                    wet = fftconvolve(data, cabinet)[offset:offset + len(source)]
                    trim = .1 / rms(wet[active])
                    variants.append((kind, wet, trim))
                room = min(1., *(.88 / np.max(np.abs(wet) * trim) for _,wet,trim in variants))
                for kind, wet, trim in variants:
                    file = output / f'{instrument}-{amp}-{setting}-{kind}.wav'
                    result = wet * trim * room
                    wavfile.write(file, rate, np.int16(np.rint(32767 * result)))
                    writer.writerow([instrument,amp,setting,kind,f'{db(rms(result[active])):.5f}',
                                     f'{db(trim * room):+.5f}',sha256(file.read_bytes()).hexdigest()])
