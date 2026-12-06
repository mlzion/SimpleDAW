"""Verify held voices across a loaded-bank switch and post-tail unload."""
import argparse
import ctypes as c
import ctypes.util
from pathlib import Path

from audition import BLOCK, Renderer


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("first", type=Path)
    parser.add_argument("second", type=Path)
    args = parser.parse_args()
    lib = c.CDLL(ctypes.util.find_library("fluidsynth"))
    lib.fluid_synth_sfload.argtypes = [c.c_void_p, c.c_char_p, c.c_int]
    lib.fluid_synth_sfunload.argtypes = [c.c_void_p, c.c_int, c.c_int]
    lib.fluid_synth_sfcount.argtypes = [c.c_void_p]
    lib.fluid_synth_get_active_voice_count.argtypes = [c.c_void_p]

    def render(switch):
        player = Renderer(args.first)
        synth = player.synth
        try:
            second = lib.fluid_synth_sfload(synth, bytes(args.second), 0)
            assert second >= 0 and lib.fluid_synth_sfcount(synth) == 2
            assert player.select(synth, 0, player.bank, 0, 0) == 0
            assert player.cc(synth, 0, 64, 127) == 0
            assert player.on(synth, 0, 60, 91) == 0
            output = (c.c_float * (2 * BLOCK))()
            capture = bytearray()
            for block in range(192):
                if block == 48:
                    assert player.off(synth, 0, 60) == 0
                    if switch:
                        assert player.select(synth, 0, second, 0, 4) == 0
                if block == 128:
                    assert player.cc(synth, 0, 64, 0) == 0
                assert player.render(synth, BLOCK, output, 0, 2, output, 1, 2) == 0
                capture.extend(bytes(output))
            for _ in range(6000):
                if not lib.fluid_synth_get_active_voice_count(synth):
                    break
                assert player.render(synth, BLOCK, output, 0, 2, output, 1, 2) == 0
            assert lib.fluid_synth_get_active_voice_count(synth) == 0
            assert player.select(synth, 0, second, 0, 4) == 0
            assert lib.fluid_synth_sfunload(synth, player.bank, 0) == 0
            assert lib.fluid_synth_sfcount(synth) == 1
            assert player.on(synth, 0, 64, 91) == 0
            assert player.render(synth, BLOCK, output, 0, 2, output, 1, 2) == 0
            assert any(output)
            return capture
        finally:
            player.close()

    reference = render(False)
    switched = render(True)
    assert reference == switched
    print("PASS: cross-bank program select leaves held piano capture sample-identical.")
    print("PASS: pedal release retires voices, old bank unloads, second bank remains playable.")

    lib.fluid_synth_get_voicelist.argtypes = [c.c_void_p, c.POINTER(c.c_void_p), c.c_int, c.c_int]
    lib.fluid_synth_get_voicelist.restype = None
    lib.fluid_voice_get_key.argtypes = [c.c_void_p]
    player = Renderer(args.first, polyphony=8)
    synth = player.synth
    try:
        assert player.select(synth, 0, player.bank, 0, 0) == 0
        assert player.cc(synth, 0, 64, 127) == 0
        assert player.on(synth, 0, 36, 91) == 0
        output = (c.c_float * (2 * BLOCK))()
        voices = (c.c_void_p * 8)()

        def keys():
            lib.fluid_synth_get_voicelist(synth, voices, len(voices), -1)
            return {lib.fluid_voice_get_key(voice) for voice in voices if voice}

        assert 36 in keys()
        for key in range(37, 73):
            assert player.on(synth, 0, key, 91) == 0
            assert player.render(synth, BLOCK, output, 0, 2, output, 1, 2) == 0
        assert 72 in keys() and 36 not in keys()
        assert player.cc(synth, 0, 64, 0) == 0
        for key in range(36, 73):
            player.off(synth, 0, key)
        for _ in range(6000):
            if not lib.fluid_synth_get_active_voice_count(synth):
                break
            assert player.render(synth, BLOCK, output, 0, 2, output, 1, 2) == 0
        assert lib.fluid_synth_get_active_voice_count(synth) == 0
        print("PASS: the 8-voice limit retires a held low note, plays the latest note and clears.")
    finally:
        player.close()


    def segmented_capture(frames):
        player = Renderer(args.first)
        synth = player.synth
        out = (c.c_float * (2 * frames))()
        capture = bytearray()
        try:
            for start in range(0, 16384, frames):
                if start == 0:
                    assert player.select(synth, 0, player.bank, 0, 0) == 0
                    assert player.on(synth, 0, 60, 100) == 0
                if start == 8192:
                    assert player.off(synth, 0, 60) == 0
                assert player.render(synth, frames, out, 0, 2, out, 1, 2) == 0
                capture.extend(bytes(out))
            return capture
        finally:
            player.close()

    assert segmented_capture(64) == segmented_capture(512)
    print("PASS: independent dry contexts match for 64- and 512-frame blocks at shared event boundaries.")


if __name__ == "__main__":
    main()
