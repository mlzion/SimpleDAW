# SimpleDAW project status

## Current development — v0.27.0

MIDI Control and VMI Integration is active on `v0.27.0-vmi`. Original `v0.34.0-vmi` retained at `ea592480d4aee3e1653efd3433882e1804057a46`. Application version reconciled; next build and owner acceptance pending. Historical sequence statements below are superseded by the authoritative roadmap.

## Active sequence — owner approved 2026-12-09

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
