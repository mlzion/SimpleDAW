#!/usr/bin/env python3
"""Verify JUCE's 440 Hz test signal at a paced, two-channel ALSA PCM sink."""

import array
import math
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import threading
import time

binary = Path(sys.argv[1]).resolve()
for mode in ("output", "duplex"):
    with tempfile.TemporaryDirectory() as temporary:
        home = Path(temporary)
        fifo = home / "pcm.fifo"
        os.mkfifo(fifo)
        (home / ".asoundrc").write_text(f"""
pcm.l0out {{
  type plug
  slave {{ pcm "l0sink" format FLOAT_LE channels 2 }}
  hint {{ show on description "SimpleDAW L0 Output" }}
}}
pcm.l0sink {{
  type file
  slave.pcm "null"
  file "{fifo}"
  format "raw"
}}
pcm.l0in {{
  type plug
  slave {{ pcm "null" channels 2 }}
  hint {{ show on description "SimpleDAW L0 Input" }}
}}
""")
        captured = bytearray()
        # Hold one end open across ALSA's probe opens and closes. Pace the
        # otherwise unclocked null PCM and cap the amount retained in memory.
        fd = os.open(fifo, os.O_RDWR | os.O_NONBLOCK)
        stop = threading.Event()

        def read_sink():
            while not stop.is_set():
                try:
                    data = os.read(fd, 2048)
                except BlockingIOError:
                    data = b""
                if len(captured) < 2_000_000:
                    captured.extend(data)
                time.sleep(max(0.001, len(data) / (48000 * 8)))

        reader = threading.Thread(target=read_sink)
        reader.start()
        try:
            subprocess.run([str(binary), f"--linux-alsa-{mode}-test"],
                           env={**os.environ, "HOME": str(home)}, check=True, timeout=20)
        finally:
            stop.set()
            reader.join()
            os.close(fd)

        samples = array.array("f")
        samples.frombytes(captured[:len(captured) // 8 * 8])
        # Use non-overlapping 100 ms windows, where 440 Hz is exactly 44 cycles.
        # Find at least four windows with strong fundamental on each channel
        # and require an entire silent window before the tone.
        frames = 4800
        sine = [math.sin(2 * math.pi * 440 * i / 48000) for i in range(frames)]
        cosine = [math.cos(2 * math.pi * 440 * i / 48000) for i in range(frames)]
        silent = False
        tone_windows = 0
        for start in range(0, len(samples) - frames * 2 + 1, frames * 2):
            left = samples[start:start + frames * 2:2]
            right = samples[start + 1:start + frames * 2:2]
            if max(map(abs, left)) < 1e-5 and max(map(abs, right)) < 1e-5:
                silent = True
            amplitudes = [
                2 * math.hypot(sum(a * b for a, b in zip(channel, sine)),
                               sum(a * b for a, b in zip(channel, cosine))) / frames
                for channel in (left, right)
            ]
            if silent and min(amplitudes) > 0.25 and abs(amplitudes[0] - amplitudes[1]) < 0.02:
                tone_windows += 1
        if tone_windows < 4:
            raise SystemExit(f"ALSA {mode}: expected 440 Hz on both outputs after silence; got {tone_windows} windows")
        print(f"PASS ALSA {mode}: {tone_windows} stereo 440 Hz windows after silence", flush=True)
