# Full-application ALSA backend diagnostic

The owner reported an immediate exit when selecting ALSA in CB2. Reproduce with the original CB2 revision `73b26d79ad2a315eb109f008eb630262b74f4b94` or the recorded WF1A revision. Keep JACK as the working path. Run the diagnostic with transport stopped and a disposable project.

## What the source establishes

The pinned JUCE device selector calls `AudioDeviceManager::setCurrentAudioDeviceType` on backend selection. The manager closes the previous device, selects default or remembered names and opens the chosen backend. Tracktion's attached manager adds its callback and graph/device reconfiguration to this path. JUCE's ALSA enumerates configured PCM hints while ALSA HW enumerates cards and hardware endpoints. Backend, PCM graph and retained selection thus need to be recorded separately. The CB2 output-only and duplex software tests instantiate a standalone JUCE AudioDeviceManager and capture a stereo test tone at a virtual PCM sink. Only the application selector test exercises Tracktion and the existing Edit. No root cause has been established.

## Owner reproduction and symbolized capture

1. Record which application revision/release failed, distribution, session type (Plasma Wayland/XWayland or X11), interface model, and whether JACK is native JACK or PipeWire JACK. Record `aplay -l`, `arecord -l`, `aplay -L` and `arecord -L`. Review output before sharing host-specific details.
2. Use the unstripped output of the pinned Linux build with `-DCMAKE_CXX_FLAGS=-g1`, or its exact matching debug symbols and executable. CB2 and WF1A symbols must match their executable. Keep XWayland's display and authorization, and the original `XDG_RUNTIME_DIR` for host PipeWire/JACK.
3. Use a new shell in the graphical session. Put the absolute unstripped executable path in `simpledaw_binary`, then run:

   ```bash
   diagnosis_dir=$(mktemp -d)
   mkdir -p "$diagnosis_dir"/{home,config,data,cache}
   real_xauth=${XAUTHORITY:-"$HOME/.Xauthority"}
   env HOME="$diagnosis_dir/home" XDG_CONFIG_HOME="$diagnosis_dir/config" \
       XDG_DATA_HOME="$diagnosis_dir/data" XDG_CACHE_HOME="$diagnosis_dir/cache" \
       XAUTHORITY="$real_xauth" gdb -q --args "$simpledaw_binary"
   ```

   In GDB use `set pagination off`, `set logging file /absolute/path/to/alsa-gdb.log`, `set logging enabled on`, and `run`. When stopped by a fatal signal use `thread apply all bt full`, `info sharedlibrary`, and `info registers`. Include host ALSA and PCM-plugin symbols where available. Preserve the application stderr and review stack/local contents before sharing.
4. In **Options → Audio and MIDI Devices**, reproduce the original sequence. Test selecting ALSA directly, from ALSA HW, and from an active JACK session in separate fresh profiles. Record whether it fails at click, default-device open, manual endpoint selection, Test or restart. Record chosen input/output, rate and buffer, with output-only and duplex tested separately if safe. Test ALSA HW independently if the build exposes it. After any success, close the dialog, quit and confirm restart and JACK recovery.
5. Repeat with a fresh profile and a **copy** of the owner's application preferences and relevant ALSA user configuration to compare fresh versus saved settings. For the copied-settings case, place a copy of `~/.config/SimpleDAW` under the isolated config directory and `~/.SimpleDAW` and `~/.asoundrc` under the isolated home if present. Use the same host runtime/session and fixture project. The application tree and host configuration remain available for inspection while the isolated run writes only its temporary settings.
6. Record whether the original packaged AppImage also reproduces under identical settings. An unstripped development executable and an AppImage can load different desktop libraries. If only packaging reproduces, preserve the exact extracted binary and its library mappings for the next diagnostic build.

A software null/file PCM or JACK dummy driver exercises lifecycle and callbacks on a host without an audio interface. Physical PCM setup, USB channel isolation, PipeWire configuration, and the owner's original failure need owner hardware verification.
