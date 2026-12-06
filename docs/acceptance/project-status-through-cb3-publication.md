# Historical project status through CB3 publication

Snapshot of the status at `979560c`. See [current status](../../PROJECT_STATUS.md) for later decisions.

## v0.26.4 — WF3B Corrective Build 3

The owner passed CB2 R01–R07 and used SoundFont, guitar amplifiers and effects together in a recording. CB3 addresses R08 category retention and adds dynamic patch preparation. WF3B remains open pending owner acceptance. [CB3 retest](../testing/wf3b-cb3.md) · [Verified CB3 Linux download](https://raw.githubusercontent.com/mlzion/SimpleDAW/472a2d0d04df9626112b6e190d52278c6088e8ce/SimpleDAW-v0.26.4-Linux-x86_64-WF3B-CB3.zip)

## v0.26.4 — WF3B Corrective Build 2

The owner passed CB1 R02–R05 and R07 on f137a10. R01 and R06 were partial. CB2 application revision 8998630bf1545a7438ee9511d7142df32dcc7e4d passed all 26 Ubuntu 22.04 regressions, verified layout at 1920×1080, and passed packaged SoundFont and RAT smoke checks. WF3B awaits CB2 and SF01–SF11 owner retest. Whole-bank loading remains in use. The count-in investigation and physical-device qualification remain open. [CB1 owner results](../testing/wf3b-cb1.md#owner-results-on-f137a10) · [CB2 retest](../testing/wf3b-cb2.md) · [Verified GitHub download](https://raw.githubusercontent.com/mlzion/SimpleDAW/84bd86c24ab3369d3128d6aea9b371750b2d0f43/SimpleDAW-v0.26.4-Linux-x86_64-WF3B-CB2.zip)

## v0.26.4 — WF3B Corrective Build 1

The owner suspended initial WF3B acceptance. CB1 application revision `f137a1091475300acc994b015e2aa78109833e89` passed R01–R07 in the hosted GUI-to-engine test and all 26 Ubuntu 22.04 regressions. The packaged AppImage passed SoundFont and RAT checks. WF3B awaits owner retest. Physical device qualification and the intermittent hosted count-in discrepancy remain open. [CB1 acceptance record](../testing/wf3b-cb1.md) · [GitHub acceptance ZIP](https://raw.githubusercontent.com/mlzion/SimpleDAW/907b8fcc66a49ef891997857ba289f123394e908/SimpleDAW-v0.26.4-Linux-x86_64-WF3B-CB1.zip) · [Initial WF3B evidence](../testing/wf3b-soundfont-player.md)

## WF3C MIDI Performance and Expression Editing

The owner approved the design direction for Piano Roll Notes and Expression views and controller recording while notes play. Schedule WF3C after dedicated Four Oscillator development and before VST3 hosting. Detailed recording and editing rules require further approval. [Master Design](../specifications/wf3-soundfont-player.md#wf3c-midi-performance-and-expression-editing) · [Development plan](../tasks/wf3-development-plan.md)

## v0.26.4 — WF3A SoundFont qualification

The owner moved WF3 ahead of WF5D. WF3A covers engine and library qualification, a headless prototype and auditions for owner review. WF3B has since been authorized. External VST3, NAM, remaining stomp boxes and the Four Oscillator editor revision are deferred. [WF3A results](../../research/wf3a/README.md) · [Approved design](../specifications/wf3-soundfont-player.md)

## v0.26.4 — WF5C6B1 accepted

The owner passed R01–R10 on `95f3420c7c0ac55c043f542da295f6d71fbba132`. Retain RAT-Style Distortion. The owner heard no significant tonal improvement over the existing effects and deferred the remaining classic stomp boxes. The original application, corresponding source, test logs and hashes are preserved. The hosted count-in callback discrepancy remains monitored. [Acceptance and artifacts](../testing/wf5c6b1-rat-pilot.md#final-owner-acceptance--r01r10-pass)


## v0.26.4 — WF5C6A classic stomp box research

WF5C6A qualified classic stomp box models on a separate research branch. The owner selected RAT for the WF5C6B1 pilot after finding the tonal differences subtle. The circuit, licensing and extraction audit proposes adjustable TS808- and RAT-inspired first candidates and independent plans for the other seven targets. The Linux harness and CC0 auditions are available for owner review. Production changes require separate WF5C6B authorization. [Research report and proposal](../research/wf5c6a-classic-stomp-boxes.md) · [Verified GitHub ZIP](https://raw.githubusercontent.com/mlzion/SimpleDAW/dca187c3d87c7ccbd6cb7b1c4c78ee80f45ef25c/SimpleDAW-v0.26.4-WF5C6A-Stomp-Box-Research.zip)

## v0.26.4 — WF5C5 native modulation and sync

Six native modulation effects and Free/Sync tempo control share the accepted insert infrastructure. All five native amps carry forward from the accepted WF5C3 baseline. Application `47641b9516a3550e0e7bed20e159a62391f55534` passed all 23 Linux tests, packaged X11 and software ALSA output and duplex. The owner passed M01–M10 and rated all six effects Good and useful. [Effect report and acceptance](../testing/wf5c5-modulation.md) · [Verified GitHub bundle](https://raw.githubusercontent.com/mlzion/SimpleDAW/74d87965c95417948b66c09d4d7760badc59f6f8/SimpleDAW-v0.26.4-Linux-x86_64-WF5C5-Modulation-and-Sync.zip)

## v0.26.4 — WF5C4 NAM A2 research

The owner accepted the WF5C4 feasibility research and deferred NAM Player and parametric neural modeling indefinitely. Preserve the complete research and favor continuously adjustable effects. [Feasibility report](../research/wf5c4-nam-a2.md)

## v0.26.4 — WF5C3 amplifier completion

Five native amps share one cabinet system. The production build retires the temporary B processing and explicitly handles old B projects and presets. New Plexi inserts default to the captured Marshall 1960AX. The remaining amp models use behaviorally distinct DSP. Application `8f4e78546ba4e22ce4b2eba45ad18e05fe22a881` passed 22 Linux tests, packaged X11 and software ALSA. The owner accepted AC01–AC10, with all five native amplifiers retained. [Amp report and checklist](../testing/wf5c3-amplifiers.md) · [Verified GitHub bundle](https://raw.githubusercontent.com/mlzion/SimpleDAW/1ee5f568016a616c76fe1971f94d3081c2186e4a/SimpleDAW-v0.26.4-Linux-x86_64-WF5C3-Amplifier-Completion.zip)

## v0.26.4 — WF5C2 amplifier and drive comparison

American Clean is accepted on `794870ed749937c59afdf34ae2e526e44067d694`. All live-tested functions passed. Owner acceptance uses Codex verification for user IR loading and offline export. WF5C2 compares native British Plexi and Airwindows LeadAmp preamp through the same cabinet and adds temporary B paths for three drive effects. Linux candidate `e6d6189cb945f9aa07c813da2b92a71cd4a30873` passed 22 automated checks, packaged X11 and software ALSA verification. The owner accepted all ten live checks, preferred the native Plexi and chose native JUCE production DSP. [Acceptance, DSP and scope](../testing/wf5c2-comparison.md) · [Verified GitHub bundle](https://raw.githubusercontent.com/mlzion/SimpleDAW/11c5829f3e92148b68e34f7984dd5b5bd8e3307d/SimpleDAW-v0.26.4-Linux-x86_64-WF5C2-DSP-Comparison.zip)

## v0.26.4 — WF5C American Clean and cabinet pilot

The owner accepted the WF5B closeout and WF5C research from draft PR #40 and authorized the American Clean and shared cabinet pilot. Linux candidate `794870e` passed 21 CTests, packaged X11 and software ALSA verification. The other four amplifier targets moved through the follow-on WF5C2 and WF5C3 work. [Pilot scope and acceptance](../testing/wf5c-pilot.md) · [Verified GitHub bundle](https://raw.githubusercontent.com/mlzion/SimpleDAW/bc7f52ee464721c338012cd8be959fcb8578b363/SimpleDAW-v0.26.4-Linux-x86_64-WF5C-American-Clean-Pilot.zip) · [Research basis](../research/wf5c-amplifier-research.md)

## v0.26.4 — WF5B closed and WF5C research

WF5B is accepted on `0b459513e44e72f372efd93b1191e6000560cf3b`. Combined Batch 3/4 passed 12/12 and the owner accepted all twelve effects with no corrective build. Effect copy and paste remain available. WF5C amplifier and cabinet research is ready for owner review. Production integration awaits separate authorization. [Final WF5B acceptance](../testing/wf5b-combined-3-4.md#final-owner-result--1212-pass) · [WF5C research and plan](../research/wf5c-amplifier-research.md)

## v0.26.4 — WF5B Combined Batch 3/4

The owner authorized one development and live acceptance cycle for Delay, Chorus, Clean Boost, Soft Overdrive, Mid-Boost Overdrive, Hard Distortion and Fuzz. Batch 2 commit `cf1933aefd0775cabdb643c21767d4240890e85b` is the accepted baseline. Individual effect copy and paste carry forward. Gate Hold, WF3, optional effects, amplifiers and external VST3 work remain deferred. [Implementation plan](../tasks/wf5b-native-effects-plan.md#combined-batch-34) · Candidate `0b45951` passed all 20 Linux CTests, packaged X11 and software ALSA checks. [Combined verification and acceptance](../testing/wf5b-combined-3-4.md) · [GitHub acceptance bundle](https://raw.githubusercontent.com/mlzion/SimpleDAW/85ab2141e21224531b7c00c80573fd933ca22516/SimpleDAW-v0.26.4-Linux-x86_64-WF5B-Combined-Batch3-4.zip)

## v0.26.4 — WF5B Batch 2

Native Parametric EQ, Limiter and Noise Gate use the existing shared insert editor. Linux baseline `cf1933a` passed 14/14 live owner checks. It also passed all 19 CTests, packaged X11 verification and separate ALSA output and duplex checks. WF3 and the other deferred requirements carry forward. [Plan](../tasks/wf5b-native-effects-plan.md#batch-2-implementation) · [Verification and owner checklist](../testing/wf5b-batch2.md) · [GitHub acceptance bundle](https://raw.githubusercontent.com/mlzion/SimpleDAW/d6cb29d92f53a420c1ec5f079b5a47a4cd950c22/SimpleDAW-v0.26.4-Linux-x86_64-WF5B-Batch2.zip)

## v0.26.4 — WF5B TC1

CB1 owner retest on `ec7a0e5` recorded 10/11 PASS. REG03 was the transport exception. TC1 build `8acd05e` corrects the transport start and count-in paths. All 18 Linux CTests and packaged X11 verification passed. WF3 and the existing outstanding requirements carry forward. The owner passed TC01–TC11 on `8acd05e68b3c368893f90d63fecba94d6305ed9d`, the new accepted application baseline. W21, W24 and REG03 are closed as functionally accepted on Linux. The owner authorized Batch 2 native EQ, Limiter and Noise Gate. [CB1 owner result](../testing/wf5b-batch1-cb1.md#owner-result--1011-pass) · [TC1 verification and owner checklist](../testing/wf5b-tc1.md) · [GitHub acceptance bundle](https://raw.githubusercontent.com/mlzion/SimpleDAW/68241166baf139ab59a51c65e0c73f451fa3ae98/SimpleDAW-v0.26.4-Linux-x86_64-WF5B-TC1.zip)

## v0.26.4 — WF5B Batch 1 CB1

The original Batch 1 build `002f3db` passed 16/16 live owner checks. CB1 build `ec7a0e5` refines the shared parameter controls, header, bypass presentation and Inspector meter. All 18 Linux CTests and packaged X11 verification passed. The intermittent hosted count-in result was reproduced on both builds. CB1 GUI and effects were accepted. REG03 is tracked in TC1. W21, W24, WF3 and existing outstanding requirements carry forward. [Original acceptance](../testing/wf5b-batch1.md#original-owner-acceptance--1616-pass) · [CB1 retest](../testing/wf5b-batch1-cb1.md) · [GitHub acceptance bundle](https://raw.githubusercontent.com/mlzion/SimpleDAW/3d87a1237a22c7d28bfb3718d4b497709e61b210/SimpleDAW-v0.26.4-Linux-x86_64-WF5B-Batch1-CB1.zip)

## v0.26.4 — WF5B Batch 1 original owner acceptance

The owner accepted WF5A and approved the native-first roadmap and standardized Effects Editor design. Compressor and Reverb are the first live acceptance batch. Five gain and drive effects are in the WF5B inventory. WF5C plans five amplifier sound targets and a common independently selectable cabinet IR system, with external VST3 support next. The owner authorized Batch 1 and approved vertical controls, functional presets and global metering. Batch 1 implements these for Compressor and Reverb, with Inspector and track meter refinements. The Ubuntu 22.04 x86-64 candidate at `002f3db` passed all 18 Linux CTests and packaged X11 verification. The AppImage and matching source archive were checksum-verified. The owner accepted all 16 live checks on this build. Windows CI remains separately gated. W21, W24, WF3 and existing deferred items carry forward. PRs #33 and #34 remain open and unmerged. [Master Design](../specifications/effects-and-instruments-supplement-2026-11-21.md#wf5b-and-wf5c-master-design-amendment) · [WF5B plan](../tasks/wf5b-native-effects-plan.md) · [Batch 1 acceptance checklist](../testing/wf5b-batch1.md) · [GitHub acceptance bundle](https://raw.githubusercontent.com/mlzion/SimpleDAW/04cb268d3c8400a39d6c6c77e7d31431c4e6cc5b/SimpleDAW-v0.26.4-Linux-x86_64-WF5B-Batch1.zip)

## v0.26.4 — WF5A research accepted

WF5A recommends retaining native DSP as the default and qualifying one private, headless ySFX pilot after owner authorization. The isolated Linux harness built the pinned runtime, measured 1,440 gain configurations, and exercised mixed effects, Bostone and Tale MIDI. Plexi's cross-rate IR path and real-time file loading require adaptation. Four Oscillator and the deferred WF3 SoundFont path remain the instrument baseline. Hardware callback qualification, Windows x64 verification, library promotion and production integration remain open. [WF5A report](../research/wf5a-runtime-qualification.md) · [Harness and results](../../research/wf5a/README.md)

## v0.26.4 — WF4 owner acceptance closed

Build `e7ec4ca` was the accepted WF4 application baseline. The owner passed W22–W32 and approved deferring W21 to the next WF phase. W26 passed. The secondary SSD mounting issue is external to SimpleDAW. W24 passed functional acceptance and carries forward an engine-timed handoff improvement. The accepted build passed 18 Linux CTests and packaged native X11 verification. PR #33 remains open, draft and unmerged. [Acceptance record](../testing/wf4.md) · [Next WF phase](https://github.com/mlzion/SimpleDAW/blob/979560c/docs/specifications/README.md#next-wf-phase) · [Draft PR #33](https://github.com/mlzion/SimpleDAW/pull/33)

## v0.26.4 — WF2 accepted

The owner accepted WF2 CB1 build `55e2c9d`, including W11 MIDI Synth discovery and W15 track heights. The original `f2cd4da` live run recorded 33/35 PASS. The corrective retest closed both failures, with no outstanding owner-reported failures. W08–W16, Recent Projects, default folders and the user drum library are accepted. The Four Oscillator and SoundFonts folder preference remain in the baseline. The SoundFont renderer, chooser and instrument interface move to WF3. The WF2 closeout prepared the WF4 handoff. [Acceptance records and checksums](../testing/wf2.md#wf2-cb1-acceptance-closeout) · [WF4 handoff](https://github.com/mlzion/SimpleDAW/blob/979560c/docs/specifications/README.md#wf4-handoff)

## v0.26.4 — WF1B accepted

The owner accepted W01–W07 on WF1B CB1 build `63e0d7e`. The original candidate `4a3988d` passed 26/27 owner live checks. CB1 resolved the functional W03 failure. The owner accepted flashing and a white border on selected tracks and clips regardless of Inspector or editor activity, and a faint, steady border on contextual parents. The accepted Drum Draw delay remains in the baseline. CB1 previously passed 18/18 Linux CTests and packaged X11 verification. Draft PR #33 stays open and unmerged. [Acceptance, artifact and source](../testing/wf1b.md#wf1b-cb1-acceptance-closeout)

The accepted WF1B source and carry-forward items are recorded in the current development plan. [Development plan](https://github.com/mlzion/SimpleDAW/blob/979560c/docs/specifications/README.md#current-development-plan--wf1b-to-wf2)

## v0.26.4 — WF1A CB1 accepted

Owner acceptance of the initial WF1A build recorded 21/24 passes, with B03 stereo input selection and E04 ALSA startup reliability failing, and E02 Linux VST3 deferred. CB1 adds crash-resistant Linux audio startup, parallel mono/stereo capture routes and the Piano Roll label correction in draft PR #33. The Linux candidate at `86e831f` passed 18/18 CTests, software audio recovery and native JACK recording and playback, and packaged native X11 regression checks. The owner passed R01–R09 and R11, with R10 N/A because the crash did not recur. JACK and the default PipeWire ALSA device passed, including mono/stereo recording and restart. Direct ALSA hardware and the original crash cause remain unqualified. The complete WF0 audit and W01–W29 register are requested. [CB1 acceptance and retest](../testing/wf1a-cb1.md) · [Draft PR #33](https://github.com/mlzion/SimpleDAW/pull/33)

## v0.26.4 — WF1A integration foundation

WF1A combines accepted MD0, the existing v0.26.3 direct gestures with permanent UAT, and the Linux L0 CB2 corrections. Draft PR #33 awaits owner live acceptance. The candidate at `9a211f4` passed 18/18 Linux CTests, native X11 editing and chooser checks, offline X11 and Weston/XWayland packaging checks, and JACK dummy recording/playback. The ALSA crash did not reproduce with software PCMs on CB2 or WF1A. Owner hardware verification remains open. [Draft PR #33](https://github.com/mlzion/SimpleDAW/pull/33). WF1B and new W01–W29 implementation require separate authorization. [Integration and owner checklist](../testing/wf1a-integration.md) · [ALSA diagnostic](../testing/wf1a-alsa-diagnostic.md) · [Workflow register](../WORKFLOW_IMPROVEMENT_LOG.md)

## v0.25.1 — Master Drum Track MD0 — ACCEPTED

The owner passed all scheduled Windows live tests and corrective retests, including D63-R9 through R12. The integrated audio render verified D44. All 17 Linux x64 Release and all 17 Windows x64 Release `/MD` CTests passed on accepted commit `25ff152ffbd918ef9eba710939a4cf40730efff8`. Windows verification covered executable version, runtime imports, isolated startup and shutdown, and ZIP contents including matching source and all ten drum WAVs. [Windows run](https://github.com/mlzion/SimpleDAW/actions/runs/45701407785) · [Accepted ZIP](https://github.com/mlzion/SimpleDAW/actions/runs/45701407785/artifacts/15063758284)

[PR #27](https://github.com/mlzion/SimpleDAW/pull/27) merged into `main` at `ba3e4acdd6183a36b7f471d9457cdffc63fde13a`. The merge tree matches the accepted commit. The final controls and the remaining MD1 and Drum Mixer boundaries are documented in the acceptance record and phase plan. [MD0 acceptance](../testing/md0-drum-master.md#final-acceptance) · [Development plan](https://github.com/mlzion/SimpleDAW/blob/979560c/docs/specifications/README.md#md0-master-drum-track--accepted-and-merged)

## Deferred integration — MX0 Mixer Foundation

MX0 remains separately scoped after MD0. The Mixer Foundation remains on `feature/mixer-mx0` in draft PR #28. Its reported Linux results apply to the MX0 branch. Integration with the accepted MD0 baseline, Windows x64 `/MD` CI, and live acceptance are pending separate authorization. [Mixer Foundation PR #28](https://github.com/mlzion/SimpleDAW/pull/28)

MX1 retains FX return routing. MX2 retains Drum Mixer lane expansion. MD1 retains Master Drum Track live recording and monitoring. Experimental Context UI CUI0/CUI1 remains on its separate draft PR #29. [Development plan and scope boundaries](https://github.com/mlzion/SimpleDAW/blob/979560c/docs/specifications/README.md#next-integration--mx0-mixer-foundation)

## Historical release — v0.24.1 Piano Roll P0

The historical sections describe each milestone at the time of its acceptance or review. For the current toolbar requirements, see the [UAT matrix](../architecture.md#universal-actions-toolbar).

This release integrates the reusable editor from foundation commit `6486a5f`. MIDI clips open by double-click in the slide-up area shared with E1. The active editor owns UAT commands, with independent Timeline and Track selections. Note Duplicate, right-drag velocity, and remembered draw velocity are included. Note edits use Tracktion's Edit UndoManager and propagate across linked MIDI clips. Audition uses the current effective clip channel and existing instrument path. Track-owned MIDI routing remains deferred. [Editing and acceptance notes](../research/piano-roll-p0.md)

**Accepted baseline `73b9554`.** Linux and Windows x64 Release `/MD` passed 14/14 CTests. Windows live acceptance P01–P12 passed, as reported by the owner. [Windows run](https://github.com/mlzion/SimpleDAW/actions/runs/45196843591) · [Baseline ZIP](https://github.com/mlzion/SimpleDAW/actions/runs/45196843591/artifacts/14829881549)

**Final acceptance `885631e`.** All 14 Windows x64 Release `/MD` CTests passed. Runtime dependency verification, isolated startup, and ZIP integrity checks passed. The owner reported F01–F05 live checks passed, with no outstanding acceptance defects. Debian 13 x64 Release (GCC 14, `-O1`, Xvfb) passed 14/14 CTests, with three additional passes each for Piano Roll and E1. [Final Windows run](https://github.com/mlzion/SimpleDAW/actions/runs/45291914568) · [Accepted ZIP](https://github.com/mlzion/SimpleDAW/actions/runs/45291914568/artifacts/14875361245) · [Acceptance record](../research/piano-roll-p0.md#acceptance)

[PR #24](https://github.com/mlzion/SimpleDAW/pull/24) merged into `main` at `05d2c37`. The application, tests, and build configuration match the accepted commit.

## Historical release — Inspector v0.23.1 and Effects Editor E1

Windows live acceptance is **COMPLETE**. The original R01–R12 cycle on `4475447` recorded 9 PASS, 2 PARTIAL and 1 FAIL. On final accepted commit `69359da16e7b327a09cd8c1c97054832987eac52`, all four focused retests passed: live MIDI note termination, Clip Mute indicators, MIDI clip color controls and legacy REPLACE overlap compatibility. Clip Gain Undo follows the intentional global Undo/Redo restriction during playback and recording. No acceptance defects remain. [Acceptance record](../testing/v0.23.1-live-test.md)

PR #20 integrated Inspector and E1 into `main` in merge commit `8d9c7e796e166246549fea0773f2c163b1705dee`. The merge reconciles documentation with the approved MIDI-routing amendment. The application, tests and build configuration match the accepted commit. PR #21 is superseded by this integration. [Inspector PR #20](https://github.com/mlzion/SimpleDAW/pull/20) · [Effects Editor PR #21](https://github.com/mlzion/SimpleDAW/pull/21)

On the accepted commit, Windows x64 Release `/MD` passed 13/13 CTests, runtime dependency verification and isolated startup. Debian 13 x64 Release with Clang 19 and Xvfb passed 13/13 CTests. [Windows workflow run](https://github.com/mlzion/SimpleDAW/actions/runs/45129466466) · [Acceptance ZIP and matching source](https://github.com/mlzion/SimpleDAW/actions/runs/45129466466/artifacts/14797247592)

The original Piano Roll P0 foundation remains on `feature/piano-roll-p0` at `6486a5f`. MIDI track routing, channel controls, lossless multichannel import and project migration await separate implementation authorization. Pattern Editor, Master Drum Track, Automation Editor, Bus 1/Bus 2, Mixer, clip time-stretch and parent/child routing remain deferred. [Piano Roll P0 branch](https://github.com/mlzion/SimpleDAW/tree/feature/piano-roll-p0) · [Phase plan](../specifications/README.md)

## MIDI track routing amendment

The approved design moves MIDI channel selection to tracks, retains Arm and Monitor, and specifies lossless import and saved-project compatibility. Inspector and Piano Roll branch conflicts and the Setup enumeration path were reviewed by static inspection. Windows builds, live USB controller discovery and hot-plug behavior remain unverified for this amendment. [Master Specification amendment](../specifications/midi-track-routing.md) · [Code inspection](../research/midi-track-routing-review.md)

## Windows build policy

Windows x64 development, acceptance and distribution use `/MD`. The acceptance workflow contains one `/MD` job and runs only by explicit, authorized manual dispatch. `/MT` remains available for requested local diagnostics. The source package, notices and separately installed Microsoft runtime requirements continue to apply. The policy branch passed all five CTests on local Linux, including Effects Foundation E0, and static checks of workflow triggers and package contents. Windows CI was not run for this update. [Build policy](../build/windows-build-policy.md) · [Diagnostic commands](../msvc-dynamic-runtime.md#requested-mt-diagnostics)

## Historical release — v0.22.1 Universal Actions Toolbar

v0.22.1 replaces the Edit toolbar with the permanent EDIT, MOVE, SIZE and MODIFY groups. Timeline and Tracks have independent mouse selections and visible focus. Inspector and read-only Effects can take focus. Single-clip Copy, Paste and Delete use Tracktion clipboard and undo operations. Windows x64 CI for `ccc2153` passed all four CTests on /MD and /MT, including the new `universal_actions` suite and the three v0.21 regression suites. Both builds passed version, runtime-import and isolated startup checks. The /MD artifact includes the executable and corresponding source. [Windows CI](https://github.com/mlzion/SimpleDAW/actions/runs/44856382800) · [Windows x64 artifact](https://github.com/mlzion/SimpleDAW/actions/runs/44856382800/artifacts/14688326869)

User-reported Windows live acceptance is complete with 45 PASS, 0 PARTIAL, 0 FAIL and 0 UNTESTED across the grouped acceptance checks. The record identifies individual checklist subconditions that were not independently verified. Editing the boundaries of an existing ruler time selection remains a carry-forward usability item. CREATE, MOVE, SIZE, SPLIT, TRIM and reserved positions are disabled. Advanced multiselection edits, unfinished editor functionality and recording/take changes are deferred. [Architecture and action availability](../architecture.md#universal-actions-toolbar) · [Windows live acceptance record](../testing/v0.22.1-live-test.md)

## Historical release — v0.22.2 accepted Windows baseline

PR #10 implements the PR #12 simplification. Timeline groups retain Cut, Copy, Paste, Delete and Move. SIZE requires a single Timeline clip, and MODIFY remains disabled. Horizontal MOVE and single-clip SIZE use 10 ms with Snap Off. Tracks use single selection, confirmed Delete and one-row reorder. UAT COPY/PASTE duplicates the complete track below the current selection. Inspector COPY SETTINGS / APPLY SETTINGS transfers selective mixer, effect and output settings while preserving destination automation and recording inputs. [Task sheet](../tasks/v0.22.2-first-task-sheet.md) · [Architecture](../architecture.md#universal-actions-toolbar)

The owner accepted `f1b872b3880abff19679458132e8574eddb5097c` on Windows. R1–R4 and audio playback passed. Live MIDI playback is deferred until MIDI file import is implemented. Windows x64 `/MD` and `/MT` each passed four CTests, version verification, runtime-import inspection and isolated startup. The GitHub Actions Node.js 20 deprecation warning is nonblocking maintenance. The v0.22.2 acceptance applies to this tested commit. Windows integration verification for the combined v0.22.2 and Effects Foundation E0 tree remains pending. Windows x64 `/MD` is the standard build and distribution runtime. [Acceptance record](../testing/v0.22.2-live-test.md) · [Windows CI](https://github.com/mlzion/SimpleDAW/actions/runs/44961160114) · [Build policy](../build/windows-build-policy.md)

### Targeted UAT rework

R1 shares the 24-track limit between Insert and Paste and reveals newly pasted rows. R3 keeps independent selections and derives highlights and Inspector context from focus. R2 enforces a 1/16-bar minimum for SIZE shrink in musical beats, with the original start meter and extension allowed for existing short clips. R4 persists fixed Audio/MIDI track types and rejects incompatible placement atomically. Untyped homogeneous tracks are inferred, and mixed legacy tracks are reported with their clips preserved.

All four CTests passed in a local Linux build with pinned JUCE and Tracktion. The cases cover track 24 and its persistence, focus and selection, size boundaries across tempo changes, compatible and incompatible Paste/Move/drag, Undo/Redo, and legacy track typing. Track renaming and compact number/type labels are deferred to v0.23. Preferred labels are `1A Track 1`, `2A Track 2` and `3M Track 3`. Preserve existing user-defined track names when implementing the format. MIDI file import and live MIDI playback verification remain pending. [Rework task sheet](../tasks/v0.22.2-uat-rework-task-sheet.md) · [Acceptance checklist](../testing/v0.22.2-live-test.md)

## Historical milestone — v0.21 Main GUI Foundation

Phase 1 audio engine and repository documentation have merged into main. The v0.21 Main GUI Foundation merged in PR #3 after user-reported Windows live acceptance (2026-11-20), with documented deferrals. [Phase 1 PR #1](https://github.com/mlzion/SimpleDAW/pull/1) · [Repository documentation PR #2](https://github.com/mlzion/SimpleDAW/pull/2)

The JUCE window adds a two-row transport, a shared track-list and arrangement view, and collapsible resizable Inspector and workspace panels. The view reads Tracktion's Edit and uses engine track, clip, metering and transport APIs. The shared row layout keeps vertical scrolling and MIN/MAX track heights synchronized. JUCE application properties persist panel sizes and visibility.

Both Audio Track and MIDI Track commands create Tracktion audio tracks, which support both kinds of clips. The MIDI label is a workflow distinction. Input arming and plugin setup remain accessible from Options and Insert. Project format and the source-paired Windows /MD distribution are carried forward. [Phase 1 architecture](../architecture.md) · [Windows distribution](../windows-download.md)

## Historical design snapshot — 2026-11-21

Clip GLUE, GROUP/UNGROUP, one-level Parent/Child Track hierarchy with audio parent buses and Track List drag/drop, and clip MIX/REPLACE overlap precedence/visual indicators are accepted **design only**, not implemented or tested. See [decision supplement](../specifications/clip-glue-group-parent-overlap-2026-11-21.md). This does not change open v0.22.2 implementation scope. No Windows CI or application testing was requested or run for this documentation update.

## Historical record — specification import and planning

PR #4 merged the [specification and phase-plan index](../specifications/README.md) and three original PDFs. The import verified SHA-256 hashes and visually inspected all 14 pages. The phase plan is Draft 0.1. Its phase identifiers differ from the earlier audio-engine Phase 1. Pending design decisions remain listed in the index. [Planning PR #4](https://github.com/mlzion/SimpleDAW/pull/4) · [Historical project status](https://github.com/mlzion/SimpleDAW/blob/2987bf4/PROJECT_STATUS.md)

## Historical record — PR #3 corrections

Physical inputs retain independent track destinations. The assignment menu and temporary channel badges read Tracktion's enabled state. Timeline moves and ranges preview during drags, recording thumbnails use Tracktion's live cache, and finalized media can draw from its source while a playback proxy is unavailable. Both audio import commands use the snapped edit cursor.

Missing WAV sources remain in the Edit with relink and confirmed delete actions. New, Open and Exit prompt for unsaved edits. The read-only Effects workspace shows the selected track's actual chain. Missing external plugins remain in the project and are reported on open. [Live retest checksheet](../testing/v0.21-live-test.md)

The audio monitoring report exposes the active device, buffer, reported delays, monitor routing and plugin latency without changing engine behavior. The driver/interface and physical loopback have yet to be measured. [Monitoring investigation](../testing/v0.21-monitoring.md)

The `project()` version in `CMakeLists.txt` supplies the application and Windows properties. A zero patch on a three-part version is omitted from the title and release names. CMake generates the executable path and artifact name for CI. For v0.21, the executable is `SimpleDAW-v0.21.exe` and GitHub supplies `SimpleDAW-v0.21-Windows-x64.zip`. [Windows download guide](../windows-download.md)

Removing an input destination now requests Tracktion's graph update explicitly, including when another track still uses the input. Existing audio assignments can be removed during playback. Space and Delete are window shortcuts that act on key-down and respect text focus. Delete uses the existing item action first, or clears the ruler range and loop markers when no item is selected. [Final live acceptance checks](../testing/v0.21-live-test.md)

## Historical verification — v0.21

The final correction workflow at `53425ec` passed all three Windows x64 CTests, version properties, PE import inspection, and isolated startup for `/MD` and `/MT`. The correction tests cover hosted input meter checks across route removal, Space transport dispatch, and Delete selection precedence, undo, and text protection. [Final correction CI](https://github.com/mlzion/SimpleDAW/actions/runs/44679304999) · [Current PR checks](https://github.com/mlzion/SimpleDAW/pull/3/checks)

The existing generated-audio CTest covers import, project reopen, reverb persistence and non-silent stereo export. The v0.21 GUI CTest covers component initialization, track creation and selection, transport seek and loop state, timeline zoom, MIDI item insertion, project reopen and panel settings. Windows CI runs these tests and also inspects PE imports and launches the packaged executable from an isolated directory. The correction CTest adds drag previews, snapped placement, dirty-state transitions, independent effects, unavailable plugin retention, missing-audio relinking, waveform reload and multiple recording targets on one hosted input. Consult the workflow result for the exact commit. [Windows workflow](https://github.com/mlzion/SimpleDAW/actions/workflows/windows.yml)

User-reported Windows 11 live acceptance completed on 2026-11-20: 43 functional checks passed, D03 and E01 partial, F03 MIDI hardware test not performed. C06 final punch capture passed, but its live waveform preview is misaligned and deferred to v0.22. The post-recording Save/Delete prompt is also proposed for v0.22. The tested build is probably workflow #49 (not locally verified). Hardware: HD USB Audio Device, Windows Audio Exclusive Mode, 48 kHz / 480 samples; actual round-trip latency was not measured. VST3 amp modelers and built-in reverb passed, exact plugin names unrecorded. See the updated live acceptance checksheet. [Live test checksheet](../testing/v0.21-live-test.md)

## Historical limitations — v0.21 accepted baseline

- Inspector content and Mixer, Piano Roll and Drum Editor content are placeholders. Effects shows the chain read-only. The read-only 1 and 2 input badges are temporary until Inspector routing is available. Drum Master processing is planned for v0.26.
- Duplicate remains disabled. Single-clip mouse dragging works within a lane while stopped. Complex looping, stretched media and overlapping takes can have simplified previews. Locating audio updates the selected clip source and matching take references.
- Save As creates a copy in the current folder so relative media paths still resolve. Source media remain in their original locations.
- Count-in is off or one bar. Punch and Loop share the ruler selection. If a range has not been selected or set in the project, Loop uses the arrangement length or at least one bar.
- VST3 scans run in-process and WAV export waits synchronously. The distributed build uses the system Microsoft x64 v14 runtime. The optional ASIO build remains separate. [Feasibility notes](../feasibility.md) · [Licensing](../licensing.md)

## Historical branch record — Effects Foundation E0

The isolated effects branch adds a windowless CTest path for the pinned Tracktion Reverb and Compressor. Native plugin lists, parameters, bypass and Edit serialization supply the foundation. The Compressor serves as a second insert for chain verification. The proposed Inspector/Effects Editor contract retains eight user audio-effect slots per track and records the remaining decisions for E1. [E0 tests and integration contract](../testing/effects-foundation-e0.md)

Local Debian 13 x64 Release build with Clang 19 and Xvfb passed all five CTests: `project_round_trip`, `main_gui`, `gui_corrections`, `universal_actions` and `effects_foundation`. Windows CI has not been dispatched and live device acceptance is pending.

## Historical branch record — Effects Editor E1

The E1 feature branch adds a reusable slide-up editor for native Tracktion Reverb and Compressor. It binds to track and plugin IDs in the active Edit, edits native parameter state during playback, displays bypass, and closes on target deletion or project replacement. Reverb uses independent Wet and Dry levels. Inspector owns chain actions and will call the editor on an effect-row double-click. [Integration contract and acceptance checklist](../testing/effects-editor-e1.md)

The isolated E1 branch passed all six CTests on Debian 13 x64 Release with Clang 19 and Xvfb, including E0 and the new `effects_editor` suite. Five additional consecutive E1 runs passed. **PENDING** — Separately authorized integrated Windows x64 /MD build and live acceptance.
