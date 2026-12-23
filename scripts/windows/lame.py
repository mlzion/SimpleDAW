#!/usr/bin/env python3
"""Acquire and build the pinned standalone Windows LAME encoder."""
from __future__ import annotations
import argparse, hashlib, shutil, subprocess, tarfile, urllib.request
from pathlib import Path

URL = "https://deb.debian.org/debian/pool/main/l/lame/lame_3.100.orig.tar.gz"
SHA256 = "ddfe36cab873794038ae2c1210557ad34857a4b6bdc515785d1da9e175b1da1e"
ARCHIVE = "lame_3.100.orig.tar.gz"

def digest(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for block in iter(lambda: f.read(1024 * 1024), b""): h.update(block)
    return h.hexdigest()

def acquire(directory: Path) -> None:
    directory.mkdir(parents=True, exist_ok=True)
    archive = directory / ARCHIVE
    if not archive.exists() or digest(archive) != SHA256:
        with urllib.request.urlopen(URL, timeout=60) as response, archive.open("wb") as out:
            shutil.copyfileobj(response, out)
    if digest(archive) != SHA256:
        raise SystemExit("LAME 3.100 source archive checksum mismatch")
    source = directory / "source"
    if source.exists(): shutil.rmtree(source)
    source.mkdir()
    with tarfile.open(archive, "r:gz") as tf:
        tf.extractall(source, filter="data")
    root = source / "lame-3.100"
    if not (root / "Makefile.MSVC").is_file() or not (root / "LICENSE").is_file():
        raise SystemExit("LAME source archive is missing expected build or license files")
    (directory / "SOURCE-SHA256.txt").write_text(f"{SHA256}  {ARCHIVE}\n", encoding="ascii")

def build(directory: Path, output: Path) -> None:
    source = directory / "source" / "lame-3.100"
    if not (directory / ARCHIVE).is_file() or digest(directory / ARCHIVE) != SHA256:
        raise SystemExit("verified LAME source archive is required")
    subprocess.run(["nmake", "/nologo", "/f", "Makefile.MSVC", "MSVCVER=Win64",
                    "ASM=NO", "MMX=NO", "MACHINE=/machine:X64"], cwd=source, check=True)
    exe = source / "output" / "lame.exe"
    output.mkdir(parents=True, exist_ok=True)
    shutil.copy2(exe, output / "lame.exe")
    for name in ("COPYING", "LICENSE", "README"):
        shutil.copy2(source / name, output / name)
    subprocess.run([str(output / "lame.exe"), "--version"], check=True)

def main() -> None:
    p = argparse.ArgumentParser()
    p.add_argument("command", choices=("acquire", "build")); p.add_argument("directory", type=Path)
    p.add_argument("output", nargs="?", type=Path)
    a = p.parse_args()
    if a.command == "acquire": acquire(a.directory)
    else:
        if a.output is None: p.error("build requires an output directory")
        build(a.directory, a.output)
if __name__ == "__main__": main()
