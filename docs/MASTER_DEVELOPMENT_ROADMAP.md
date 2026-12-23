# SimpleDAW Master Development Roadmap

## Authoritative version register — owner direction 2026-12-10

Version numbers replace phase identifiers for new work. Historical identifiers remain for traceability only. Planned work uses v0.50.0 and above; shelved work uses v0.90.xx (display convention; use unpadded numeric patch components for semantic-version tooling). These are inventory placeholders, not release commitments or execution order. When selected, move a task to the next available active version, remove its placeholder, and start from accepted main. Preserve historical branches, tags and evidence; reconcile in-progress or shelved branches before integration. Each active version has a dedicated branch, intermediate B/CB builds and independent owner-approved Z-series cleanup detours (Z1, Z2; corrections Z1R1, etc.), owner acceptance and explicit merge authorization. Documentation-only administration does not authorize builds or application merges.

| Version | Scope | Status |
| --- | --- | --- |
| v0.26.4 | SoundFont Player | Merged |
| v0.26.5 | Original 4OSC work | Historical suspended branch, PR #55 |
| v0.26.6 | Mixer Foundation | Integrated |
| v0.26.7 | Bus Inspector and FX Routing | Integrated |
| v0.26.8 | Chromatic Tuner | Accepted, integration authorized |
| v0.27.0 | MIDI Control and VMI Integration; Z1 cleanup | Integrated; full MIDI qualification deferred |
| v0.28.0 | Advanced Clip Editing and Recoverable Punch | B1–B4 and Z1 accepted; B5 complete; final integration authorized |
| v0.29.0 | Audio Loop Recording and Takes | Merged; B1–B4 owner accepted; PR #63 |
| v0.30.0 | MIDI Recording and Takes | B0–B3 and Z1 accepted; merged via PR #64 |
| v0.31.0 | Drum Mixer Expansion | Owner accepted 33/33; merged via PR #65 (`5bf76b86`) |
| v0.32.0 | Mixer Automation Foundation | Merged via PR #66 (`f3bf8063`); B5 owner 18/18 PASS, Level 2 4/4 PASS; [acceptance](acceptance/v0.32.0-MA1.md), [design](Automation-Design.md), [plan](v0.32.0-MA1-Implementation-Plan.md) |
| v0.33.0 | External Plugin Hosting | Suspended after accepted B3-A02-R1; remaining B3-A03/A04, B4–B9 preserved in [closure](acceptance/v0.33.2-stabilization.md). |
| v0.33.1 | Mandatory delta audit | Closed; [audit](audits/v0.33.1-stabilization.md). |
| v0.33.2 | Stabilization and Streamlining | Integrated via PR #67; 23/23 automated, owner accepted; formal publication deferred. [Closure](acceptance/v0.33.2-stabilization.md). |

| v0.34.0 | Advanced Audio Export and Z1 cleanup | Integrated via PR #68; owner accepted 34/34. [Closure](v0.34.0-CLOSURE.md). |
| v0.34.1 | Mandatory delta audit and Z1 incremental audit | Closed; no required corrections. [Audit](audits/v0.34.1-AE1.md). |

| v0.35.0 | Live Editing and Transport Restrictions | Integrated via PR #69; A01–A03 complete; B1 and B2 owner accepted (19/19 and 29/29); B2 automated 23/23 PASS; original B1 hosted_transport failure cause deferred to v0.35.1; B3 owner runtime 25 PASS, 1 VMI deferred; recording_integrity corrected in CB3 and targeted Level 1 PASS; B4 owner accepted 28/28; cumulative owner 101/101 and final automated 23/23 PASS; VMI runtime and external plugin live editing deferred by owner; mandatory v0.35.1 AE1 closed with owner-approved residual MIDI limitation. Playback editing prioritized; normal recording live mixing only, punch protected. [Scope](acceptance/v0.35.0-live-editing.md). |
| v0.35.1 | Mandatory delta audit | AE1 closed with explicit owner deferral of residual AE1-01; AE1-02–04 accepted; nine no-action and original VMI/external plugin deferral retained. [Disposition](audits/v0.35.1-AE1.md). |
| v0.35.2 | Live editing corrections | Integrated via PR #70; owner accepted with known limitation; Level 1 cumulative 6/6, final Level 2 23/23 (50857054691); merge complete. Deferred residual AE1-01: non-transposed same-pitch live editing can terminate an unaffected sounding note; transposed case passes. Future correction must close runtime coverage gap. [Audit](audits/v0.35.1-AE1.md). |
| v0.36.0–v0.36.3 | Final core refinements | Owner accepted R01–R15; final owner 14/14, Level 2 6/6 (50955159432); accepted application SHA `0c660d520edf72626010116ab68924f24614b531`; integration authorized. Earlier Level 2 runs 50907142032 and 50926019367 passed. |
| v0.37.0 | Windows Integration and Qualification | Qualified; B1–B7 closed; Windows and Linux 23/23 automated PASS; final owner acceptance Windows 12/12, Linux 13/13. v0.37.1 delta audit PASS; documentation closeout complete; merged via PR #73 (77e2ff7). Basic Alpha 1 for informal workflow feedback. [Scope and qualification](acceptance/v0.37.0-windows.md). |

## Recording scope split — owner approved 2026-12-13

- v0.29.0: accepted independent punch passes, persistent audio take groups, Original split/mute recovery, active take selection, Delete Active Take, Keep Active Take, Explode Takes, group editing, undo/redo and persistence. Incomplete passes discarded. Audio Combine excluded. Separate take Inspector accepted; integration and optional click-to-audition deferred. B4 owner acceptance 15 PASS, 0 FAIL, 0 unverified; Level 2 run 49401532012 passed at `1bb6f1f3b85f7fdaa0b1623c07168b98a39f8d72`; merged via PR #63 (`d5b6ca29014ce6bfa3c4d72e9dcb1abb577b52a9`).
- v0.30.0: MIDI punch takes and overdubs, individual Mute/Solo/Merge, shared take management and Z1 cleanup accepted. [Closure](v0.30.0-CLOSURE.md). B4 advanced mixed takes deferred; standard mixed recording retained. Drum Master V2 and B5 independent velocity/expression deferred to planned inventory. MIDI editing during playback and Inspector Explode button deferred.

Cleanup: [Z register](Z-register.md). Z-002, Z-010 refinement and Z-011–014 accepted in v0.34.0-Z1.

## Planned inventory — not execution order

| Placeholder | Scope |
| --- | --- |
| v0.51.0 | Advanced Drum Master Recording — lower priority; detailed scope deferred ; live MIDI recording (computer keyboard, physical MIDI, future VMI, monitoring, additive overdub and loop capture), explicitly deferred from alpha; [IDEA-010](https://github.com/mlzion/SimpleDAW/blob/design-sandbox/SIMPLEDAW_IDEAS.md#idea-010--drum-master-live-midi-recording-2026-12-21), technical feasibility and detailed design pending |
| v0.52.0 | Track management and parent/child routing |
| v0.56.0 | Advanced MIDI Recording — independent velocity and expression recording, controller overdubbing |
| v0.58.0 | Advanced automation and LFO — deferred UAT integration and copy/paste qualification, other extensions; clip ADSR/LFO are separate clip effects, not Mixer automation; scope subject to review |
| v0.60.0 | Project safety and workflow refinement; Inspector Explode delivered in v0.32.0; review advanced mixed takes. Live editing restrictions moved to v0.35.0. |
| v0.62.0 | Advanced MIDI Control — deferred GUI/VMI automation envelope behavior alignment, VMI qualification, reconnect/state synchronization, OSC, dynamic project/track information, configurable mappings, MIDI Learn and remote effects/instrument control; scope subject to design approval |

| v0.63.0 | Dynamic Tempo and Clip Synchronization — global BPM changes and song tempo map with stepped and gradual transitions; existing audio, MIDI and drum clips follow musical timing; pitch-preserving variable-rate audio stretching subject to native engine qualification. |

### v0.63.0 — Dynamic Tempo and Clip Synchronization

Owner-approved future feature direction (2026-12-22); placeholder only, not implementation authorization.

- Global BPM changes automatically adjust existing audio, MIDI and drum clip positions and durations to retain musical bar/beat alignment.
- Project-wide tempo map supports section-specific BPM changes and gradual acceleration/deceleration, including within a single existing audio clip (e.g. a recording made at constant 100 BPM follows a ramp from 100 to 120 BPM without rerecording).
- Audio follows tempo through non-destructive, pitch-preserving stretching; MIDI notes and drum events retain musical timing. Preserve original source media.
- Keep automation, markers, loop boundaries, metronome and tempo-synchronized effects aligned with the tempo map; review time-based versus beat-based semantics.
- Proposed UI: existing global BPM control, hideable tempo map, stepped/ramped transitions, snapping, Undo/Redo, persistence and optional per-audio-clip Follow Tempo override. Detailed UX and override behavior remain subject to owner approval.
- Engineering gate: audit the exact pinned Tracktion Engine tempo sequence, Auto-Tempo, clip synchronization, warp and time-stretch facilities before selecting implementation. Verify variable-rate stretching within a clip, original recordings made across tempo changes, existing clip stretch/loop/take behavior, multitrack synchronization, recording, export, audio quality and CPU load on Linux and Windows. Native capability is not yet verified in SimpleDAW; prefer reuse over custom DSP.

## Closed planned inventory

- SoundFont sample extraction (former v0.51.0 resource scope): satisfied through Polyphone and existing WAV support.
- v0.61.0 Performance audit and optimization: superseded by v0.33.1, v0.33.2 and mandatory delta audits; broader performance qualification remains deferred.

## Shelved inventory

| Placeholder | Scope |
| --- | --- |
| v0.90.01 | 4OSC Synthesizer — preserve original branch and PR |
| v0.90.02 | Mixing Assistant — provisional shelving |
| v0.90.03 | Mastering Assistant — provisional shelving |

## Release milestones

v0.99.0 — final release qualification; v1.0.0 — first stable release.

## Historical reference — superseded numbering and sequence

The following retained material records previous decisions and detailed scope. Its version assignments, next-task statements and sequencing are not authoritative. Preserve applicable technical requirements subject to owner review.


## Active sequence — owner approved 2026-12-09

MX1 v0.26.7 is integrated into main. TU1 v0.26.8 Chromatic Tuner (Recording Utilities) is owner accepted at CB1, application `072335a8c3bac417835e3940b15211323516d5dc`, and authorized for integration into main. Level 3 publication deferred. Next: AU1 v0.26.9 Automation Foundation, deferred until next week. This supersedes earlier next-phase statements; remaining historical scope is retained. See [TU1 plan](TU1-Plan.md).

## v0.26.6 — MX0 Mixer Foundation (OWNER ACCEPTED)

Accepted application `3edfe88add787d9d5c795a0e594512d117a95a58`. Owner authorized integration into main with explicit outstanding qualification; formal Level 3 publication remains pending. General cosmetic cleanup deferred. Next: v0.26.7 MX1 Bus Inspector, FX sends/returns and Master processing. [Closure](MX0-Closure.md).

## Owner review summary — Workflow 2.0

MX0 owner acceptance supersedes the v0.26.4 development baseline upon integration. Owner-approved order: MX0 Mixer integration → track management and editing → automation recording/editing/playback → finished song export → integrated production workflow qualification → resume 4OSC, VST3 and other enhancements. 4OSC v0.26.5 is suspended, PR #55 retained. Windows qualification deferred. Exact future version assignments and phase boundaries require owner review.

## Historical milestone planning (superseded sequence)

The table and detailed design gates below retain prior scope and decisions for reference; their order, version assignments and Windows gates are not active requirements. Use the owner-approved order above and Workflow 2.0 verification rules.


| Version | Phase and scope | Dependencies and exit criteria |
| --- | --- | --- |
| v0.26.4 | WF3B SoundFont Player, closed on CB3 | Owner acceptance recorded. C10 carries forward as T02. [Closure](acceptance/v0.26.4-wf3b-cb3.md) |
| **v0.26.5** | Four Oscillator, R18, R19 | Approved synth specification and CB3 baseline. Pass detailed gate below. |
| v0.26.6 | WF3C MIDI Expression and controller overdubbing | v0.26.5 and detailed WF3C design approval. Pass detailed gate below. |
| v0.27.0 | WF5D VST3 hosting and editor integration | WF3C. Qualify real instrument and effect plugins on Linux and Windows, scan failures, missing plugin preservation, editor lifetime, parameter/state restoration, MIDI routing, offline export and safe reopen. Approve hosting boundary, scan isolation, architecture and qualification set first. |
| v0.28.0 | SoundFont resource curation and Master Drum sample resources | VST3 milestone, library inventory and rights review. Audition curated melodic patches, confirm provenance and redistribution, validate Master Drum category/velocity mapping and document measured switching behavior and resource impact. |
| v0.29.0 | MX0 Mixer Foundation integration | Accepted CB3-derived baseline with MD0. Reconcile draft PR #28 independently. Qualify shared controls, grouped faders and undo, stereo metering, workspace return, Master and MD0 strip behavior, save/reopen and Linux/Windows live acceptance. |
| v0.30.0 | MX1 routing, buses and parent/child tracks | MX0 and owner decision on exclusive Bus 1/2 versus FX sends/returns. Verify routing matrices, no double summing or orphan output, mute/solo, meters, effects and persistence. |
| v0.31.0 | MX2 Drum Mixer and MD1 live drums | MX0/MX1 and MD0; sample coverage from v0.28.0. Verify drum mixer lanes and routing, live monitoring and recording, note mapping and lifecycle. Pattern Library requires explicit IDEA-006 promotion and approved file/mapping/audition contract. |
| v0.32.0 | Timeline, Audio Clip Editor and WF6 structural editing | Parent/child routing available. Verify Glue, Group/Ungroup, remaining overlap rules and non-destructive waveform edits and Undo. Qualify mutation during playback and note termination. Clip locking requires IDEA-001 promotion. |
| v0.33.0 | Advanced recording and takes | Timeline safety and structural editing. Accept punch/loop behavior, capture preview, keep/delete handling, take grouping/editing/audition and save/reopen under approved Rules 28–82. Decide Add Takes and review actual monitoring latency. |
| v0.34.0 | MIDI routing, import and controller mapping | WF3C and VST3. Reconcile track channel semantics with hybrid monitoring and plugin/MPE behavior. Verify lossless channel-aware import or clear atomic rejection, MIDI Learn mappings and reconnect behavior. ChordMidi design review is a candidate follow-on. |
| v0.35.0 | Automation and track LFO | Stable mixer routing and supported parameter inventory. Verify lanes, curves, WRITE/manual precedence, persistence and track lifecycle, with phase/reset rules for LFO. Shapeable automation clips and clip LFO require separate approval. |
| v0.36.0 | Mixing Assistance | MX0–MX2 and automation foundations. Approve musical UX and analysis/suggestion behavior first. Live acceptance on real songs by musicians using reversible controls and meaningful audition. |
| Unassigned (historical placeholder) | Mastering Assistant, render and export | Mixing Assistance, analysis and approved loudness/export criteria. Verify level-matched audition, final mix output, range and formats, processed/dry stems, reversible render/freeze and file error handling for approved scope. |
| v0.38.0 | Project safety, workflow and late-stage audio editing | Managed projects and integrated editors. Verify recovery/backups, safe cleanup, missing resources, preference/help refinements and pending interaction rules. Audio Quantization feasibility/design can be reviewed here after core editors, effects and automation. |
| v0.39.0 | **Performance Audit and Optimization** | All major functional components integrated and accepted or explicitly dispositioned. Measure, identify, optimize and remeasure using the plan below. |
| v0.99.0 | Final v1.0 qualification and release candidate | Performance exit accepted. Verify cross-platform regression, hardware, accessibility, packaging, licensing, help, and v1.0 save/restore compatibility contract. Obtain owner acceptance of exact candidate. |
| **v1.0** | First published stable release | Publish owner-accepted release with source, tested distribution, verified checksums and compatibility policy effective from this version. |

Additional effects, external MIDI and shelved experiments stay visible in the [Feature Register](FEATURE_REGISTER.md). The [Ideas Sandbox](ideas/README.md) provides review slots for concepts without adding them to a development phase.

## v0.26.5 — Four Oscillator, R18 and R19

- **Starting point:** Latest accepted `main`, integrated through PR #54 and verified against tagged CB3 application source `13b012f`. Keep the dedicated instrument editor on the Inspector’s Four Oscillator path. Use the [capability report](../research/wf3b-cb2/four-oscillator.md) to approve the final control layout, oscillator/tuning/unison bounds, voice modes, envelopes, filter and modulation controls, performance mappings and internal effects exposure.
- **Instrument and presets:** A useful self-contained synth with a dedicated editor, responsive controls, stereo metering and clipping indication, synth-specific preset save/load, and standard MIDI performance support. Audition a varied factory bank across bass, leads, pads, strings, brass, plucks, bells, keys, vintage analog and experimental sounds. The existing 40–60 target is provisional pending owner approval. Confirm patch levels, meaningful variety and controller response.
- **Editor behavior:** Exercise [R18 and R19](specifications/editor-title-and-preset-management.md) across applicable editors. Verify adjacent tracks and live rename, close controls, user preset deletion cancel and confirm, factory protection, favorite removal, list refresh and persistence. Compare active settings and playback before and after deletion. Confirm scope of applicable editor families, selected-entry behavior and whether Undo is available during the design review.
- **Acceptance:** Verify synth creation, switching and removal, playing and recording through existing hybrid MIDI, project save/reopen and offline export, factory and user preset round trips, stereo/clipping indication and a mixed SoundFont/synth/native-effects regression. Qualify supported controller response separately from capture. Record limits for physical aftertouch and platform hardware. Deliver source-paired package, checksums and owner checklist.
- **Boundary:** This phase ends with the dedicated synth and editor refinements. WF3C, VST3, library curation and performance optimization have their own milestones.

## WF3C MIDI Expression and controller overdubbing — deferred, version TBD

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
- **D04 — Routing:** Resolve FX1/FX2 sends/returns versus exclusive Bus 1/2 output, including Drum Master and parent routing. Approve integration of MX0 against the current line.
- **D05 — Clip/recording:** Resolve Glue with REPLACE, group resize vs single-selection UAT, locks with group mutations, playback mutation safety, Add Takes Review 83 and post-recording choice. Confirm remaining Review 75–90 questions by subject.
- **D06 — Resources:** Approve melodic library inclusion/rights, percussion selection and package, pattern format/GM mapping and default-kit coverage.
- **D07 — Assistants/automation:** Confirm Mixer and Mastering Assistant feature sets and acceptance material, track LFO arbitration, automation touch/WRITE and whether to promote shapeable or clip modulation.
- **D08 — Workflow/release:** Confirm recovery/cleanup policy, export formats and behavior, late-stage sandbox promotions, hardware/performance thresholds, compatibility scope at v1.0, release packaging and eventual mainline integration. Windows qualification is deferred; any compilation requires separate owner authorization.

## v0.27.0 — VMI implementation references

Historical v0.34.0-vmi work continues as v0.27.0-vmi. See [A01 research](research/vmi-a01.md), [A02 protocol](specifications/vmi-a02.md), and [B1 implementation and acceptance](specifications/vmi-b1.md). B2 and Z1R1 are reflected in the current A02 protocol; B1 is historical.

## Approved stabilization transition — 2026-12-18
Feature work uses v0.xx.0, mandatory delta audit v0.xx.1, and approved corrections or resumed work v0.xx.2 onward. Z remains incidental cleanup. v0.33.0 external hosting is suspended; B3-A02-R1 accepted at f7b6968ec7b3d24f9140dbb220326d0dd3b2cc14 (owner 13/13, targeted 5/5). v0.33.1 audit approved and closed for bounded corrections; v0.33.2-stabilization starts from that accepted source, not main. Follow the approved audit at docs/audits/v0.33.1-stabilization.md (repository-relative path). C01 first, C02 next, C07 constraints immediately. Targeted development verification; complete active suite and owner acceptance for release. Existing explicit build and merge authorization, provenance and current-version integrity requirements remain. Historical development project compatibility not required; do not delete user files or presets. This transition supersedes conflicting historical version/status statements.


## Basic Alpha 1 transition — owner approved 2026-12-21

v0.36.x closes core refinements R01–R15: recursive libraries, drum controls and audition, fit controls, duplication, save reminder, automation grid and numeric node editing, plugin classification, shared drum selector, Native Set/ND_ filenames, persistent Ctrl+J disable with explosion, and IR directory. No outstanding acceptance failures. Existing deferred issues remain deferred. v0.37.0 is Windows integration and qualification, not the historical mastering-assistant placeholder. Historical roadmap rows below the authoritative register are not active version assignments. Windows and Linux qualification complete; final delta audit passed. No release publication authorized yet.
