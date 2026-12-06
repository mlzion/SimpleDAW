"""Report SF2 byte size, SHA-256, metadata and sample header statistics."""
import hashlib
import json
import mmap
from pathlib import Path
import struct
import sys


def chunks(data, start, end):
    while start + 8 <= end:
        tag, length = struct.unpack_from("<4sI", data, start)
        begin = start + 8
        stop = begin + length
        if stop > end:
            raise ValueError(f"Truncated {tag!r}")
        yield tag, begin, stop
        start = stop + (length & 1)


def inspect(path):
    with path.open("rb") as stream, mmap.mmap(stream.fileno(), 0, access=mmap.ACCESS_READ) as data:
        if data[:4] != b"RIFF" or data[8:12] != b"sfbk":
            raise ValueError(f"Invalid SoundFont {path}")
        lists = {data[a:a+4]: dict((tag, (lo, hi)) for tag, lo, hi in chunks(data, a+4, b))
                 for kind, a, b in chunks(data, 12, len(data)) if kind == b"LIST"}
        info = lists[b"INFO"]
        tables = lists[b"pdta"]
        version = struct.unpack_from("<HH", data, info[b"ifil"][0])
        presets = list(struct.iter_unpack("<20sHHHIII", data[slice(*tables[b"phdr"])]))[:-1]
        samples = list(struct.iter_unpack("<20sIIIIIBbHH", data[slice(*tables[b"shdr"])]))[:-1]
        return {
            "file": path.name,
            "bytes": len(data),
            "sha256": hashlib.sha256(data).hexdigest(),
            "format_version": ".".join(map(str, version)),
            "bank_name": data[slice(*info[b"INAM"])].split(b"\0")[0].decode(errors="replace"),
            "banks": sorted({p[2] for p in presets}),
            "presets": len(presets),
            "gm_bank0_programs": len({p[1] for p in presets if p[2] == 0 and p[1] < 128}),
            "instrument_definitions": (tables[b"inst"][1] - tables[b"inst"][0]) // 22 - 1,
            "sample_headers": len(samples),
            "left_or_right_sample_headers": sum(bool(s[-1] & 6) for s in samples),
            "instrument_zone_records": (tables[b"ibag"][1] - tables[b"ibag"][0]) // 4 - 1,
            "instrument_modulator_records": (tables[b"imod"][1] - tables[b"imod"][0]) // 10 - 1,
        }


if __name__ == "__main__":
    print(json.dumps([inspect(Path(filename)) for filename in sys.argv[1:]], indent=2))
