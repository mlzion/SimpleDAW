#!/usr/bin/env python3
"""Exercise the normal Linux application entry point with disposable profiles."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time
import xml.etree.ElementTree as ET


def until(predicate, description, timeout=12):
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        value = predicate()
        if value:
            return value
        time.sleep(.01)
    raise RuntimeError(description)


class Profile:
    def __init__(self, root):
        self.home = root
        self.config = root / ".config" / "SimpleDAW"
        self.config.mkdir(parents=True)
        (root / "Documents").mkdir()
        self.settings = self.config / "Settings.xml"
        self.pending = self.config / "AudioStartup.pending"
        self.last_good = self.config / "AudioLastGood.xml"
        self.settings.write_text('<PROPERTIES><VALUE name="cb1UnrelatedPreference" val="preserve"/></PROPERTIES>')
        self.cycle = 0

    def configure(self, **attrs):
        root = ET.parse(self.settings).getroot()
        for elem in root.findall("./VALUE[@name='audio_device_setup']"):
            root.remove(elem)
        value = ET.SubElement(root, "VALUE", {"name": "audio_device_setup"})
        ET.SubElement(value, "DEVICESETUP", attrs)
        ET.ElementTree(root).write(self.settings, encoding="utf-8", xml_declaration=True)

    def launch(self, *args):
        self.cycle += 1
        self.log = self.home / f"startup-{self.cycle}.log"
        env = {**os.environ, "HOME": str(self.home), "XDG_CONFIG_HOME": str(self.home / ".config"),
               "ALSA_CONFIG_PATH": str(alsa_config), "JACK_NO_START_SERVER": "1"}
        with self.log.open("w") as stream:
            self.app = subprocess.Popen([binary, *args], env=env, stdout=stream, stderr=subprocess.STDOUT)

    def message(self, text):
        until(lambda: text in self.log.read_text(), f"{text!r} missing from {self.log}")

    def close(self):
        def visible():
            ids = subprocess.run(["xdotool", "search", "--onlyvisible", "--name", "^SimpleDAW v"],
                                 capture_output=True, text=True).stdout.split()
            return ids[-1] if ids else None

        window = until(visible, f"No application window for {self.log}")
        subprocess.run(["xdotool", "windowactivate", "--sync", window, "key", "alt+F4"], check=True, timeout=10)
        assert self.app.wait(timeout=12) == 0, self.log.read_text()
        assert ET.parse(self.settings).find("./VALUE[@name='cb1UnrelatedPreference']").get("val") == "preserve"
        print("\n".join(line for line in self.log.read_text().splitlines()
                        if line.startswith("SimpleDAW audio startup:")), flush=True)


binary = str(Path(sys.argv[1]).resolve())
with tempfile.TemporaryDirectory(prefix="cb1-recovery-") as temporary:
    path = Path(temporary)
    alsa_config = path / "alsa.conf"
    alsa_config.write_text('''</usr/share/alsa/alsa.conf>
pcm.!default {
    type plug
    slave { pcm "null" channels 2 }
    hint { show on description "CB1 Software PCM" }
}
''')
    interrupted = Profile(path / "interrupted")
    interrupted.launch()
    until(interrupted.pending.exists, "startup marker was never written")
    interrupted.app.kill()
    assert interrupted.app.wait(timeout=10) != 0
    for _ in range(2):
        interrupted.launch()
        interrupted.message("previous audio startup did not complete")
        interrupted.close()
        assert interrupted.pending.is_file()
    print("PASS SIGKILL during initialization, repeated recovery, unrelated preferences", flush=True)

    profile = Profile(path / "saved")
    profile.launch()
    profile.message("verified ALSA callback stream")
    profile.close()
    original = profile.last_good.read_bytes()
    assert not profile.pending.exists()
    backend = ET.fromstring(original).attrib["deviceType"]
    profile.configure(deviceType=backend, audioDeviceRate="-4", audioDeviceInChans="1012")
    profile.launch("--safe-start")
    profile.message("requested safe start")
    profile.close()
    assert not profile.pending.exists()
    profile.launch()
    profile.message("invalid saved audio setup")
    profile.close()
    assert profile.last_good.read_bytes() == original
    profile.launch("--restore-last-good-audio")
    profile.message(f"verified {backend} callback stream")
    profile.close()
    assert not profile.pending.exists()
    print("PASS explicit safe start, invalid settings, last-known-good restore and preservation", flush=True)

    profile.configure(deviceType=backend, audioOutputDeviceName="CB1 intentionally unavailable endpoint")
    profile.launch()
    profile.message("leaving audio disabled")
    profile.close()
    assert profile.pending.is_file()
    profile.launch()
    profile.message("previous audio startup did not complete")
    profile.close()
    print("PASS unavailable endpoint and no repeated open", flush=True)
