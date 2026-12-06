# SimpleDAW v0.26.4 · WF5B Batch 1 CB1

The original build `002f3db` passed the owner's 16/16 live functional checks. CB1 is a separate GUI retest. [Original acceptance, package and hashes](wf5b-batch1.md)

[GitHub acceptance bundle](https://raw.githubusercontent.com/mlzion/SimpleDAW/3d87a1237a22c7d28bfb3718d4b497709e61b210/SimpleDAW-v0.26.4-Linux-x86_64-WF5B-Batch1-CB1.zip) · [Bundle SHA-256](https://raw.githubusercontent.com/mlzion/SimpleDAW/3d87a1237a22c7d28bfb3718d4b497709e61b210/SimpleDAW-v0.26.4-Linux-x86_64-WF5B-Batch1-CB1.zip.sha256)

## Owner result — 10/11 PASS

The owner tested application commit `ec7a0e57a6aad2d5864af96b884c3358609514a1`. R01–R05, R06A–R06C, REG01 and REG02 passed. The GUI refinements, effects functionality and normal recording/playback are accepted. REG03 failed. The owner reported intermittent playback that did not begin at the edit cursor before the punch window. REG03 passes forward to TC1 as a transport exception. [TC1 qualification](wf5b-tc1.md)

| ID | Owner retest |
| --- | --- |
| R01 | Bypass Compressor and Reverb. The button alternates bright and muted yellow on a 1.6-second cycle. Re-enable to restore the normal appearance. Check bypass editing and the recording guard. |
| R02 | Toggle bypass from the editor and from the Inspector. Check gray bypassed rows, active coloring, selection, double-click opening and reordering. |
| R03 | At minimum and normal window sizes, check the single header row with title left, Presets and Save centered, and Bypass and Close right. |
| R04 | Check the thicker horizontal Inspector track meter, scale and 0 dBFS reference. Drive overload, lower the level, and click to reset the red latch. Compare bar thickness with the vertical Effects Editor bars. |
| R05 | Check that the Timeline track meter retains its original size, orientation, colors, overload latch and zero reference. |
| R06 | Check the shared horizontal slider style, readable Track and Item titles and numerical entry. Verify drag, resets, Undo/Redo and existing editing restrictions. |
| REG01 | Verify Compressor and Reverb controls, presets, DSP, metering and project reopen. |
| REG02 | Verify normal recording, monitoring and playback. |

W21, W24, WF3 and other deferred requirements remain open. Batch 2 awaits live CB1 acceptance and separate authorization.

## Build and verification

Application commit `ec7a0e57a6aad2d5864af96b884c3358609514a1`. Built with the repository's pinned Ubuntu 22.04 x86-64 image and GCC 12.3. The AppImage and corresponding source archive were checksum-verified.

- All 18 Linux CTests passed from a fresh profile. The Effects Editor test verified header alignment, bypass flash, the gray/active Inspector row, and the shared Inspector meter and slider layout alongside the existing effects regressions.
- Packaged X11 verification passed in the Ubuntu 26.04 runtime image, including extraction, packaged Effects Editor and device tests, software ALSA output and duplex, 20 New/Open cancellation cycles, media chooser workflows, normal startup and shutdown, and an unchanged payload.
- The hosted record/count-in test failed intermittently. An isolated comparison reproduced one pass and one failure on the original accepted AppImage and one pass and one failure on CB1. No transport changes were made for CB1.
- AppImage SHA-256 `e708c8eb4552e88c9d94040a0966c555862986ecf6c0758530d0a83ae0618af9`.
- Corresponding source SHA-256 `daa175d2a7a2d27729bf70c28b9f31d20ec449dececce452451653f6af7304f0`.

Windows CI was not dispatched. Physical-device testing and final visual assessment belong to the owner retest.

Verify the bundle checksum before unpacking. Inside the bundle, run `sha256sum -c SHA256SUMS`. If FUSE is unavailable, launch with `APPIMAGE_EXTRACT_AND_RUN=1 ./SimpleDAW-v0.26.4-Linux-x86_64.AppImage`.

### Transport exception closeout

The owner passed all 11 TC1 live checks on Linux application commit `8acd05e68b3c368893f90d63fecba94d6305ed9d`. This closes REG03 and completes CB1 acceptance. The original CB1 retest remains recorded as 10/11 PASS. [TC1 owner result](wf5b-tc1.md#owner-result--1111-pass)
