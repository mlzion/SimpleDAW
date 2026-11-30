#!/usr/bin/env bash
set -euo pipefail
root=$(cd -- "$(dirname -- "$0")/../.." && pwd)
juce=$(realpath -- "${1:?Specify the JUCE Git checkout}")
tracktion=$(realpath -- "${2:?Specify the Tracktion Git checkout}")
out=$(realpath -m -- "${3:?Specify the output directory}")
version=$(sed -n 's/^project(SimpleDAW VERSION \([^ ]*\) .*/\1/p' "$root/CMakeLists.txt")
name="SimpleDAW-v${version}-Linux-x86_64-L0-CB1"
juce_rev=19edd538429c93d277bf95b55aaa7e3eb545f951
tracktion_rev=0a5f4e6a5f53d09c89b414a44386a12df7fa1ec6
source_rev=$(git -C "$root" rev-parse HEAD)
epoch=$(git -C "$root" show -s --format=%ct "$source_rev")
scratch=$(mktemp -d)
trap 'rm -rf -- "$scratch"' EXIT
mkdir -p "$out"
git -C "$root" archive --prefix=SimpleDAW/ "$source_rev" | tar -x -C "$scratch"
git -C "$juce" archive --prefix=JUCE/ "$juce_rev" | tar -x -C "$scratch"
git -C "$tracktion" archive --prefix=Tracktion/ "$tracktion_rev" | tar -x -C "$scratch"
printf 'SimpleDAW %s\nJUCE %s\nTracktion %s\n' "$source_rev" "$juce_rev" "$tracktion_rev" > "$scratch/SOURCE-REVISIONS.txt"
tar --sort=name --mtime="@$epoch" --owner=0 --group=0 --numeric-owner -C "$scratch" -cf - . |
    gzip -n > "$out/$name-source.tar.gz"
(cd "$out" && sha256sum "$name-source.tar.gz" > "$name-source.tar.gz.sha256")
