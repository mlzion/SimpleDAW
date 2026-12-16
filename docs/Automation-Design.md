# SimpleDAW v0.32.0 — Mixer Automation Foundation
Status: owner-approved functional design; technical gate pending. Supersedes clip-based design in Git history. No coding or build authorization.

## Workflow
Establish static mix. Select valid time window first; Auto Select is unavailable without one. Click eligible Mixer or Bus Inspector sliders to toggle membership in a temporary parameter filter instead of adjusting values. Selected handles pulse in automation dot color until Auto Edit. Selection creates no data. Auto Edit replaces mixer strips with selected parameter list and one node editor; retain transport, compressed overview, timeline, markers and time window. Window fills editor. Switch envelopes without interrupting playback. Return restores Auto Select, selection and window; turn Auto Select off to clear filter and restore normal mixing. Deselecting never deletes data. No permanent arrangement lanes or automation clips.

## Envelopes
One independent continuous envelope per stable destination parameter across project. Initial scope volume, pan and FX1/FX2 sends wherever supported, including drum lanes, Drum Master and buses as applicable; no individual drum sends. EQ, switches and effect parameters deferred. Static mixer ganging unchanged; no envelope grouping/linking.
Normalize static slider position to 0–100%; offset is -100 to +100 percentage points. Effective position = clamp(static + offset, 0, 100), then convert using existing slider scale. Clamping does not alter stored values. Zero offset means static. Linear interpolation; hold first/last values outside node span; empty envelope means static. Musical time; tempo changes retain musical positions. Existing snap for creation, movement and paste; OFF uses 1/64 note in editor only. Vertical resolution 0.1 percentage points; playback interpolation continuous independent of editing grid.
Time window is only a viewport; no automatic boundary nodes or resets. User inserts zero nodes as needed. Editing may change interpolation outside window between adjacent nodes.

## Editing and feedback
Reuse Piano Roll mouse conventions (verify exact existing gestures), drag-box, multi-node selection, group movement within one envelope, copy/paste/delete, Undo/Redo. Paste preserves relative node timing and offsets, supports cross-parameter paste, replaces existing nodes within pasted span in one Undo transaction. Clear Envelope removes all nodes for displayed parameter across project, confirmation and Undo/Redo. Empty envelope displays zero offset.
Static handle stays editable in normal mixer; colored dot indicates effective automated position in Mixer/Inspector. Global Auto ON/OFF in Mixer command bar, default ON; OFF bypasses offsets and hides dots without changing data; editing remains possible.
Playback and recording apply existing automation; loop and seek follow transport position, pause holds effective values, stop returns static. Edit while listening; WAV export includes automation when ON.

## Persistence
Save envelopes, stable destination IDs and global bypass in existing project data, preferably destination-owned/native storage; no separate file. Temporary selection and Auto Select not saved. Rename/reorder preserve identity; delete removes associated envelopes with Undo restoring both; duplicate creates independent copies for new destination. No storage needed for empty envelopes. Runtime consolidated table permitted; exact representation subject to audit.

## Technical gate
Reuse [DM1-B3 destination infrastructure](audits/v0.31.0-DM1-B3-mixer-destinations.md). Audit pinned Tracktion and local patches for relative normalized scaling, native curve evaluation, musical timing, storage, real-time safety, drum/bus/send DSP paths, playback/record/seek/loop/pause/stop/export and lifecycle. Static setters are not audio-thread APIs. No implementation until technical findings reviewed. Owner tests visible/audible workflows; targeted internal timing/DSP/persistence tests only.
Deferred: live/MIDI automation recording, Read/Write/Touch/Latch, EQ/effect/switch automation, linked/group envelopes, multiple editors, permanent lanes, clip ADSR/LFO (separate future sound shaping).
Carry forward hosted Mixer B3 startup failure, live MIDI remote verification awaiting VMI, individual drum sends; review Z register before merge.
