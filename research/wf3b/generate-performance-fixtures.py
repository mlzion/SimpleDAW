"""Generate original type-0 MIDI fixtures. Run from the desired output folder."""
from pathlib import Path
import struct


def vlq(value):
    parts = [value & 127]
    while value >= 128:
        value >>= 7
        parts.insert(0, (value & 127) | 128)
    return bytes(parts)


def write(name, events):
    track = bytearray(b'\x00\xff\x51\x03\x07\xa1\x20')
    previous = 0
    for tick, message in events:
        track.extend(vlq(tick - previous))
        track.extend(message)
        previous = tick
    track.extend(b'\x00\xff\x2f\x00')
    Path(name + '.mid').write_bytes(
        b'MThd' + struct.pack('>IHHH', 6, 0, 1, 480)
        + b'MTrk' + struct.pack('>I', len(track)) + track
    )


for name, status, values, centre in (
    ('pitch-bend', 0xE0, [(0, 64), (0, 96), (0, 32), (0, 64)], (0, 64)),
    ('modulation', 0xB0, [(1, 0), (1, 96), (1, 32), (1, 0)], (1, 0)),
    ('expression', 0xB0, [(11, 100), (11, 45), (11, 85), (11, 127)], (11, 127)),
    ('polyphonic-aftertouch', 0xA0, [(60, 0), (60, 96), (60, 48), (60, 0)], (60, 0)),
    ('channel-aftertouch', 0xD0, [(0,), (96,), (48,), (0,)], (0,)),
):
    events = [(0, (0x90, 60, 96))]
    events.extend((tick, (status, *data)) for tick, data in zip((0, 240, 480, 720), values))
    events.extend(((960, (0x80, 60, 0)), (960, (status, *centre))))
    write(name, events)

write('sustain', [
    (0, (0xB0, 64, 127)), (0, (0x90, 60, 94)), (120, (0x90, 64, 87)),
    (240, (0x90, 67, 90)), (480, (0x80, 60, 0)), (480, (0x80, 64, 0)),
    (480, (0x80, 67, 0)), (1440, (0xB0, 64, 0)),
])
