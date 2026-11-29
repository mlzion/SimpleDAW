# SimpleDAW v0.26.3 Linux AppImage verification

## Source and build

| Item | Result |
| --- | --- |
| Application baseline | Clean checkout of `experiment/context-ui` at `41315db87430a2648a40cec3a4ae49ca99ee712f`. The packaged application, CMake configuration, dependency patches, assets and test sources match this tree. |
| Packaging branch and artifact source | `packaging/linux-appimage-v0.26.3` at `6c4c9d81dc1578322dc9aa71ccbbe43400abc46d`. The AppImage and source archive record this commit. |
| Dependencies | JUCE 8.0.6 at `19edd538429c93d277bf95b55aaa7e3eb545f951` and Tracktion Engine v3.2.0 at `0a5f4e6a5f53d09c89b414a44386a12df7fa1ec6`. |
| Build baseline | Ubuntu 22.04 x86-64, GCC 12.3, Release with `-O1 -march=x86-64 -mtune=generic`. The ELF declares the x86-64 baseline and requires glibc symbols through 2.35. |
| Packaging tools | SHA-256-verified appimagetool 1.9.1 and type-2 runtime 20251108. |
| AppImage SHA-256 | `0cf6952b79960f1e816b245b836eae8690bb55be8c91fc968e9067b2b8f71665` |
| Source archive SHA-256 | `fffa5d102b9a387b3545637eb3e7c2bcbd553ee5930c1abebd9e7c478b4c30fa` |

Clang 14 rejected the existing C++20 lambda capture of a structured binding. GCC 12 built the existing code on the same Linux baseline. The scripts and runtime test can be used in a future GitHub Actions job. The Windows workflow and `/MD` configuration were outside the packaging diff and no Windows CI was dispatched.

## Verification

| Check | Result |
| --- | --- |
| Linux CTests | **18/18 passed** on Ubuntu 22.04 Release under Xvfb, including audio overlap, MIDI import, device setup, Piano Roll, Context UI and drum tests. |
| Clean offline package | **Passed** on Ubuntu 26.04.1 in a read-only container with networking disabled, running as an unprivileged user with a fresh home and no compilers or development packages. |
| FUSE and relocation | The direct launch produced the expected mount error with no `/dev/fuse`. **Passed** explicit extraction, manual `AppRun`, and automatic extract-and-run using both the flag and environment variable. The AppImage and working-directory names contained spaces. A FUSE-capable mount remains an owner check. |
| Project and audio data | **Passed** project save, reopen and render with the packaged binary. All ten bundled WAV files and the drum sample licence were byte-for-byte identical to the source. The packaged drum test found all five starter samples, rendered a non-silent one-shot and reopened a saved drum project. |
| Native window lifecycle | **Passed** normal X11 startup and native close under Xvfb/Openbox. **Passed** startup and native close for the X11 client under Weston 14.0.2 and XWayland 24.1.10. |
| Context UI and editors | **Passed** packaged Context Toolbar, GUI Corrections, Piano Roll, Drum Grid and Effects Editor regressions on both display stacks. These checks cover application-side popup opening and dismissal, middle-click and wheel handling, direct editing and editor behavior. Physical pointer delivery, KDE focus and stacking, fractional scaling, multiple monitors and GPU rendering remain for owner acceptance. Headless Weston used software rendering. |
| Writable state | **Passed** startup and all package checks with a read-only extracted payload. The native process used `$HOME/.config/SimpleDAW` and the project tests used writable temporary paths. The extracted file hashes matched after running the checks. |

The payload carries the ALSA client library and configuration fallback, font libraries, C++ runtime and X11 libraries used by JUCE, including libraries loaded at runtime. The loader, glibc, display server, device nodes and host audio services come from the target system. The AppImage includes desktop metadata, the application icon, licence notices and the Ubuntu runtime package inventory.

## Audio, MIDI and owner acceptance

The pinned JUCE and Tracktion stack builds **ALSA HW**, **ALSA** and ALSA sequencer MIDI support. The packaged hosted-device regression exposes separate mono `Input 1` and `Input 2` endpoints. The source audit confirmed that the Setup dialog enables channels in stereo pairs and the track Inspector selects from separate Tracktion wave routes. Capture isolation and independent selection on the physical USB 2×2 remain for the owner to verify. The hosted regression checks arming, metering and recording with a software fixture, and the container had no physical audio or MIDI devices.

JUCE includes an optional JACK backend, disabled in this build, and the pinned revision has no native PipeWire backend. On Ubuntu Studio, configured PipeWire ALSA PCMs may be visible through **ALSA**. Their playback, capture and channel exposure remain for live verification. Using PipeWire’s JACK layer would require a JACK-enabled build. Test the direct USB device through **ALSA HW** first.

JUCE uses X11 for Linux windowing. Under Plasma Wayland the application runs through XWayland. A successful Weston run establishes that compatibility path for startup, shutdown and the packaged regressions. Complete the owner checklist on Plasma 6.6.6 with the actual GPU, compositor settings and USB devices. [Owner acceptance checklist](../testing/v0.26.3-linux-live-test.md) · [Launch and rebuild instructions](linux-appimage.md)
