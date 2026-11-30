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
if timeout 15 "$image" --smoke-test > "$base/fuse.log" 2>&1; then
    echo "Expected the direct FUSE launch to fail without /dev/fuse." >&2
    exit 1
fi
grep -iF "cannot mount AppImage" "$base/fuse.log"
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
if [[ "$mode" == x11 ]]; then
    python3 "$(dirname -- "$0")/verify-audio.py" "$appdir/AppRun"
    cp "$appdir/usr/bin/Drum Samples/Kick_Classic.wav" chooser.wav
    printf '\x4d\x54\x68\x64\x00\x00\x00\x06\x00\x00\x00\x01\x00\x60\x4d\x54\x72\x6b\x00\x00\x00\x0c\x00\x90\x3c\x64\x60\x80\x3c\x00\x00\xff\x2f\x00' > chooser.mid

    choose_menu_row() {
        local menu_x=$1 row=$2 menu
        xdotool mousemove --window "$window" "$menu_x" 16 click 1
        menu=$(timeout 5 xdotool search --sync --onlyvisible --name '^menu$' | head -1)
        local left top
        read -r left top < <(xwininfo -id "$menu" | awk '/Absolute upper-left X:/ {x=$NF} /Absolute upper-left Y:/ {print x, $NF}')
        xdotool mousemove "$((left + 42))" "$((top + 13 + (row - 1) * 22))" sleep .25 click 1
    }

    file_dialog() {
        local position=$1 title=$2 choice=$3 dialog
        choose_menu_row 34 "$position"
        dialog=$(timeout 5 xdotool search --sync --onlyvisible --name "^$title$" | head -1)
        if [[ -n "$choice" ]]; then
            xdotool mousemove --window "$dialog" 220 431 click 1 key ctrl+a type "$choice"
            xdotool key Return
        else
            xdotool key Escape
        fi
        for ((attempt=0; attempt<30; attempt++)); do
            if ! xdotool search --onlyvisible --name "^$title$" >/dev/null; then
                sleep .25
                printf 'PASS dialog %s (%s)\n' "$title" "${choice:-cancelled}"
                return
            fi
            sleep .1
        done
        echo "Dialog did not close: $title" >&2
        return 1
    }

    file_dialog 1 'Create project' ''
    file_dialog 1 'Create project' chooser.tracktionedit
    test -s chooser.tracktionedit
    file_dialog 4 'Save project as' ''
    file_dialog 4 'Save project as' chooser-copy.tracktionedit
    test -s chooser-copy.tracktionedit
    file_dialog 2 'Open project' ''
    file_dialog 2 'Open project' chooser.tracktionedit
    xdotool getwindowname "$window" | grep -F -- '- chooser.tracktionedit'
    choose_menu_row 177 1
    sleep .3
    file_dialog 5 'Import WAV at the edit cursor' ''
    file_dialog 5 'Import WAV at the edit cursor' chooser.wav
    choose_menu_row 177 2
    sleep .3
    file_dialog 6 'Import MIDI at the edit cursor' ''
    file_dialog 6 'Import MIDI at the edit cursor' chooser.mid
    xdotool key ctrl+s
    for ((attempt=0; attempt<30; attempt++)); do
        if grep -qi '<AUDIOCLIP' chooser.tracktionedit && grep -qi '<MIDICLIP' chooser.tracktionedit; then break; fi
        sleep .1
    done
    grep -qi '<AUDIOCLIP' chooser.tracktionedit
    grep -qi '<MIDICLIP' chooser.tracktionedit
fi
python3 - "$window" <<'PY_CLOSE'
# Send the same WM_DELETE_WINDOW protocol message as an X11 window manager.
import ctypes as c
import sys

class ClientMessage(c.Structure):
    _fields_ = [
        ("type", c.c_int), ("serial", c.c_ulong), ("send_event", c.c_int),
        ("display", c.c_void_p), ("window", c.c_ulong), ("message_type", c.c_ulong),
        ("format", c.c_int), ("data", c.c_long * 5),
    ]

class Event(c.Union):
    _fields_ = [("client", ClientMessage), ("padding", c.c_long * 24)]

x11 = c.CDLL("libX11.so.6")
x11.XOpenDisplay.argtypes = [c.c_char_p]
x11.XOpenDisplay.restype = c.c_void_p
x11.XInternAtom.argtypes = [c.c_void_p, c.c_char_p, c.c_int]
x11.XInternAtom.restype = c.c_ulong
x11.XSendEvent.argtypes = [c.c_void_p, c.c_ulong, c.c_int, c.c_long, c.POINTER(Event)]
x11.XCloseDisplay.argtypes = [c.c_void_p]
display = x11.XOpenDisplay(None)
if not display:
    raise RuntimeError("Could not open the test X11 display")
window = int(sys.argv[1])
event = Event()
event.client = ClientMessage(
    33, 0, 1, display, window, x11.XInternAtom(display, b"WM_PROTOCOLS", 0), 32,
    (c.c_long * 5)(x11.XInternAtom(display, b"WM_DELETE_WINDOW", 0)),
)
if not x11.XSendEvent(display, window, 0, 0, c.byref(event)):
    raise RuntimeError("Could not send the native close request")
x11.XCloseDisplay(display)
PY_CLOSE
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
test -d "$HOME/.config/SimpleDAW"
manifest_after=$(find "$appdir" -type f -exec sha256sum {} + | sort | sha256sum)
test "$manifest_before" = "$manifest_after"
chmod -R u+w "$appdir"
printf 'PASS %s: project round-trip, bundled drum render, editor/device regressions, native startup and shutdown, immutable payload\n' "$mode"
