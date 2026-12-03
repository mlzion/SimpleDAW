# WF2 interface cleanup

WF2 covers W08–W16 on the accepted WF1B CB1 baseline. The owner accepted WF2 CB1 build `55e2c9d`, including the W11 and W15 corrections. The approved musical editor mouse standard and W03 focus conventions remain in force. [WF1B acceptance](../testing/wf1b.md#wf1b-cb1-acceptance-closeout)

| ID | Interface rule |
| --- | --- |
| W08 | Arm tracks through the Track List and Track Inspector. Remove ARM Audio and ARM MIDI from the menus. |
| W09 | Settings contains Audio and MIDI Devices, Audio Monitoring Report and Enable Drum Master. The last item retains the existing checked state and stopped-state guard. |
| W10 | Menu order is File, Edit, Insert, Settings, Help. Help retains About SimpleDAW. |
| W11 | Track Inspector Add Effect lists Add MIDI Synth first. It is enabled for ordinary MIDI tracks without an instrument. The disabled entry explains when the track type or an existing instrument prevents insertion. Reverb, Compressor and Load VST3 remain available as applicable. A track can have one instrument. Instruments precede effects. Audio effects retain the eight-insert limit and insertion position before built-in EQ and fader. |
| W12 | Reverb is available through Track Inspector Add Effect. Existing plugin state and effect order remain compatible. |
| W13 | Side-by-side + Audio and + MIDI under TRACKS share the Insert menu track creation commands and the 24 ordinary-track limit. |
| W14 | Add below the lowest selected track or selected clip parent. A drum reference resolves to the complete Drum Master subtree. With an empty selection, add at the end. Focus the new track and clear clip selection. |
| W15 | The track-height MIN/MAX control occupies the far-left bottom segment at Track List width. The Track Inspector’s per-track height control remains available. |
| W16 | Double-click an eligible slider track or thumb to reset its model parameter. Existing drag, text-entry, linked-clip and transport behavior remain in force. |

Add Effect uses the existing Four Oscillator synth and Tracktion VST3 loader. The owner deferred the SoundFont renderer, application-owned chooser and instrument interface to WF3. The Four Oscillator and the SoundFonts folder preference remain part of WF2. FluidSynth is outside this closeout. Plugin-owned state continues to use the existing project serialization. Third-party VST3 runtime qualification remains open.

## W15 track heights

The bottom MIN/MAX control applies to the highlighted ordinary tracks and Drum Master. With clip editing focus it uses the highlighted clip parents, including a parent associated with an open musical editor. With no track or clip selection it applies to all visible resizable tracks. It maximizes the group if any target is at MIN, then minimizes it when all targets are at MAX. Other rows retain their heights.

The owner accepted mixed-height group normalization and fixed MIN drum lane height in CB1. MIN is 44 px and MAX is 76 px. Drum lanes remain fixed at MIN, and a lane-only selection disables the control. Drum Master collapse and lane visibility follow MD0. The Track List and Timeline share the same row positions. The bottom control changes the current project's arrangement view for the open session. It preserves selection, focus, transport position, project content and Undo history. Existing project-level heights and the old height preference remain readable as initial view defaults.

## Parameter reset inventory

| Control | Reset | Transport |
| --- | --- | --- |
| Track volume | 0 dB | Stopped or playback |
| Track pan | Centre | Stopped or playback |
| Clip gain | 0 dB | Stopped or playback |
| Clip fade in and fade out | 0 seconds each | Stopped, unlooped audio clip |
| Track EQ low, mid and high gains | 0 dB each | Stopped or playback |
| MIDI Clip Inspector transpose | 0 semitones | Stopped or playback |
| MIDI Clip Inspector velocity | 100% multiplier, zero change | Stopped or playback |
| Reverb room size, damping, width | 30%, 50%, 100% | Existing native Effects Editor playback guard |
| Reverb wet, dry and freeze | Wet unity gain (stored as 1/3), dry gain 0.5 (about −6.02 dB), freeze off | Existing native Effects Editor playback guard |
| Compressor threshold, ratio | −6 dB, 2:1 (stored reciprocal 0.5) | Existing native Effects Editor playback guard |
| Compressor attack, release and output gain | 100 ms, 100 ms, 0 dB | Existing native Effects Editor playback guard |

Native effect controls use Tracktion’s parameter defaults and existing value conversions. Reset uses the same parameter mutation and history as a normal adjustment. An isolated slider click waits through the double-click interval. A drag starts at the movement threshold. A double-click commits the default without applying the first click position. Pending slider clicks are cancelled when the selected parameter context changes or that control becomes unavailable.

Musical notes and hits, their event-level velocity controls, velocity bars, timeline/ruler, BPM, time signature, transport and third-party editors retain existing interactions. The loop count keeps its text edit double-click. Toggle and choice controls retain their existing click behavior.

## WF2-RP01 Recent Projects

The File menu lists up to six successfully opened or saved projects directly, newest first. New and Save As enter history only after creating the file. Saving or reopening an existing path moves it to the top without duplication. Labels use the project basename, with a parent folder or path when names collide.

A recent item uses the same open path and unsaved-project confirmation as File → Open. Missing files and disconnected drives keep their menu entry. Selecting an unavailable item reports its path without replacing the active project. Clear Recent Projects removes application history. Media and project files remain intact. The six-entry direct menu supersedes the original ten-entry submenu in [Ideas Sandbox IDEA-005](https://github.com/mlzion/SimpleDAW/blob/design-sandbox/docs/ideas/SIMPLEDAW_IDEAS.md#idea-005--recent-projects-2026-11-26).

## WF2 default folders and drum library

Settings → Default Folders provides independent folder browsing for Projects, Audio imports, MIDI imports, Drum Samples, SoundFonts, the additional VST3 search location, and Exports. Restore Defaults clears these preferences. All preferences are application-local. An unavailable configured folder is retained and the chooser starts in Documents. Standard defaults use Documents. The optional user drum library defaults to `Documents/SimpleDAW/Drum Samples`. Create that folder yourself or select an existing folder. The application does not create, move or delete media. Save As retains the existing same-folder guard for relative project media.

The SoundFonts preference is stored for the WF3 chooser. The VST3 location starts the existing file or bundle chooser, which scans the selected candidate. Changing it leaves plugin references untouched. Automatic project folder creation and media management remain in WF4.

### Bundled and user drum samples

| Package | Exact path within the running layout |
| --- | --- |
| Linux AppImage | `$APPDIR/usr/bin/Drum Samples/`, where `$APPDIR` is the transient AppImage mount or extraction root and the executable is `$APPDIR/usr/bin/SimpleDAW`. An explicitly extracted image has `squashfs-root/usr/bin/Drum Samples/`. |
| Windows ZIP | `<extracted ZIP root>\\Drum Samples\\`, beside `SimpleDAW.exe`. |
| Local CMake build | `Drum Samples/` beside the built executable. |

Put WAV files directly in the selected user folder with the operating system file manager. Use `Category_Name.wav`, for example `Shaker_Tight.wav`. The prefix before the first underscore becomes the category. Prefix matching ignores case. WAV names without a prefix appear under Other. The scan covers both library roots. It skips subdirectories. User items carry a “(user)” label when browsing alongside bundled starters.

Refresh Library is available in Default Folders and the drum lane sample menu. The sample menu also scans when opened. Bundled selections retain `library:<filename>`; user library selections store their actual absolute paths. Existing relative and absolute references resolve as before. Switching the default folder cannot retarget an already selected sample. Missing samples retain their references for reconnect or Locate WAV. Audition continues to use the lane’s selected sample.
