#!/usr/bin/env bash
set -euo pipefail
image=$(realpath -- "${1:?Specify the AppImage}")
mode=${2:-x11}
test "$(id -u)" -ne 0
test ! -e /dev/fuse
umask 077
base=$(mktemp -d)
app_pid=
session_pid=
cleanup() {
    if [[ -n "$app_pid" ]]; then kill "$app_pid" 2>/dev/null || true; fi
    if [[ -n "$session_pid" ]]; then kill "$session_pid" 2>/dev/null || true; fi
    if [[ -d "${appdir:-}" ]]; then chmod -R u+w "$appdir"; fi
    rm -rf -- "$base"
}
trap cleanup EXIT
export HOME="$base/home" XDG_CONFIG_HOME="$base/config" XDG_RUNTIME_DIR="$base/runtime"
export XDG_DATA_HOME="$base/data" XDG_CACHE_HOME="$base/cache" TMPDIR="$base/tmp"
mkdir -p "$HOME/Documents" "$XDG_CONFIG_HOME" "$XDG_RUNTIME_DIR" "$TMPDIR" "$base/other directory"
if [[ "$mode" == xwayland ]]; then
    unset DISPLAY XAUTHORITY
    export XDG_SESSION_TYPE=wayland WAYLAND_DISPLAY=simpledaw-wayland
    weston --backend=headless --renderer=pixman --width=1600 --height=1000 --xwayland \
        --socket="$WAYLAND_DISPLAY" --idle-time=0 --log="$base/weston.log" &
    session_pid=$!
    for ((attempt=0; attempt<100; attempt++)); do
        export DISPLAY=$(sed -n 's/.*xserver listening on display \(:[0-9]*\).*/\1/p' "$base/weston.log" 2>/dev/null | tail -n1)
        if [[ -n "$DISPLAY" ]] && xdpyinfo >/dev/null 2>&1; then break; fi
        sleep 0.1
    done
    cat "$base/weston.log"
    xdpyinfo >/dev/null
elif [[ "$mode" == x11 ]]; then
    openbox > "$base/openbox.log" 2>&1 &
    session_pid=$!
else
    echo "Use x11 or xwayland." >&2
    exit 2
fi
cp -- "$image" "$base/SimpleDAW owner test.AppImage"
image="$base/SimpleDAW owner test.AppImage"
cd "$base/other directory"
unset APPIMAGE_EXTRACT_AND_RUN
echo "Checking explicit extraction and packaged resources"
"$image" --appimage-extract > "$base/extract.log"
test "$(find 'squashfs-root/usr/bin/Drum Samples' -name '*.wav' | wc -l)" -eq 10
test -f 'squashfs-root/usr/bin/Drum Samples/LICENSE.txt'
test -f squashfs-root/simpledaw.desktop
test -f squashfs-root/.DirIcon
test -f squashfs-root/usr/share/icons/hicolor/scalable/apps/simpledaw.svg
test -f squashfs-root/usr/share/applications/simpledaw.desktop
appdir="$PWD/squashfs-root"
# Read-only files model the mounted AppImage and catch accidental in-image writes.
chmod -R a-w "$appdir"
manifest_before=$(find "$appdir" -type f -exec sha256sum {} + | sort | sha256sum)
cd "$HOME/Documents"
timeout 60 "$appdir/AppRun" --smoke-test
timeout 60 "$image" --appimage-extract-and-run --drum-master-test
for test_flag in context-toolbar-test correction-test piano-roll-test drum-grid-test effects-editor-test device-setup-test; do
    timeout 60 env APPIMAGE_EXTRACT_AND_RUN=1 "$image" "--$test_flag"
done
echo "Checking native window and normal exit"
"$appdir/AppRun" > "$base/app.log" 2>&1 &
app_pid=$!
window=$(timeout 20 xdotool search --sync --onlyvisible --all --pid "$app_pid" --name 'SimpleDAW v0\.26\.3' | head -n1)
if [[ "$mode" == x11 ]]; then xdotool windowactivate --sync "$window"; fi
xdotool windowfocus --sync "$window"
xdotool key alt+F4
for ((attempt=0; attempt<100; attempt++)); do
    if ! kill -0 "$app_pid" 2>/dev/null; then break; fi
    sleep 0.1
done
if kill -0 "$app_pid" 2>/dev/null; then
    cat "$base/app.log"
    echo "Native window did not close." >&2
    exit 1
fi
wait "$app_pid"
app_pid=
cat "$base/app.log"
test -d "$XDG_CONFIG_HOME/SimpleDAW"
manifest_after=$(find "$appdir" -type f -exec sha256sum {} + | sort | sha256sum)
test "$manifest_before" = "$manifest_after"
chmod -R u+w "$appdir"
printf 'PASS %s: project round-trip, bundled drum render, editor/device regressions, native startup and shutdown, immutable payload\n' "$mode"
