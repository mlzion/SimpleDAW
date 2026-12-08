# SimpleDAW project status

**Accepted and closed** — v0.26.4 WF3B CB3, Linux x86-64, application `13b012fb7c48324479fcf32d120159086369873d`. The owner recorded 65 PASS, 0 FAIL and 1 UNVERIFIED (C10 aftertouch). The accepted application and reorganized documentation are integrated into `main` via [PR #54](https://github.com/mlzion/SimpleDAW/pull/54). The [v0.26.4 tag](https://github.com/mlzion/SimpleDAW/tree/v0.26.4) identifies the exact packaged source. [Closure and downloads](docs/acceptance/v0.26.4-wf3b-cb3.md)

**Current development** — v0.26.5 4OSC, [draft PR #55](https://github.com/mlzion/SimpleDAW/pull/55), not yet accepted. Owner direction: finish GUI and audition keyboard, approximately 40 useful factory presets, user presets/favorites, R18/R19 and regression; no further synth expansion. Linux builds only for this phase.

**Next development baseline** — After v0.26.5 acceptance and merge, prioritize Master/FX bus Timeline tracks and routing, mixer integration, recording, editing, automation including MIDI expression, manual mixing/mastering and export, project safety and real-song qualification. Defer VST3, additional instruments and assistants until core production is complete. Version numbering pending reconciliation. [Roadmap and decision gates](docs/MASTER_DEVELOPMENT_ROADMAP.md)

**Open qualification** — Aftertouch, physical audio/MIDI, direct hardware ALSA, the intermittent hosted count-in timing investigation, and Windows integration for the Linux development line. [Technical Issue Register](docs/TECHNICAL_ISSUE_REGISTER.md)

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
