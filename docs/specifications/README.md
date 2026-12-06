# SimpleDAW specifications and development plan

The dated PDFs are historical reference documents. The index records subsequent implementation status and links to the current decisions.

| Document | Scope and status |
| --- | --- |
| [Master Specification](SimpleDAW_Master_Spec_With_Pending.pdf) | Consolidated working specification, 20 November 2026; approved Reviews 1–74, Review 75 pending, Reviews 76–90 proposed. 8 pages. |
| [Universal Actions Integration Specification](SimpleDAW_Universal_Actions_Integration_Spec.pdf) | Integration draft and decision register, 20 November 2026; separates accepted principles, pending details and recommendations. 3 pages. |
| [Development Phase Plan — Draft 0.1](SimpleDAW_Development_Phase_Plan_Draft_0_1.pdf) | Preliminary phases 0–12, dependencies and acceptance criteria, 20 November 2026. Phase identifiers are not application versions. 3 pages. |

## Current Master Specification amendments

- [Mandatory Build Publication Standard](build-publication-standard.md) — owner-approved Master Design and development procedure amendment, effective 6 December 2026 for all build deliveries.

- [WF3 SoundFont Player architecture and priorities](wf3-soundfont-player.md) records the owner’s approved resource and playback design and WF5C6B1 closeout.

- [WF5B and WF5C Effects and Instruments amendment](effects-and-instruments-supplement-2026-11-21.md#wf5b-and-wf5c-master-design-amendment) records the approved native effects roadmap, editor standard and five amplifier targets.

- [WF4 transport and project design](wf4-transport-project-gui.md#master-design-amendment-w21) — owner-approved W21 playback-start revision and WF4 closeout.

- [WF2 interface cleanup](wf2-interface-cleanup.md) — W08–W16 and parameter reset inventory.

- [WF1B W03 exclusive editing focus and selection indication](wf1b-w03-editing-focus.md) (final owner-accepted CB1 conventions)

- [Musical Editor Mouse Interaction Standard](musical-editor-mouse-interaction.md) (owner-approved WF1B addendum)

- [MIDI track routing](midi-track-routing.md) — approved amendment to Master Specification sections 8 and 14. Governs Setup, both Inspectors, Piano Roll audition, MIDI import and saved-project compatibility.

## Implementation status and historical handoffs

- [v0.24.1 Piano Roll P0 acceptance](../research/piano-roll-p0.md#acceptance) — **ACCEPTED and merged** in PR #24. The owner passed P01–P12 and F01–F05, and the final Windows x64 Release `/MD` run passed 14/14 CTests.

- [v0.22 design decisions — Reviews 01–82](v0.22-design-decisions-reviews-01-82.md) — accepted UAT and later-phase recording design decisions; Review 83 pending. v0.22.1 is limited to the UAT foundation, not advanced recording features.
- [v0.21 acceptance and v0.22 handoff](v0.21-acceptance-v0.22-handoff.md) — records accepted live testing, documented limitations and candidate v0.22 work. This supplement does not supersede the dated PDFs or approve pending designs.

- [v0.22.2 toolbar and creation-controls handoff](v0.22-design-decisions-reviews-01-82.md#v0222-toolbar-and-creation-controls-handoff--accepted-2026-11-20) — approved CUT replacement for CREATE, permanent global Undo/Redo, minimum-window sizing, deferred circular + creation controls, and Inspector-specific Duplicate/Clone/Loop.

- [v0.22.2 expanded implementation task sheet](../tasks/v0.22.2-first-task-sheet.md) — historical task sheet. The v0.22.2 UAT and global Undo/Redo implementation merged in PR #10 and passed its recorded acceptance checks. [v0.22.2 acceptance](../testing/v0.22.2-live-test.md)
- [Clip Glue, Groups, Parent/Child Tracks and MIX/REPLACE (21 Nov 2026)](clip-glue-group-parent-overlap-2026-11-21.md) — accepted design supplement. Legacy REPLACE compatibility shipped with the Inspector acceptance. General clip Glue and Groups, parent/child tracks, and the full MIX/REPLACE design remain deferred. [Inspector acceptance](../testing/v0.23.1-live-test.md)


- [v0.23.1 Inspector, Clone/Loop and MIDI Import decisions](v0.23.1-inspector-and-midi-import.md) — Inspector, E1 and MIDI import shipped through PR #20. MD0 subsequently refined the UAT and clone and loop controls. The separate MIDI track-routing amendment remains deferred. [Current UAT matrix](../architecture.md#universal-actions-toolbar)
- [v0.23.1 Codex first-iteration task sheet](../tasks/v0.23.1-inspector-first-iteration.md) — historical implementation scope, E1 boundaries, and acceptance criteria for the Inspector release.

## How to use this set

Read the repository [instructions](../../AGENTS.md) and [project status](../../PROJECT_STATUS.md) before assigning work. Accepted design does not mean implemented, merged or tested. Pending and recommended items require decisions before implementation.

The Universal Actions supplement records newer interaction decisions; reconcile explicit replacements with the master specification while preserving approved functionality. Flag unresolved conflicts rather than inventing behavior. Maintain specification decisions in the SimpleDAW specification chat and bring approved outcomes from development/testing chats back into the shared documents through review.

The dated phase plan predates v0.21 acceptance. PR #3 later merged after Windows live acceptance. The initial audio-engine Phase 1 and the phase plan’s Universal Actions Phase 1 refer to different planning contexts.

## Verification of this import

All three original PDFs were parsed and all 14 pages rendered for visual inspection. The imported files are byte-for-byte copies; no PDF content was rewritten. No application builds, automated application tests or hardware acceptance tests ran for this documentation import.

| File | SHA-256 |
| --- | --- |
| `SimpleDAW_Master_Spec_With_Pending.pdf` | `09e221586f2e3686becad6863152e74e3459f51d39168a2cf601bc74033da7f0` |
| `SimpleDAW_Universal_Actions_Integration_Spec.pdf` | `d1e19f22134f135be581438f6ac4e576fd5da9c24cc6fe850f74297ba613c04b` |
| `SimpleDAW_Development_Phase_Plan_Draft_0_1.pdf` | `c58a7109b0c645a13c0016c07b5946376254f7ee19fffb1a6330b88a8df800b9` |

## MD0 Master Drum Track — accepted and merged

MD0 shipped in v0.25.1 after Piano Roll P0. The accepted implementation covers the Master, channel-10 lanes, sample library, Drum Master routing, shared 1–4-bar MIDI insertion and the slide-up Drum Pattern Editor. Its final UAT focus rules, Inspector Loop controls, and clone roles supersede the corresponding earlier foundation proposals. [MD0 specification](md0-master-drum-track-2026-11-23.md) · [Acceptance and final controls](../testing/md0-drum-master.md#final-acceptance) · [Merged PR #27](https://github.com/mlzion/SimpleDAW/pull/27)

Drum Mixer remains sequenced after the normal Mixer. MDT recording and monitoring remain scoped to MD1. The dated phase-plan PDF remains the original planning record.

## WF1A integration direction

The owner approved direct clip and note sizing in place of the permanent Size group, with permanent Universal Actions retained for the other editing operations. The WF1A record reconciles the historical documents and describes the current transport permissions. [WF1A reconciliation](../testing/wf1a-integration.md#master-design-reconciliation)

## Current development plan

| Work package | Status |
| --- | --- |
| WF1B W01–W07 | Owner-accepted on CB1, source `63e0d7e`. Draft PR #33 remains open and unmerged. |
| WF2 W08–W16 | Accepted by the owner on Linux CB1 build `55e2c9d`. The original `f2cd4da` run recorded 33/35 PASS; CB1 closed W11 and W15. [Verification and owner acceptance](../testing/wf2.md). |
| WF2 scope amendments | WF2-RP01 and configurable default folders, including a user drum library, passed owner acceptance on `f2cd4da` and passed packaged regression in CB1. Automatic project folder creation and media management remain in WF4. [Specification](wf2-interface-cleanup.md#wf2-rp01-recent-projects) |
| WF3A | Current priority. Headless SoundFont engine qualification and owner audition. [Results](../../research/wf3a/README.md) |
| WF3B | Owner-authorized SoundFont Player. The owner-authorized replacement RAT baseline passed verification. Qualify the renderer, routing, editor, persistence and Linux delivery on the implementation branch. [Design and staging](wf3-soundfont-player.md#wf3b-approved-production-design) |
| WF5D | External VST3 development deferred behind WF3. |
| WF4 | Owner acceptance closed on `e7ec4ca`. W22–W32 passed. W21 correction deferred with owner approval. [Acceptance record](../testing/wf4.md) |
| WF5A | Owner accepted the research. Preserve the report, harness and measurements. Draft PR #34 remains unmerged. |
| WF5B | Native Effects Library. Batch 1 production is authorized for the standardized Compressor and Reverb editor, presets and metering. The owner passed all 16 Batch 1 checks on `002f3db`. The owner accepted the CB1 GUI refinements on `ec7a0e5`. The remaining REG03 transport exception carries into TC1. [Approved plan and amendments](../tasks/wf5b-native-effects-plan.md). |
| WF5B Combined Batch 3/4 | Owner accepted all twelve native effects, with 12/12 PASS on `0b45951`. [Combined acceptance](../testing/wf5b-combined-3-4.md) |
| WF5B Batch 2 | Native Parametric EQ, Limiter and Noise Gate passed 14/14 owner checks on `cf1933a`. [Batch 2 acceptance](../testing/wf5b-batch2.md) |
| WF5B TC1 | Correct W21, W24 and CB1 REG03. The owner passed all 11 Linux checks on `8acd05e`. The owner authorized Batch 2 native EQ, Limiter and Noise Gate. [Transport verification](../testing/wf5b-tc1.md) |
| WF5C5 | Native Flanger, Phaser, Tremolo, Vibrato, Stereo Doubler and Auto Wah, plus optional tempo sync for Delay, Chorus and the LFO effects. [Tests and checklist](../testing/wf5c5-modulation.md) |
| WF5C6A | Separate owner review of circuit topology, licenses and headless comparisons. Initial WF5C6B candidates are adjustable TS808-style and RAT-style pedals. [Research](../research/wf5c6a-classic-stomp-boxes.md) |
| WF5C6B1 | Closed with R01–R10 PASS. Retain RAT-Style Distortion. All remaining classic stomp-box development is deferred. [Acceptance](../testing/wf5c6b1-rat-pilot.md#final-owner-acceptance--r01r10-pass) |
| WF5C4 | Owner accepted NAM A2 feasibility. NAM Player and parametric modeling are deferred indefinitely. [Research report](../research/wf5c4-nam-a2.md) |
| WF5C3 | Owner accepted all ten Linux checks on `8f4e785`. Retain the five native amps and captured cabinet expansion. [Qualification and checklist](../testing/wf5c3-amplifiers.md) |
| WF5C2 | Owner accepted all ten Linux live checks on `e6d6189`, preferred native British Plexi and chose native JUCE for production. [Owner checklist](../testing/wf5c2-comparison.md) |
| WF5C | The owner accepted American Clean and shared cabinet on Linux at `794870e`. The current schedule places WF3 ahead of WF5D. [Pilot](../testing/wf5c-pilot.md) |
| WF6 | Structural editing during playback remains a qualification item, including MIDI note termination and linked mutations. |

- **Baseline:** The accepted Linux application baseline is WF5C3 at `8f4e785`. WF5C5 is the next Linux acceptance build. Historical WF4, WF2 and WF1B baselines and artifacts remain recorded. [WF4 accepted build](../testing/wf4.md#accepted-linux-x86-64-build) · [WF2 artifact, checksums and acceptance](../testing/wf2.md#wf2-cb1-acceptance-closeout) · [WF1B acceptance](../testing/wf1b.md#wf1b-cb1-acceptance-closeout)
- **Platform qualification:** Direct hardware ALSA and the original startup failure remain open. Carry forward physical audio/MIDI and sparse channel mask checks, Plasma Wayland, direct FUSE, third-party Linux VST3 loading, and native horizontal wheel input on pinned JUCE X11. Retain prior PipeWire-mediated ALSA and JACK acceptance evidence. [WF1A CB1](../testing/wf1a-cb1.md) · [WF1B evidence](../testing/wf1b.md)
- **Build infrastructure:** Docker VFS container creation hit the disk-space limit. The RAM-backed Ubuntu toolchain recovery is recorded. Reusable build capacity remains an infrastructure follow-up. Windows qualification requires separate authorization. [Recovery record](../testing/wf1b.md#candidate-and-recovery-evidence)
- **Historical records:** Recover the original WF0 audit and authoritative W01–W29 workflow register when available. Preserve the partial register and existing acceptance history. [Workflow register](../WORKFLOW_IMPROVEMENT_LOG.md)

## WF4 handoff

WF4 owner acceptance is closed on `e7ec4ca`. W22–W32 passed, including W26. The secondary SSD mounting issue is external to SimpleDAW. [Acceptance record](../testing/wf4.md)

## Next WF phase

- W21 edit-cursor playback start and W24 engine-timed count-in handoff closed with TC1 Linux owner acceptance. [Accepted transport baseline](../testing/wf5b-tc1.md#owner-result--1111-pass)
- Carry forward outstanding Windows integration and platform qualification, including direct ALSA hardware, Plasma Wayland and third-party Linux VST3. Windows builds require separate authorization.
- Preserve WF3 scope, its approval requirements, and existing deferred features. Keep PR #33 open, draft and unmerged.

## Deferred integration — MX0 Mixer Foundation

Draft PR #28 retains the separately scoped Mixer Foundation. Its foundation covers the mixer workspace, channel scrolling, pinned FX1, FX2 and Master strips, and native Tracktion mixer controls and meters. Integration against accepted MD0, Windows CI, and live acceptance await separate authorization. [MX0 Mixer Foundation PR #28](https://github.com/mlzion/SimpleDAW/pull/28)

FX return routing remains in MX1. Drum Mixer lane expansion remains in MX2, after the normal Mixer. Master Drum Track recording and monitoring remain in MD1. Experimental Context UI CUI0/CUI1 stays on its separate branch and draft PR. [Context UI PR #29](https://github.com/mlzion/SimpleDAW/pull/29)


## Deferred circuit-informed stomp box modeling

The owner found the native drive pedals functional but tonally underwhelming. Reducing gain on higher-gain pedals made their voices too similar to lower-gain pedals. Give each pedal a distinct circuit-informed voice. Research circuit topology, clipping mechanism, pre- and post-clipping frequency shaping, dynamic response, published schematics, circuit simulations and rights-cleared DSP before selecting designs. Preserve the WF5C2 Airwindows comparison and established native pedals pending this phase.

| Pedal category | Approved research candidates |
| --- | --- |
| Clean Boost | MXR Micro Amp |
| Soft Overdrive | Boss BD-2 Blues Driver |
| Mid-Boost Overdrive | Ibanez TS808 |
| Hard Distortion | Pro Co RAT and Boss DS-1 |
| Fuzz | Big Muff and Fuzz Face |
| Guitar Compressor/Sustainer | MXR Dyna Comp and Boss CS-3 |

WF3 precedes WF5D in the current plan. External VST3 development, other deferred effects and Windows qualification carry forward.
