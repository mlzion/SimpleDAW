# WF4 transport, project management and GUI refinement

The owner authorized WF4 on the v0.26.4 integration branch for Linux development and qualification. The branch started at documentation closeout `cff74fd`. The source tree matches the accepted WF2 CB1 application at `55e2c9d`. PR #33 stays draft and unmerged. The WF4 request supersedes the older Master Spec where it specifies edit-cursor independence, a single resource root, the managed folder layout, and explicit Drum Master movement. [WF2 acceptance](../testing/wf2.md#wf2-cb1-acceptance-closeout) · [Draft PR #33](https://github.com/mlzion/SimpleDAW/pull/33)

## Master Design amendment W21

**All new playback begins at the edit cursor, regardless of Loop status or cursor position.**

The owner approved this revision at WF4 acceptance and deferred the correction to the next WF phase. Build `e7ec4ca` retains its existing behavior of starting at the loop start when Loop is enabled and the edit cursor is outside the half-open loop range. [WF4 acceptance record](../testing/wf4.md)

## TC1 transport clarification

New Play starts at the edit cursor. Pause resumes the paused transport position. A start before an enabled loop plays into it and then cycles. A start within it cycles at the end. The owner clarified that a start at or after the end runs forward until Stop or a seek into the loop. Stop retains the independent edit cursor.

Stopped punch Record starts playback from the edit cursor. With the cursor before the markers, existing project material plays before punch-in and the engine captures only the marked interval. The existing post-punch behavior and restrictions on simultaneous loop and punch recording carry forward. Starts inside or beyond the punch interval retain their existing engine policies.

Count-in follows the approved settings and target tempo/meter. The engine prepares transport and capture while the graph remains stopped, then starts at the next device buffer after the final count-in samples. The GUI observes completion and maintains a stationary timeline during the count. Normal audio and MIDI share the same transport start. [TC1 verification](../testing/wf5b-tc1.md)

## Approved requirements and implementation

| Checkpoint | Requirement | Implementation |
| --- | --- | --- |
| WF4A | W21 Loop start | In `e7ec4ca`, new playback uses the edit cursor when Loop is off or the cursor is inside the half-open loop range. With Loop on and the cursor outside the range, playback starts at the loop start. The [revised W21 requirement](#master-design-amendment-w21) is deferred to the next WF phase. Pause resumes the paused playback position. Stop restores the stopped transport display to the unchanged edit cursor. Recording retains its Tracktion start and loop rules. |
| WF4B | W22 Saved-state indicator | A project-state checkpoint backs the title asterisk and Save, Discard, Cancel prompt. It excludes Tracktion's transport state and save metadata. A successful save updates the checkpoint. Undo can restore it and Redo can leave it. |
| WF4A | W23 Metronome | The output graph uses Tracktion's built-in clicks and tempo map. Click enable, playback and recording filters, accent, and volume are application preferences. The live output graph adds clicks downstream of project processing. |
| WF4A | W24 Count-in | A separate preference and transport toggle control one to four bars. The audio graph counts samples and clicks at the target position's meter and tempo while the project transport remains stopped. The GUI displays remaining beats and starts transport from the stored target after completion. Owner functional acceptance passed. The engine-timed handoff improvement carries forward to the next WF phase. |
| WF4B | W25 Managed projects | New and Save As reserve a named folder with Audio, Samples, Backups and Exports. Imported and recorded audio and custom samples use relative references. Save As stages referenced files, keeps bundled samples shared, and opens the independent destination after success. Failed copies can leave a reported incomplete destination folder. Legacy projects retain their locations and layout until Save As. |
| WF4B | W26 Resource root | Settings controls one root. The six fixed directories are created on use. Existing data stays in place and unavailable configured drives are reported. Projects, audio and MIDI import start in Projects. Drum samples start in Drum Samples. Exports start in a managed project's Exports. VST3 uses the system search locations. |
| WF4A | W27 Timeline follow | The timeline automatically reveals the moving transport cursor. The Follow button is removed. |
| WF4C | W28 Inspector toggle | The switch is below the Inspector, aligned to its width, and remains accessible when the Inspector is closed. |
| WF4C | W29 Undo and Redo | The UAT uses the existing JUCE UndoManager, with side-by-side controls and a read-only menu of applied and redoable transactions. The top applied entry identifies the current position. |
| WF4C | W30 Universal zoom | Two workspace-aware controls. The timeline centers clip bounds and affected rows. Piano Roll scales both axes. The Drum Pattern Editor zooms within its 32-step limit and centers the selected lanes without resizing them. |
| WF4A | W31 Transport pulse | Existing button hues are dimmed when inactive and use the synchronized track and clip pulse when active. Stop retains its neutral style. |
| WF4D | W32 Drag reorder | Headers support single and group sibling reorder, with insertion preview and one Undo transaction. The Drum Master displays with its child lanes as a unit. Legacy projects keep the pinned display until a root reorder is committed. Lane membership and order are independent of the Master position. |

Older independent folder values are retained in the preference file. The interface derives paths solely from the chosen root. Save As opens a new session with its own history. Individual project files continue to use the Tracktion extension and format. MIDI and drum patterns stay embedded.

## Pre-implementation audit

- Tracktion owns playback, loop wrapping, sample processing, device I/O, and recording. Its previous loop start test used a 100 ms end guard. The recording path has its own rules for loop, punch, arm and preroll.
- Tracktion's ClickNode adds cues at the live monitoring output. Its recording preroll advanced the timeline and used a constrained mix of beat and bar settings. WF4 uses the same graph and click samples while the transport remains stopped during the countdown.
- EditFileOperations manages ordinary saves. The legacy application used a same-folder Save As guard, external WAV references, a project-local recording destination and a bundled or user drum sample reference. Recent Projects already verified files before changing the active project. The managed layout retains the engine save path and stage-loads independent copies.
- Edit state and the JUCE UndoManager are authoritative for project edits. UI selection, viewport geometry, and editor focus live in the application. The Inspector, arrangement, and editors share UAT routing and the existing GUI timer and pulse phase.
- The previous track list pinned the Drum Master to row one while the engine stored lanes as tracks linked by Master ID. Reorder uses the existing children and IDs, with the display grouping preserved on every load.

## UAT Move removal gate

The four directions remain available. Direct gestures and command steps share placement or note mutation code where applicable. The Context UI remains outside this work.

| Workspace | Existing Up / Down | Existing Left / Right | Direct equivalent and gate result |
| --- | --- | --- | --- |
| Track List | Move one regular track or drum lane one eligible sibling position | Unavailable | Header drag reorders sibling tracks or lanes. Group drag is available within a single sibling set. Keep the one-step commands while owner review is pending. |
| Timeline | Move compatible selected clips one eligible row | Move selected clips by a snap division, a local bar, or 10 ms with Snap OFF | Single and group clip drag use shared placement, boundary and clone rules. Snap OFF drag distance depends on viewport scale. A fixed fine-positioning step has no equivalent at all scales. |
| Piano Roll | Transpose selected notes one semitone | Move selected notes by snap step, or 1/96 beat with Snap OFF | Single and group note drag supports time/pitch movement, shared linked-note mutation and bounds. At some zoom levels the pointer cannot reproduce the exact Snap OFF increment. |
| Drum Pattern Editor | Move selected hits to adjacent kit lanes | Move selected hits by one sixteenth-note cell | Existing hit drag moves one or more selected cells with the same destination rules and linked mutation. Group, subdivision and Undo/Redo equivalence need the full removal-gate review. |
| Inspector and other workspaces | No independent Move directions | No independent Move directions | The UAT uses the active workspace. |

The fixed-step gaps keep the group in the UAT. Removal is pending owner review.

## Carry forward

WF3 retains the Four Oscillator editor, SoundFont player, rendering and chooser integration, the requested effects work and outstanding approvals. Drum Patterns is reserved for the future Drum Pattern Library, including approved default-kit preview. VST3 native editor and state persistence, Reaper interchange, external clip storage, arbitrary history-position selection, unused-media cleanup and Mixer remain excluded. Windows integration, hardware qualification, platform limitations and historical specification recovery stay open. [Development plan](README.md) · [Verification and owner checklist](../testing/wf4.md)
