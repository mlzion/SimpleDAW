#!/usr/bin/env python3
"""Drive the packaged chooser through X11 menu and keyboard events."""

import ctypes as c
import hashlib
import subprocess
import sys
import time
from pathlib import Path

window = int(sys.argv[1])


def xd(*args):
    return subprocess.check_output(["xdotool", *(str(arg) for arg in args)], text=True).strip()


def until(description, predicate):
    deadline = time.monotonic() + 5
    while time.monotonic() < deadline:
        if predicate():
            return
        time.sleep(0.025)
    raise RuntimeError(description)


geometry = dict(line.split("=", 1) for line in xd("getwindowgeometry", "--shell", window).splitlines())
left = (int(geometry["WIDTH"]) - 600) // 2
top = (int(geometry["HEIGHT"]) - 500) // 2
x = c.CDLL("libX11.so.6")
x.XOpenDisplay.restype = c.c_void_p
x.XGetImage.argtypes = [c.c_void_p, c.c_ulong, c.c_int, c.c_int,
                        c.c_uint, c.c_uint, c.c_ulong, c.c_int]
x.XGetImage.restype = c.c_void_p
x.XGetPixel.argtypes = [c.c_void_p, c.c_int, c.c_int]
x.XGetPixel.restype = c.c_ulong
x.XDestroyImage.argtypes = [c.c_void_p]
display = x.XOpenDisplay(None)


def header():
    """Sample the rendered header, including glyphs, inside the main window."""
    image = x.XGetImage(display, window, left + 8, top + 4, 300, 60, c.c_ulong(-1), 2)
    if not image:
        raise RuntimeError("Could not read the main X11 window")
    try:
        pixels = [x.XGetPixel(image, col, row) for row in range(0, 60, 2) for col in range(0, 300, 3)]
        return hashlib.sha256(repr(pixels).encode()).digest(), len(set(pixels))
    finally:
        x.XDestroyImage(image)


def menu_row(menu_x, row):
    xd("mousemove", "--window", window, menu_x, 16, "click", 1)
    menu = subprocess.check_output(
        ["timeout", "5", "xdotool", "search", "--sync", "--onlyvisible", "--name", "^menu$"], text=True
    ).splitlines()[0]
    info = subprocess.check_output(["xwininfo", "-id", menu], text=True)
    coords = [int(line.split()[-1]) for line in info.splitlines() if "Absolute upper-left" in line]
    xd("mousemove", coords[0] + 42, coords[1] + 13 + (row - 1) * 22, "sleep", ".1", "click", 1)


def top_level_windows():
    return set(xd("search", "--onlyvisible", "--class", "^SimpleDAW$").splitlines())


def chooser(row, title, cancel="Escape"):
    before, _ = header()
    windows = top_level_windows()
    menu_row(34, row)

    def painted():
        after, colours = header()
        return after != before and colours >= 12

    until(f"{title}: chooser header did not render", painted)
    if top_level_windows() != windows:
        raise RuntimeError(f"{title}: the chooser mapped another native window")
    if cancel == "Cancel":
        xd("mousemove", "--window", window, left + 470, top + 476, "click", 1)
        until(f"{title}: Cancel did not restore the underlying editor", lambda: header()[0] == before)
    else:
        xd("key", "Escape")
        until(f"{title}: Esc did not restore the underlying editor", lambda: header()[0] == before)
    until(f"{title}: focus did not return to the main window",
          lambda: int(xd("getwindowfocus")) == window and top_level_windows() == windows)


# Keep the rendered signature for acceptance, which may repaint the underlying editor.
def accept_chooser(row, title, choice):
    before, _ = header()
    windows = top_level_windows()
    menu_row(34, row)
    until(f"{title}: chooser header did not render", lambda: header()[0] != before and header()[1] >= 12)
    shown = header()[0]
    if top_level_windows() != windows:
        raise RuntimeError(f"{title}: the chooser mapped another native window")
    xd("mousemove", "--window", window, left + 220, top + 431, "click", 1,
       "key", "ctrl+a", "type", choice)
    xd("key", "Return")
    until(f"{title}: chooser did not accept", lambda: header()[0] != shown)
    until(f"{title}: focus did not return", lambda: int(xd("getwindowfocus")) == window)
    print(f"PASS {title} accepted {choice}", flush=True)


for row, title in ((1, "New Project"), (2, "Open Project")):
    for cycle in range(100):
        chooser(row, title, cancel="Cancel" if cycle % 2 else "Escape")
    print(f"PASS {title}: 100 consecutive open/cancel cycles (50 Cancel, 50 Esc)", flush=True)

accept_chooser(1, "New Project", "chooser.tracktionedit")
until("Missing newly created project", lambda: Path("chooser.tracktionedit").is_file())
chooser(4, "Save As", cancel="Cancel")
accept_chooser(4, "Save As", "chooser-copy.tracktionedit")
until("Missing saved copy", lambda: Path("chooser-copy.tracktionedit").is_file())
accept_chooser(2, "Open Project", "chooser.tracktionedit")
until("Main window did not show the reopened project",
      lambda: xd("getwindowname", window).endswith(" - chooser.tracktionedit"))
menu_row(177, 1)
chooser(5, "Import Audio", cancel="Cancel")
accept_chooser(5, "Import Audio", "chooser.wav")
menu_row(177, 2)
chooser(6, "Import MIDI")
accept_chooser(6, "Import MIDI", "chooser.mid")
xd("key", "ctrl+s")
until("Imported audio and MIDI were not both saved",
      lambda: all(tag in Path("chooser.tracktionedit").read_text() for tag in ("<AUDIOCLIP", "<MIDICLIP")))
chooser(7, "Export Audio", cancel="Cancel")
accept_chooser(7, "Export Audio", "chooser-render.wav")
until("Missing rendered WAV", lambda: Path("chooser-render.wav").is_file()
      and Path("chooser-render.wav").stat().st_size > 44)
print("PASS actual File menus, project round-trip, media import/export, and main-window focus", flush=True)
