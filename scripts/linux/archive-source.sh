#!/usr/bin/env bash
set -euo pipefail
root=$(cd -- "$(dirname -- "$0")/../.." && pwd)
source "$root/scripts/linux/fluidsynth-source.sh"
juce=$(realpath -- "${1:?Specify the JUCE Git checkout}")
tracktion=$(realpath -- "${2:?Specify the Tracktion Git checkout}")
out=$(realpath -m -- "${3:?Specify the output directory}")
version=$(sed -n 's/^project(SimpleDAW VERSION \([^ ]*\) .*/\1/p' "$root/CMakeLists.txt")
name="SimpleDAW-v${version}-Linux-x86_64"
juce_rev=19edd538429c93d277bf95b55aaa7e3eb545f951
tracktion_rev=0a5f4e6a5f53d09c89b414a44386a12df7fa1ec6
source_rev=$(git -C "$root" rev-parse HEAD)
epoch=$(git -C "$root" show -s --format=%ct "$source_rev")
scratch=$(mktemp -d)
trap 'rm -rf -- "$scratch"' EXIT
mkdir -p "$out"
git -C "$root" archive --prefix=SimpleDAW/ "$source_rev" | tar -x -C "$scratch"
rm -- "$scratch/SimpleDAW/tests/fixtures/SimpleDAW_Test.sf2"
git -C "$juce" archive --prefix=JUCE/ "$juce_rev" | tar -x -C "$scratch"
git -C "$tracktion" archive --prefix=Tracktion/ "$tracktion_rev" | tar -x -C "$scratch"
printf 'SimpleDAW %s\nJUCE %s\nTracktion %s\n' "$source_rev" "$juce_rev" "$tracktion_rev" > "$scratch/SOURCE-REVISIONS.txt"
if [[ -f "$fluidsynth_archive" ]]; then
    verify_fluidsynth_archive
    mkdir "$scratch/FluidSynth"
    tar -xzf "$fluidsynth_archive" --strip-components=1 -C "$scratch/FluidSynth"
    printf 'FluidSynth %s\n' "$fluidsynth_revision" >> "$scratch/SOURCE-REVISIONS.txt"
fi
if [[ -f /opt/simpledaw/lame/lame_3.100.orig.tar.gz ]]; then
    mkdir "$scratch/LAME"
    cp /opt/simpledaw/lame/lame_3.100.orig.tar.gz "$scratch/LAME/"
    echo 'LAME 3.100 ddfe36cab873794038ae2c1210557ad34857a4b6bdc515785d1da9e175b1da1e' >> "$scratch/SOURCE-REVISIONS.txt"
fi
tar --sort=name --mtime="@$epoch" --owner=0 --group=0 --numeric-owner -C "$scratch" -cf - . |
    gzip -n > "$out/$name-source.tar.gz"
(cd "$out" && sha256sum "$name-source.tar.gz" > "$name-source.tar.gz.sha256")
