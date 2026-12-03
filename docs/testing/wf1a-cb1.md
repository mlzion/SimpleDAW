# SimpleDAW v0.26.4 WF1A corrective build 1

Owner results for draft PR #33 were **21/24 passed**. B03 failed because the device offered only separate mono inputs. E04 failed because ALSA initialization and subsequent startup were unreliable. E02 remains deferred because a Linux VST3 was unavailable to the owner.

| Finding | Disposition |
| --- | --- |
| F01 / E04 | The original failure is associated with the saved profile. Linux startup recovery is implemented. The original configuration and physical reproduction remain pending. |
| F05 / B03 | Linux offers separate mono inputs and an additional stereo route for each active adjacent hardware pair. Verify on the owner’s 2×2 interface. |
| F02 | Piano Roll uses an ASCII minus in the Pitch Minus button. |
| F03/F04 | The complete WF0 audit and W01–W29 register were unavailable in the checkout or workspace. Original source material is requested. The partial register remains available. |
| E02 | Owner Linux VST3 test remains deferred. |

## Owner acceptance of CB1

The owner accepted the CB1 artifact at `86e831f235aa356b6289c9ef3c50edab3dc97463`. R01–R09 and R11 passed. R10 was N/A because the crash did not recur. JACK recording, playback and restart passed. ALSA operation and restart passed through the default PipeWire device at 44,100 Hz and 512 samples, with input and output channels 1 + 2 enabled. Independent mono and stereo recording and Piano Roll `PITCH -` passed. Direct ALSA hardware access and the original crash cause remain open. [WF1B acceptance and transport matrix](wf1b.md)

## Audio startup and investigation

The owner reported that ALSA worked briefly, then both the WF1A and older CB2 AppImages crashed on launch. Reinstalling the AppImage did not restore launch. Moving `~/.config/SimpleDAW` aside restored startup and initially selected ALSA. JACK worked and persisted across restart. This supports a profile-dependent failure and does not identify the crashing component.

The pinned Tracktion manager reads `audio_device_setup` and calls JUCE with the saved backend, endpoint names, rate, buffer and channel masks before it registers Tracktion’s callbacks. The old path also allowed JUCE to attempt a default device on an open error. Tracktion applies separate per-backend input and output settings, then queues device and graph preparation on the message thread. Device enumeration, open, callback startup, graph preparation and saved-state restoration can therefore occur during the critical interval. A symbolized crash or the preserved state is needed to distinguish them. Linux now validates the basic saved settings, tries the requested configuration without a fallback device open, and logs the outcome.

Before backend enumeration or open, CB1 writes `AudioStartup.pending` in the existing application preferences folder. A native crash or killed process leaves it on disk. On the next regular launch, CB1 skips hardware audio initialization and opens the application with audio disabled. Failed device opens also leave the marker in place. A verified callback stream writes `AudioLastGood.xml` and clears the marker. The snapshot is separate from `Settings.xml` and contains only audio parameters. Device selections made through Options can establish a new last-known-good setup.

Use one of these commands from the folder containing the extracted AppImage download:

```sh
./SimpleDAW-v0.26.4-Linux-x86_64.AppImage --safe-start
./SimpleDAW-v0.26.4-Linux-x86_64.AppImage --restore-last-good-audio
```

Safe start opens the interface with audio disabled. Choose a device in **Options → Audio and MIDI Devices**. Restore explicitly retries the last callback-verified configuration and remains protected by the startup marker. Add `APPIMAGE_EXTRACT_AND_RUN=1` before either command if FUSE is unavailable. Project and panel preferences continue to use their existing files.

## Supply the failing and working configuration

Close SimpleDAW. Copy the preserved and current settings into a visible folder using these commands. If the preserved directory has another name, adjust the first source path.

```sh
diagnostics="$HOME/Documents/SimpleDAW-CB1-diagnostics"
mkdir -p "$diagnostics"
cp "$HOME/.config/SimpleDAW-backup/Settings.xml" "$diagnostics/failing-Settings.xml"
cp "$HOME/.config/SimpleDAW/Settings.xml" "$diagnostics/working-Settings.xml"
```

Review both XML files for personal paths, device identifiers and plug-in information before sharing them privately. If you prefer to share only audio settings, include the `VALUE` entries named `audio_device_setup` and `audiosettings` from both files. Include the interface model, backend and application version. Preserve the original backup separately. If the crash recurs, use the matching CB1 debug symbols and the [GDB procedure](wf1a-alsa-diagnostic.md#owner-reproduction-and-symbolized-capture).

## Owner retest

1. Launch CB1 using the current working profile. Confirm the selected backend, JACK startup, recording, playback and normal relaunch. On the same installation, verify `--safe-start` opens the application and that choosing JACK restores audio and persists it.
2. With a **copy** of the failing profile, launch CB1. If it crashes once, launch again and confirm it opens with audio disabled and displays the recovery message. Verify a second relaunch stays usable and select JACK to recover. Record the settings and startup log rather than repeatedly opening the faulty setup.
3. Enable both input channels in the device dialog. In each audio track’s Inspector, verify two mono choices and a stereo pair. Feed different identifiable signals into left and right. Arm a left mono, right mono and stereo track together. Check monitoring, recorded channel count and ordering, playback and input assignment after reopening the project.
4. Open Piano Roll and check the Pitch Minus text. Check New/Open, media operations, and the previously accepted gestures. Keep E02 deferred until a Linux VST3 is available.

## CB1 verification

The package and matching source were built from `86e831f235aa356b6289c9ef3c50edab3dc97463` on Ubuntu 22.04 x86-64 with GCC 12, pinned JUCE and Tracktion, and no network in the build container. The AppImage and debug file have GNU build ID `61f75b59826a55497374b59be011baff0c4af454`. GDB resolved source lines in the packaged executable. SHA-256 checks passed for the AppImage, source archive, and symbols.

- **18/18 Linux CTests passed**, including the hosted-device check for the two mono routes and the stereo pair.
- **Native recovery passed** against both the build executable and the AppImage payload. The harness killed the process after it wrote the startup marker, verified two successful audio-disabled launches, checked unrelated preferences, exercised explicit safe start, rejected invalid saved settings, restored last-known-good audio, and verified recovery after an unavailable endpoint.
- **Native JACK fixture passed** for configuration persistence and restart, monitoring while recording, simultaneous mono-left, mono-right and stereo capture, project reopen and capture through the three saved routes, and playback to an independent meter. The fixture supplied 440 Hz on the left and 880 Hz on the right. Measured peaks were 0.25 left mono, 0.10 right mono and (0.25, 0.10) stereo in file channel order.
- **Native ALSA software checks passed** for switching JACK → ALSA → JACK and steady 48 kHz / 256-frame output-only and duplex test-tone callbacks.
- **Packaged X11 checks passed** for clip and note gestures, ruler isolation, focus, linked clips, Drum Draw/Select, and Undo/Redo. The packaged Piano Roll visibly rendered `PITCH -`. The chooser passed 100 New and 100 Open cancellation cycles, project and media operations, drum sample relink, and New/Open after a device change. Offline startup and shutdown, FUSE-free extraction and the immutable payload also passed.

The owner’s physical USB interface, the original crash, Plasma Wayland, direct FUSE launch, sparse device channel masks, and third-party Linux VST3 loading remain unverified for CB1. To compare the original audio crash with CB1, use the preserved configuration and matching debug symbols. The code trace identifies the startup stages and packed callback channel layout for investigation. A root cause for the owner's crash still requires a reproducible failure or a symbolized crash trace.
