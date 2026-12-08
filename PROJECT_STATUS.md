# SimpleDAW project status

## v0.26.6 — MX0 Mixer Foundation Integration (ACTIVE)

Owner authorized phase opening on 2026-12-08. Integration branch `feature/mx0-integration` starts from main `05da1271fc1830ce048017727439b2b18fbe2439`. Preserve original `feature/mixer-mx0` (PR #28) and suspended 4OSC (PR #55). A1: preliminary source audit; B1: workspace/channel strips (Level 1); B2: native controls, grouped faders and Inspector synchronization (Level 1); B3: stereo metering and owner evaluation (Level 2); B4: full regression, owner acceptance and merge to main (Level 3). Detailed monitoring and meter audit remains required before their integration. No engine patch by default. Linux only; compilation requires separate owner authorization. Release version v0.26.6 is assigned to MX0; the historical provisional WF3C version is superseded and WF3C will be renumbered when scheduled. MX1/MX2 are follow-on candidates within mixer development; their ordering and scope remain subject to review, before track editing, automation, export and integrated workflow qualification.

**Accepted and closed** — v0.26.4 WF3B CB3, Linux x86-64, application `13b012fb7c48324479fcf32d120159086369873d`. The owner recorded 65 PASS, 0 FAIL and 1 UNVERIFIED (C10 aftertouch). The accepted application and reorganized documentation are integrated into `main` via [PR #54](https://github.com/mlzion/SimpleDAW/pull/54). The [v0.26.4 tag](https://github.com/mlzion/SimpleDAW/tree/v0.26.4) identifies the exact packaged source. [Closure and downloads](docs/acceptance/v0.26.4-wf3b-cb3.md)

**Next development baseline** — Workflow 2.0 recovery accepted and closed (2026-12-08); next MX0 Mixer integration, track management/editing, automation, finished song export and integrated workflow qualification. 4OSC v0.26.5 is suspended at `37f4d187818f05856f1c9c58b12f01ea4db72e2e` ([PR #55](https://github.com/mlzion/SimpleDAW/pull/55)); B2R2 unverified, B3 deferred. Preserve branch and accepted baseline. Mixer source audit authorized; no engineering build authorized. Windows qualification deferred; Linux active.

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
