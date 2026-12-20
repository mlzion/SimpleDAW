#!/usr/bin/env bash
# Build the standalone encoder with its own copy of libmp3lame. The application
# communicates only via files and process arguments.
set -euo pipefail
prefix=/opt/simpledaw/lame
mkdir -p "$prefix"
archive="$prefix/lame_3.100.orig.tar.gz"
if [[ ! -f "$archive" ]]; then
    curl -fLsS --retry 3 https://deb.debian.org/debian/pool/main/l/lame/lame_3.100.orig.tar.gz -o "$archive"
fi
echo "ddfe36cab873794038ae2c1210557ad34857a4b6bdc515785d1da9e175b1da1e  $archive" | sha256sum -c -
src=$(mktemp -d)
trap 'rm -rf -- "$src"' EXIT
tar -xzf "$archive" --strip-components=1 -C "$src"
cd "$src"
CFLAGS='-O2 -fcommon' ./configure --prefix="$prefix" --disable-shared --enable-static --disable-gtktest
make -j2
make install
cp COPYING LICENSE README "$prefix/"
"$prefix/bin/lame" --version
