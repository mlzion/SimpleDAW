"""Report SF2 preset-directory counts and content verification times."""
import hashlib
from pathlib import Path
import struct
import sys
from time import perf_counter


def presets(path):
    with path.open("rb") as f:
        riff, size, form = struct.unpack("<4sI4s", f.read(12))
        if riff != b"RIFF" or form != b"sfbk":
            raise ValueError("Expected an SF2 RIFF")
        while f.tell() + 8 <= size + 8:
            tag, length = struct.unpack("<4sI", f.read(8))
            end = f.tell() + length
            if tag == b"LIST" and f.read(4) == b"pdta":
                while f.tell() + 8 <= end:
                    tag, length = struct.unpack("<4sI", f.read(8))
                    if tag == b"phdr":
                        if length < 38 or length % 38:
                            raise ValueError("Invalid phdr")
                        entries = struct.iter_unpack("<20sHHHIII", f.read(length))
                        return [(bank, program) for _, program, bank, *_ in list(entries)[:-1]]
                    f.seek(length + length % 2, 1)
            f.seek(end + length % 2)
    raise ValueError("Missing phdr")


print("bank,bytes,presets,gm_bank_0,percussion_bank_128,other_presets,directory_ms,sha256_ms,sha256")
for name in sys.argv[1:]:
    path = Path(name)
    start = perf_counter()
    ids = presets(path)
    directory = (perf_counter() - start) * 1000
    start = perf_counter()
    with path.open("rb") as f:
        digest = hashlib.file_digest(f, "sha256").hexdigest()
    digest_time = (perf_counter() - start) * 1000
    gm = sum(bank == 0 for bank, _ in ids)
    percussion = sum(bank == 128 for bank, _ in ids)
    print(f"{path.name},{path.stat().st_size},{len(ids)},{gm},{percussion},{len(ids)-gm-percussion},"
          f"{directory:.3f},{digest_time:.3f},{digest}")
