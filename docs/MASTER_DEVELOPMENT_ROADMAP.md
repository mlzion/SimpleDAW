# SimpleDAW Master Development Roadmap

## Owner review summary

Owner direction, 2026-12-07: finish the restricted v0.26.5 4OSC phase, then prioritize a complete recording-to-export music production workflow before optional instrument expansion, VST3 or assistants. Preserve all existing approved features and deferred concepts. Start each phase from accepted main; merge at acceptance. Version assignments below v0.26.5 are deliberately pending reconciliation; the sequence is the planning baseline, not implementation authorization. Historical version references in registers/specifications remain traceable to the previous roadmap.

## Priority 1 — Core production

| Order | Phase and scope | Dependencies and exit criteria |
| --- | --- | --- |
| Closed v0.26.4 | WF3B SoundFont Player | 65 PASS, 0 FAIL, C10 unverified. [Closure](acceptance/v0.26.4-wf3b-cb3.md) |
| Current v0.26.5 | 4OSC finish, R18/R19 | Restricted scope below; owner acceptance and merge. |
| 1 | Track architecture, Master and FX buses (MX1 routing) | Audit MX0 first. Protected Master and FX Timeline tracks and Inspector controls, optional Timeline visibility, no clips/record arm, exempt from ordinary 24-track limit. Establish shared channel state, sends/returns and parent/child routing; resolve D04 routing details before implementation. Verify routing, no double summing, processing, mute/solo, metering, persistence without mixer. |
| 2 | MX0 mixer integration and MX2 drum mixer | Adapt reusable PR #28 code to current accepted architecture, not blind merge. Mixer and Timeline/Inspector share channel state; verify grouped faders, undo, metering, Master/FX/MD0 strips, drum lanes, workspace return, save/reopen. |
| 3 | Recording completion, MD1 live drums and takes | Existing sample coverage; verify live monitoring, note mapping, punch/loop, capture preview, keep/delete, take grouping/editing/audition and persistence under approved Rules 28–82. Decide Add Takes and monitoring latency. Coordinate editing prerequisites before affected recording work. |
| 4 | Audio/MIDI editing, Timeline and WF6 | Glue, Group/Ungroup, overlap, non-destructive waveform editing, Undo, playback mutation safety and note termination. Promote clip locking explicitly. |
| 5 | Automation and WF3C expression | Stable routing and parameter inventory; volume, pan, mute, effects and bus parameters, lanes/curves, WRITE/manual precedence, persistence, track lifecycle. WF3C gate below. Track LFO and shapeable clips retain separate design decisions. |
| 6 | Manual mixing/mastering, render and export | Existing effects and buses; verify finished stereo mix, range, formats, normalization, processed/dry stems, approved render/freeze behavior and file errors. No assistant dependency. |
| 7 | Project safety and management | Backups, recovery, safe unused-media cleanup protecting shared references, missing resources, portability, workflow refinements. |
| 8 | Core production qualification | Produce and export a real song entirely in SimpleDAW; verify end-to-end workflow, reliability and practical performance. Correct blockers before optional expansion. |

## Priority 2 — Expanded capabilities and final release

The following retain their prior acceptance requirements; order and version numbers within this group remain provisional.

| Phase | Scope and gate |
| --- | --- |
| WF5D VST3 hosting and editor integration | WF3C. Qualify real instrument and effect plugins on Linux and Windows, scan failures, missing plugin preservation, editor lifetime, parameter/state restoration, MIDI routing, offline export and safe reopen. Approve hosting boundary, scan isolation, architecture and qualification set first. |
| SoundFont resource curation and Master Drum sample resources | Library inventory and rights review. Audition curated melodic patches, confirm provenance and redistribution, validate Master Drum category/velocity mapping and document measured switching behavior and resource impact. |
| MIDI routing, import and controller mapping | WF3C and VST3. Reconcile track channel semantics with hybrid monitoring and plugin/MPE behavior. Verify lossless channel-aware import or clear atomic rejection, MIDI Learn mappings and reconnect behavior. ChordMidi design review is a candidate follow-on. |
| Mixing Assistance | MX0–MX2 and automation foundations. Approve musical UX and analysis/suggestion behavior first. Live acceptance on real songs by musicians using reversible controls and meaningful audition. |
| Mastering Assistant | Mixing Assistance, analysis and approved loudness/export criteria. Verify level-matched audition, final mix output, range and formats, processed/dry stems, reversible render/freeze and file error handling for approved scope. |
| Performance Audit and Optimization | All major functional components integrated and accepted or explicitly dispositioned. Measure, identify, optimize and remeasure using the plan below. |
| Final v1.0 qualification and release candidate | Performance exit accepted. Verify cross-platform regression, hardware, accessibility, packaging, licensing, help, and v1.0 save/restore compatibility contract. Obtain owner acceptance of exact candidate. |
| First published stable release | Publish owner-accepted release with source, tested distribution, verified checksums and compatibility policy effective from this version. |
| Additional enhancements | Additional synths/effects, MIDI mapping enhancements, track LFO, step sequencer/arpeggiator, ChordMidi, audio quantization, pattern library and other sandbox concepts retain their approval/design gates. |

Final comprehensive performance audit remains after major functional integration; address serious performance blockers during core development. Linux is the current build/owner-test target; Windows qualification remains open and separately authorized. See [Feature Register](FEATURE_REGISTER.md), [Ideas Sandbox](ideas/README.md) and [Project Status](../PROJECT_STATUS.md).

## v0.26.5 — Four Oscillator, R18 and R19

- **Starting point:** Latest accepted `main`, integrated through PR #54 and verified against tagged CB3 application source `13b012f`. Keep the dedicated instrument editor on the Inspector’s Four Oscillator path. Use the [capability report](../research/wf3b-cb2/four-oscillator.md) to approve the final control layout, oscillator/tuning/unison bounds, voice modes, envelopes, filter and modulation controls, performance mappings and internal effects exposure.
- **Instrument and presets:** A useful self-contained synth with a dedicated editor, responsive controls, stereo metering and clipping indication, synth-specific preset save/load, and standard MIDI performance support. Audition a varied factory bank across bass, leads, pads, strings, brass, plucks, bells, keys, vintage analog and experimental sounds. Owner agreed to approximately 40 useful presets: 8 bass, 8 leads, 8 pads, 6 keys, 4 plucked, 4 brass/strings, 2 atmospheric; quality takes precedence over count. Confirm patch levels, meaningful variety and controller response.
- **Editor behavior:** Exercise [R18 and R19](specifications/editor-title-and-preset-management.md) across applicable editors. Verify adjacent tracks and live rename, close controls, user preset deletion cancel and confirm, factory protection, favorite removal, list refresh and persistence. Compare active settings and playback before and after deletion. Confirm scope of applicable editor families, selected-entry behavior and whether Undo is available during the design review.
- **Acceptance:** Verify synth creation, switching and removal, playing and recording through existing hybrid MIDI, project save/reopen and offline export, factory and user preset round trips, stereo/clipping indication and a mixed SoundFont/synth/native-effects regression. Qualify supported controller response separately from capture. Record limits for physical aftertouch and platform hardware. Deliver source-paired package, checksums and owner checklist.
- **Boundary:** Finish existing block-selection/parameter-panel GUI, alignment, spacing and proportions; redesign audition piano and retain hide/show. Complete factory/user presets and favorites, R18/R19 and functional regression. No synthesis architecture, modulation or internal effects expansion except necessary defect fixes. Linux builds only for current phase. After acceptance and merge, proceed to bus/track architecture.

## Core automation phase — WF3C MIDI Expression and controller overdubbing

- **Approved direction:** Piano Roll Notes and interchangeable full-workspace Expression views. Select pitch bend, CC1, CC11, CC64, channel pressure or poly pressure. Draw/freehand, select, move, modify and delete events with existing musical-editor interactions. Expression is clip-owned and independent of instrument. Parameter automation is track-owned. [Master Design](specifications/wf3-soundfont-player.md#wf3c-midi-performance-and-expression-editing)
- **Recording:** Capture the selected controller while existing notes play. Preserve notes and other event types. Provide per-pass Undo and independent expression recording. Approve replacement/merge, loop passes and boundary behavior, clone propagation, poly-pressure note association and on-screen capture before implementation. Confirm event interpolation, snapping and change ordering where those affect audible playback.
- **Acceptance:** Build fixtures for all event types, including software pressure inputs. Exercise view switching, editing, monitoring and overdub while notes play, cancel/Undo/Redo, loop boundaries and clone behavior as approved. Verify save/reopen and clip duplication and rendered playback. Separate capture/retention, event playback and instrument response in the results. Run physical controller/aftertouch checks where hardware is available and retain any unverified result explicitly.
- **Dependencies:** Accepted synth phase, Piano Roll P0 and musical-editor conventions, WF3B performance retention and hybrid routing. Align the event model with later VST3 hosting. DAW-wide MIDI Learn and parameter automation have separate phases.

## Performance Audit and Optimization

Use one modest reference system comparable to the owner’s Ryzen 3 mini PC with 8 GB RAM, ideally dual boot or with matched hardware for Linux and Windows. Record CPU model, RAM, storage, OS, audio interface, driver, sample rate and buffer, display setup, build SHA, project fixture hashes and measurement method. Include a recommended-tier machine to support the final hardware guidance.

1. **Measure** quiet and busy states in representative recorded-audio, drums, SoundFont, Four Oscillator, VST3 and effects projects. Include a realistic mixed project and 24 ordinary tracks at capacity with the Master Drum as supported. Compare one versus 24 SoundFont tracks, same and distinct patches, switching and held notes, cold and warm loading, repeated reopen and resource release. Use repeatable takes and project/export workloads.
2. **Identify** CPU per process and callback, deadline percentiles/max and misses/xruns/dropouts, practical buffer sizes and physical round-trip latency. Measure RSS and allocated/live memory separately, duplicate allocations, per-track FluidSynth metadata/voices, sample sharing/cache reuse and lifetime/leaks. Profile GUI event latency and redraw, disk I/O and audio streaming, and project load/save times under concurrent playback where supported.
3. **Optimize** the bottlenecks shown by measurements, prioritizing audible deadline failures and impact on the reference machine. Review resource sharing/caching and retirement, allocations, GUI work and I/O against correctness and owner-approved goals.
4. **Remeasure** identical fixtures on both platforms before and after changes, with a published buffer/xrun and latency matrix, load/save timings, memory and CPU results, and functional regression/owner listening. Report minimum and recommended hardware with supported project/buffer expectations. Agree numerical thresholds with the owner before declaring exit; derive them from the devices, workloads and baseline evidence.

Preserve the [CB3 historical benchmark and CSV](../research/wf3b-cb3/loading-report.md). It measures hosted FluidSynth renderers and distinguishes first-track benefits from 24-track RSS growth. Full application profiling, leak attribution and hardware deadlines remain future checks.

## Owner and design decisions

- **D01 — v0.26.5:** Approve synth control inventory, MIDI/MPE defaults, presets and audition gate. Confirm editor coverage, long track names and management behavior for active preset/favorite references.
- **D02 — WF3C:** Approve the event editing and overdub rules listed above and the physical pressure test plan.
- **D03 — VST3/MIDI:** Approve discovery and failure isolation, supported plugin/platform matrix, channel routing/import, program changes, MPE and external MIDI scope.
- **D04 — Routing:** Resolve FX1/FX2 sends/returns versus exclusive Bus 1/2 output, including Drum Master and parent routing. Owner direction is track-first, then adapt MX0 against the accepted shared channel architecture. Detailed routing and visibility behavior require design approval.
- **D05 — Clip/recording:** Resolve Glue with REPLACE, group resize vs single-selection UAT, locks with group mutations, playback mutation safety, Add Takes Review 83 and post-recording choice. Confirm remaining Review 75–90 questions by subject.
- **D06 — Resources:** Approve melodic library inclusion/rights, percussion selection and package, pattern format/GM mapping and default-kit coverage.
- **D07 — Assistants/automation:** Confirm Mixer and Mastering Assistant feature sets and acceptance material, track LFO arbitration, automation touch/WRITE and whether to promote shapeable or clip modulation.
- **D08 — Workflow/release:** Confirm recovery/cleanup policy, export formats and behavior, late-stage sandbox promotions, hardware/performance thresholds, compatibility scope at v1.0, release packaging and eventual mainline integration. Windows CI requires its existing separate authorization.
