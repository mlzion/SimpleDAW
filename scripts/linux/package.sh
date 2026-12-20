#!/usr/bin/env bash
set -euo pipefail
export LC_ALL=C
root=$(cd -- "$(dirname -- "$0")/../.." && pwd)
source "$root/scripts/linux/fluidsynth-source.sh"
build=$(realpath -- "${1:?Specify the Release build directory}")
tools=$(realpath -- "${2:?Specify the AppImage tool directory}")
out=$(realpath -m -- "${3:?Specify the output directory}")
test "$(uname -m)" = x86_64
(cd "$tools" && sha256sum -c "$root/scripts/linux/appimage-tools.sha256")
source_commit=$(git -C "$root" rev-parse HEAD)
if [[ -n $(git -C "$root" status --porcelain) ]]; then
    echo "Commit packaging and source changes before creating a traceable artifact." >&2
    exit 1
fi
stamp=SimpleDAW-tested-source-commit
if [[ ${SIMPLEDAW_LEVEL:-} == 2 && -f "$build/SimpleDAW-evaluation-source-commit" ]]; then
    stamp=SimpleDAW-evaluation-source-commit
fi
if [[ $(cat "$build/$stamp") != "$source_commit" ]]; then
    echo "Build and test this checkout with scripts/linux/build.sh first." >&2
    exit 1
fi
version=$(sed -n 's/^project(SimpleDAW VERSION \([^ ]*\) .*/\1/p' "$root/CMakeLists.txt")
name="SimpleDAW-v${version}-Linux-x86_64"
exe="$build/SimpleDAW_artefacts/Release/SimpleDAW"
scratch=$(mktemp -d)
trap 'rm -rf -- "$scratch"' EXIT
app="$scratch/AppDir"
mkdir -p "$app/usr/"{bin,lib,share/doc,share/applications,share/icons/hicolor/scalable/apps} "$out"
install -m644 "$build/Qualification.txt" "$app/usr/share/doc/SimpleDAW-verification.txt"
install -m755 "$root/scripts/linux/AppRun" "$app/AppRun"
install -m755 "$exe" "$app/usr/bin/SimpleDAW"
lame=/opt/simpledaw/lame
cmp "$lame/bin/lame" "$(dirname -- "$exe")/lame"
install -m755 "$lame/bin/lame" "$app/usr/bin/lame"
mkdir -p "$app/usr/share/doc/LAME"
install -m644 "$lame/"{COPYING,LICENSE,README} "$app/usr/share/doc/LAME/"
strip --strip-unneeded "$app/usr/bin/SimpleDAW"
diff -qr "$root/assets/Drum Samples" "$(dirname -- "$exe")/Drum Samples"
cp -a "$(dirname -- "$exe")/Drum Samples" "$app/usr/bin/"
install -m644 "$root/scripts/linux/simpledaw.desktop" "$app/simpledaw.desktop"
desktop-file-validate "$app/simpledaw.desktop"
ln -s ../../../simpledaw.desktop "$app/usr/share/applications/simpledaw.desktop"
install -m644 "$root/scripts/linux/simpledaw.svg" "$app/simpledaw.svg"
ln -s simpledaw.svg "$app/.DirIcon"
ln -s ../../../../../../simpledaw.svg "$app/usr/share/icons/hicolor/scalable/apps/simpledaw.svg"
cp -a "$root/"{COPYRIGHT,LICENSE,LICENSES,THIRD_PARTY_NOTICES.md} "$app/usr/share/doc/"
install -d "$app/usr/share/doc/SimpleDAW-CabinetIR"
install -m644 "$root/assets/CabinetIR/"{PROVENANCE.md,CC0-1.0.txt,manifest.json} "$app/usr/share/doc/SimpleDAW-CabinetIR/"
install -m644 "$root/assets/CabinetIR/captured/PROVENANCE.md" "$app/usr/share/doc/SimpleDAW-CabinetIR/CAPTURED.md"
printf '%s\n' "$source_commit" > "$app/usr/share/doc/SimpleDAW-source-commit.txt"

# JUCE resolves these desktop libraries with dlopen, so they do not all appear in ldd.
# Keep the loader, glibc and the host GL/DRI stack on the target system.
multiarch=/usr/lib/x86_64-linux-gnu
desktop_libraries=(libX11.so.6 libXext.so.6 libXcursor.so.1 libXrandr.so.2
    libXinerama.so.1 libXrender.so.1 libXss.so.1)
dependencies="$scratch/ldd.txt"
ldd "$exe" > "$dependencies"
ldd "$app/usr/bin/lame" >> "$dependencies"
for library in "${desktop_libraries[@]}"; do
    test -f "$multiarch/$library"
    ldd "$multiarch/$library" >> "$dependencies"
    printf '%s => %s/%s\n' "$library" "$multiarch" "$library" >> "$dependencies"
done
if grep -F "not found" "$dependencies"; then
    exit 1
fi
awk '$2 == "=>" && $3 ~ /^\// {print $1, $3}' "$dependencies" | sort -u |
while read -r soname path; do
    case "$soname" in
        libc.so.*|libm.so.*|libdl.so.*|libpthread.so.*|librt.so.*|libresolv.so.*|libutil.so.*|\
        libasound.so.*|libstdc++.so.*|libgcc_s.so.*|libGL.so.*|libGLX.so.*|libGLdispatch.so.*|libEGL.so.*) continue ;;
    esac
    install -m644 "$(readlink -f -- "$path")" "$app/usr/lib/$soname"
    resolved=$(readlink -f -- "$path")
    if [[ "$soname" == libfluidsynth.so.3 ]]; then
        if [[ "$resolved" != /usr/local/lib/* || "$(pkg-config --modversion fluidsynth)" != "$fluidsynth_version" ]] \
            || ! verify_fluidsynth_archive; then
            echo "Use the pinned FluidSynth build and matching source archive for packaging." >&2
            exit 1
        fi
        for notice in LICENSE AUTHORS; do
            tar -xOzf "$fluidsynth_archive" "fluidsynth-$fluidsynth_revision/$notice" \
                > "$app/usr/share/doc/FluidSynth-$notice"
        done
        printf 'FluidSynth %s (%s)\n' "$fluidsynth_version" "$fluidsynth_revision"
        continue
    fi
    package=$(dpkg-query -S "$resolved" 2>/dev/null || dpkg-query -S "${resolved#/usr}")
    package=${package%%:*}
    install -m644 "/usr/share/doc/$package/copyright" "$app/usr/share/doc/$package.copyright"
    dpkg-query -W -f='${binary:Package} ${Version} (${source:Package} ${source:Version})\n' "$package"
done | sort -u > "$app/usr/share/doc/Linux-runtime-packages.txt"
# Use host ALSA, its configuration and PCM plugins together. The host C++
# runtime also serves dynamically loaded sound providers and plugins.
patchelf --set-rpath '$ORIGIN/../lib' "$app/usr/bin/SimpleDAW"
patchelf --set-rpath '$ORIGIN/../lib' "$app/usr/bin/lame"
for library in "$app/usr/lib/"*.so.*; do
    patchelf --set-rpath '$ORIGIN' "$library"
done
readelf -d "$app/usr/bin/SimpleDAW" | grep -F '(RUNPATH)'

export ARCH=x86_64 APPIMAGE_EXTRACT_AND_RUN=1
export SOURCE_DATE_EPOCH=$(git -C "$root" show -s --format=%ct "$source_commit")
"$tools/appimagetool" --no-appstream --runtime-file "$tools/runtime-x86_64" "$app" "$scratch/$name.AppImage"
# Exercise the extracted payload with no host encoder lookup. Keep packaging
# independent of any desktop or audio device on the build host.
(
    cd "$scratch"
    unset APPIMAGE_EXTRACT_AND_RUN
    "$scratch/$name.AppImage" --appimage-extract >/dev/null
    test -x squashfs-root/usr/bin/lame
    squashfs-root/usr/bin/lame --version
    timeout 90 xvfb-run -a squashfs-root/AppRun --routing-export-test
)
install -m755 "$scratch/$name.AppImage" "$out/$name.AppImage"
install -m644 "$app/usr/share/doc/Linux-runtime-packages.txt" "$out/$name-runtime-packages.txt"
printf 'SimpleDAW packaging commit %s\n' "$source_commit" > "$out/$name-source.txt"
(cd "$out" && sha256sum "$name.AppImage" > "$name.AppImage.sha256")
