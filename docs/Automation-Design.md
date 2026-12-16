# SimpleDAW — Mixer Automation Foundation

[DM1-B3 Mixer destination audit and reuse notes for v0.32.0](audits/v0.31.0-DM1-B3-mixer-destinations.md)

Status: owner-approved preliminary functional direction, 2026-12-14. Planned placeholder v0.57.0; promote only when selected under the authoritative roadmap. This supersedes the 2026-12-08 live-recording-first design (retained in Git history). No implementation or build authorization.

## Objective
Simple graphical dynamic mixing: establish a static mix, select a time window and parameters, edit nodes while listening to loop playback. Simplicity first; extend only when practical use demonstrates a need and simplicity is retained.

## Workspace and workflow
- Reuse the existing Mixer workspace, transport, compressed arrangement overview (thin clip representations, not track selectors), timeline header, time window tool, markers, track selection, ganging and Undo/Redo/History.
- Normal Mixer mode adjusts static values as today.
- Automation selection mode lets the user click and highlight applicable Mixer parameters instead of changing their values. Select different parameters on different tracks; select applicable Master/FX bus controls through the Bus Inspector. Reuse existing selection conventions where practical.
- Open Automation Editor: replace mixer strips with a selected-parameter list alongside a time-based node editor. Retain the compressed overview and shared transport. No separate permanent screen or additional normal arrangement lanes.
- The selected time window fills the node editor. Switch between selected envelopes while listening; initially edit one envelope at a time. Return to Mixer without unnecessarily resetting playback or selection context.
- Existing automation clip editing should restore its saved destinations, envelopes and time range without reselecting parameters. Exact selection mechanism remains open.

## Relative adjustments and ganging
Automation changes effective parameter values without overwriting the static mix. Zero adjustment means no deviation; subsequent static mix changes preserve relative automation. Use parameter-appropriate relative scaling (not literal multiplication of every parameter, e.g. centered pan). Define limits and conversions during design/implementation.
One ganged parameter adjustment applies to the group through one envelope, preserving each member's static setting. Other parameters are independently adjusted. Group destinations must be preserved with saved automation rather than depend on current selection. Initial candidates: volume, pan, three-band EQ gains, FX1/FX2 sends, applicable bus and effect parameters; confirm actual initial inventory before coding.

## Automation clips
Reusable time-based containers independent of musical audio/MIDI/drum clips. Retain destination identities, time boundaries and envelopes. Intended basic operations: create, edit, move, duplicate (independent copy), clone (linked copy), loop and delete. Exact storage, grouping of envelopes into clips, visualization and selection remain open; choose the simplest practical approach. Do not introduce elaborate linking, nested groups or advanced overlap management. Use stable destination identities through rename/reorder; resolve deletion safely.

## Separate clip effects
Clip ADSR and LFO are sound-shaping effects, not part of the Mixer automation workspace. They should follow musical clip duplication, cloning and looping. Inspector or Effects Editor placement is deferred. No clip-effect implementation is included in Automation Foundation.

## Deferred scope
Live/MIDI automation recording, Read/Write/Touch/Latch modes, multiple simultaneous node editors, nested groups, elaborate linking, advanced overlap handling, permanent arrangement automation lanes and custom clip modulation editors. Do not design for every contingency.

## Technical gate and acceptance
Before coding, audit pinned Tracktion Engine capabilities and reuse native processing, curves, interpolation and persistence where compatible with the relative clip model. Resolve parameter scaling, storage, existing-clip editing, boundary continuity, minimal overlap behavior, stable destination lifecycle, playback/seek/loop/export consistency and current-version save/reopen. Avoid redundant engine work. Retain audit under docs/audits and link it here per AGENTS.md. Owner evaluates visible workflow and audible behavior; targeted internal tests cover timing, DSP and persistence. Acceptance: establish static mix, select destinations/parameters and range, edit while listening, reopen and reuse adjustments reliably. No version promotion, source changes or build dispatch authorized by this document.
