# SimpleDAW v0.26.4 WF1A integration

WF1A starts at accepted main `94cb46763b114aa27740ac083395ee9495b369d7` (PR #31). The CB2 artifact source `73b26d79ad2a315eb109f008eb630262b74f4b94` descends from that revision. The packaging branch subsequently added its artifact handoff at `168d0c1`. The repository contained these revisions and historical design records. The standalone WF0 audit and the source register for W07–W29 were unavailable for comparison.

## Provenance and retained functionality

| Area | Source | WF1A behavior and verification |
| --- | --- | --- |
| Permanent UAT and Undo/Redo | Accepted MD0 main; W06 Classic paths at `f0fa21b` | EDIT, MOVE and MODIFY remain visible. Global history remains available while stopped. Inspect focus and eligibility per existing dispatcher. CTests `universal_actions`, `direct_editing`, `inspector_clone`. |
| Clip and note gestures | `f0fa21b`, as carried in CB2 | Selected interiors move, focused edges size; group deltas are common and honor the first limit. Audio edge drags trim/reveal source. Narrow events retain movement. Each release commits one undoable change. CTests `direct_editing`, `universal_actions`, `piano_roll`. |
| Ruler, reveal, snap and Track List | Experimental W01–W05 at `a8fcd4b`; F07 at `f0fa21b` | Carry forward existing ruler handles and isolation, Piano Roll reveal, 1 Bar default and compact track labels. The permanent transport snap selector supplies the Timeline grid. CTests `direct_editing`, `universal_actions`. |
| MD0 and Drum Pattern Editor | Accepted MD0 main; W06 Drum Grid in CB2 | Protected Master and lanes, sample routing and stable placement. Existing direct Draw/Select, hit movement, subdivision and relative velocity. CTests `drum_grid`, `drum_master`, `drum_voices`. |
| Piano Roll, Inspector, Effects Editor and compatibility | Accepted P0, Inspector/E1 and MD0 main; application integration from CB2 | Existing linked-note propagation and history, clone roles, clip/track Inspector controls and Effects Editor. No project format migration or dependency revision change. CTests `piano_roll`, `inspector_clone`, `inspector_loop`, `inspector_effects`, `effects_editor`, `project_round_trip`. |
| Linux audio and packaging | L0/CB1 through CB2 `73b26d7` | Host ALSA and JACK, relative RUNPATH, internal app-owned chooser and async dismissal, matching source archive and native/offline verifiers. CB2's ALSA callback fixture exercises a standalone JUCE manager. |
| CUI experiment | `experiment/context-ui`, PR #29 and accepted experimental tags | Branch, source and review history remain available. WF1A exposes permanent UAT only. |
| Mixer MX0 | `feature/mixer-mx0` at `9a9abc1`, draft PR #28 | MX0 remains on its branch for its separately authorized integration. |

## Master Design reconciliation

- The three 20 November PDFs are historical records. The UAT Integration Specification and Phase Plan include Size, and the v0.22 Layout Reviews confirmed the four-group toolbar. WF1A applies the owner's explicit Size replacement, preserving EDIT, MOVE, MODIFY and global Undo/Redo. Prior single-item limits on UAT Size remain historical. The later W06 requirements expressly describe direct group edge sizing and its bounds; this integration carries those gestures and leaves Split and Trim eligibility unchanged. Direct sizing reuses the loop-pattern and clone-family sizing handlers. The Inspector retains Loop and repeat count. [Specifications index](../specifications/README.md)
- The Master Specification's middle-button panning and wheel-zoom text predates W06. The v0.26.3 interaction direction supplies wheel navigation and empty-workspace right-wheel horizontal panning for the integrated editors, alongside existing explicit zoom controls. Wheel cycling and snap arrows specific to the CUI popup remain in the experiment. [W01–W06 design history](https://github.com/mlzion/SimpleDAW/blob/73b26d79ad2a315eb109f008eb630262b74f4b94/docs/WORKFLOW_IMPROVEMENT_LOG.md)
- The Master Specification calls for drum edits during playback. Existing Drum Grid, Piano Roll and Timeline structural mutations remain stopped-only at WF1A. Live playback qualification is a development requirement. Approve each newly enabled operation after runtime evidence and before changing its transport policy. MD1 recording and monitoring, Mixer phases, the separate MIDI routing amendment, and deferred take/group, general clip group and overlap work keep their historical scope. [Accepted MD0 specification](../specifications/md0-master-drum-track-2026-11-23.md)
- Multi-selection in this baseline uses the existing workspace selection model. It carries no persistent GROUP/UNGROUP behavior. Existing project data, source-media protection and compatible placement rules still apply. [Clip and group design](../specifications/clip-glue-group-parent-overlap-2026-11-21.md)

## Transport policy and future regression strategy

Permissions below include the usual selection, focus, placement, device and bounds checks. Paused uses the stopped path when Tracktion reports neither playback nor recording. Rows describe the scoped editing surfaces, along with the existing live exceptions relevant to regression.

| Operation | Stopped | Playback | Recording |
| --- | --- | --- | --- |
| Selection, focus, editor reveal and non-mutating navigation | Allowed | Allowed | Allowed |
| Ruler ordinary seek | Allowed | Allowed by existing seek path | Blocked |
| Ruler cursor handle and range creation, move, resize or clear | Allowed | Blocked | Blocked |
| Permanent UAT Cut, Copy, Paste, Delete, Move and Modify across editing targets | Allowed for eligible target | Blocked | Blocked |
| Direct clip or note move and resize, note/hit Draw, hit movement, note/hit velocity and drum subdivision edits | Allowed for eligible target | Blocked | Blocked |
| Track insertion, reorder, duplication/removal; media import; Inspector settings apply and effect insertion/removal | Allowed for eligible target | Blocked | Blocked |
| Options removal of an existing audio input route | Allowed | Existing removal path | Blocked |
| Inspector Volume/Pan, EQ and EQ Bypass, audio clip gain, clip mute, MIDI clip velocity/transpose, effect bypass | Allowed on eligible controls | Existing live path | Blocked |
| Effects Editor parameter changes and opening an eligible effect | Allowed | Existing live path | Existing parameter and open paths |
| Effects Editor bypass | Allowed | Existing live path | Blocked |
| Inspector clip fades, Loop/count, track input/arming through Inspector and output routing | Allowed on eligible controls | Blocked | Blocked |
| Global Undo/Redo | Allowed when history exists | Blocked | Blocked |
| Device backend diagnostics | Stop transport and use a scratch project | Keep stopped for qualification | Keep stopped for qualification |

For later playback qualification, drive one operation at a time through its normal entry point. Start with the same stopped reference case, repeat during running playback with a known JACK signal, and repeat with an armed fixture recording to verify the recording gate. Include transitions between press, preview and release. Verify track and source identity, atomic rejection, group spacing and linked propagation, undo transaction boundaries after Stop, uninterrupted audio, playhead continuity, no stuck MIDI and stable recording media. Keep permission checks at command and gesture boundaries while exercising candidate edit plans and commits through the existing shared handlers.

## Verification results

The AppImage, source archive and matching debug symbols were produced from `9a211f4fb7a524df79caff5c27cc175702b3165e`. The archive lists that SimpleDAW revision and the two exact dependency revisions. The AppImage embeds the same SimpleDAW SHA. All three SHA-256 checks and the packaged ELF-to-debug build ID comparison passed.

| Environment | Result |
| --- | --- |
| Ubuntu 22.04 x86-64 Release with GCC 12 and Xvfb | **18/18 CTests passed.** Includes UAT, direct editing and ruler, correction/device and history, Drum Master and Drum Grid, Piano Roll, Inspector, Effects Editor, overlap, MIDI and project round-trip. |
| Native X11 under Xvfb/Openbox | **Passed** actual pointer/key checks for permanent UAT and focus, middle press, grouped clip/note center and edge dragging, ruler isolation, Piano Roll reveal, Master and lane reorder protection, Drum Draw/Select, group movement and relative velocity, linked MIDI mutation and Undo/Redo. Also opened and cancelled the VST3 chooser. |
| Offline packaged X11 | **Passed** extraction and normal startup/shutdown, packaged resources, smoke/editor/device tests, immutable payload, 100 New and 100 Open cancel cycles, successful New/Open, Save As, WAV/MIDI import, WAV export, drum sample selection/relink and New/Open after switching backend. |
| Offline Ubuntu 26.04 on Weston/XWayland | **Passed** FUSE-free startup from a separate directory, normal shutdown, smoke/editor/device tests and immutable payload. The container ran without network access. |
| Ubuntu 26.04 native X11 audio relink | **Passed** opening and cancelling the missing-audio chooser, then accepting replacement WAV and saving the same clip identity and position. |
| JACK and ALSA software fixtures | **Passed** native JACK startup from persisted settings, recording and playback, switch through the native selector from JACK to ALSA and back on original CB2 and WF1A, and the standalone ALSA output and duplex tone checks. [Diagnostic results](wf1a-alsa-diagnostic.md#software-fixture-results) |

The build container initially ran out of disk space. The suite was rerun in a smaller Ubuntu 22.04 image with the same dependency pins and complete temporary storage. The shipped suite uses the corrected direct editing test setup. During the native run the existing Piano Roll Pitch Minus label rendered garbled on Linux. Its source label predates WF1A.

Physical ALSA, JACK/PipeWire, USB audio channel isolation and MIDI hardware, Plasma Wayland interaction, direct FUSE mounting, and third-party VST3 loading remain owner environment checks. Playback structural editing remains deferred pending operation-specific qualification and approval. The separate WF0 audit and detailed W07–W29 entries remain needed for documentary reconciliation.

## Owner live acceptance

Use a disposable copy of an existing project and a new project. First validate JACK on the owner setup and save separately before the ALSA diagnostic.

1. Check permanent EDIT, MOVE, MODIFY and global history on startup. Verify middle click does not open the experimental popup and Options has no mode selection. Dispatch the same action with Timeline, Track List, Piano Roll and Drum Editor focus.
2. Move and size single and grouped clips and notes by center and edge. Include off-grid events, a compatible and incompatible destination, a narrow item and an audio source limit. Check one Undo and Redo per successful gesture and unchanged state on rejected movement.
3. Drag ruler cursor and time-window handles. Check preview, snap, collapse and focus/selection retention. Click and drag below the ruler and confirm ruler state is isolated. Open a low MIDI clip and confirm its row stays visible above Piano Roll.
4. Verify Master placement and lane protection. Draw/select/move hits, change subdivision, and move a group into an occupied step. Change grouped note/hit velocity and confirm spacing between values and common stopping at a limit. Edit a linked MIDI child, verify propagation and restore with Undo.
5. Open Inspector and Effects Editor on an existing project. Check clone badges, Loop and effect editing. Exercise New/Open cancellation and acceptance several times, Save As, WAV/MIDI import, export and relink. Repeat New/Open after a device change.
6. On JACK, record several seconds to the intended physical input, play back from the intended physical output and reopen the saved project. During playback check selection/view navigation, guarded structural edits and the existing live Inspector paths. During recording verify blocked structural edits and intact recording media.
7. Try the AppImage from a separate working directory with networking off. Test direct FUSE launch where available and extraction fallback. On Plasma Wayland, check chooser paint/focus and pointer gestures. Report build SHA and any difference from the fixture results.
