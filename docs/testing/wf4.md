# WF4 Linux verification and owner acceptance

## Owner acceptance closeout

The owner closed WF4 on accepted application build `e7ec4ca`. W22–W32 passed. The owner approved deferring the W21 correction to the next WF phase.

- W21 revised requirement. All new playback begins at the edit cursor, regardless of Loop status or cursor position.
- W24 passed functional owner acceptance. The engine-timed count-in handoff improvement carries forward.
- W26 passed. The secondary SSD mounting issue is external to SimpleDAW.

Synthetic audio and MIDI fixtures exercise repeatable transport and persistence behavior. The owner results above are separate from the Linux test record below. The closeout changes documentation only and preserves the original package, source archive, checksums and test records.

## Accepted Linux x86-64 build

- Build revision `e7ec4ca4cdaf4e8c20c8bd899a1307736a17bf7a`, including application commit `210fdcf`. The AppImage embeds the build revision, and the archive includes the same SimpleDAW revision and the pinned JUCE and Tracktion sources.
- The Ubuntu 22.04 GCC 12 Linux build passed all 18 CTests. Hosted audio tests passed all eight playback and recording transport combinations. The same suite exercised the new loop boundaries, timeline follow, group track and lane reorder, Inspector layout, and project/resource fixtures.
- The packaged X11 fixture passed New and Open cancellation stress, managed New and Save As, existing project Open, audio and MIDI import, export to Exports, custom drum sample assignment and missing sample relinking. Packaged ALSA fixtures passed output and duplex with a software PCM. The combined Metronome & Count-in window opened in a native X11 smoke check.
- The owner package is hosted on GitHub with no scheduled expiration. [WF4 Linux ZIP](https://raw.githubusercontent.com/mlzion/SimpleDAW/51d6e2fee5d5714fe5c3cd1d7b265e8bf710488a/SimpleDAW-v0.26.4-Linux-x86_64-WF4.zip) · [SHA-256](https://raw.githubusercontent.com/mlzion/SimpleDAW/51d6e2fee5d5714fe5c3cd1d7b265e8bf710488a/SimpleDAW-v0.26.4-Linux-x86_64-WF4.zip.sha256)
- Windows CI was not dispatched. PR #33 remains open, draft and unmerged. WF4A through WF4D were developed in the integration checkout and consolidated into one application commit.

## Build verification and original owner checklist

| Item | Automated coverage | Original owner checklist |
| --- | --- | --- |
| W21 | Hosted Linux playback starts around both loop boundaries, including the final 100 ms, with loop both enabled and disabled. | **Audio hardware, visual.** Start inside and outside the loop, hear the wrap, Stop and verify the edit cursor stays put. Repeat loop recording. |
| W22 | Project preferences test covers dirty state, Undo to the saved checkpoint, Redo, and Cancel. | **Visual.** Check title asterisk, Save/Discard/Cancel on New, Open and Exit, and failed save. Select, scroll, zoom and operate transport with a clean project. |
| W23 | Hosted transport exercises metronome toggle states. | **Audio hardware.** Hear regular and accented clicks, change volume, toggle while rolling, try 4/4 and 6/8, and verify recorded/exported material contains only project or input audio. |
| W24 | Hosted start matrix covers four toggle combinations for each transport action, plus Stop cancelling recording preroll at project start. | **Audio and MIDI hardware.** Verify all eight combinations, 1–4 bars, click and monitoring levels, audible project start, clean MIDI and audio starts, Stop, and only the first loop pass. **Visual.** Verify the count takes over the time display and the timeline remains stationary. |
| W25 | Managed creation and Save As exercise spaced paths, reused references, relative WAV paths, backups and a naming conflict. Baseline project, clone, drum and MIDI tests continue to exercise serialization. | **Audio hardware and filesystem.** Record into Audio, relink WAVs safely, Save As a legacy project with custom samples, open an independently copied project, and inspect the directories and export default. |
| W26 | Preference persistence, reserved directories, duplicates in Recent Projects, naming conflict, offline root and retry. | **Visual and removable drive.** Choose a root with spaces under a mounted drive, open its choosers, restart, unplug, retry after remount, and verify files stay in place when changing roots. |
| W27 | Arrangement transport tests exercise playback and loop starts. | **Visual, audio hardware.** Watch the cursor during playback, recording and loop wrap. Verify the view scrolls while zoom and selections stay fixed. |
| W28 | Direct-editing test verifies width, alignment and visibility when closed. | **Visual.** Resize the Inspector, then close and reopen it from its bottom-toolbar switch. |
| W29 | Direct-editing test verifies transaction description and Undo. JUCE owns redo storage and truncation. | **Visual.** Expand history, inspect ordering and dimmed redo commands, verify outside click dismisses, and execute a new edit after Undo. |
| W30 | GUI, Piano Roll and Drum Pattern Editor regression checks exercise zoom/navigation and edit data retention. | **Visual.** Zoom the three workspaces with and without selections, then during playback. Verify selected tracks or lanes are centered, height settings survive and playback follow takes precedence. |
| W31 | Existing pulse phase assertions cover the shared modulation. | **Visual.** Compare Record, Play, Pause, Loop, Metronome and Count-in in inactive, active and disabled states. Compare active pulse phase with the track and clip highlights. |
| W32 | Direct-editing test exercises grouped sibling movement and one-step Undo. | **Visual.** Reorder ordinary tracks, a multi-selection, the Drum Master group, and drum lanes. Try invalid cross-parent destinations and cancel. Inspect routing, numbering, selection, and the retained UAT Move controls. |

## Known qualification limits

- Count-in clicks are sample-clocked. The message thread observes completion on the existing 30 Hz GUI update and invokes the Tracktion transport from the stored target. The handoff can add up to one GUI update interval under normal scheduling, with additional delay under load. Functional acceptance passed. The engine-timed handoff improvement remains open for the next WF phase.
- Save As starts a new project session. A failed destination stays inactive and can remain on disk with the copied files. Existing project files and referenced media remain available.
- The UAT Move controls are retained for fixed fine-positioning and until the direct-manipulation gate is complete.
- Linux/Windows project portability uses relative paths with portable separators. Outstanding Windows integration and platform qualification remain open. This includes direct ALSA hardware, Plasma Wayland and third-party Linux VST3.

[Approved scope and Move inventory](../specifications/wf4-transport-project-gui.md)
