"""Write original MIDI examples and level-matched, dry FluidSynth renders."""
import argparse
import array
import ctypes as c
import ctypes.util
import json
import math
from pathlib import Path
import struct
import sys
import wave

PROGRAMS = {
    "acoustic-piano": (0, 60), "electric-piano": (4, 60),
    "nylon-guitar": (24, 52), "electric-guitar": (27, 52),
    "acoustic-bass": (32, 36), "electric-bass": (33, 36),
    "strings": (48, 57), "trumpet": (56, 60),
    "flute": (73, 67), "organ": (19, 57),
}
RATE = 48000
BLOCK = 64
TICK_FRAMES = 50  # 480 PPQ at 120 BPM


def variable_length(value):
    result = [value & 127]
    while value >= 128:
        value >>= 7
        result.insert(0, (value & 127) | 128)
    return bytes(result)


def performance(program, root):
    events = [(0, 0xc0, program, 0), (0, 0xb0, 11, 109)]
    if program in (0, 4):
        events += [(24, 0xb0, 64, 127), (960, 0xb0, 64, 0),
                   (1200, 0xb0, 64, 127), (1872, 0xb0, 64, 0)]
    for tick, interval, velocity, duration in (
        (0, 0, 70, 360), (192, 4, 81, 456), (384, 7, 97, 440),
        (672, 12, 112, 328), (960, 9, 92, 230), (1200, 5, 83, 260),
        (1440, 2, 71, 240), (1680, 0, 95, 480),
    ):
        if program in (32, 33, 56, 73):
            duration = min(duration, 182)
        events.extend(((tick, 0x90, root + interval, velocity),
                       (tick + duration, 0x80, root + interval, 0)))
    if program in (48, 56, 73, 19):
        events.extend(((384, 0xb0, 11, 88), (672, 0xb0, 11, 116),
                       (1440, 0xb0, 11, 95)))
    return sorted(events)


def write_midi(path, events):
    track = bytearray(b"\x00\xff\x51\x03\x07\xa1\x20")
    last = 0
    for tick, status, first, second in events:
        track.extend(variable_length(tick - last))
        track.extend((status, first) if status == 0xc0 else (status, first, second))
        last = tick
    track.extend(b"\x00\xff\x2f\x00")
    path.write_bytes(b"MThd" + struct.pack(">IHHH", 6, 0, 1, 480)
                     + b"MTrk" + struct.pack(">I", len(track)) + track)


class Renderer:
    def __init__(self, path, polyphony=None):
        lib = c.CDLL(ctypes.util.find_library("fluidsynth"))
        pointer = c.c_void_p
        integer = c.c_int
        string = c.c_char_p

        def api(name, result, *args):
            function = getattr(lib, name)
            function.restype = result
            function.argtypes = args
            return function

        self.settings = api("new_fluid_settings", pointer)()
        set_int = api("fluid_settings_setint", integer, pointer, string, integer)
        set_num = api("fluid_settings_setnum", integer, pointer, string, c.c_double)
        set_num(self.settings, b"synth.sample-rate", RATE)
        for setting in (b"reverb.active", b"chorus.active", b"dynamic-sample-loading"):
            set_int(self.settings, b"synth." + setting, 0)
        if polyphony is not None:
            set_int(self.settings, b"synth.polyphony", polyphony)
        self.synth = api("new_fluid_synth", pointer, pointer)(self.settings)
        self.delete_synth = api("delete_fluid_synth", None, pointer)
        self.delete_settings = api("delete_fluid_settings", None, pointer)
        self.bank = api("fluid_synth_sfload", integer, pointer, string, integer)(
            self.synth, str(path).encode(), 0)
        if self.bank < 0:
            self.close()
            raise ValueError(f"Cannot load {path}")
        self.select = api("fluid_synth_program_select", integer, pointer,
                          integer, integer, integer, integer)
        self.reset = api("fluid_synth_system_reset", integer, pointer)
        self.cc = api("fluid_synth_cc", integer, pointer, integer, integer, integer)
        self.on = api("fluid_synth_noteon", integer, pointer, integer, integer, integer)
        self.off = api("fluid_synth_noteoff", integer, pointer, integer, integer)
        self.render = api("fluid_synth_write_float", integer, pointer, integer,
                          pointer, integer, integer, pointer, integer, integer)

    def close(self):
        self.delete_synth(self.synth)
        self.delete_settings(self.settings)

    def play(self, events):
        self.reset(self.synth)
        buffer = (c.c_float * (2 * BLOCK))()
        clip = array.array("f")
        position = 0
        for frame in range(0, RATE * 5, BLOCK):
            while position < len(events) and events[position][0] * TICK_FRAMES <= frame:
                _, status, first, second = events[position]
                if status == 0xc0:
                    if self.select(self.synth, 0, self.bank, 0, first) < 0:
                        raise ValueError(f"Missing GM program {first}")
                elif status == 0xb0:
                    self.cc(self.synth, 0, first, second)
                elif status == 0x90:
                    self.on(self.synth, 0, first, second)
                else:
                    self.off(self.synth, 0, first)
                position += 1
            if self.render(self.synth, BLOCK, buffer, 0, 2, buffer, 1, 2) < 0:
                raise RuntimeError("Audio rendering failed")
            clip.extend(buffer)
        return clip


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("banks", nargs="*", type=Path,
                        help="Only supply banks cleared for the intended use")
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    events = {name: performance(*patch) for name, patch in PROGRAMS.items()}
    for name, phrase in events.items():
        write_midi(args.output / f"{name}.mid", phrase)
    levels = {}
    for bank in args.banks:
        renderer = Renderer(bank)
        try:
            folder = args.output / bank.stem
            folder.mkdir(exist_ok=True)
            for name, phrase in events.items():
                samples = renderer.play(phrase)
                rms = math.sqrt(sum(x*x for x in samples[:RATE * 5]) / (RATE * 5))
                peak = max(map(abs, samples))
                if not math.isfinite(rms) or rms <= 0 or peak <= 0:
                    raise ValueError(f"Invalid signal for {bank}, {name}")
                gain = min(10 ** (-24 / 20) / rms, 10 ** (-2 / 20) / peak)
                pcm = array.array("h", (round(value * gain * 32767) for value in samples))
                if sys.byteorder == "big":
                    pcm.byteswap()
                with wave.open(str(folder / f"{name}.wav"), "wb") as stream:
                    stream.setparams((2, 2, RATE, 0, "NONE", "not compressed"))
                    stream.writeframes(pcm.tobytes())
                levels[f"{bank.stem}/{name}"] = {
                    "raw_peak_dbfs": 20 * math.log10(peak),
                    "trim_db": 20 * math.log10(gain),
                    "matched_rms_dbfs": 20 * math.log10(rms * gain),
                }
        finally:
            renderer.close()
    (args.output / "levels.json").write_text(json.dumps(levels, indent=2) + "\n")


if __name__ == "__main__":
    main()
