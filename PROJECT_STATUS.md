# SimpleDAW project status

## Current — v0.33.2 Stabilization and Streamlining

Engineering complete; 23/23 automated regression and 6/6 Level 3 owner checks passed on source `006c88c5`. Version-only correction `3f8a1444` verified; corrected Level 3 run 50575027112 pending. Formal publication, exact-build confirmation, tag and main integration remain pending. [Closure and carry-forward](docs/acceptance/v0.33.2-stabilization.md). v0.33.1 audit closed; v0.33.0 external hosting suspended after accepted B3-A02-R1. Next scope not selected. Historical status below is retained for traceability.

## v0.33.0 — B3-A01 closed, B3-A02 at owner acceptance

B2 and B3-A01 are closed on `v0.33.0-plugins`. B3-A01-R1 is accepted at `9a2a0e758cdf1f76571c5a89382ca0499fc83fbd` with Level 2 at 6 PASS, 0 FAIL and owner evaluation at 13 PASS, 0 FAIL, 1 UNVERIFIED. Unsupported original editors (R13) remain non-blocking. B3-A02 implements VST3 state preservation and awaits Level 2 and owner evaluation, including FA-01 and FA-02. [B2 closure](docs/acceptance/v0.33.0-B2.md) · [B3-A01 acceptance](docs/acceptance/v0.33.0-B3-A01.md) · [B3-A02 owner checklist](docs/acceptance/v0.33.0-B3-A02.md)

## v0.28.0 — Owner accepted 2026-12-13

Advanced Clip Editing and Recoverable Punch. B0/B0.1 audits complete; B1–B4 owner accepted at `5324cd601a0f577b88fc46f5c8220c061210c7af`. [Acceptance record](docs/acceptance/v0.28.0-B1-B4.md). B5 complete; Z1 accepted at `3cf12e18991bce26482bfec0cafb92335f84eabf`. [Z1 acceptance](docs/acceptance/v0.28.0-Z1.md). Combined 82 PASS, 0 FAIL, 1 deferred; final main integration authorized. Branch `v0.28.0-clip-editing`. Loop Recording and Audio/MIDI Takes remains v0.29.0; External Plugin Hosting remains v0.50.0. See [active scope](docs/specifications/v0.28.0-clip-editing.md) and [next version](docs/specifications/v0.29.0-loop-takes.md).

## v0.27.0 — Owner accepted 2026-12-12

MIDI Control and VMI Integration and Z1 cleanup accepted at `114ed4a9111ced3fb32a2204eb0c5e18fd3a4c87`. [Level 2 owner build](https://github.com/mlzion/SimpleDAW/actions/runs/48923721195/artifacts/16594103648). Z1: 17 original requirements and transport Loop regression passed owner evaluation. Earlier Loop issue resolved after VMI activation; root cause and isolated restart behavior not established. Prior run 48922812123 failed vmi_application (Loop clickability) and mixer_b1 (ruler wheel); both corresponding behaviors subsequently passed owner evaluation. Delivery run used only vmi_protocol; full MIDI qualification and Level 3 publication deferred. Owner authorized main integration. Next selected version: v0.28.0 Advanced Clip Editing and Recoverable Punch. See [current MIDI protocol](docs/specifications/vmi-a02.md).

## Historical sequence — superseded 2026-12-09

MX1 v0.26.7 is integrated into main. TU1 v0.26.8 Chromatic Tuner (Recording Utilities) is owner accepted at CB1, application `072335a8c3bac417835e3940b15211323516d5dc`, and authorized for integration into main. Level 3 publication deferred. Next: AU1 v0.26.9 Automation Foundation, deferred until next week. This supersedes earlier next-phase statements; remaining historical scope is retained. See [TU1 plan](docs/TU1-Plan.md).

## v0.26.6 — MX0 Mixer Foundation (OWNER ACCEPTED)

Accepted application `3edfe88add787d9d5c795a0e594512d117a95a58`. Owner authorized integration into main with explicit outstanding qualification; formal Level 3 publication remains pending. General cosmetic cleanup deferred. Next: v0.26.7 MX1 Bus Inspector, FX sends/returns and Master processing. [Closure](docs/MX0-Closure.md).

**Accepted and closed** — v0.26.4 WF3B CB3, Linux x86-64, application `13b012fb7c48324479fcf32d120159086369873d`. The owner recorded 65 PASS, 0 FAIL and 1 UNVERIFIED (C10 aftertouch). The accepted application and reorganized documentation are integrated into `main` via [PR #54](https://github.com/mlzion/SimpleDAW/pull/54). The [v0.26.4 tag](https://github.com/mlzion/SimpleDAW/tree/v0.26.4) identifies the exact packaged source. [Closure and downloads](docs/acceptance/v0.26.4-wf3b-cb3.md)

**Next development baseline** — Workflow 2.0 recovery accepted and closed (2026-12-08); next MX1 bus integration, track management/editing, automation, finished song export and integrated workflow qualification. 4OSC v0.26.5 is suspended at `37f4d187818f05856f1c9c58b12f01ea4db72e2e` ([PR #55](https://github.com/mlzion/SimpleDAW/pull/55)); B2R2 unverified, B3 deferred. Preserve branch and accepted baseline. MX0 functional development closed; no further engineering build authorized. Windows qualification deferred; Linux active.

**Workflow 2.0 qualification** — [PR #57](https://github.com/mlzion/SimpleDAW/pull/57), main build `8ae00178890fe9733651eaa78c1412e6f6df091c`, [Linux run #1](https://github.com/mlzion/SimpleDAW/actions/runs/48103865044): Level 2 full regression, packaging, provenance and hosted startup passed. Owner confirmed download and application launch. No application source changes or Codex invocation. Cache performance and targeted test selection remain to be measured in subsequent authorized builds. Existing v0.26.4 release tag retained.

**Open qualification** — Aftertouch, physical audio/MIDI, direct hardware ALSA, the intermittent hosted count-in timing investigation, and deferred Windows integration for the Linux development line. [Technical Issue Register](docs/TECHNICAL_ISSUE_REGISTER.md)

## Documentation

| Authority | Location |
| --- | --- |
| Functional and behavioral requirements | [Master Design](docs/specifications/README.md) |
| Phase scope, acceptance gates and dependencies | [Master Development Roadmap](docs/MASTER_DEVELOPMENT_ROADMAP.md) |
| Approval, implementation and acceptance by feature | [Feature Register](docs/FEATURE_REGISTER.md) |
| Concepts and proposals awaiting promotion | [Ideas Sandbox](docs/ideas/README.md) |
| Defects, debt, investigations and qualification | [Technical Issue Register](docs/TECHNICAL_ISSUE_REGISTER.md) |
| Historical test evidence and decisions | [Acceptance Records](docs/acceptance/README.md) |
| Development, packaging, versioning and compatibility policy | [AGENTS.md](AGENTS.md) |

## Approved stabilization transition — 2026-12-18
Feature work uses v0.xx.0, mandatory delta audit v0.xx.1, and approved corrections or resumed work v0.xx.2 onward. Z remains incidental cleanup. v0.33.0 external hosting is suspended; B3-A02-R1 accepted at f7b6968ec7b3d24f9140dbb220326d0dd3b2cc14 (owner 13/13, targeted 5/5). v0.33.1 audit approved and closed for bounded corrections; v0.33.2-stabilization starts from that accepted source, not main. Follow the approved audit at docs/audits/v0.33.1-stabilization.md (repository-relative path). C01 first, C02 next, C07 constraints immediately. Targeted development verification; complete active suite and owner acceptance for release. Existing explicit build and merge authorization, provenance and current-version integrity requirements remain. Historical development project compatibility not required; do not delete user files or presets. This transition supersedes conflicting historical version/status statements.
