# SimpleDAW Master Design

The topical documents below define functional and behavioral requirements. Apply explicit owner-approved amendments over the dated baseline where their scope overlaps. Implementation and acceptance status live in the [Feature Register](../FEATURE_REGISTER.md). Scheduling lives in the [Master Development Roadmap](../MASTER_DEVELOPMENT_ROADMAP.md).

| Design area | Authority |
| --- | --- |
| Original requirements and pending reviews | [Master Specification, Reviews 1–74](SimpleDAW_Master_Spec_With_Pending.pdf) with pending Review 75 and proposed Reviews 76–90 |
| Universal Actions, selections and advanced recording | [UAT integration decisions](SimpleDAW_Universal_Actions_Integration_Spec.pdf), [Reviews 01–82 and later UAT changes](v0.22-design-decisions-reviews-01-82.md), and [current action matrix](../architecture.md#universal-actions-toolbar) |
| Clip Glue, groups, hierarchy and overlap | [Approved editing and routing supplement](clip-glue-group-parent-overlap-2026-11-21.md) |
| Inspector, clone/loop and MIDI import | [v0.23.1 design](v0.23.1-inspector-and-midi-import.md) and [track-owned MIDI amendment](midi-track-routing.md) |
| Master Drum and Pattern Editor | [MD0 design](md0-master-drum-track-2026-11-23.md) and [accepted controls](../testing/md0-drum-master.md#final-acceptance) |
| Musical editors and focus | [Mouse interaction standard](musical-editor-mouse-interaction.md) and [W03 focus](wf1b-w03-editing-focus.md) |
| GUI, project folders and transport | [WF2 interface cleanup](wf2-interface-cleanup.md) and [WF4 and TC1 transport/project decisions](wf4-transport-project-gui.md) |
| Native effects, amps, instruments and track LFO | [Effects and Instruments supplement](effects-and-instruments-supplement-2026-11-21.md) |
| SoundFont, hybrid MIDI, expression and Four Oscillator direction | [WF3 amendments](wf3-soundfont-player.md) |
| Track editor titles and preset/favorite management | [R18 and R19](editor-title-and-preset-management.md) |

## Specification precedence and open conflicts

| Topic | Reconciliation |
| --- | --- |
| UAT and contextual experiment | Later v0.22.2, MD0, WF1B, WF2 and WF4 decisions govern their features. CUT replaced CREATE in the permanent EDIT group. Use current mouse/focus conventions where defined; pending mixed-object actions and Move removal require review (D05/D08). CUI remains experimental. |
| Legacy clips and projects | [AGENTS compatibility policy](../../AGENTS.md#compatibility-and-closure) supersedes pre-v1.0 obligations for legacy channel migration and conversions in dated MIDI, MD0 and project documents. Preserve current-version data, explicit error behavior, and note breaking changes. |
| MIDI routing and import | Approved track-owned routing supersedes older clip-channel UI and allows track creation for lossless multichannel import. WF3B hybrid monitoring governs live routing within its scope. Reconcile arm/monitor semantics, output remapping, pressure/MPE and external MIDI in D03. |
| Bus and aux | Master PDF and MX1 describe FX1/FX2 sends/returns; v0.23.1 describes exclusive Bus 1/2 destinations and no aux returns. Add MD0/parent routing to the owner decision in D04. |
| Overlap, Glue, group SIZE | Legacy REPLACE compatibility and overlap visualization have evidence. Full Glue rendering with REPLACE and linked group resize around existing SIZE behavior require D05. |
| Resources and managed paths | Managed WF4 folders and one resource root supersede old independent folders and older export defaults within WF4 scope. VST3 still uses system locations. Pattern-library folder, cleanup semantics and external storage need decisions. |
| Transport | TC1 supersedes early WF4 start rules and GUI-timed handoff. Functional owner acceptance applies. Hosted timing investigation remains open. |
| SoundFont loading | CB3 per-patch preparation and cache sharing supersede CB2 whole-bank playback as the operational baseline. Earlier architecture and measurements remain historical. Use the roadmap for current sequence. |
| Native effects | Native JUCE and five-amp acceptance supersede the preliminary lineup and temporary B comparisons. Track LFO remains approved, with design gaps. IDEA-003 shapeable/clip modulation is proposed. |
| Numbering | Master PDF Review 83 (FX routing proposal) and v0.22 decision Review 83 (open Add Takes rule) are independent. Likewise WF1A numbering and later WF1B/WF2/WF4 labels cover distinct historical scopes. |

The [Workflow 2.0 Build Publication Standard](build-publication-standard.md) governs provenance, GitHub delivery, verification and acceptance tags. See [AGENTS.md](../../AGENTS.md#compatibility-and-closure) for the pre-v1.0 compatibility policy.

## Historical planning inputs

The [Draft 0.1 Phase Plan](SimpleDAW_Development_Phase_Plan_Draft_0_1.pdf), [historical specification index at CB3 publication](https://github.com/mlzion/SimpleDAW/blob/979560c/docs/specifications/README.md), [workflow history](../WORKFLOW_IMPROVEMENT_LOG.md), and [historical acceptance](../acceptance/README.md) preserve planning and delivery history. The roadmap supersedes their milestone ordering. Review 75's snap override/grid-line questions and the remaining proposed Reviews 76–90 require review by subject against later amendments.

## Verification of this import

All three original PDFs were parsed and all 14 pages rendered for visual inspection. The imported files are byte-for-byte copies; no PDF content was rewritten. No application builds, automated application tests or hardware acceptance tests ran for this documentation import.

| File | SHA-256 |
| --- | --- |
| `SimpleDAW_Master_Spec_With_Pending.pdf` | `09e221586f2e3686becad6863152e74e3459f51d39168a2cf601bc74033da7f0` |
| `SimpleDAW_Universal_Actions_Integration_Spec.pdf` | `d1e19f22134f135be581438f6ac4e576fd5da9c24cc6fe850f74297ba613c04b` |
| `SimpleDAW_Development_Phase_Plan_Draft_0_1.pdf` | `c58a7109b0c645a13c0016c07b5946376254f7ee19fffb1a6330b88a8df800b9` |

## Stabilization audit and accepted amendments

[v0.33.1 delta audit and v0.33.2 corrections](../audits/v0.33.1-stabilization.md), [framework patch inventory](../audits/v0.33.2-c06.md), and [functional closure](../acceptance/v0.33.2-stabilization.md). Preserve current-version project integrity; retired historical compatibility paths are not required. Normal workflow owner acceptance complements deterministic internal tests. No new feature scope is implied.
