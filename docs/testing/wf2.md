# SimpleDAW v0.26.4 WF2 owner acceptance

WF2 continues from documentation closeout `932e200` and accepted WF1B application baseline `63e0d7e`. The baseline remains the reference for the approved mouse gestures and focus behavior. [WF2 design and parameter reset inventory](../specifications/wf2-interface-cleanup.md)

| ID | Coverage | Owner check |
| --- | --- | --- |
| W08 | Menu inventory, native recording fixture using Inspector arming | Verify ARM menu entries are gone. Assign and arm inputs in the Track Inspector and check monitoring while recording. |
| W09 | Settings menu inventory, native Devices and backend-switch checks | Open Devices and Monitoring Report from Settings. Toggle Enable Drum Master and verify the checked state. |
| W10 | Menu order and About command | Confirm Help is last and opens About. |
| W11 | Inspector synth insertion, instrument eligibility, VST3 chooser and project persistence paths | Add the built-in synth on a MIDI track, reopen the project and verify it remains first in the chain. A second synth must be unavailable. Use the VST3 chooser with a compatible installed plugin if available. |
| W12 | Reverb placement in the Inspector, existing Effects Editor suite | Add Reverb, reopen a project with existing Reverb and verify settings, bypass and effect order. |
| W13 | Button bounds, activation, ordinary track limit and Insert menu commands | Add each track type from both entry points. Verify the controls disable at 24 ordinary tracks and while transport prevents creation. |
| W14 | Single-track, track-group, clip, clip-group, drum and empty selection insertion | Check each insertion reference, including a collapsed Drum Master. Confirm only the new track has editing focus. Undo and redo creation, then save and reopen. |
| W15 | Left bottom bounds and native MIN/MAX toggle | Toggle twice in the arrangement and with the Inspector, Piano Roll and Drum Pattern Editor visible. Confirm rows stay aligned. |
| W16 | Model mutation, reset arbitration, history and default inventory | Change each listed parameter, double-click the slider track or thumb, and check its default. Undo once, redo, save and reopen. Repeat playback-safe adjustments during playback. Verify excluded controls and fade protections retain their interactions. |

For regression acceptance, repeat the previously approved musical editor click, drag, velocity and selection gestures. Check ruler isolation, linked edits, exclusive focus, the selected-item flash, and the steady contextual parent outline. Use a disposable project.

## Linux candidate and verification

The AppImage was built from `2d6eec8766452544261337b0bf1355146d6c6260` with the pinned dependencies. The **18/18 Linux CTests** passed. The Universal Actions suite includes the WF2 tests for menu placement, track creation and insertion references, the ordinary track limit and exclusive focus, model parameter resets, volume history after Save, and pan reset during playback. The fixture compares actual Tracktion values for clip gain and fades, MIDI controls and Reverb defaults.

- Packaged X11 input opened Devices from Settings, inserted the Four Oscillator synth and Reverb in order, opened and cancelled VST3, created tracks through both buttons and the Insert menu below the drum group, and toggled workspace MIN/MAX with the Inspector, Piano Roll and Drum Pattern Editor. Volume reset, one Undo, one Redo, and the saved reset value passed. Inspector and menu behavior used an existing project fixture.
- The accepted musical editor gesture, linked-edit, ruler, group, velocity and history regressions passed. The offline AppImage suite passed 100 New and 100 Open cancellation cycles, import and export, drum sample relinking, startup and shutdown, and immutable payload checks.
- The JACK dummy fixture passed Inspector input assignment and arming, automatic monitoring, independent mono and stereo capture, playback, reopen, backend switching and restart. Software ALSA output/duplex and startup recovery passed.
- A separate native probe confirmed one Undo after Save on a clean volume reset. When an instrument and effect had just been inserted, Save before Undo left the volume unchanged on the first Undo. The same behavior reproduced on accepted WF1B CB1 with ordinary volume text edits after inserting those plugins. This remains an existing Save/history interaction.

SoundFont selection and persistence could not be exercised because the accepted source has no application-owned SoundFont chooser. The existing plugin state serialization remains in use. Third-party VST3 runtime loading, direct hardware ALSA, horizontal wheel input, structural editing during playback, Linux build capacity, final Windows integration, the original WF0 audit and the authoritative workflow register remain open. [Development plan](https://github.com/mlzion/SimpleDAW/blob/979560c/docs/specifications/README.md#current-development-plan--wf1b-to-wf2)

## Commits and artifact

- `029dc36` implements menu consolidation, Inspector insertion, track creation and layout, and parameter resets.
- `c640655` and `df5296d` correct insertion anchors, including Tracktion's first track and the visible Drum Master boundary.
- `a02b68f` keeps instrument insertion available when audio insert slots are full and scopes reset gestures to their control context.
- `2d6eec8` applies reset through the standalone mutation path. `f793788` and `c623353` add WF2 regression coverage, with fixture follow-ups in `bf64280`, `0ac2bb4` and `8491fb5`.

The [Linux x86-64 acceptance ZIP](https://raw.githubusercontent.com/mlzion/SimpleDAW/13ff7df9254c592827280174f42ecced7f53124c/SimpleDAW-v0.26.4-Linux-x86_64-WF2.zip) includes the AppImage, matching source, debug symbols, payload SHA-256 checksums and owner checklist. The AppImage and symbols share build ID `f0d61ef39549901f05e045fc0549b746116b00f1`. ZIP SHA-256 is `159c289f9c81a07dde705016eec8eccc1924908fd9ba71521ee7eb6519f03f90`. The previous accepted ZIPs and diagnostics were retained. The build used the recovered Ubuntu toolchain and RAM-backed packaging with 62 MiB free on the workspace filesystem.

## Scope amendments — owner checks

- **WF2-RP01:** Save and open seven disposable projects. Check the six newest entries directly in File. Reopen an older entry, Save As in the project folder, and verify order and deduplication. Open two same-named projects in different directories, then restart. Temporarily rename a recent file, try opening it, then restore it. Confirm the entry and the active project survive. Cancel on an unsaved-project prompt and check both the active project and recent order. Use Clear Recent Projects and verify the files remain.
- **Default folders:** Set independent folders for all seven rows and restart. Check starting locations for New/Open, imports, Locate, VST3 and export. Disconnect or rename a configured directory, check fallback, then reconnect. Restore defaults. The SoundFonts preference has no application-owned chooser in this build.
- **Drum library:** Add `Shaker_Tight.wav` and an unprefixed WAV to a user folder. Refresh and check Shaker, Other and bundled starter categories. Select and audition the user sample, save, and change the default folder. Reopen and verify that the selected sample still resolves. Rename the original sample temporarily and check missing indication and recovery without changing the saved path.

## Updated Linux candidate with scope amendments

The [updated Linux x86-64 acceptance ZIP](https://raw.githubusercontent.com/mlzion/SimpleDAW/49866a012fb4727c50e50d207cd4cf34efc4b2c4/SimpleDAW-v0.26.4-Linux-x86_64-WF2-Amendments.zip) contains the AppImage, matching source at `f2cd4da5248a581e114b607ee40682180d98167c`, matching debug symbols, payload SHA-256 checksums and owner checklist. Build ID `596331ddfff8efa7733543757496acc4e75add11`. GitHub download SHA-256 `79805055497af0b640e003180bbd39d510751ec61b6876e39151f21ba1aca0b3`.

| Scope | Verification |
| --- | --- |
| WF2-RP01 | Packaged X11 passed the six-entry limit and order, direct open, duplicate prevention, Save As, unavailable file retention, unsaved cancellation, restart persistence and Clear. Automated checks also exercised same-name projects in different folders. |
| Default Folders and drum library | Packaged X11 passed directory browsing, Refresh Library, prefix category and sample assignment, preference persistence after restart, and Restore Defaults with the existing project sample reference retained. Automated checks covered independent preferences, fallback and library references. The owner checklist covers all folder rows and physical removable storage. |
| Linux regression | 18/18 CTests passed. Packaged musical editor, UAT, linked-edit, ruler and history checks passed. The offline package verification passed, including 100 New and 100 Open chooser cancellation cycles. JACK dummy monitoring, mono/stereo recording, playback and restart, software ALSA switching and startup recovery passed. |

`a18d0dc` implements both amendments, `6049d91` adds specifications and regression tests, and `f2cd4da` uses a portable separator for duplicate-name labels. Ideas Sandbox disposition is recorded on `design-sandbox` at `ca3715b`.

The Linux audio tests used software fixtures. The SoundFonts folder is stored in preferences. Its file-dialog behavior remains pending an application-owned SoundFont chooser. VST3 uses the existing manual loader with the configured starting location. The audio-disabled and no-output status messages still refer to Options. Open the device selector from Settings. Prior platform, build capacity, playback qualification and historical documentation items remain open.

## WF2 CB1 owner retest

The owner reported 33/35 PASS on `f2cd4da`. W11 failed because MIDI Synth was missing from Track Inspector Add Effect. W15 failed because bottom MIN/MAX did not operate on the intended tracks. All other results, including Recent Projects, default folders and the user drum library, passed. The original acceptance ZIP remains linked above.

1. Create an ordinary MIDI track and select it in the Track List. Open Track Inspector → Add Effect. Choose **Add MIDI Synth**, play a MIDI clip, and verify audible output. Open Add Effect again and verify the existing instrument prevents a second insertion. Add Reverb on the same track and verify processing after the instrument. Open and cancel Load VST3. On an Audio or drum track, the MIDI Synth entry explains the MIDI track restriction.
2. With one ordinary track selected, press bottom MIN/MAX twice. Confirm that only its row changes and that the Timeline stays aligned. Add another selected track at a different height and check that the first press maximizes both, and the second minimizes both.
3. Select clips on two tracks and repeat. Verify the two parent rows resize while clip selection, the Inspector and UAT targets remain intact. Repeat with the Piano Roll and Drum Pattern Editor open. Clear selection and verify all resizable rows toggle. Confirm the Drum Master resizes, its lanes stay at MIN, and collapsed lanes stay hidden.
4. Start with audio disabled, or try playback with no active output. Verify that the status line directs you to **Settings → Audio and MIDI Devices**.

### CB1 verification and download

[Download the CB1 Linux x86-64 ZIP](https://raw.githubusercontent.com/mlzion/SimpleDAW/bdbfd6a49629b649ab1bfc8323f4dd52c4b45edf/SimpleDAW-v0.26.4-Linux-x86_64-WF2-CB1.zip). It contains the AppImage, corresponding source at `55e2c9d823df514992112d8d601013bb4d77ecee`, debug symbols, payload SHA-256 checksums and owner retest checklist. The AppImage and symbols share build ID `d358563f152e329e362233ba4fd24125cc021d1e`. The downloaded ZIP SHA-256 is `48411767eb9bbbc37667bd1ac468181fb0e9b2fd749f144b5040356ab7648088`.

| Scope | Result |
| --- | --- |
| W11 | Packaged X11 confirmed the command at the top of Add Effect on a MIDI track, insertion ahead of Reverb, duplicate prevention and access to the VST3 chooser. An automated offline render produced audible output from the inserted Four Oscillator. The original missing-entry report could not be reproduced on the earlier MIDI fixture. Third-party plugin runtime remains unqualified. |
| W15 | Packaged X11 verified single and multiple tracks, mixed-height MAX normalization, clip parents, both musical editors, empty selection, synchronized Track List and Timeline geometry, and fixed, collapsible drum lanes. The model check verified unchanged selection, project state, Undo history and transport position. |
| Audio Settings and recovery | Both corrected status messages rendered in packaged X11. A JACK dummy server and software ALSA PCM passed mono/stereo capture, playback, switch and restart. Startup recovery passed with interrupted initialization, repeated launches, invalid settings, last-known-good restore and an unavailable endpoint. |
| Accepted WF2 regression | All 18 Linux CTests passed. The targeted packaged run covered track creation, volume reset with Undo/Redo, recent-project order and persistence, unsaved protection, default folder restore and retained user sample paths. Musical editor gestures, linked editing, permanent UAT, ruler isolation and Drum Draw timing regression checks passed. Offline X11 verification passed, including 100 New and 100 Open chooser cancellation cycles, accepted chooser operations, drum rendering and immutable payload checks. |

This build uses Tracktion Four Oscillator for MIDI Synth and stores the SoundFonts folder preference. SoundFont rendering, chooser integration and loaded-reference persistence were outside its verification. See the owner deferral below.

`5e9b779` corrects instrument discovery, track heights and Settings references. `478d051` checks the exact width. `55e2c9d` records owner acceptance and the Master Design update. The cached Ubuntu build and test environment was reused offline with build outputs in RAM. The original acceptance and diagnostic evidence was retained.

## WF2 CB1 acceptance closeout

The owner accepted Linux CB1 build `55e2c9d823df514992112d8d601013bb4d77ecee`. The original `f2cd4da` result remains 33/35 PASS, with W11 MIDI Synth discovery and W15 bottom track height targeting recorded as the original failures.

| Check | Closeout result |
| --- | --- |
| R01, R02, R04–R12 | Owner PASS |
| R03 | Packaged VST3 chooser access verified by Codex. Owner did not run this check. Third-party VST3 runtime qualification remains open. |
| R13 | Owner accepted based on Codex verification of both corrected audio status messages. |

The owner accepted W11 and W15, including fixed MIN drum lane height and mixed-height group normalization. No owner-reported failures remain. The owner deferred the SoundFont renderer, chooser integration and instrument interface to WF3. The existing Four Oscillator and SoundFonts folder preference carry forward. FluidSynth is outside this closeout.

The accepted CB1 source, Linux ZIP, and checksums are recorded in [CB1 verification and download](#cb1-verification-and-download). The [original acceptance ZIP and checksums](#updated-linux-candidate-with-scope-amendments) also remain available. This closeout used the existing verification evidence and changed documentation only. Carry-forward qualification and WF4 authorization are tracked in the [development plan](https://github.com/mlzion/SimpleDAW/blob/979560c/docs/specifications/README.md#current-development-plan--wf1b-to-wf2).
