# SimpleDAW — Effects and Instruments Supplemental Specification
Version: Draft 0.1 • 2026-11-21
Status: DESIGN DECISIONS ACCEPTED; IMPLEMENTATION NOT AUTHORIZED BY THIS DOCUMENT
Parent: SimpleDAW Master Scope and existing UAT/Inspector design specifications.

## 1. Purpose and precedence
This supplement records decisions from the Effects Reviews and defines the isolated E1 Reverb/Effects Editor foundation. Existing Master Scope, UAT hierarchy, track routing, and Inspector Copy Settings/Apply Settings remain authoritative. If conflicts emerge, flag them for review; do not silently supersede them. ACCEPTED means design approved, not implemented or tested. PENDING and DEFERRED items must not be treated as requirements for E1.

## 2. Effects inventory — ACCEPTED
Essential (8): Equalizer (EQ), Compressor, Limiter, Noise Gate, Reverb, Delay/Echo, Chorus, Distortion/Overdrive.
Optional/later (6): Flanger, Phaser, Pitch Shifter, Tremolo, Stereo Widener, Graphic EQ.
Excluded (1): De-esser.
Additional guitar/bass amp models are ACCEPTED as a category, with exact model lineup PENDING. Other effects may be added in later reviews.

## 3. Track effects architecture — ACCEPTED
- Maximum eight audio-processing effects per track. MIDI instrument and two track LFO modulators are separate and do not consume effect slots.
- Signal processes in displayed order, top to bottom.
- Effects assigned, selected, ordered, individually bypassed, and removed from Track Inspector.
- Reordering by drag/drop and large Up/Down controls.
- Track-wide FX bypass in addition to individual effect bypass.
- Factory and user presets supported as a system goal.
- Copy/Paste **one selected effect at a time**, including its type, model if relevant, all settings/parameter values, preset modifications, and bypass state. Paste makes an independent copy and respects eight-slot limit.
- No separate whole-chain Copy/Paste action: existing Inspector track duplication and Copy Settings/Apply Settings handle whole-track/effects settings; preserve their existing behavior and constraints.
- Audio effects available on audio and MIDI/instrument tracks, after instrument sound generation as applicable.
- Effects Editor is **not** a floating plugin window: it occupies the existing shared bottom slide-up editing panel (alongside Piano Roll, Pattern Editor, etc.). Selecting an effect in Inspector opens that panel and displays its parameters. Editing windows retain established UAT priority.
- Large, clearly labeled controls and numeric values; no dependence on tiny handles or modifier keys.

## 4. Built-in amplifier modeling — ACCEPTED / PENDING
ACCEPTED: built-in Guitar Amp and Bass Amp effect categories; each exposes selectable amp models in the shared bottom editor. At most **one amplifier effect (guitar or bass) per track**. Cabinet simulation integrated into amp workflow with selectable cabinets and bypass; exact controls/IR handling PENDING.
PENDING: precise model lineup and tonal targets; illustrative candidates discussed were British Plexi, American Clean, Modern High Gain, Vintage Bass, Modern Bass, not a finalized list.
ACCEPTED DIRECTION: evaluate porting the existing separate Plexi REAPER JSFX DSP to native C++ rather than assuming JSFX can run natively in Tracktion. Audit source, licensing, DSP equivalence, cabinet processing, performance, and compatibility before committing implementation.
Routing: existing parent/child track routing may be used; note parent amp after child amp is **series** processing, not independent parallel amps. Parallel amps require distinct paths/tracks. No special amp router is specified.

## 5. Built-in MIDI instruments — ACCEPTED / PENDING
ACCEPTED lineup: standard acoustic Piano, electric Organ, simple Analog/subtractive Synth, simple Digital/FM-style Synth. Instrument selection belongs to track Inspector; parameters use shared bottom editor; MIDI input, clip playback and Piano Roll audition feed the instrument on the containing track’s output channel. Instrument audio feeds normal track effects. See the [MIDI track routing amendment](midi-track-routing.md).
ACCEPTED approach: sample-based piano; synthesized organ and synthesizers. Sample licensing, distribution, exact sound library, voices, presets, polyphony, and detailed controls PENDING. Do not assume Tracktion ships a redistributable piano library.

## 6. Track LFO modulation — ACCEPTED
- Two independent LFOs per audio or MIDI/instrument track; these are modulation sources, not audio-effect slots.
- One destination parameter per LFO, selected from compatible track, instrument, or effect parameters.
- Waveforms: sine, triangle, square, sawtooth.
- Rate in Hz or song-tempo-synchronized note divisions.
- Explicit minimum and maximum parameter limits, in destination's natural units (dB, Hz, pan, %, etc.); enable/bypass each LFO.
- Examples: track pan, volume, effect cutoff, reverb wet/dry, amp gain.
- Existing automation must be preserved rather than overwritten by LFO operation.
PENDING: exact automation/LFO combination rule, phase/reset, rate ranges, smoothing, supported destinations, parameter safety/clamping and GUI location details. No automation destructive writes.

## 7. Phase E1 — FIRST IMPLEMENTATION — ACCEPTED
Goal: use **only Reverb** to prove Inspector-to-Effects-Editor-to-audio-engine wiring; no implementation of EQ or other effects yet.
- Track Inspector: add/select/bypass/remove Reverb; show it in chain. Reuse existing Inspector architecture, not a competing interaction system.
- Selecting Reverb automatically opens shared bottom Effects Editor.
- Bottom editor: large sliders with numerical readouts for **Room Size, Decay, Damping, Wet/Dry**.
- Presets: **Small Room, Large Room, Hall, Plate**.
- Reverb audio processing should use actual built-in Tracktion Engine capabilities where available. Codex must inspect pinned engine source/API and document exact available parameters. Map approved controls faithfully; do not fake unsupported DSP parameters. If Plate cannot be meaningfully distinguished with available DSP, report limitation and request decision rather than mislabel.
- Parameters apply during playback; effect bypass restores dry signal; save/reload effect and parameters.
- Architect reusable parameter definitions and editor binding so future effects can be added without rebuilding the editor.
- E1 need not deliver full eight-effect management, additional DSP, amp models, instruments, or LFOs; prepare extensible structure only.

## 8. E1 Windows acceptance criteria — PROPOSED, PENDING USER TEST
E1-01: Add Reverb to a selected audio track through Inspector; correct effect entry appears.
E1-02: Select Reverb; shared bottom panel slides open to Effects Editor without disturbing other editor content/state.
E1-03: Room Size, Decay, Damping, Wet/Dry sliders show numerical values and audibly affect playback.
E1-04: Each factory preset recalls consistent parameter settings; Plate behavior is verified or explicitly flagged.
E1-05: Individual bypass produces unprocessed audio and can be reversed without loss of settings.
E1-06: Remove effect safely; no lingering processing or crash.
E1-07: Save, close, reopen project; effect order/selection as applicable, bypass, parameters, preset state restore.
E1-08: Check audio and MIDI/instrument track compatibility where instrument output is available.
E1-09: Regression test Inspector, UAT, playback/recording, project load, and current Windows x64 packaging.
E1-10: Verify no effect is unintentionally added to other tracks; CPU/stability sanity test.
E1-11: No merges without explicit user approval; separate branch/PR from active v0.22.2 UAT work.

## 9. Implementation workflow — ACCEPTED DIRECTION
Develop E1 in an isolated branch and PR while Windows UAT proceeds separately. Do not alter the active UAT branch. Keep overlap with UAT/Inspector changes minimal; rebase or reconcile against latest main before integration. Windows build and live UAT precede merge approval. Documentation-only PR for this specification should not implement effects.

## 10. Open questions / deferred reviews
PENDING: actual Tracktion effect API inventory; reverb parameter mapping and Plate viability; exact preset parameter values; GUI layout details; LFO+automation arithmetic and bounds; amp and instrument exact DSP/assets/licenses; how user presets are stored; full effect-chain multi-instance behavior.
DEFERRED: Review 6 EQ and detailed controls for compressor, limiter, and other effects until E1 foundation is tested.

## WF5B and WF5C Master Design amendment

The owner accepts the WF5A research and approves the revised development roadmap. WF5B prioritizes Tracktion native DSP, pinned JUCE and existing bundled dependencies. Clean Boost, Soft Overdrive, Mid-Boost Overdrive, Hard Distortion and Fuzz are part of the effects development inventory. ySFX research is retained for future reference. Production ySFX integration, a custom DSP architecture and independent plugin development are deferred. [WF5A research](../research/wf5a-runtime-qualification.md)

The accepted Effects Editor refinement uses reusable JUCE controls in the existing slide-up workspace and Inspector flow. Use wide bars approximately 24–32 logical pixels tall, outlined hollow rectangular handles initially, colored value fill, centered titles above, direct numerical entry and centered unit-bearing readouts below, double-click reset, consistent typography and spacing, state styling, and common preset and bypass controls. Support logarithmic and bipolar scaling. Apply the design to the existing Compressor and Reverb first and obtain live owner acceptance before expanding the library. Design for reuse by future amp, instrument and mixer surfaces. Use efficient event-driven rendering. Final dimensions, spacing and colors remain subject to live acceptance. [WF5B implementation plan for review](../tasks/wf5b-native-effects-plan.md)

WF5C planning limits the curated amplifier library to four to six models. The five approved sound targets for planning are **American Clean**, **British Plexi**, **British Class A**, **Modern High Gain**, and **Vintage Bass**. Plan one common cabinet IR system independently selectable from the amp model, with cabinet bypass. Model implementation, licensing, IR assets and performance qualification remain WF5C decisions. External VST3 support is the next major priority after amplifier development. This sequence preserves existing VST3 behavior.

Linux leads development and acceptance, with Windows compatibility retained. W21, W24, deferred WF3 and existing carry-forward requirements remain in scope for their assigned work. WF5B production coding starts after review and approval of its implementation plan.

### WF5B Batch 1 production decision

The owner approves vertical sliders, editable readouts, validation, default reset, bypass editing and Undo/Redo in the existing slide-up Effects Editor. Batch 1 covers Compressor and Reverb. Factory and app-wide user presets use a common interface. Factory presets are protected, modified settings are indicated, project values persist independently of preset availability, and applying a preset uses one Undo transaction.

The global meter standard uses vertical input/output meters in the Effects Editor, horizontal meters in the Inspector and existing track meter layouts. Share dBFS scaling and response. Use green, amber and red segments, latched overload with click reset, a 0 dBFS reference, and readable scales and peaks where space permits. Take effect measurements at each side of the selected insert, with dry passthrough reflected in bypass. Display actual compressor attenuation before makeup gain. Future Limiter and Noise Gate use gain-reduction and activity feedback respectively. Publish peaks from audio without calling GUI, blocking or allocating. Poll the visible editor at about 25 Hz.

The owner approves the proposed effect ranges, defaults and initial sample-domain Limiter. Investigate optional Gate Hold and Free/Sync Delay during their respective later batches. Package Batch 1 for Linux live acceptance before expanding the effects library. Windows CI and merges require separate authorization.

### WF5B Batch 1 CB1 refinement

The original Batch 1 application passed 16/16 live owner checks on `002f3db`. CB1 keeps its functional acceptance and adds a slow yellow bypass flash, gray bypassed Inspector rows, and one Effects Editor header row with left title, centered preset controls, and right bypass and Close controls. The Inspector uses standardized horizontal Track and Item sliders and a thicker horizontal track meter. Timeline meter dimensions stay the same. Effects Editor sliders and per-insert meters are vertical. Future amplifier editors use vertical sliders and meters; instrument editors reuse the controls and select metering appropriate to the instrument. Future Mixer meters are vertical. [GUI standards](../architecture.md#wf5b-shared-parameter-and-meter-standards) · [CB1 retest](../testing/wf5b-batch1-cb1.md)


### WF5B Batch 2 native inserts

The 11/11 Linux TC1 owner result makes application commit `8acd05e68b3c368893f90d63fecba94d6305ed9d` the accepted baseline. Batch 2 expands the insert menu with Tracktion Parametric EQ and JUCE Limiter and Noise Gate. All three share the accepted editor, app-wide presets and insert metering. The independent Inspector track EQ retains its existing layout and DSP path. Effects copy and paste use separate insert identities and the eight-insert limit.

Parametric EQ exposes two shelves and two bells with logarithmic frequency, bipolar gain and Q. The Limiter is sample-domain with automatic makeup and actual compression-stage reduction. Noise Gate exposes attenuation feedback. The initial Gate has threshold, ratio, attack and release. [Batch 2 parameter and acceptance plan](../tasks/wf5b-native-effects-plan.md#batch-2-implementation)


### WF5B Combined Batch 3/4

Batch 2 passed 14/14 owner checks on Linux. The owner approved one combined Batch 3/4 production and acceptance cycle for native Delay, Chorus, Clean Boost, three named overdrive/distortion modes and Fuzz. The seven inserts use the established shared control, preset, metering and project state paths. Individual effect copy and paste remain available. The free-time Delay ships first. The owner will review the combined Linux package before further library work. [Scope and implementation](../tasks/wf5b-native-effects-plan.md#combined-batch-34) · [Combined checks](../testing/wf5b-combined-3-4.md)


### WF5B final acceptance and WF5C research

WF5B closed on `0b459513e44e72f372efd93b1191e6000560cf3b` with 12/12 PASS and all twelve native effects accepted. Delay decay follows Feedback and the Chorus Centre Delay control passed. The owner reported no outstanding defects. Individual effect copy and paste remain available pending further evaluation. The five approved WF5C amplifier targets and one independently selectable and bypassable cabinet per amp remain the design scope. WF5C research proposes American Clean as the first reference insert, shared JUCE convolution and a rights-cleared factory audition set. Production remains subject to separate authorization. [Acceptance](../testing/wf5b-combined-3-4.md#final-owner-result--1212-pass) · [Research](../research/wf5c-amplifier-research.md)


### WF5C American Clean pilot

The owner approved American Clean and shared cabinet infrastructure for production qualification. One amplifier with its cabinet is one insert. The accepted Effects Editor provides the seven amp controls and a dedicated cabinet control row. Modelled 1×12 is the default. User WAVs remain project-managed for offline operation, with cabinet-only bypass and explicit relink. The other four amplifier models await a separate gate. [Pilot specification and acceptance](../testing/wf5c-pilot.md)


### WF5C2 comparison

The owner accepted American Clean and authorized a British Plexi A/B and qualified pedal alternatives. The shared cabinet remains one insert with the amp and retains independent selection and bypass. Native A remains available. CC0 captured cabinets are identified separately from modelled cabinets. The 24-track limit remains, and 24 concurrent amplifiers are a stress case. [DSP, provenance and acceptance](../testing/wf5c2-comparison.md)


### WF5C3 production amplifier completion

The owner accepted native American Clean and British Plexi, approved native JUCE for the remaining amps, and deferred circuit-informed stomp box modeling. The five amp types share the accepted Effects Editor, cabinet processing, project media and preset behavior and each occupies one insert slot. Preserve the 24 user-track limit excluding Drum Master and eight user audio inserts per track. New Plexi instances select the captured Marshall 1960AX. Saved cabinet selections and the historical implicit modeled Plexi choice remain stable. Existing WF5C2 B markers are preserved with labeled latency-aligned dry playback and explicit undoable conversion. B presets stay available to the archived comparison build while the production editor labels them unavailable. [WF5C3 controls, behavior and checks](../testing/wf5c3-amplifiers.md) · [Development plan](README.md#deferred-circuit-informed-stomp-box-modeling)


### WF5C3 owner baseline and WF5C4 research boundary

The owner accepted AC01–AC10 on `8f4e78546ba4e22ce4b2eba45ad18e05fe22a881`. All five native amplifiers remain the production library. Standalone gain pedal voicing remains deferred. WF5C4 authorizes only research and an isolated headless NAM benchmark. Any future NAM insert or factory capture requires separate authorization and a model-specific redistribution audit. [Owner record](../testing/wf5c3-amplifiers.md#final-owner-acceptance--1010-pass) · [Feasibility report](../research/wf5c4-nam-a2.md)


### WF5C5 native modulation

The owner accepted WF5C4 research, deferred NAM Player and parametric neural modeling indefinitely, and prefers continuously adjustable effects. WF5C5 adds six native modulation effects and optional Free/Sync for Delay, Chorus and LFO modulation. Keep legacy Free values, stable state identifiers, existing editor and meter conventions, the native amp/cabinet system and accepted track and insert limits. The later WF5C6A/B sequence separates circuit-based research and owner-approved production implementation. [Specifications and verification](../testing/wf5c5-modulation.md) · [Development plan](README.md#deferred-circuit-informed-stomp-box-modeling)

## WF5C6B1 closeout and WF3 priority

Retain RAT-Style Distortion on the owner-accepted build. Defer all other classic stomp-box development. WF3 moves ahead of WF5D, and VST3 development remains deferred. [Acceptance](../testing/wf5c6b1-rat-pilot.md#final-owner-acceptance--r01r10-pass) · [WF3 Master Design](wf3-soundfont-player.md)

## v0.33.0 B2 plugin browser closure

The owner accepted the B2 browser, scan cancellation and plugin organization persistence. External instrument state preservation (FA-01 and FA-02) moves to B3-A02. Guaranteed scanner process isolation is deferred as future hardening. [B2 acceptance](../acceptance/v0.33.0-B2.md) · [Final B2 scope audit](../audits/v0.33.0-b2-final-scope.md)

## v0.33.0 B3-A01 original VST3 editors

Double-click a VST3 effect in its chain or use Instrument Edit for the VST3 instrument on a MIDI track. Open one non-modal window per plugin instance. The title is **Track/Bus Name — Plugin Name**. Use the vendor's preferred size and supported resize constraints. The X closes the editor while audio processing continues. Windows follow their plugin instances across selection, reorder and workspace changes, and close when their instances leave the project. Use the status line when the original editor is unavailable. The existing native editor paths continue to apply.

[Source review](../audits/v0.33.0-b3-a01-plugin-editors.md) · [Owner acceptance checklist](../acceptance/v0.33.0-B3-A01.md)

## v0.33.0 B3-A02 VST3 state preservation

Preserve the complete processor state supplied by JUCE and Tracktion across project save/reopen, effect Copy/Paste and chain history, and instrument replacement or removal. Preserve instance identity during reorder. The existing clipboard destination rules, MIDI data, routing, downstream effects and compatible automation associations continue to apply. [State audit](../audits/v0.33.0-b3-a02-vst3-state.md) · [Owner acceptance checklist](../acceptance/v0.33.0-B3-A02.md)
