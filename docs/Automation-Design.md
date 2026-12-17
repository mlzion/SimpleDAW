# SimpleDAW v0.32.0 — Mixer Automation Foundation
Status: owner-approved native absolute automation design; technical verification pending. Supersedes relative and clip-based designs in Git history. No coding or build authorization.

## Workflow
Establish static mix. Select valid time window first; Auto Select is unavailable without one. Click eligible Mixer or Bus Inspector sliders to toggle membership in a temporary parameter filter instead of adjusting values. Selected handles pulse in automation dot color until Auto Edit. Selection creates no data. Auto Edit replaces mixer strips with selected parameter list and one node editor; retain transport, compressed overview, timeline, markers and time window. Window fills editor. Switch envelopes without interrupting playback. Return restores Auto Select, selection and window; turn Auto Select off to clear filter and restore normal mixing. Deselecting never deletes data. No permanent arrangement lanes or automation clips.

## Envelopes
One independent continuous native absolute envelope per stable destination parameter across project. Initial scope volume, pan and FX1/FX2 sends wherever supported, including drum lanes, Drum Master and buses as applicable; no individual drum sends. EQ, switches and effect parameters deferred. Static mixer ganging unchanged; no linked/group envelope editor.
Use native Tracktion curve storage, interpolation and playback wherever practical. Nodes represent actual parameter values, not relative offsets. Linear native interpolation; hold first/last values outside node span; empty envelope means static. Store time in seconds; musical display and snap use tempo map; tempo changes do not move existing nodes. Existing snap for creation, movement and paste; OFF uses 1/64 note in editor only. Time window is only a viewport; no automatic boundary nodes or resets. Editing may affect interpolation outside window.
Universal editor uses shared slider scaling for vertical positioning and real units for labels/readouts. Volume -60 to +6 dB, midpoint -12 dB, 0.1 dB control resolution; FX send -100 to +6 dB, midpoint -18 dB; pan linear -100 to +100. Preserve native interpolation rather than add custom DSP; verify graphical correspondence and editing resolution.

## Editing and feedback
Reuse Piano Roll mouse conventions (verify exact existing gestures), drag-box, multi-node selection, group movement within one envelope, copy/paste/delete, Undo/Redo. Paste preserves relative timing; cross-parameter paste via normalized slider positions is the proposed conversion, subject to native mapping verification. Replace existing nodes within pasted span in one Undo transaction. Clear Envelope removes all nodes for displayed parameter across project, confirmation and Undo/Redo.
Static handle remains editable. Moving slider shifts the entire existing envelope, not merely visible window, clamping nodes independently. No extra runtime relative offset. Preserve gesture-start node values so reversing before release restores shape; commit one Undo transaction. Exact native-unit delta conversion and static ganging interaction require verification. With no envelope slider behaves normally. Static handle and static MIDI feedback remain independent of effective playback; effective MIDI feedback deferred.
MA1-B5 supersedes transport-dependent visibility. With Auto ON, every supported Mixer and Inspector slider continuously shows a dot. An empty curve follows the static handle. Otherwise sample the native curve at the edit cursor when stopped or at the transport head during play, recording and pause, including endpoint holds. Refresh on cursor, envelope and slider changes. Stopped audio stays static. Mixer Inspector handles use the solid white strip style and retain Auto Select pulsing.
Global Auto ON/OFF in Mixer command bar, default ON; OFF uses static value, hides dots, preserves curves and allows editing.
Playback and recording apply existing automation; loop and seek follow transport position, pause holds effective values, stop returns static. Edit while listening; WAV export includes automation when ON.

## Persistence
Save native envelopes, independent static values, stable destination IDs and global bypass in existing project data; no separate file. Temporary selection and Auto Select not saved. Rename/reorder preserve identity; delete removes associated envelopes with Undo restoring both; duplicate creates independent copies for new destination. No storage needed for empty envelopes.

## Technical gate
Reuse [DM1-B3 destination infrastructure](audits/v0.31.0-DM1-B3-mixer-destinations.md). [MA1-A01 historical findings and follow-up](audits/v0.32.0-MA1-A01.md) supersede the earlier relative preflight recommendation. Native AutomationCurve::addToValues supports range-based clamped shifts; verify units and gesture integration. Verify independent static persistence/history, native bypass, single-node behavior, live edits, transport/export, send smoothing, real-time safety and lifecycle. Prefer native mechanisms; no custom engine modifications unless demonstrated necessary. Static setters are not audio-thread APIs. Owner tests visible/audible workflows; targeted internal timing/DSP/persistence tests only.
Deferred: live/MIDI automation recording, Read/Write/Touch/Latch, EQ/effect/switch automation, linked/group envelopes, multiple editors, permanent lanes, clip ADSR/LFO (separate future sound shaping).
Carry forward hosted Mixer B3 startup failure, live MIDI remote verification awaiting VMI, individual drum sends; review Z register before merge.


## MA1-B5 review

[Integration review](audits/v0.32.0-MA1-B5.md) · [Owner evaluation](acceptance/v0.32.0-MA1.md) · [Z register](Z-register.md)

The owner deferred Universal Actions Toolbar integration, extra automation buttons and copy/paste corrections for practical evaluation. Copy/paste remains unverified by the owner.
