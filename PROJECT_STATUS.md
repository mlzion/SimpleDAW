# SimpleDAW project status

**Accepted and closed** — v0.26.4 WF3B CB3, Linux x86-64, application `13b012fb7c48324479fcf32d120159086369873d`. The owner recorded 65 PASS, 0 FAIL and 1 UNVERIFIED (C10 aftertouch). The accepted application and reorganized documentation are integrated into `main` via [PR #54](https://github.com/mlzion/SimpleDAW/pull/54). The [v0.26.4 tag](https://github.com/mlzion/SimpleDAW/tree/v0.26.4) identifies the exact packaged source. [Closure and downloads](docs/acceptance/v0.26.4-wf3b-cb3.md)

**v0.26.5 B1Q in design review** — The owner and design reviewer approved the B1 architecture. B1Q adds matched hosted timing, three-rate DSP probes, a legacy project comparison, graph render parity and an expanded audition bundle. All 29 Linux regression tests passed, including both SoundFont tests. It corrects the high-pitch table range and MIDI event timing for versioned instruments. Physical audio, physical MIDI and owner interaction remain available for B2 qualification after authorization. [Draft PR #55](https://github.com/mlzion/SimpleDAW/pull/55) · [B1 contract](docs/specifications/v0.26.5-4osc-b1.md) · [B1Q report](docs/4osc/b1q-qualification.md)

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
