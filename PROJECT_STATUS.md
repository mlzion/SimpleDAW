# SimpleDAW project status

## v0.26.3 — Direct Manipulation & Interaction Standardization

W06 applies in Classic and Experimental modes. Timeline clips and Piano Roll notes support direct group movement and edge sizing. Drum Pattern Editor has Draw and Select modes, direct group move with atomic replacement, and a bottom velocity panel for active hits. Both musical editors use a shared velocity delta for selected events. The wheel navigates, including right-wheel horizontal pan started over empty editor space. The Size toolbar is removed. Experimental Context UI still opens on Move, cycles with Edit, and retains the snap selector.

The F07 implementation confines Timeline cursor and range gestures to presses in the ruler and preserves the current editing focus and clip selection. Owner Windows live acceptance remains pending. [W06 requirements](docs/WORKFLOW_IMPROVEMENT_LOG.md#w06--global-mouse-interaction-and-direct-editing-v0263) · [Input and engine audit](docs/CONTEXT_UI_MOVE_AUDIT.md#v0263-interaction-audit)

Debian 13 x64 Release under Xvfb passed all 18 CTests. Regression coverage includes ruler isolation in both modes, empty-area wheel ownership, Inspector scrolling, group note and clip sizing with Undo, group velocity limits, and atomic drum replacement and restoration. Native X11 checks verified popup cycling and dismissal, ruler cursor and range gestures, clip-area isolation, Drum Draw/Select, group velocity, and two-axis drum movement. Windows x64 Release `/MD` CI at `f0fa21b` passed 18/18 CTests, ten additional Inspector Clone runs, isolated startup, and package verification. [Windows ZIP and matching source](https://github.com/mlzion/SimpleDAW/actions/runs/45911468096/artifacts/15161026068) · [Owner live checklist](docs/testing/v0.26.3-live-test.md)

Linux L0 packaging is ready for owner live acceptance on the separate `packaging/linux-appimage-v0.26.3` branch. The AppImage at `6c4c9d8` uses Ubuntu 22.04 with generic x86-64 instructions. All 18 Linux CTests passed. Clean offline Ubuntu 26.04.1 tests passed for native startup and shutdown on X11 and Weston/XWayland, FUSE-free fallback, project round-trip, bundled drum rendering and editor regressions. Physical USB audio and MIDI, Plasma Wayland pointer behavior and direct FUSE mounting await owner acceptance. [Build and verification report](docs/build/linux-appimage-verification.md) · [Linux owner checklist](docs/testing/v0.26.3-linux-live-test.md)

Linux L0 Corrective Build 1 replaces the process-wide library override with relative ELF RUNPATHs, uses host ALSA and JACK, and uses the internal JUCE chooser on Linux. Owner reports L12–L14 are tracked in the [Linux owner checklist](docs/testing/v0.26.3-linux-live-test.md). At `69f206e`, Ubuntu 22.04 passed all 18 CTests, including independent mono track assignment. The unpackaged and AppImage ALSA fixtures captured the 440 Hz Devices tone on both outputs with continuous callbacks at 48 kHz and 256 frames in output-only and duplex modes. The Ubuntu 26.04 X11 suite exercised acceptance and cancellation for all five File menu dialogs. Offline X11 and Weston/XWayland checks and downloaded artifact checksums passed. Separate pinned JUCE probes passed with dummy JACK and an isolated PipeWire JACK provider. KDE Plasma Wayland, the owner’s silent USB output and physical channel isolation remain for live acceptance. [Corrective build verification](https://github.com/mlzion/SimpleDAW/actions/runs/46358241083) · [Corrective AppImage bundle](https://github.com/mlzion/SimpleDAW/actions/runs/46358241083/artifacts/15349687431)

Owner testing of CB1 on Ubuntu Studio 26.04.1 under Plasma Wayland found an intermittent blank modal chooser, dismissed by Esc. CB2 hosts JUCE's Linux file chooser inside the main window and guards its asynchronous lifecycle. The precise cause of the blank CB1 window remains unconfirmed. CB2 at `73b26d7` passed all 18 Linux CTests, 100 packaged X11 open/cancel cycles per command, project and media checks, and offline XWayland startup and shutdown. Plasma Wayland acceptance remains pending. [CB2 verification and changed files](docs/testing/v0.26.3-linux-cb2.md) · [CB2 owner retest](docs/testing/v0.26.3-linux-live-test.md#corrective-build-2-retest)

## v0.26.2 — Context UI Move CUI2 — ACCEPTED EXPERIMENTAL MILESTONE

The owner accepted `a8fcd4b` as `v0.26.2-experimental`. All A–J Windows live checks passed except G05. F01–F06 are closed. W01–W05 are accepted with one W03 exception, F07 (Timeline ruler interaction isolation), deferred to v0.26.3. [Acceptance record](docs/testing/context-ui-move.md#final-owner-acceptance) · [Accepted Windows ZIP and matching source](https://github.com/mlzion/SimpleDAW/actions/runs/45890602357/artifacts/15152520441)

Move opens first in experimental mode and cycles with Edit. The popup remains anchored across commands while its originating workspace and target remain valid. Move reuses UAT dispatch and includes the workspace-specific snap selector. Classic mode restores the permanent Edit and Move groups. [CUI2 scope and verification](docs/CONTEXT_UI_EXPERIMENT.md#v0262--cui2-move-approved-implementation-scope) · [Movement audit](docs/CONTEXT_UI_MOVE_AUDIT.md)

W01–W05 are implemented within the approved scope. Piano Roll reveals its edited row after layout, ruler handles directly move the edit cursor and move or resize the time window, Timeline snap defaults to 1 Bar, and the Track List uses compact numbered names without input-channel badges. Existing Master Drum Track positioning passed regression coverage. [Workflow Improvement Log](docs/WORKFLOW_IMPROVEMENT_LOG.md)

Debian 13 x64 Release (Clang 19, `-O1`, Xvfb) passed all 18 CTests and three additional runs of `context_toolbar`. Native X11 checks verified Move-first opening, wheel wrap, dismissal, classic restoration and the snap arrow rolling from 1 Bar to OFF without closing the popup. Accepted Windows x64 Release `/MD` CI passed all 18 CTests, ten additional Inspector Clone runs, and runtime and startup verification. [Draft PR #29](https://github.com/mlzion/SimpleDAW/pull/29)

Initial Windows x64 Release `/MD` CI at `d38f90b` passed all 18 CTests and portable verification. The owner reported eight clean passes, two passes with findings, and two failures in live testing. Corrections address snap chevrons, post-layout Piano Roll visibility, larger ruler handles, and usable short time-window drags under coarse snap. [Windows acceptance and findings](docs/testing/context-ui-move.md)

Correction CI at `c9a89fd` passed 16 of 18 Windows CTests. The chevron test now closes the graphics session before retrieving pixels. The Inspector Clone fail-fast remains unclassified from the available log. The subsequent accepted run used instrumented checkpoints and the termination did not recur. All 18 Linux CTests and 20 additional runs each of the two focused cases passed. [Failure investigation](docs/testing/context-ui-move.md#windows-failure-investigation-at-c9a89fd)

The owner passed F01–F04 at `e1f9ed9` and reported F05 at `efa4ed2`. Revised W03 restores continuous ruler drag feedback, snaps the committed length, clears zero-length drags and adds direct handle movement, resizing and deletion. The F06 audit confirmed and removed ruler targeting that could override clip commands. The owner closed F05 and F06 in the final acceptance. [Acceptance record](docs/testing/context-ui-move.md#f01f05-owner-results)

## v0.26.1 — Context UI Foundation CUI0/CUI1 — ACCEPTED EXPERIMENTAL MILESTONE

The experimental branch adds a session-only Options toggle, a middle-click Edit popup and a labeled wheel test page. The popup uses the existing UAT availability and dispatch for Cut, Delete, Copy and Paste, and validates editing focus and selection again before dispatching. Classic mode is the startup default. [Implementation brief](docs/CONTEXT_UI_EXPERIMENT.md) · [Baseline command and input audit](docs/CONTEXT_UI_AUDIT.md)

Debian 13 x64 Release (Clang 19, `-O1`, Xvfb) passed all 15 CTests, including the new context toolbar test. A native X11 smoke test verified the Options switch, middle-click opening, wheel wrap in both directions, Escape, outside click and classic restoration. Those results apply to the pre-MD0 experiment at `831a5e1`. Later Context UI phases await separate authorization.

The experiment integrates accepted MD0 from `main` at `94cb467`. The popup keeps the Master and lane UAT protections and routes focused Drum Pattern Editor actions through its own clipboard and hit handlers. It validates the pattern, selected hits and paste step, and consumes the wheel while open, including inertial events addressed to the grid. The accepted menu changes are recorded in the [command and input audit](docs/CONTEXT_UI_AUDIT.md#accepted-md0-changes).

The integrated Debian 13 x64 Release build (Clang 19, `-O1`, Xvfb) passed all 18 CTests, including grid, voices, Master routing and playback, and the extended Context UI regression. A native X11 smoke test passed for the Options switch, popup wheel cycling, dismissal and classic restoration.

The owner passed C01–C10 at `790f532` and C11 at `e1921ec`. The accepted Edit order is Cut | Copy | Paste | Delete. The accepted revision passed all 18 Linux and Windows x64 Release `/MD` CTests, runtime dependency verification, and isolated Windows startup and shutdown. The first experimental milestone is tagged `v0.26.1-experimental` at `e1921ec`. [Acceptance record](docs/testing/context-ui-foundation.md) · [Accepted ZIP and matching source](https://github.com/mlzion/SimpleDAW/actions/runs/45731539661/artifacts/15077700824) · [Draft PR #29](https://github.com/mlzion/SimpleDAW/pull/29)

## v0.25.1 — Master Drum Track MD0 — ACCEPTED

The owner passed all scheduled Windows live tests and corrective retests, including D63-R9 through R12. The integrated audio render verified D44. All 17 Linux x64 Release and all 17 Windows x64 Release `/MD` CTests passed on accepted commit `25ff152ffbd918ef9eba710939a4cf40730efff8`. Windows verification covered executable version, runtime imports, isolated startup and shutdown, and ZIP contents including matching source and all ten drum WAVs. [Windows run](https://github.com/mlzion/SimpleDAW/actions/runs/45701407785) · [Accepted ZIP](https://github.com/mlzion/SimpleDAW/actions/runs/45701407785/artifacts/15063758284)

[PR #27](https://github.com/mlzion/SimpleDAW/pull/27) merged into `main` at `ba3e4acdd6183a36b7f471d9457cdffc63fde13a`. The merge tree matches the accepted commit. The final controls and the remaining MD1 and Drum Mixer boundaries are documented in the acceptance record and phase plan. [MD0 acceptance](docs/testing/md0-drum-master.md#final-acceptance) · [Development plan](docs/specifications/README.md#md0-master-drum-track--accepted-and-merged)

## Deferred integration — MX0 Mixer Foundation

MX0 integration is deferred while CUI0/CUI1 takes priority on the experimental branch. The Mixer Foundation remains on `feature/mixer-mx0` in draft PR #28. Its reported Linux results apply to the MX0 branch. Integration with the accepted MD0 baseline, Windows x64 `/MD` CI, and live acceptance are pending separate authorization. [Mixer Foundation PR #28](https://github.com/mlzion/SimpleDAW/pull/28)

MX1 retains FX return routing. MX2 retains Drum Mixer lane expansion. MD1 retains Master Drum Track live recording and monitoring. Experimental Context UI CUI0/CUI1 remains on its separate draft PR #29. [Development plan and scope boundaries](docs/specifications/README.md#deferred-integration--mx0-mixer-foundation)

## Historical release — v0.24.1 Piano Roll P0

The historical sections describe each milestone at the time of its acceptance or review. For the current toolbar requirements, see the [UAT matrix](docs/architecture.md#universal-actions-toolbar).

This release integrates the reusable editor from foundation commit `6486a5f`. MIDI clips open by double-click in the slide-up area shared with E1. The active editor owns UAT commands, with independent Timeline and Track selections. Note Duplicate, right-drag velocity, and remembered draw velocity are included. Note edits use Tracktion's Edit UndoManager and propagate across linked MIDI clips. Audition uses the current effective clip channel and existing instrument path. Track-owned MIDI routing remains deferred. [Editing and acceptance notes](docs/research/piano-roll-p0.md)

**Accepted baseline `73b9554`.** Linux and Windows x64 Release `/MD` passed 14/14 CTests. Windows live acceptance P01–P12 passed, as reported by the owner. [Windows run](https://github.com/mlzion/SimpleDAW/actions/runs/45196843591) · [Baseline ZIP](https://github.com/mlzion/SimpleDAW/actions/runs/45196843591/artifacts/14829881549)

**Final acceptance `885631e`.** All 14 Windows x64 Release `/MD` CTests passed. Runtime dependency verification, isolated startup, and ZIP integrity checks passed. The owner reported F01–F05 live checks passed, with no outstanding acceptance defects. Debian 13 x64 Release (GCC 14, `-O1`, Xvfb) passed 14/14 CTests, with three additional passes each for Piano Roll and E1. [Final Windows run](https://github.com/mlzion/SimpleDAW/actions/runs/45291914568) · [Accepted ZIP](https://github.com/mlzion/SimpleDAW/actions/runs/45291914568/artifacts/14875361245) · [Acceptance record](docs/research/piano-roll-p0.md#acceptance)

[PR #24](https://github.com/mlzion/SimpleDAW/pull/24) merged into `main` at `05d2c37`. The application, tests, and build configuration match the accepted commit.

## Historical release — Inspector v0.23.1 and Effects Editor E1

Windows live acceptance is **COMPLETE**. The original R01–R12 cycle on `4475447` recorded 9 PASS, 2 PARTIAL and 1 FAIL. On final accepted commit `69359da16e7b327a09cd8c1c97054832987eac52`, all four focused retests passed: live MIDI note termination, Clip Mute indicators, MIDI clip color controls and legacy REPLACE overlap compatibility. Clip Gain Undo follows the intentional global Undo/Redo restriction during playback and recording. No acceptance defects remain. [Acceptance record](docs/testing/v0.23.1-live-test.md)

PR #20 integrated Inspector and E1 into `main` in merge commit `8d9c7e796e166246549fea0773f2c163b1705dee`. The merge reconciles documentation with the approved MIDI-routing amendment. The application, tests and build configuration match the accepted commit. PR #21 is superseded by this integration. [Inspector PR #20](https://github.com/mlzion/SimpleDAW/pull/20) · [Effects Editor PR #21](https://github.com/mlzion/SimpleDAW/pull/21)

On the accepted commit, Windows x64 Release `/MD` passed 13/13 CTests, runtime dependency verification and isolated startup. Debian 13 x64 Release with Clang 19 and Xvfb passed 13/13 CTests. [Windows workflow run](https://github.com/mlzion/SimpleDAW/actions/runs/45129466466) · [Acceptance ZIP and matching source](https://github.com/mlzion/SimpleDAW/actions/runs/45129466466/artifacts/14797247592)

The original Piano Roll P0 foundation remains on `feature/piano-roll-p0` at `6486a5f`. MIDI track routing, channel controls, lossless multichannel import and project migration await separate implementation authorization. Pattern Editor, Master Drum Track, Automation Editor, Bus 1/Bus 2, Mixer, clip time-stretch and parent/child routing remain deferred. [Piano Roll P0 branch](https://github.com/mlzion/SimpleDAW/tree/feature/piano-roll-p0) · [Phase plan](docs/specifications/README.md)

## MIDI track routing amendment

The approved design moves MIDI channel selection to tracks, retains Arm and Monitor, and specifies lossless import and saved-project compatibility. Inspector and Piano Roll branch conflicts and the Setup enumeration path were reviewed by static inspection. Windows builds, live USB controller discovery and hot-plug behavior remain unverified for this amendment. [Master Specification amendment](docs/specifications/midi-track-routing.md) · [Code inspection](docs/research/midi-track-routing-review.md)

## Windows build policy

Windows x64 development, acceptance and distribution use `/MD`. The acceptance workflow contains one `/MD` job and runs only by explicit, authorized manual dispatch. `/MT` remains available for requested local diagnostics. The source package, notices and separately installed Microsoft runtime requirements continue to apply. The policy branch passed all five CTests on local Linux, including Effects Foundation E0, and static checks of workflow triggers and package contents. Windows CI was not run for this update. [Build policy](docs/build/windows-build-policy.md) · [Diagnostic commands](docs/msvc-dynamic-runtime.md#requested-mt-diagnostics)

## Historical release — v0.22.1 Universal Actions Toolbar

v0.22.1 replaces the Edit toolbar with the permanent EDIT, MOVE, SIZE and MODIFY groups. Timeline and Tracks have independent mouse selections and visible focus. Inspector and read-only Effects can take focus. Single-clip Copy, Paste and Delete use Tracktion clipboard and undo operations. Windows x64 CI for `ccc2153` passed all four CTests on /MD and /MT, including the new `universal_actions` suite and the three v0.21 regression suites. Both builds passed version, runtime-import and isolated startup checks. The /MD artifact includes the executable and corresponding source. [Windows CI](https://github.com/mlzion/SimpleDAW/actions/runs/44856382800) · [Windows x64 artifact](https://github.com/mlzion/SimpleDAW/actions/runs/44856382800/artifacts/14688326869)

User-reported Windows live acceptance is complete with 45 PASS, 0 PARTIAL, 0 FAIL and 0 UNTESTED across the grouped acceptance checks. The record identifies individual checklist subconditions that were not independently verified. Editing the boundaries of an existing ruler time selection remains a carry-forward usability item. CREATE, MOVE, SIZE, SPLIT, TRIM and reserved positions are disabled. Advanced multiselection edits, unfinished editor functionality and recording/take changes are deferred. [Architecture and action availability](docs/architecture.md#universal-actions-toolbar) · [Windows live acceptance record](docs/testing/v0.22.1-live-test.md)

## Historical release — v0.22.2 accepted Windows baseline

PR #10 implements the PR #12 simplification. Timeline groups retain Cut, Copy, Paste, Delete and Move. SIZE requires a single Timeline clip, and MODIFY remains disabled. Horizontal MOVE and single-clip SIZE use 10 ms with Snap Off. Tracks use single selection, confirmed Delete and one-row reorder. UAT COPY/PASTE duplicates the complete track below the current selection. Inspector COPY SETTINGS / APPLY SETTINGS transfers selective mixer, effect and output settings while preserving destination automation and recording inputs. [Task sheet](docs/tasks/v0.22.2-first-task-sheet.md) · [Architecture](docs/architecture.md#universal-actions-toolbar)

The owner accepted `f1b872b3880abff19679458132e8574eddb5097c` on Windows. R1–R4 and audio playback passed. Live MIDI playback is deferred until MIDI file import is implemented. Windows x64 `/MD` and `/MT` each passed four CTests, version verification, runtime-import inspection and isolated startup. The GitHub Actions Node.js 20 deprecation warning is nonblocking maintenance. The v0.22.2 acceptance applies to this tested commit. Windows integration verification for the combined v0.22.2 and Effects Foundation E0 tree remains pending. Windows x64 `/MD` is the standard build and distribution runtime. [Acceptance record](docs/testing/v0.22.2-live-test.md) · [Windows CI](https://github.com/mlzion/SimpleDAW/actions/runs/44961160114) · [Build policy](docs/build/windows-build-policy.md)

### Targeted UAT rework

R1 shares the 24-track limit between Insert and Paste and reveals newly pasted rows. R3 keeps independent selections and derives highlights and Inspector context from focus. R2 enforces a 1/16-bar minimum for SIZE shrink in musical beats, with the original start meter and extension allowed for existing short clips. R4 persists fixed Audio/MIDI track types and rejects incompatible placement atomically. Untyped homogeneous tracks are inferred, and mixed legacy tracks are reported with their clips preserved.

All four CTests passed in a local Linux build with pinned JUCE and Tracktion. The cases cover track 24 and its persistence, focus and selection, size boundaries across tempo changes, compatible and incompatible Paste/Move/drag, Undo/Redo, and legacy track typing. Track renaming and compact number/type labels are deferred to v0.23. Preferred labels are `1A Track 1`, `2A Track 2` and `3M Track 3`. Preserve existing user-defined track names when implementing the format. MIDI file import and live MIDI playback verification remain pending. [Rework task sheet](docs/tasks/v0.22.2-uat-rework-task-sheet.md) · [Acceptance checklist](docs/testing/v0.22.2-live-test.md)

## Historical milestone — v0.21 Main GUI Foundation

Phase 1 audio engine and repository documentation have merged into main. The v0.21 Main GUI Foundation merged in PR #3 after user-reported Windows live acceptance (2026-11-20), with documented deferrals. [Phase 1 PR #1](https://github.com/mlzion/SimpleDAW/pull/1) · [Repository documentation PR #2](https://github.com/mlzion/SimpleDAW/pull/2)

The JUCE window adds a two-row transport, a shared track-list and arrangement view, and collapsible resizable Inspector and workspace panels. The view reads Tracktion's Edit and uses engine track, clip, metering and transport APIs. The shared row layout keeps vertical scrolling and MIN/MAX track heights synchronized. JUCE application properties persist panel sizes and visibility.

Both Audio Track and MIDI Track commands create Tracktion audio tracks, which support both kinds of clips. The MIDI label is a workflow distinction. Input arming and plugin setup remain accessible from Options and Insert. Project format and the source-paired Windows /MD distribution are carried forward. [Phase 1 architecture](docs/architecture.md) · [Windows distribution](docs/windows-download.md)

## Historical design snapshot — 2026-11-21

Clip GLUE, GROUP/UNGROUP, one-level Parent/Child Track hierarchy with audio parent buses and Track List drag/drop, and clip MIX/REPLACE overlap precedence/visual indicators are accepted **design only**, not implemented or tested. See [decision supplement](docs/specifications/clip-glue-group-parent-overlap-2026-11-21.md). This does not change open v0.22.2 implementation scope. No Windows CI or application testing was requested or run for this documentation update.

## Historical record — specification import and planning

PR #4 merged the [specification and phase-plan index](docs/specifications/README.md) and three original PDFs. The import verified SHA-256 hashes and visually inspected all 14 pages. The phase plan is Draft 0.1. Its phase identifiers differ from the earlier audio-engine Phase 1. Pending design decisions remain listed in the index. [Planning PR #4](https://github.com/mlzion/SimpleDAW/pull/4) · [Historical project status](https://github.com/mlzion/SimpleDAW/blob/2987bf4/PROJECT_STATUS.md)

## Historical record — PR #3 corrections

Physical inputs retain independent track destinations. The assignment menu and temporary channel badges read Tracktion's enabled state. Timeline moves and ranges preview during drags, recording thumbnails use Tracktion's live cache, and finalized media can draw from its source while a playback proxy is unavailable. Both audio import commands use the snapped edit cursor.

Missing WAV sources remain in the Edit with relink and confirmed delete actions. New, Open and Exit prompt for unsaved edits. The read-only Effects workspace shows the selected track's actual chain. Missing external plugins remain in the project and are reported on open. [Live retest checksheet](docs/testing/v0.21-live-test.md)

The audio monitoring report exposes the active device, buffer, reported delays, monitor routing and plugin latency without changing engine behavior. The driver/interface and physical loopback have yet to be measured. [Monitoring investigation](docs/testing/v0.21-monitoring.md)

The `project()` version in `CMakeLists.txt` supplies the application and Windows properties. A zero patch on a three-part version is omitted from the title and release names. CMake generates the executable path and artifact name for CI. For v0.21, the executable is `SimpleDAW-v0.21.exe` and GitHub supplies `SimpleDAW-v0.21-Windows-x64.zip`. [Windows download guide](docs/windows-download.md)

Removing an input destination now requests Tracktion's graph update explicitly, including when another track still uses the input. Existing audio assignments can be removed during playback. Space and Delete are window shortcuts that act on key-down and respect text focus. Delete uses the existing item action first, or clears the ruler range and loop markers when no item is selected. [Final live acceptance checks](docs/testing/v0.21-live-test.md)

## Historical verification — v0.21

The final correction workflow at `53425ec` passed all three Windows x64 CTests, version properties, PE import inspection, and isolated startup for `/MD` and `/MT`. The correction tests cover hosted input meter checks across route removal, Space transport dispatch, and Delete selection precedence, undo, and text protection. [Final correction CI](https://github.com/mlzion/SimpleDAW/actions/runs/44679304999) · [Current PR checks](https://github.com/mlzion/SimpleDAW/pull/3/checks)

The existing generated-audio CTest covers import, project reopen, reverb persistence and non-silent stereo export. The v0.21 GUI CTest covers component initialization, track creation and selection, transport seek and loop state, timeline zoom, MIDI item insertion, project reopen and panel settings. Windows CI runs these tests and also inspects PE imports and launches the packaged executable from an isolated directory. The correction CTest adds drag previews, snapped placement, dirty-state transitions, independent effects, unavailable plugin retention, missing-audio relinking, waveform reload and multiple recording targets on one hosted input. Consult the workflow result for the exact commit. [Windows workflow](https://github.com/mlzion/SimpleDAW/actions/workflows/windows.yml)

User-reported Windows 11 live acceptance completed on 2026-11-20: 43 functional checks passed, D03 and E01 partial, F03 MIDI hardware test not performed. C06 final punch capture passed, but its live waveform preview is misaligned and deferred to v0.22. The post-recording Save/Delete prompt is also proposed for v0.22. The tested build is probably workflow #49 (not locally verified). Hardware: HD USB Audio Device, Windows Audio Exclusive Mode, 48 kHz / 480 samples; actual round-trip latency was not measured. VST3 amp modelers and built-in reverb passed, exact plugin names unrecorded. See the updated live acceptance checksheet. [Live test checksheet](docs/testing/v0.21-live-test.md)

## Historical limitations — v0.21 accepted baseline

- Inspector content and Mixer, Piano Roll and Drum Editor content are placeholders. Effects shows the chain read-only. The read-only 1 and 2 input badges are temporary until Inspector routing is available. Drum Master processing is planned for v0.26.
- Duplicate remains disabled. Single-clip mouse dragging works within a lane while stopped. Complex looping, stretched media and overlapping takes can have simplified previews. Locating audio updates the selected clip source and matching take references.
- Save As creates a copy in the current folder so relative media paths still resolve. Source media remain in their original locations.
- Count-in is off or one bar. Punch and Loop share the ruler selection. If a range has not been selected or set in the project, Loop uses the arrangement length or at least one bar.
- VST3 scans run in-process and WAV export waits synchronously. The distributed build uses the system Microsoft x64 v14 runtime. The optional ASIO build remains separate. [Feasibility notes](docs/feasibility.md) · [Licensing](docs/licensing.md)

## Historical branch record — Effects Foundation E0

The isolated effects branch adds a windowless CTest path for the pinned Tracktion Reverb and Compressor. Native plugin lists, parameters, bypass and Edit serialization supply the foundation. The Compressor serves as a second insert for chain verification. The proposed Inspector/Effects Editor contract retains eight user audio-effect slots per track and records the remaining decisions for E1. [E0 tests and integration contract](docs/testing/effects-foundation-e0.md)

Local Debian 13 x64 Release build with Clang 19 and Xvfb passed all five CTests: `project_round_trip`, `main_gui`, `gui_corrections`, `universal_actions` and `effects_foundation`. Windows CI has not been dispatched and live device acceptance is pending.

## Historical branch record — Effects Editor E1

The E1 feature branch adds a reusable slide-up editor for native Tracktion Reverb and Compressor. It binds to track and plugin IDs in the active Edit, edits native parameter state during playback, displays bypass, and closes on target deletion or project replacement. Reverb uses independent Wet and Dry levels. Inspector owns chain actions and will call the editor on an effect-row double-click. [Integration contract and acceptance checklist](docs/testing/effects-editor-e1.md)

The isolated E1 branch passed all six CTests on Debian 13 x64 Release with Clang 19 and Xvfb, including E0 and the new `effects_editor` suite. Five additional consecutive E1 runs passed. **PENDING** — Separately authorized integrated Windows x64 /MD build and live acceptance.
