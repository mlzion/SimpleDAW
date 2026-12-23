"""Pack the staged Windows sources with UTF-8 names and verify the complete payload."""
import gzip
import hashlib
import sys
import tarfile
from pathlib import Path


def pack(stage, archive):
    # Use PAX paths rather than converting Windows filenames through a local code page.
    # Discard checkout times and machine-specific ownership for repeatable archives.
    def normalize(info):
        info.uid = info.gid = info.mtime = 0
        info.uname = info.gname = ''
        return info

    with archive.open('wb') as output, gzip.GzipFile(filename='', fileobj=output, mode='wb',
                                                    compresslevel=6, mtime=0) as compressed:
        with tarfile.open(fileobj=compressed, mode='w', format=tarfile.PAX_FORMAT,
                          encoding='utf-8') as bundle:
            bundle.add(stage, arcname='.', filter=normalize)


def verify(stage, archive):
    expected = {p.relative_to(stage).as_posix(): p for p in stage.rglob('*') if p.is_file()}
    count = len(expected)
    with tarfile.open(archive, 'r:gz', encoding='utf-8') as bundle:
        for member in bundle:
            if member.isdir():
                continue
            name = member.name.removeprefix('./')
            path = expected.pop(name, None)
            if not member.isfile() or path is None or path.suffix.lower() in ('.sf2', '.sf3'):
                raise ValueError(f'Unexpected source archive member: {name}')
            with path.open('rb') as original, bundle.extractfile(member) as archived:
                if hashlib.file_digest(original, 'sha256').digest() != hashlib.file_digest(archived, 'sha256').digest():
                    raise ValueError(f'Source archive content mismatch: {name}')
    if expected:
        raise ValueError(f'Missing {len(expected)} source files, including {next(iter(expected))}')
    print(f'Verified {count} archived source files against staging (SHA256).')


if __name__ == '__main__':
    source, destination = map(Path, sys.argv[1:])
    pack(source, destination)
    verify(source, destination)
