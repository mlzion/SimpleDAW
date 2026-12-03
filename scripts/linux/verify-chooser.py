#!/usr/bin/env python3
"""Drive the packaged chooser through X11 menu and keyboard events."""

import ctypes as c
import os
import shutil
import subprocess
import sys
import time
from pathlib import Path

window = int(sys.argv[1])
projects = Path.home() / "Documents" / "SimpleDAW" / "Projects"
project_folder = projects / "chooser"
project_file = project_folder / "chooser.tracktionedit"
copy_file = projects / "chooser-copy" / "chooser-copy.tracktionedit"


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
    image = x.XGetImage(display, window, left + 8, top + 4, 584, 60, c.c_ulong(-1), 2)
    if not image:
        raise RuntimeError("Could not read the main X11 window")
    try:
        pixels = [x.XGetPixel(image, col, row) for row in range(0, 60, 2) for col in range(0, 584, 3)]
        return pixels, len(set(pixels))
    finally:
        x.XDestroyImage(image)


def popup_row(row):
    menu = subprocess.check_output(
        ["timeout", "5", "xdotool", "search", "--sync", "--onlyvisible", "--name", "^menu$"], text=True
    ).splitlines()[0]
    info = subprocess.check_output(["xwininfo", "-id", menu], text=True)
    coords = [int(line.split()[-1]) for line in info.splitlines() if "Absolute upper-left" in line]
    xd("mousemove", coords[0] + 42, coords[1] + 13 + (row - 1) * 22, "sleep", ".25", "click", 1)


def menu_row(menu_x, row):
    xd("mousemove", "--window", window, menu_x, 16, "click", 1)
    popup_row(row)


def top_level_windows():
    return set(xd("search", "--onlyvisible", "--class", "^SimpleDAW$").splitlines())


def show_chooser(open_dialog, title):
    before, _ = header()
    windows = top_level_windows()
    open_dialog()
    until(f"{title}: chooser header did not render",
          lambda: header()[0] != before and header()[1] >= 12)
    if top_level_windows() != windows:
        raise RuntimeError(f"{title}: the chooser mapped another native window")
    return before, header()[0], windows


def chooser_dismissed(shown):
    current, _ = header()
    # Most of the sampled header is the chooser background and glyphs.
    # Compare against the painted chooser because the editor behind it can
    # independently repaint as waveforms and device state settle.
    return sum(a != b for a, b in zip(current, shown)) > len(shown) // 4


def chooser(row, title, cancel="Escape", *, open_dialog=None):
    _, shown, windows = show_chooser(open_dialog or (lambda: menu_row(34, row)), title)
    if cancel == "Cancel":
        xd("mousemove", "--window", window, left + 455, top + 476, "click", 1)
    else:
        xd("key", "Escape")
    until(f"{title}: {cancel} did not restore the underlying editor", lambda: chooser_dismissed(shown))
    until(f"{title}: focus did not return to the main window",
          lambda: int(xd("getwindowfocus")) == window and top_level_windows() == windows)


def accept_chooser(row, title, choice, *, open_dialog=None):
    _, shown, windows = show_chooser(open_dialog or (lambda: menu_row(34, row)), title)
    xd("mousemove", "--window", window, left + 220, top + 431, "click", 1,
       "key", "ctrl+a", "type", choice)
    if "/" in choice:
        # JUCE uses the first Return on a path to navigate to its parent.
        xd("key", "Return", "sleep", ".15")
    xd("key", "Return")
    until(f"{title}: chooser did not accept", lambda: chooser_dismissed(shown))
    until(f"{title}: focus did not return",
          lambda: int(xd("getwindowfocus")) == window and top_level_windows() == windows)
    print(f"PASS {title} accepted {choice}", flush=True)


cycles = int(os.environ.get("SIMPLEDAW_CHOOSER_CYCLES", "100"))
for row, title in ((1, "New Project"), (2, "Open Project")):
    for cycle in range(cycles):
        chooser(row, title, cancel="Cancel" if cycle % 2 else "Escape")
    print(f"PASS {title}: {cycles} consecutive open/cancel cycles", flush=True)

accept_chooser(1, "New Project", "chooser.tracktionedit")
until("Missing newly created project", project_file.is_file)
chooser(4, "Save As", cancel="Cancel")
chooser(4, "Save As")
accept_chooser(4, "Save As", "chooser-copy.tracktionedit")
until("Missing saved copy", copy_file.is_file)
accept_chooser(2, "Open Project", str(project_file))
until("Main window did not show the reopened project",
      lambda: xd("getwindowname", window).endswith(" - chooser.tracktionedit"))
menu_row(177, 1)
chooser(5, "Import Audio", cancel="Cancel")
chooser(5, "Import Audio")
accept_chooser(5, "Import Audio", str(Path("chooser.wav").resolve()))
menu_row(177, 2)
chooser(6, "Import MIDI", cancel="Cancel")
chooser(6, "Import MIDI")
accept_chooser(6, "Import MIDI", str(Path("chooser.mid").resolve()))
xd("key", "ctrl+s")
until("Imported audio and MIDI were not both saved",
      lambda: all(tag in project_file.read_text() for tag in ("<AUDIOCLIP", "<MIDICLIP")))
chooser(7, "Export Audio", cancel="Cancel")
chooser(7, "Export Audio")
accept_chooser(7, "Export Audio", "chooser-render.wav")
exported = project_folder / "Exports" / "chooser-render.wav"
until("Missing rendered WAV", lambda: exported.is_file() and exported.stat().st_size > 44)
# Kick is the first drum lane in a newly created project.
xd("mousemove", "--window", window, 85, 400, "click", 1)


def locate_drum_sample(missing=False):
    xd("mousemove", "--window", window, 1280, 364, "click", 1)
    until("Drum sample menu did not open",
          lambda: subprocess.run(["xdotool", "search", "--onlyvisible", "--name", "^menu$"],
                                 stdout=subprocess.DEVNULL).returncode == 0)
    # Audition is disabled when the current sample is missing.
    xd("key", *(["Down"] * (3 if missing else 4)), "Return")


chooser(None, "Locate drum sample", cancel="Cancel", open_dialog=locate_drum_sample)
chooser(None, "Locate drum sample", open_dialog=locate_drum_sample)
for name in ("drum-first.wav", "drum-relinked.wav"):
    shutil.copyfile("chooser.wav", name)
accept_chooser(None, "Locate drum sample", str(Path("drum-first.wav").resolve()), open_dialog=locate_drum_sample)
xd("key", "ctrl+s")
until("Selected drum sample was not saved", lambda: 'sample="Samples/drum-first.wav"' in project_file.read_text())
(project_folder / "Samples" / "drum-first.wav").unlink()
accept_chooser(None, "Relink missing drum sample", str(Path("drum-relinked.wav").resolve()),
               open_dialog=lambda: locate_drum_sample(missing=True))
xd("key", "ctrl+s")
until("Relinked drum sample was not saved", lambda: 'sample="Samples/drum-relinked.wav"' in project_file.read_text())
print("PASS actual File menus, project round-trip, media import/export, drum selection and relinking", flush=True)

menu_row(273, 1)
devices = subprocess.check_output(
    ["timeout", "5", "xdotool", "search", "--sync", "--onlyvisible", "--name", "^Audio and MIDI devices$"],
    text=True,
).splitlines()[0]
xd("mousemove", "--window", devices, 430, 71, "click", 1)
popup_row(2)
prefs = Path.home() / ".config/SimpleDAW/Settings.xml"
until("JACK selection was not persisted", lambda: prefs.exists() and 'deviceType="JACK"' in prefs.read_text())
xd("key", "Escape")
until("Devices window did not close", lambda: devices not in top_level_windows())
chooser(1, "New Project after switching to JACK", cancel="Cancel")
chooser(2, "Open Project after switching to JACK")
print("PASS New and Open after a persisted Devices backend change", flush=True)
