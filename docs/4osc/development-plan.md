# 4OSC development and verification plan

The owner and design reviewer approved A02 and authorized B1. The [A03 closure](../specifications/v0.26.5-4osc-a03.md) defines the authorized B1 scope. The [A01 record](../specifications/v0.26.5-4osc-a01.md), [investigation](a02-technical-investigation.md) and [feasibility matrix](a02-feasibility-matrix.md) provide the phase context. B2, B3 and B4 each require separate authorization.

## Batches

| Batch | Dependencies and deliverables | Relative complexity and exit |
| --- | --- | --- |
| B1 — Synth architecture, state and MIDI behavior | Accepted CB3 application tree and approved A02 decisions. Keep `4osc`, add versioned new-state behavior, fixed voices/routing and controller behavior, prove dry output, qualify legacy preserves and expose reusable parameter/monitoring interfaces. | High. DSP and old-project behavior have the largest regression exposure. Exit on headless wave, filter, phase, voice/MIDI, state and export tests plus callback profiling of zero, one and two LFOs. |
| B1Q — Engine qualification | Approved B1 architecture. Repeat accepted and branch callback measurements, expand DSP and legacy/mechanical verification, rerun SoundFont regressions, and deliver dry auditions. | Exit at design review with measured limitations, proposed thresholds and a B2 readiness recommendation. |
| B2 — Schematic editor and performance interaction | B1 parameter and routing contract. Bind editor via Inspector and track lifecycle, include audition keyboard, existing slider/meter styles, overflow behavior and accurate routing/response display. Include R18 across applicable editors. | High. Host/focus and lifecycle are the main risks. Exit on interaction verification at target and narrow sizes, routing parity, title renaming and active transport. Optional live indicators require separate performance evidence. |
| B3 — Factory patches and preset management | B1 state schema and B2 audition workflow. Prepare the 40-patch catalog, typed user snapshots, favorites, factory protection and R19 across applicable preset-capable editors. | Medium code complexity with substantial musical review. Exit on catalog inventory/validation, level and distinctness audition, file/preference failure tests and project independence. |
| B4 — Integration, regression and owner acceptance | B1–B3 complete. Run the agreed platform, device and test scope, document any deferred observations and publish the exact source-paired candidate under release rules after separate authorization. | Medium integration complexity. Exit after formal owner acceptance of the identified package and checksums, followed by separate closure/merge authorization. |

Move MIDI engine behavior into B1 so live, recorded and offline response share one contract. Keep on-screen controls and audition interaction in B2. The original sequence otherwise stands. Keep WF3C controller overdubbing and VST3 outside the phase.

[B1 qualification](b1-qualification.md) records the initial baseline and handoff. [B1Q qualification](b1q-qualification.md) records the repeated measurements, corrections and remaining checks. The [B1 contract](../specifications/v0.26.5-4osc-b1.md#b2-binding) gives the editor handoff.

## Risk and verification gates

| Risk | Verification proposal | Gate |
| --- | --- | --- |
| Aliasing, DC, table boundary artifacts or PWM zipper noise | FFT against band-limited references for static high/low notes, fine and coarse tuning, PWM extremes and full rate sweeps at 44.1/48/96 kHz. Measure DC and abrupt transitions. Set quantitative thresholds with reviewer after baseline comparison. | B1 |
| Resonance instability, clipping or discontinuities | Impulse/frequency response of LP/HP/BP/notch and bypass, both channels and filter envelope/key/velocity response. Exercise high resonance, coefficient sweeps, rapid automation, waveform/bypass changes and patch switches. Check finiteness, peak and click levels. | B1 |
| Voice allocation, pitch lag or stuck notes | Script 17+ overlapping notes, repeated notes, steals and releases. Cover mono priority, fallback, glide endpoints, both phase modes, CC1/CC11/CC64, pitch bend and velocity, combined controllers, panic and transport/loop/seek handling. Separate event retention from audible response. | B1/B4 |
| Dual routes, confusing depth or unexpected contention | Check rate endpoints and all waveforms, every destination, mask subsets and both sources targeting one parameter. Verify cancellation, saturation, order independence, disabled and inapplicable routes. Profile callback percentiles and allocations with maximum voices, active edits and background renders. Record machine, rate, blocks and test fixture. | B1 |
| Save/load incompatibility or nondeterministic export | Golden CB3 fixture with legacy defaults and one with explicit unison, FX, matrix and automation. Compare IDs/state/audible results and export with agreed tolerances. New fixture covers all controls, clone, duplicate, undo/redo and save/reopen without the preset store. Compare real-time and offline render slices with identical MIDI/controller streams at different block sizes, controlled phase/seed and sample rates. | B1/B4 |
| Host overlays hide controls or leave stale targets | GUI regression for 1920 × 1080, wide/narrow and high-DPI logical sizes, Inspector resize/hide/restore, keyboard focus, transport/record, track switch/deletion/replacement, project change, close and open repeatedly. Verify routing lines, bypass and enable states against the synth, title updates, audition note termination, stereo peak and overload reset. | B2 |
| Preset mutation alters tracks or loses entries | Test 40 unique IDs and categories, strict round trip, malformed/newer data handling, save, reopen, duplicate-name behavior and failure recovery. Test favorite toggle/removal, deletion cancel and confirm, factory protection, two editors refreshing and unchanged project parameters/audio after deletion. | B3 |
| Integrated graph, platform and load regressions | Rerun existing project, GUI, MIDI, SoundFont, effects, Inspector and transport checks. Render a mixed SoundFont/4OSC/native-effects project and check track EQ/inserts, pan/mute/solo, save/reopen and export. Profile on agreed reference hardware with multiple tracks. Track unknowns separately for native ALSA, Windows and physical control. | B4 |

## Preliminary owner acceptance checklist

- **4OSC-01** Insert and remove 4OSC on a MIDI track. Play each oscillator waveform, enable independently, hear tuning, pan and level changes, sweep width and hear phase mode differences across repeated notes.
- **4OSC-02** Hear independent ADSR behavior, all filter modes and bypass, cutoff and resonance, envelope amount, tracking and velocity sensitivity. Confirm representation matches controls.
- **4OSC-03** Audition both LFOs and each destination. Overlap targets and verify inactive, ineligible and bypassed paths. Confirm range endpoints, musical depth and responsiveness. Review optional live markers only if delivered.
- **4OSC-04** Play up to 16 voices, stress steals, test mono/glide, velocity, bend, wheel, expression and pedal. Play and record while editing and confirm controller playback. Verify audition and note-off on close or switch.
- **4OSC-05** At the desktop target, exercise track switching, Inspector hide/restore, timeline restoration and readable one-page controls. Verify applicable titles update after rename. Test meter balance, clip latch and reset.
- **4OSC-06** Audition a categorized 40-patch bank. Confirm distinct useful sounds, editable factory patches and protected factory entries. Save/reopen user presets, add/remove favorites, cancel and confirm deletion and verify active sound is preserved. Repeat R19 in the applicable existing editors.
- **4OSC-07** Reopen legacy and new project fixtures, verify embedded state and downstream effects, and compare playback/export with the agreed fixtures. Confirm no new integrated effects on new 4OSC tracks.
- **4OSC-08** Review the actual measurements, regression results, platform/device limitations, published archive, exact source identity and verified checksums. Record pass, fail or unverified for each item. Separate build authorization, owner acceptance and merge authorization. [Publication requirements](../specifications/build-publication-standard.md)

A02 verification comprises source inspection and documentation checks. Application verification, audition, profiling and owner acceptance above are proposed.
