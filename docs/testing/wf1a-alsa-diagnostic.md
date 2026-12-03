# Full-application ALSA backend diagnostic

The owner reported an immediate exit when selecting ALSA in CB2. Reproduce with the original CB2 revision `73b26d79ad2a315eb109f008eb630262b74f4b94` or the recorded WF1A revision. Keep JACK as the working path. Run the diagnostic with transport stopped and a disposable project.

## What the source establishes

The pinned JUCE device selector calls `AudioDeviceManager::setCurrentAudioDeviceType` on backend selection. The manager closes the previous device, selects default or remembered names and opens the chosen backend. Tracktion's attached manager adds its callback and graph/device reconfiguration to this path. This build exposes configured PCM hints under ALSA and the JACK provider under JACK. The pinned JUCE sources also contain a hardware-only ALSA enumerator. Backend, PCM graph and retained selection thus need to be recorded separately. The CB2 output-only and duplex software tests instantiate a standalone JUCE AudioDeviceManager and capture a stereo test tone at a virtual PCM sink. Only the application selector test exercises Tracktion and the existing Edit. No root cause has been established.

## Owner reproduction and symbolized capture

1. Record which application revision/release failed, distribution, session type (Plasma Wayland/XWayland or X11), interface model, and whether JACK is native JACK or PipeWire JACK. Record `aplay -l`, `arecord -l`, `aplay -L` and `arecord -L`. Review output before sharing host-specific details.
2. Use the unstripped output of the pinned Linux build with `-DCMAKE_CXX_FLAGS=-g1`, or its exact matching debug symbols and executable. CB2 and WF1A symbols must match their executable. Keep XWayland's display and authorization, and the original `XDG_RUNTIME_DIR` for host PipeWire/JACK.
3. Use a new shell in the graphical session. Put the absolute unstripped executable path in `simpledaw_binary`, then run:

   ```bash
   diagnosis_dir=$(mktemp -d)
   mkdir -p "$diagnosis_dir"/{home/.config,data,cache}
   real_xauth=${XAUTHORITY:-"$HOME/.Xauthority"}
   env HOME="$diagnosis_dir/home" XDG_CONFIG_HOME="$diagnosis_dir/home/.config" \
       XDG_DATA_HOME="$diagnosis_dir/data" XDG_CACHE_HOME="$diagnosis_dir/cache" \
       XAUTHORITY="$real_xauth" gdb -q --args "$simpledaw_binary"
   ```

   In GDB use `set pagination off`, `set logging file /absolute/path/to/alsa-gdb.log`, `set logging enabled on`, and `run`. When stopped by a fatal signal use `thread apply all bt full`, `info sharedlibrary`, and `info registers`. Include host ALSA and PCM-plugin symbols where available. Preserve the application stderr and review stack/local contents before sharing.
4. In **Options → Audio and MIDI Devices**, reproduce the original sequence. Test selecting ALSA directly, from ALSA HW, and from an active JACK session in separate fresh profiles. Record whether it fails at click, default-device open, manual endpoint selection, Test or restart. Record chosen input/output, rate and buffer, with output-only and duplex tested separately if safe. Test ALSA HW independently if the build exposes it. After any success, close the dialog, quit and confirm restart and JACK recovery.
5. Repeat with a fresh profile and a **copy** of the owner's application preferences and relevant ALSA user configuration to compare fresh versus saved settings. For the copied-settings case, place a copy of `~/.config/SimpleDAW` under the isolated home’s `.config` and `~/.SimpleDAW` and `~/.asoundrc` under the isolated home if present. Use the same host runtime/session and fixture project. The application tree and host configuration remain available for inspection while the isolated run writes only its temporary settings.
6. Record whether the original packaged AppImage also reproduces under identical settings. An unstripped development executable and an AppImage can load different desktop libraries. If only packaging reproduces, preserve the exact extracted binary and its library mappings for the next diagnostic build.

A software null/file PCM or JACK dummy driver exercises lifecycle and callbacks on a host without an audio interface. Physical PCM setup, USB channel isolation, PipeWire configuration, and the owner's original failure need owner hardware verification.


## WF1A diagnostic symbols

Verify the bundle checksums. In a scratch directory, extract the AppImage with `--appimage-extract` and decompress `SimpleDAW-v0.26.4-Linux-x86_64.debug.gz` to an absolute path named `SimpleDAW.debug`. Set `simpledaw_binary` above to the absolute path of `squashfs-root/usr/bin/SimpleDAW`. In GDB run `symbol-file /absolute/path/to/SimpleDAW.debug` before `run`. The extracted executable and supplied symbols have matching GNU build ID `8d8ff0717523c65a0253113672acb6ba860e1adc`. The `-g1` symbols provide source locations and function names. Host audio libraries may require their own debug symbols.

## Software fixture results

The original CB2 artifact checksums matched and the downloaded AppImage exercised the real Options selector from JACK to a configured ALSA software PCM and back. Packaged WF1A repeated that switch with a saved edit and reopened the persisted JACK backend on restart. With JACK dummy at 48 kHz/256 frames, a separate JACK client injected a 440 Hz signal, the native recording path saved a 2.50-second waveform at peak 0.2500, and the native playback path delivered signal to its independent meter. CB2 likewise recorded and played back the software signal.

The standalone packaged JUCE ALSA fixture passed output-only and two-input duplex at 48 kHz/256 frames, with callbacks continuing before, during and after the Devices test tone and eight measured stereo 440 Hz windows in each case. These checks use software PCMs and a JACK server without hardware. The original crash did not reproduce and its root cause remains open. No ALSA corrective behavior was applied. [Original CB2 artifact](https://github.com/mlzion/SimpleDAW/actions/runs/46723113340/artifacts/15528641660)
