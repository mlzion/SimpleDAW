#!/usr/bin/env bash
set -euo pipefail
here=$(cd -- "$(dirname -- "$0")" && pwd)
directory=$(realpath -m -- "${1:?Specify a tool directory}")
mkdir -p "$directory"
cd "$directory"
curl -fLS --retry 3 -o appimagetool \
    https://github.com/AppImage/appimagetool/releases/download/1.9.1/appimagetool-x86_64.AppImage
curl -fLS --retry 3 -o runtime-x86_64 \
    https://github.com/AppImage/type2-runtime/releases/download/20251108/runtime-x86_64
sha256sum -c "$here/appimage-tools.sha256"
chmod +x appimagetool
