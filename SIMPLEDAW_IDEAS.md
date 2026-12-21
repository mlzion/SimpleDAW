# SimpleDAW — Ideas Sandbox

> **NON-CANONICAL DESIGN SANDBOX** — Ideas here are for discussion, not implementation authorization. The Master Spec and approved amendments remain authoritative.

Repository: `mlzion/SimpleDAW`  
Branch: `design-sandbox`

## Working agreement

- Capture feature and workflow ideas discussed in the dedicated SimpleDAW sandbox chat.
- Record the target subsystem/phase, status, rationale, and any unresolved decisions.
- Use **PROPOSED**, **PENDING**, **APPROVED**, or **DEFERRED**.
- **APPROVED** means approved for eventual specification promotion, **not** permission for Codex to implement.
- Update this sandbox file directly on `design-sandbox`, without a PR for every idea.
- At agreed milestones, promote selected decisions into canonical specs via reviewed PRs.
- Notify Codex immediately only if a change affects active implementation; otherwise batch approved changes for the relevant phase.
- Do not change application code from this sandbox workflow.

## Idea register

| ID | Idea | Subsystem / phase | Status | Notes |
| --- | --- | --- | --- | --- |
| IDEA-001 | Clip locking | Timeline / Clip Inspector; post-v0.23.1 timeline/clip-editing polish | APPROVED | Total editing lockdown; Inspector-only unlock; gray clip presentation. Specification promotion and implementation not yet authorized. |
| IDEA-002 | Audio Quantization Editor | Advanced Audio Editing; late-stage, post core-feature completion | APPROVED | Guitar, piano, vocals; automatic/manual timing correction, pitch preservation, non-destructive; technical feasibility investigation required. |
| IDEA-003 | Shapeable Automation Clips for Tremolo / Vibrato | Automation Editor / audio and MIDI modulation; after core DAW operational | PROPOSED | Place movable, resizable modulation clips on automation lane; shape rate and depth over time; design details pending. |
| IDEA-004 | MIDI Step Sequencer / Arpeggiator | MIDI editing / post-core DAW | PROPOSED | Reuse Drum Pattern Editor concepts; manual and automatic sequencing; capture to MIDI clip. |
| IDEA-005 | Recent Projects | File menu / pre-release application polish | APPROVED | Six recent projects directly in File; promoted as WF2-RP01. |
| IDEA-006 | Drum Pattern Library | Master Drum Track / workflow enhancement | APPROVED | Independent reusable pattern files; default-kit audition; GM-based mapping. |
| IDEA-007 | Simplified Mixing and Mastering | Dedicated pre-v1.0 development phase after mixer/routing and automation foundations | APPROVED | Core objective: accessible mixing and mastering for non-engineers; detailed features pending design approval. |
| IDEA-008 | SoundFont-derived drum buffers | Drum Master V2 | APPROVED | Render selected SF2 percussion into RAM; reuse existing drum engine; no standalone sample files. |
| IDEA-009 | Advanced Audio Export | v0.59.0 | APPROVED | WAV/MP3, combinable scope filters, processed mix/stems/clips, automatic tails. |
| IDEA-010 | Drum Master live MIDI recording | v0.51.0 — Drum Master V2 | APPROVED | Deferred until after alpha; keyboard and common MIDI input recording. |

## Implementation phase index

This index groups sandbox ideas by **recommended** phase for future planning. A recommendation is not a release commitment or implementation authorization. Update this index whenever an idea changes status, phase, or promotion state.

### Post-v0.23.1 — Timeline & Clip Editing Polish

| Idea | Sandbox status | Canonical spec | Implementation |
| --- | --- | --- | --- |
| [IDEA-001 — Clip Locking](#idea-001--clip-locking-2026-11-22) | APPROVED | Not promoted | Not authorized |

### Late-stage — Advanced Audio Editing (after core DAW feature completion)

| Idea | Sandbox status | Canonical spec | Implementation |
| --- | --- | --- | --- |
| [IDEA-002 — Audio Quantization Editor](#idea-002--audio-quantization-editor-2026-11-22) | APPROVED | Not promoted | Not authorized; feasibility review required |

### Post-core DAW — Automation Clip Enhancements

| Idea | Sandbox status | Canonical spec | Implementation |
| --- | --- | --- | --- |
| [IDEA-003 — Shapeable Automation Clips](#idea-003--shapeable-automation-clips-for-tremolo--vibrato-2026-11-22) | PROPOSED | Not promoted | Not authorized; revisit after SimpleDAW fully operational |

### Post-core DAW — MIDI Step Sequencer / Arpeggiator

| Idea | Sandbox status | Canonical spec | Implementation |
| --- | --- | --- | --- |
| [IDEA-004 — MIDI Step Sequencer / Arpeggiator](#idea-004--midi-step-sequencer--arpeggiator-2026-11-24) | PROPOSED | Not promoted | Not authorized; revisit after core DAW completion |

### Pre-release — General Application Polish

| Idea | Sandbox status | Canonical spec | Implementation |
| --- | --- | --- | --- |
| [IDEA-005 — Recent Projects](#idea-005--recent-projects-2026-11-26) | APPROVED | [WF2-RP01](https://github.com/mlzion/SimpleDAW/blob/integration/v0.26.4-wf1a/docs/specifications/wf2-interface-cleanup.md#wf2-rp01-recent-projects) | Authorized on PR #33 |

### Workflow Enhancements — Drum Pattern Library

| Idea | Sandbox status | Canonical spec | Implementation |
| --- | --- | --- | --- |
| [IDEA-006 — Drum Pattern Library](#idea-006--drum-pattern-library-2026-12-02) | APPROVED | Not promoted | Not authorized; exact phase pending |

### Pre-v1.0 — Simplified Mixing and Mastering

| Idea | Sandbox status | Canonical spec | Implementation |
| --- | --- | --- | --- |
| [IDEA-007 — Simplified Mixing and Mastering](#idea-007--simplified-mixing-and-mastering-2026-12-06) | APPROVED | Not promoted | Not authorized; research and detailed design pending |

### Drum Master V2

| Idea | Sandbox status | Canonical spec | Implementation |
| --- | --- | --- | --- |
| [IDEA-008 — SoundFont-derived drum buffers](#idea-008--soundfont-derived-drum-buffers-2026-12-16) | APPROVED | Not promoted | Not authorized; engineering review pending |

### v0.59.0 — Advanced Audio Export

| Idea | Sandbox status | Canonical spec | Implementation |
| --- | --- | --- | --- |
| [IDEA-009 — Advanced Audio Export](#idea-009--advanced-audio-export-2026-12-17) | APPROVED | Not promoted | Not authorized |

### v0.51.0 — Drum Master live recording

| Idea | Sandbox status | Canonical spec | Implementation |
| --- | --- | --- | --- |
| [IDEA-010 — Drum Master live MIDI recording](#idea-010--drum-master-live-midi-recording-2026-12-21) | APPROVED | Not promoted | Deferred until after alpha |

### Unscheduled / awaiting phase assignment

No ideas currently assigned.

## Lifecycle and implementation history

Use the same idea ID throughout discussion, specification promotion, implementation, and release. **APPROVED** is a sandbox decision only; authorization to implement is separate.

| ID | Spec promotion (document / PR / commit) | Implementation authorization | Code PR / commit | Release / acceptance | Lifecycle |
| --- | --- | --- | --- | --- | --- |
| IDEA-001 | Not promoted | Not authorized | — | — | Sandbox approved |
| IDEA-002 | Not promoted | Not authorized | — | — | Sandbox approved; late-stage feasibility review pending |
| IDEA-003 | Not promoted | Not authorized | — | — | Proposed; revisit after core DAW completion |
| IDEA-004 | Not promoted | Not authorized | — | — | Proposed; post-core design and reuse review pending |
| IDEA-005 | [WF2-RP01](https://github.com/mlzion/SimpleDAW/blob/integration/v0.26.4-wf1a/docs/specifications/wf2-interface-cleanup.md#wf2-rp01-recent-projects) | Owner-authorized in WF2 | PR #33 | Owner acceptance pending | Promoted and implemented |
| IDEA-006 | Not promoted | Not authorized | — | — | Sandbox approved; mapping and preview feasibility pending |

| IDEA-007 | Not promoted | Not authorized | — | — | Sandbox approved objective; detailed scope pending |
| IDEA-008 | Not promoted | Not authorized | — | — | Sandbox approved for Drum Master V2; feasibility review pending |

| IDEA-009 | Not promoted | Not authorized | — | — | Sandbox approved; technical audit pending |
| IDEA-010 | Not promoted | Not authorized | — | — | Approved for future Drum Master V2; deferred from alpha |

When an idea progresses, record the canonical spec document and section, promotion PR/commit, explicit implementation authorization, implementation PR/commit, release version, and acceptance result. Never label an idea implemented solely because its sandbox status is APPROVED. Preserve history after delivery rather than removing completed ideas.

## Detailed discussions

Add an entry for each idea with its ID, date, status, scope, behavior, tradeoffs, and open questions.

### IDEA-001 — Clip Locking (2026-11-22)

**Status:** APPROVED (sandbox design decision; not yet canonical)  
**Subsystem:** Timeline / Clip Inspector / Universal Actions Toolbar  
**Recommended implementation phase:** **Post-v0.23.1 Timeline & Clip Editing polish**, after Inspector + E1 live acceptance and integration. Bundle with the next authorized clip-editing refinement phase, rather than interrupting active Inspector/E1 acceptance or the separate Piano Roll branch. Exact release version to be assigned when promoted into the Master Spec.

**Approved behavior:**
- Lock and Unlock are controlled from the Clip Inspector.
- A locked clip is completely protected from editing: no move, resize, trim, split, fade/property changes, cut, delete, copy, duplicate, or other clip-edit operations. Unlock first; no copy/paste exception.
- Locked clips cannot be added to an editable multi-selection set, including right-click toggle or drag-box selection.
- A normal click on a locked clip can target it for **Inspector viewing and unlocking only**; it does not add the clip to the editable selection set. This distinction must be preserved in the UAT action dispatcher.
- All editable Clip Inspector controls are disabled/grayed out except Unlock. Property values remain visible.
- On the timeline, locked clips are visually grayed/desaturated without adding another icon or dashed selection border. Waveforms/MIDI notes remain recognizable; existing selection/focus cues must remain unambiguous.
- Playback is unchanged.
- Clip lock state persists across save/reopen; locking and unlocking participate in Undo/Redo.
- Locking a clip does not freeze or block its parent track's mixer settings or effects.

**Implementation/acceptance notes:** Enforce the lock centrally across all edit entry points, not just by disabling Inspector buttons. Test direct gestures, UAT actions, right-click selection, marquee selection, group operations, save/reopen, and Undo/Redo. Locked clips must never be silently included in editable groups.

**Open implementation detail:** Exact UI rendering and internal separation between Inspector target and editable selection can be chosen during implementation without changing the approved behavior.

**Authority:** Approved for the ideas sandbox only. No Codex implementation or canonical-spec change is authorized until a future promotion decision.


### IDEA-002 — Audio Quantization Editor (2026-11-22)

**Status:** APPROVED (sandbox concept; implementation DEFERRED to late stage)  
**Subsystem:** Advanced Audio Editing / dedicated Audio Quantization Editor  
**Recommended implementation phase:** **Late-stage enhancement, after core DAW feature completion** (Mixer, Piano Roll, Pattern Editor, Automation Editor, and Effects). No release number assigned.

**Purpose:** Correct timing of recorded **guitar, acoustic piano, and vocals**. Drum performance quantization is not a primary use case because SimpleDAW's Drum Master uses MIDI-based drums.

**Approved high-level concept:**
- Provide a dedicated Audio Quantization Editor rather than crowding the Timeline or Inspector.
- Support automatic note-attack/transient or syllable-boundary detection where practical, plus manual timing-marker placement and correction.
- Align performance events to the musical grid with adjustable quantization strength.
- Use localized, pitch-preserving time stretching/elastic audio to preserve sustains and note decays as well as practical.
- Keep edits non-destructive and reversible, with preview, apply/cancel, and Undo support.
- Recognize that detection and natural-sounding correction vary with material; vocal and overlapping-note content may require manual intervention.

**Technical prerequisite:** Investigate Tracktion Engine's actual transient analysis, time-stretching, and potential localized warp-marker facilities, including licensing/dependency implications, before choosing an implementation. Do not assume the current engine directly supports the complete workflow.

**Delivery strategy:** If feasible, develop as a separate late-stage addendum and branch. Detailed UI, algorithms, and acceptance criteria remain for that phase.

**Authority:** Sandbox concept approved only. No change to canonical specs, active development branches, or Codex implementation authorization.


### IDEA-003 — Shapeable Automation Clips for Tremolo / Vibrato (2026-11-22)

**Status:** PROPOSED (discussion captured; not approved for canonical specification or implementation)  
**Subsystem:** Automation Editor / timeline automation lanes / audio and MIDI modulation  
**Recommended phase:** Revisit **after SimpleDAW is fully operational**; no release number or implementation commitment.

**Intent:** Add expressive, performance-like tremolo (amplitude) and vibrato (pitch) to specific musical phrases, without requiring hand-drawn repetitive automation or splitting the underlying audio/MIDI clips. The user prioritizes natural playing techniques and a small, approachable control set, not a general-purpose multi-destination modulation matrix.

**Proposed workflow:**
- Add an automation lane containing **automation clips** that can be placed at chosen timeline positions, moved, resized, copied, and duplicated using existing SimpleDAW timeline/UAT conventions.
- Each automation clip is a configurable modulation tool. Initial tools: **Tremolo** and **Vibrato**; only one mode per clip is needed, not simultaneous dual LFOs.
- Underlying audio or MIDI content remains intact; modulation runs only where its automation clip applies.
- Let the oscillation **evolve during the clip**: e.g. vibrato starts shallow and gradually grows deeper, and optionally speeds up. Candidate controls: Rate Start/End, Depth Start/End, curve shape, and enable/bypass. Prefer a simple sine oscillator initially and show the resulting shape in the clip.
- Automation clip duration may scale the rate/depth progression on resize; this is a **tentative possibility, not decided**.
- A single automation lane per track was suggested as an initial UI option, but lane count and destination organization are **not decided**.

**Audio versus MIDI:** Audio tremolo can modulate gain; audio vibrato needs pitch-modulation processing. MIDI tremolo might use expression (CC11) where supported; MIDI vibrato might use pitch bend or instrument-specific modulation CC. MIDI controller behavior varies by instrument and is channel-scoped, so overlapping clips or sustained notes need conflict and reset rules. No implementation approach is approved.

**Conflict principle:** Avoid two independent modulation sources fighting over the same parameter. Define precedence, overlap handling, and restoration of parameter/controller state during detailed design.

**Alternative considered:** Attach one tremolo/vibrato LFO to a split audio/MIDI clip and begin modulation at the split. The independent automation-clip lane is now the favored concept because it avoids altering the original performance clip; the alternative remains a design option, not an additional feature commitment.

**Open decisions for later:** Exact lane structure; destinations and parameter ownership; overlap rules; modulation phase and clip boundaries; MIDI note continuation and CC/pitch-bend resets; audio pitch quality; curve editing and resize semantics; whether/how to reuse existing canonical track LFOs. Keep this separate from the already-documented track-level LFO feature.

**Authority:** PROPOSED sandbox idea only. No canonical spec changes, Codex notification, code changes, or implementation authorization.

### IDEA-004 — MIDI Step Sequencer / Arpeggiator (2026-11-24)

**Status:** PROPOSED  
**Subsystem:** MIDI instrument tracks / pop-up editors / Drum Pattern Editor component reuse  
**Recommended phase:** After SimpleDAW is fully operational; no release commitment.

**Intent:** Provide an approachable programmable melodic step sequencer and chord arpeggiator for ordinary MIDI instrument tracks, using the Drum Pattern Editor as a potential architectural foundation.

**Proposed concept:**
- Separate pop-up editor with musical pitch rows, rhythmic step columns (16-step example), and velocity display below.
- Manual mode: activate individual notes or multiple pitches per step to program melodic or polyphonic patterns.
- Arpeggiator mode: automatically sequence notes of a held chord; candidate directions up, down, up/down and random, with octave range.
- Per-step pitch, velocity, note duration/gate and rhythmic subdivision; reuse existing grid, selection, velocity and subdivision controls where practical.
- Capture generated notes into an ordinary MIDI clip for subsequent Piano Roll editing.
- Optional future input: use chords already recorded in a MIDI clip, following chord changes across a progression rather than requiring a held keyboard chord. This is a design option, not a settled requirement.

**Architecture rationale:** Another reason to consider retaining the separate Drum Pattern Editor window and reusable editor components. Evaluate actual component reuse after the drum editor is complete; do not assume code reuse is straightforward or mandate refactoring during MD0.

**Open decisions:** Pattern length, pitch range and scrolling, gate/subdivision semantics, chord source and capture workflow, live versus offline generation, timing and note termination, and exact shared editor architecture. Detailed design and acceptance criteria deferred.

**Authority:** PROPOSED sandbox idea only. No changes to current MD0 requirements, canonical specs, application code, or implementation authorization. No Codex notification needed now.

### IDEA-005 — Recent Projects (2026-11-26)

**Status:** PROMOTED as WF2-RP01. Implementation authorized in WF2.

**Subsystem:** File menu / application preferences / project lifecycle  
**Promoted phase:** WF2. The owner’s six-entry direct menu supersedes the original ten-entry submenu proposal.

**Approved behavior:**
- Show six successfully opened or saved projects directly in File, most recent first.
- Use project names, adding a parent folder or path when names collide.
- Persist the list across application sessions; avoid duplicate entries.
- Provide Clear Recent Projects.
- Report unavailable files and keep the entries for temporary disconnections.
- Use the existing unsaved-changes prompt before switching projects.

**Open item:** WF2 owner live acceptance.

**Authority:** The owner authorized immediate implementation in WF2 on draft PR #33.

### IDEA-006 — Drum Pattern Library (2026-12-02)

**Status:** APPROVED (sandbox only)  
**Subsystem:** Master Drum Track / Drum Pattern Editor / application folder preferences  
**Recommended phase:** General workflow enhancement, ahead of advanced post-core ideas; exact phase and release remain unassigned.

**Intent:** Save individual Master Drum clips as independent pattern files for reuse in later projects, building a personal library of grooves, fills, intros and endings.

**Approved high-level behavior:**
- Save Pattern and Load/Insert Pattern workflow with a dedicated, configurable Default Drum Pattern Folder in Settings. Support user-organized subfolders and portable files independent of project storage.
- Preserve musical pattern length, hits, velocities, subdivisions and GM drum note assignments. Save rhythm data, not samples or complete kit configuration. Inserted patterns follow the destination project's tempo.
- Provide Preview/Audition and Stop controls before insertion. Audition always uses the bundled default drum sample set, not the current project's kit, and must work without an existing Master Drum Track. Preview must not modify the project or its kit.
- Proposed audition behavior: loop at the current project tempo, independently of the main transport. Confirm implementation details during design.
- Match instruments by GM note assignment rather than lane position or sample filename. Identify missing instruments before insertion. Manual substitution or adding missing lanes are candidate resolutions; exact policy remains open.
- Preserve distinct source lanes where multiple lanes share a GM note; resolve ambiguous mappings explicitly during detailed design rather than silently losing or duplicating hits.

**Technical prerequisites and open decisions:** Define versioned pattern file format, insertion position and undo behavior, mapping for missing/duplicate GM assignments, audition transport isolation, and default audition sample coverage. The current bundled sample set must be reviewed; full supported GM coverage is a desired future capability, not an existing verified asset. Define behavior for unsupported notes without silently omitting hits. Exact browser UI and file extension remain open.

**Out of scope:** Saving/loading complete drum kit configurations may be considered separately later; not part of this initial library.

**Authority:** Sandbox approval only. No canonical specification changes, active branch changes, or Codex implementation authorization.

### IDEA-007 — Simplified Mixing and Mastering (2026-12-06)

**Status:** APPROVED high-level objective for future specification promotion; individual features below are proposals, not approved implementation requirements.
**Subsystem:** Mixer, mix analysis, mastering workspace and export.
**Recommended phase:** Dedicated core pre-v1.0 development after MX0–MX2 and automation foundations, before final application refinement. Exact phase identifiers and sequencing require approval.

**Owner objective:** Make mixing and mastering less mysterious and more straightforward for musicians without audio engineering expertise. SimpleDAW should be capable yet simple to operate, supporting the complete journey from musical idea to polished recording.

**Candidate mixing assistance:**
- Gain staging and initial track level balancing.
- Instrument-specific EQ and compression starting points.
- Potential frequency masking detection and understandable corrective suggestions.
- Stereo placement, vocal and lead prominence, clipping and headroom warnings.
- Reference track comparison and visual mix analysis in musical terms.

**Candidate mastering assistance:**
- Dedicated workspace with intuitive tonal balance (warm/bright), dynamics (natural/controlled), stereo width, punch and loudness controls.
- Reuse existing native EQ, compression, limiting and other DSP where suitable.
- LUFS and true peak measurement, level-matched before/after audition, export presets and final quality checks.

**Design principles:** Assistance rather than forced processing; editable and reversible changes; plain musical terminology; conventional controls available; preserve creative intent. Investigate offline conventional DSP and analysis first, without requiring internet, AI services or paid dependencies. Analysis should identify potential issues, not claim certainty about subjective mix quality.

**Open decisions:** Analysis methods, track role identification, automatic versus suggested adjustments, reference workflow, loudness targets, stereo/mono compatibility, mastering signal chain, UI layout, undo/persistence, performance, and acceptance criteria. Qualify algorithms against real songs and listening tests before promising results.

**Authority:** Owner requested documentation of this core objective. Sandbox approval only; detailed features and canonical promotion require review. No implementation authorization or change to the current instrument development sequence.

### IDEA-008 — SoundFont-derived drum buffers (2026-12-16)

**Status:** APPROVED (sandbox design direction)  
**Target:** Drum Master V2; exact release number not assigned here.

**Objective:** Expand drum sound choices using percussion SoundFonts without replacing the existing sample-based drum engine or distributing extracted WAV sample libraries.

**Design direction:**
- Retain ordinary WAV sample support and allow SF2 percussion kits as an additional source, including mixing WAV and SF2-derived instruments within a kit.
- On kit or instrument selection, render individual percussion notes and velocity layers into temporary PCM audio buffers in RAM using SoundFont synthesis. Render on a background worker, not in the real-time audio callback; use prepared buffers for normal drum playback.
- Reuse the existing drum lane playback, independent volume/pan, EQ, effects, metering and routing. No separate persistent SoundFont synthesizer per lane is required by this design.
- Do not create standalone WAV sample files or persistent extracted sample libraries. Normal musical recording and mix export remain available.
- Save source SF2 reference, bank/preset, MIDI note and rendering configuration in project data; regenerate buffers on reopen.
- Investigate reuse of DSA's existing external FluidSynth rendering utility and SimpleDAW's existing SoundFont engine before selecting implementation. DSA's separated percussion catalogs are candidate sources; direct code reuse has not been audited.
- Initial candidate: three velocity layers (soft/medium/hard), with intermediate gain scaling. Exact velocities and layer transition behavior remain open.
- Consider reuse for default-kit audition in IDEA-006, without modifying the current project.

**Licensing rationale:** Owner recalls that the selected SoundFonts permit use, modification and redistribution; the earlier unresolved concern was redistribution of individual extracted WAV samples. RAM-only rendering for musical playback avoids distributing those extracted files. Retain source notices and verify exact applicable license terms and bundled assets before release; this is not a definitive legal determination.

**Engineering review:** Validate rendering fidelity, velocity response, decay and release tails, hi-hat choking, sample rate handling, memory/load time, safe buffer replacement, missing source recovery, project persistence, and existing drum engine compatibility. Establish whether native rendering can reuse existing dependencies. Test independent lane processing and normal mix export. No performance figures or direct reuse are yet verified.

**Authority:** Approved for future Drum Master V2 specification promotion only. No implementation authorization, canonical spec changes or changes to active development branches.

### IDEA-009 — Advanced Audio Export (2026-12-17)

**Status:** APPROVED design direction; implementation not authorized.
**Target:** v0.59.0 planned placeholder, replacing the Finished Song Export scope.

- Consolidate existing WAV export into File > Export Audio; support WAV and MP3. Reuse existing rendering and selection mechanisms.
- Independent optional filters: selected tracks, selected clips, time window. Combine by intersection; none means entire project. Disable unavailable filters and report empty intersections.
- Honor existing mute/solo (including clips, drum lanes and bus audition as applicable); selection never overrides mixer state. Render audio, MIDI instruments and drums to audio with applicable clip, track, automation, FX bus and Master processing. Exclude metronome and live input.
- Combined mix by default; individual track and individual clip files as additional modes. Preserve relative timing and gaps. Project/track export starts at project beginning; selected clips start at first included clip; explicit window overrides range. Individual track files share a common start for alignment. Exact individual clip naming/range details to be reviewed.
- Range limits source material, not output duration. Include resulting instrument releases, drum decays and effect tails even beyond an explicit window. Automatic tail detection proposed; threshold, hold time, maximum duration and handling of persistent output require engineering review. Consider pre-roll for correct state at window start without exporting preceding material.
- Preserve project state; offline render where supported, progress/cancel, safe output file handling. Proposed defaults/options: WAV 16/24/32-bit float (24-bit default), project sample rate with 44.1/48 kHz options, MP3 320 kbps CBR, stereo default with optional mono, clipping warning without automatic gain change, remembered export folder and project/track/clip-derived filenames. These UI/format details remain subject to final design review.
- Audit existing Tracktion render path and LAME integration, dependency licensing and AppImage packaging. Shared nonlinear bus/Master processing on individually rendered stems may prevent exact reconstruction of the combined mix; document and qualify behavior.
- Native MIDI file export deferred. Dry export not included in initial scope; normalization, loudness targets and mastering controls deferred. No code changes or build authorization.

### IDEA-010 — Drum Master live MIDI recording (2026-12-21)

**Status:** APPROVED future design direction; explicitly deferred from v0.36.x alpha by owner.
**Target:** v0.51.0 Drum Master V2 planned placeholder.

- Provide computer keyboard drum performance, with number keys and a second key row as candidate mapping for up to 16 lanes. Single-lane overdubbing uses the same interface. Exact mapping, velocity default and focus/shortcut handling remain design decisions.
- Common timestamped channel-10 MIDI input path for keyboard, physical MIDI controllers and future VMI DruMidi; reuse lane note assignments and existing drum playback.
- Candidate initial scope: Drum Master arm, live monitoring, normal recording/count-in, additive overdub, loop recording, undo and existing Pattern Editor editing. Advanced takes/punch and configurable mapping/velocity controls require separate review.
- Preliminary source audit on v0.36.0-final-refinements: src/DrumMaster.h sampler processes channel-10 note events at sample offsets, but existing audition uses an atomic Boolean and full velocity, unsuitable for timestamped rapid-hit capture. src/DrumInspector.inc auditionLane is gated by ordinaryTransport. src/MainGui.inc setTrackInputArmed relies on enabled assigned Tracktion inputs. src/AudioPunch.inc provides ordinary MIDI overdub infrastructure. Existing Drum Master clips and Pattern Editor are reuse candidates.
- Feasibility gate: verify native Tracktion input/recording integration with protected Drum Master, live routing to lanes, timing, loop boundaries, undo/persistence and regression of ordinary recording. No compilation or runtime verification performed in preliminary audit.
- Owner elected to preserve alpha stabilization scope rather than introduce this integration now. No code or build authorization.

## Promotion log

Append a dated entry when an approved idea is transferred into canonical specifications, with the idea ID, target spec and section, PR/commit, and any outstanding implementation authorization. Then update the phase index and lifecycle table above.

- **IDEA-005:** Promoted to WF2-RP01 on draft PR #33. Configurable default folders also move into WF2. Automatic project folder creation and media management stay in WF4.
