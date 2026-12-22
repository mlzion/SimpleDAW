"""Prepare corresponding sources, then build only from the extracted archive (Python 3.12+)."""
import argparse
import hashlib
import os
import shutil
import subprocess
import tarfile
import urllib.request
import zipfile
from pathlib import Path

FLUID = '8a76c4f8c1cfa1476bbb3106dbfae5a6fc047fff'
PROXY = '33934de09af6a6627eb44e310a8079df009abdbb'
SOURCES = {
    'FluidSynth': (f'https://codeload.github.com/FluidSynth/fluidsynth/tar.gz/{FLUID}',
                   '0c164d76c5f7496346943e79bbb799ac875da0fc8d3dd87afcd68b036a2855d1'),
    'glib': ('https://download.gnome.org/sources/glib/2.84/glib-2.84.4.tar.xz',
             '8a9ea10943c36fc117e253f80c91e477b673525ae45762942858aef57631bb90'),
    'proxy-libintl': (f'https://codeload.github.com/frida/proxy-libintl/tar.gz/{PROXY}',
                      '4ab5af85ec6124cb526a15c58bbc0877d241807e30855779808dbf9292d861aa'),
    'pcre2-10.44': ('https://github.com/PCRE2Project/pcre2/releases/download/pcre2-10.44/pcre2-10.44.tar.bz2',
                    'd34f02e113cf7193a1ebf2770d3ac527088d485d4e047ed10e5d217c6ef5de96'),
    'wrap': ('https://github.com/mesonbuild/wrapdb/releases/download/pcre2_10.44-2/pcre2_10.44-2_patch.zip',
             '4336d422ee9043847e5e10dbbbd01940d4c9e5027f31ccdc33a7898a1ca94009'),
}


def prepare(root, cache):
    cache.mkdir(parents=True, exist_ok=True)
    subprojects = root / 'glib/subprojects'
    for name, (url, digest) in SOURCES.items():
        archive = cache / name
        if not archive.exists():
            partial = archive.with_suffix('.partial')
            try:
                with urllib.request.urlopen(url, timeout=60) as response, partial.open('wb') as output:
                    shutil.copyfileobj(response, output)
                if hashlib.sha256(partial.read_bytes()).hexdigest() != digest:
                    raise ValueError(f'Invalid downloaded SHA256 for {name}')
                partial.replace(archive)
            finally:
                partial.unlink(missing_ok=True)
        if hashlib.sha256(archive.read_bytes()).hexdigest() != digest:
            raise ValueError(f'Invalid SHA256 for {name}')
        if name == 'wrap':
            with zipfile.ZipFile(archive) as patch:
                patch.extractall(subprojects)
            continue
        dest = (root if name in ('glib', 'FluidSynth') else subprojects) / name
        with tarfile.open(archive) as package:
            for entry in package:
                if not entry.isfile() or entry.name.lower().endswith(('.sf2', '.sf3')):
                    continue  # No test banks or privileged symlinks in the archive.
                entry.name = entry.name.split('/', 1)[1]
                package.extract(entry, dest, filter='data')
    if any(path.suffix.lower() in ('.sf2', '.sf3') for path in root.rglob('*')):
        raise ValueError('Unexpected SoundFont bank in corresponding source')
    notices = root / 'SoundFont-Licenses'
    notices.mkdir()
    for source, name in [
        (Path(__file__).with_name('SoundFont.txt'), 'SoundFont.txt'),
        (root / 'FluidSynth/LICENSE', 'FluidSynth-LICENSE'),
        (root / 'FluidSynth/AUTHORS', 'FluidSynth-AUTHORS'),
        (root / 'glib/LICENSES/LGPL-2.1-or-later.txt', 'GLib-COPYING'),
        (subprojects / 'proxy-libintl/COPYING', 'proxy-libintl-COPYING'),
        (subprojects / 'pcre2-10.44/LICENCE', 'PCRE2-LICENCE'),
        (subprojects / 'pcre2-10.44/LICENSE.build', 'WrapDB-LICENSE'),
    ]:
        shutil.copyfile(source, notices / name)
    with (root / 'SOURCE-REVISIONS.txt').open('a', encoding='utf-8') as manifest:
        for name, (url, digest) in SOURCES.items():
            manifest.write(f'{name} {url} SHA256 {digest}\n')


def build(root, work):
    # Restrict GLib to core and GThread. GObject and GIO would pull in libffi and zlib.
    glib = work / 'glib'
    shutil.copytree(root / 'glib', glib)
    project = glib / 'meson.build'
    config = project.read_text(encoding='utf-8')
    for module in ('gobject', 'gmodule', 'gio', 'girepository', 'fuzzing', 'docs/reference'):
        config = config.replace(f"subdir('{module}')", '')
    config = config.replace("libffi_dep = dependency('libffi', version : '>= 3.0.0')", '')
    config = config.replace("libz_dep = dependency('zlib')", '')
    project.write_text(config, encoding='utf-8')
    prefix = work / 'install'
    gb = work / 'glib-build'
    subprocess.run(['meson', 'setup', gb, glib, '--vsenv', '--buildtype=release',
                    '--prefix', prefix, '--libdir=lib', '--wrap-mode=nodownload',
                    '--force-fallback-for=libpcre2-8,intl', '-Db_vscrt=md',
                    '-Ddefault_library=shared', '-Dtests=false', '-Dintrospection=disabled',
                    '-Dpcre2:grep=false', '-Dnls=disabled', '-Dauto_features=disabled'],
                   env=dict(os.environ, CC='cl', CXX='cl'), check=True)
    subprocess.run(['meson', 'install', '-C', gb], check=True,
                   env=dict(os.environ, CC='cl', CXX='cl'))

    fluid = work / 'FluidSynth'
    shutil.copytree(root / 'FluidSynth', fluid)
    # Upstream's pkg-config fallback assumes static PCRE/Intl/Iconv dependencies.
    # Link the two shared import libraries directly from our private prefix.
    shutil.copyfile(Path(__file__).with_name('FindGLib2.cmake'), fluid / 'cmake_admin/FindGLib2.cmake')
    fb = work / 'fluid-build'
    disabled = ('alsa aufile dbus jack ladspa libinstpatch libsndfile midishare network oss '
                'dsound wasapi waveout winmidi sdl3 pulseaudio pipewire readline openmp')
    subprocess.run(['cmake', '-S', fluid, '-B', fb, '-G', 'Visual Studio 17 2022', '-A', 'x64',
                    f'-DCMAKE_INSTALL_PREFIX={prefix.as_posix()}', '-DBUILD_SHARED_LIBS=ON',
                    '-DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreadedDLL', '-Dwindows-version=0x0A00',
                    # Keep /MD, but let the separately installed VC++ Redistributable supply the CRT.
                    '-DCMAKE_INSTALL_SYSTEM_RUNTIME_LIBS_SKIP=ON',
                    '-Denable-unicode=ON', *[f'-Denable-{x}=OFF' for x in disabled.split()]], check=True)
    subprocess.run(['cmake', '--build', fb, '--config', 'Release', '--target', 'install', '--parallel', '2'], check=True)

    # Only the four shared targets from these sources may enter the ZIP.
    expected = {'fluidsynth-3.dll', 'glib-2.0-0.dll', 'gthread-2.0-0.dll', 'intl-8.dll'}
    installed = {f.name.lower() for f in (prefix / 'bin').glob('*.dll')}
    if installed != expected:
        raise ValueError(f'Unexpected SoundFont runtime inventory: {sorted(installed)}')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('mode', choices=['prepare', 'build'])
    parser.add_argument('archive_root', type=Path)
    parser.add_argument('work', type=Path)
    args = parser.parse_args()
    (prepare if args.mode == 'prepare' else build)(args.archive_root.resolve(), args.work.resolve())
