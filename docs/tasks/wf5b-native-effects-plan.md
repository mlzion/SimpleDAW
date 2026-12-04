# WF5B Native Effects Library implementation plan

**Combined Batch 3/4 production authorized.** The approved visual direction and revised roadmap are recorded in the [Master Design amendment](../specifications/effects-and-instruments-supplement-2026-11-21.md#wf5b-and-wf5c-master-design-amendment). This task sheet records approved Batch 1 behavior and the later implementation batches, controls and acceptance criteria. The application baseline is `e7ec4ca`, with WF4 documentation at `e956f4c`. The review branch descends from WF5A solely to retain its documentation and evidence.

## Batch 1 · Standardized Compressor and Reverb editor

- Extract a reusable JUCE parameter control from the existing binding pattern. Separate presentation and unit conversion from the Tracktion/Undo binding. Keep the current slide-up panel, Inspector selection, track and plugin identity resolution, close behavior and workspace/UAT focus. Apply the style to Compressor and Reverb first.
- Start with a 28 logical-pixel-wide vertical bar, centered title above, and centered numerical readout/editor below. Use a hollow outlined rectangular handle inset within the bar, with colored fill from the minimum for unipolar values and from zero for bipolar values. Use the application palette, keyboard focus outlines and text status. Test scaling and minimum-height layout before locking spacing or colors. Repaint on changes only and use JUCE vector primitives.
- Drag, arrow keys, direct entry and double-click all use the same parameter mapping. Preserve existing default semantics and Group Undo behavior. Double-click resets to the native default in one transaction. Enter commits typed input once, Escape cancels, and valid focus-loss commits once. Parsing accepts plain numbers or the displayed unit, rejects invalid/nonfinite text, restores the last value on error and clamps finite out-of-range numbers. Preserve displayed special endpoints such as mute and infinity. Keep wheel editing disabled in this editor.
- Show ACTIVE and BYPASSED separately from unavailable controls. Retain editing of bypassed settings with muted fill and an explicit BYPASSED header. Use disabled styling only for unavailable interactions, including the current recording guard on bypass. Reuse the same bypass and preset placements throughout WF5B. Batch 1 includes a shared header selector, factory snapshots, user save/load across projects, modified indication and one Undo transaction for preset recall. Keep actual project values independent of preset availability.
- Reuse explicit-value refresh and existing Tracktion property mapping for Undo/Redo. Avoid rounding saved values on open or refresh. For EQ frequency use logarithmic position and Hz display, with parse/format round trips. For bipolar values, center zero and test extrema. Keep discrete switches such as Freeze keyboard-accessible with explicit Off/On labels.

| Existing control | Batch 1 readout and entry proposal |
| --- | --- |
| Compressor Threshold | −40 to 0 dB, 0.1 dB display, default −6 dB. Convert to/from native linear gain. |
| Compressor Ratio | Approximately 1.05:1 to ∞, default 2:1. Display two decimal places. Preserve the inverse-native mapping and the native infinity endpoint. |
| Compressor Attack and Release | 0.3–200 ms and 10–300 ms respectively, both default 100 ms. Display 0.1 ms. |
| Compressor Output Gain | −10 to +24 dB, default 0 dB. Display 0.1 dB. |
| Reverb Room Size, Damping, Width | 0–100%, defaults 30%, 50% and 100%. Display 0.1%. |
| Reverb Wet Level and Dry Level | Independent native scaled gains. Wet ceiling is approximately +9.54 dB, Dry ceiling approximately +6.02 dB, and both default to 0 dB. Display 0.1 dB and a Mute endpoint. Use the native scale for both directions. |
| Reverb Freeze | Off/On with native threshold and default Off. Use the shared discrete control style. |

The precision above is for display and entry. Existing continuous parameter storage and resolution carry forward. The Batch 1 preview will show the proposed geometry and colors on the packaged Linux app. [Accepted E1 behavior](../testing/effects-editor-e1.md) · [Current Effects Editor](../../src/EffectsEditor.h)

## Library inventory and parameter proposals

The owner approved the proposed ranges and defaults. Gate Hold and Delay Sync remain follow-up investigations. Pin exact DSP source and notices when the implementation is selected. Use the Tracktion graph and existing JUCE/bundled modules, with small effect processors where a matching native insert is unavailable.

| Batch | Effect and backend | Proposed controls and starting defaults |
| --- | --- | --- |
| 2 | EQ · Tracktion four-band Equaliser | Low/high shelves, two bells. Frequency 20 Hz–20 kHz with effective Nyquist guard and logarithmic travel, gain ±20 dB with 0 dB defaults, Q 0.1–4 for the two shelves and two bells. Frequency defaults 100/400/2500/8000 Hz and Q 0.7. Use 1 Hz, 0.1 dB, 0.01 Q readouts. |
| 2 | Noise Gate · JUCE NoiseGate | Threshold −80 to 0 dB (−48), ratio 1:1–20:1 (10:1), attack 0.1–100 ms (2), release 5–1000 ms (120). Read out dB and ms to 0.1. Proposed first edition omits hold and hysteresis. |
| 2 | Limiter · JUCE Limiter | Threshold −24 to 0 dB (−1), release 10–500 ms (100), both to 0.1 unit. Verify actual peak behavior and label the threshold accordingly. Sample-domain limiter scope, with lookahead/true peak requiring a later decision. |
| 3 | Delay/Echo · JUCE DelayLine or bounded Tracktion Delay adaptation | Time 1–2000 ms (250), feedback 0–95% (30), mix 0–100% (25). Use preallocated buffers, safe live changes and a defined feedback cap. Propose free time first. |
| 3 | Chorus · JUCE Chorus | Rate 0.05–10 Hz (0.8), depth 0–100% (25), centre delay 1–50 ms (15), feedback −90 to +90% (0), mix 0–100% (30). Read out Hz to 0.01, ms and percentages to 0.1. Validate backend boundaries. |
| 4 | Clean Boost · JUCE Gain or Tracktion native gain component with an independent insert identity | Gain 0 to +24 dB (0), 0.1 dB. Preserve wide internal headroom and check unity at 0 dB. |
| 4 | Soft Overdrive · JUCE WaveShaper and existing filters | Drive 0–24 dB (6), Tone 500 Hz–12 kHz (5 kHz), Level −24 to +12 dB (0), Mix 0–100% (100). Soft saturation. |
| 4 | Mid-Boost Overdrive · JUCE IIR and WaveShaper | Common overdrive range, plus Mid Frequency 400 Hz–1.6 kHz (800 Hz) and Mid Boost 0–12 dB (6). Fixed starting Q 0.8. Qualify audible voicing differences at matched level. |
| 4 | Hard Distortion · JUCE WaveShaper, filters and optional JUCE Oversampling | Common controls with Drive 0–36 dB (12). Qualify a harder transfer and anti-aliasing at both project rates before choosing oversampling and fixed PDC. |
| 4 | Fuzz · JUCE WaveShaper, bias and filtering | Common controls with Drive 0–36 dB (18), plus Bias −100 to +100% (0). Qualify DC rejection, asymmetry and noise-floor behavior. |

For Batch 4, propose 0.1 dB/percentage readouts and logarithmic Tone/Mid Frequency positions with 1 Hz entry precision. Existing Compressor/Reverb remain the implementations from Batch 1. Keep additional Flanger, Phaser, Pitch Shifter, Tremolo, Stereo Widener and Graphic EQ on the approved inventory as later items. Candidate starting points remain the WF5A source audit. [WF5A inventory and audit](../research/wf5a-runtime-qualification.md#6-built-in-effects-inventory-and-source-decisions)

## Acceptance sequence

| Batch | Engineering proof before owner package | Owner acceptance |
| --- | --- | --- |
| 1 · Existing editor | Linux E1/editor, Inspector, Undo/Redo and save/reopen regressions. Cover drag, key, direct entry, malformed text, reset, widget refresh, plugin identity, supported layouts and bypass record guard. Check visual hierarchy under scaling and preserve existing DSP output on equivalent parameter states. | Live Compressor and Reverb review on Linux for geometry, colors, readout, keyboard entry, reset, bypass distinction, focus, and editing during playback. Resolve visual issues before adding library effects. |
| 2 · EQ and dynamics | Measure EQ response and Nyquist bounds, limiter peak behavior and gate attack/release. Exercise mono/stereo, parameter extremes and transitions, and allocation checks. | Shape an audio track with EQ, tame peaks and gate quiet material. Verify natural units, transitions, and saving/reopening. |
| 3 · Delay and chorus | Verify impulse spacing, feedback stability, modulation, tails, buffer preparation and live switching. | Audition stereo and mono, change rates and times during playback, check bypass and tails. |
| 4 · Five gain and drive effects | Verify gain law, level-matched transfer curves, aliasing, DC, finite output, headroom, latency and bypass. Check steady-state allocation and shared graph load. | Compare all five effects at matched loudness on representative audio, audition mono and stereo and confirm the controls. |

Each expansion batch verifies independent instances, graph order, accepted slot rules, Undo/Redo, supported clipboard operations, project reopen and offline export. Check representative mixed workloads, physical-device monitoring and stable callback operation on Linux. Windows x64 /MD compatibility is maintained in code and dependencies. Windows build dispatch requires separate authorization. Packaging and acceptance records are additive. W21 and W24 closed at TC1 acceptance. WF3 and other deferred work remain tracked separately.

## Owner-approved Batch 1 production amendments

The vertical bar orientation supersedes the horizontal proposal. The owner approved numerical validation, reset, bypass editing and Undo. Batch 1 includes factory and user preset functionality, modified indication, and undoable preset recall. The Inspector stays in its existing workflow and presents a horizontal track meter. Add the shared color scale and overload reset to track rows in their original layout. Use vertical selected-insert meters in the Effects Editor.

The owner approved ranges and defaults and the initial sample-domain Limiter. Investigate Gate Hold and Free/tempo-synchronized Delay in their own batches. Packaging and live acceptance criteria are in the [Batch 1 test record](../testing/wf5b-batch1.md). The Batch 1 authorization stopped at live acceptance. The subsequent Batch 2 authorization is recorded below.

### Follow-up feasibility for Batches 2 and 3

The pinned JUCE NoiseGate has a detector and attack/release filtering with no Hold control. Evaluate a sample-counted Hold between crossing below threshold and closing, using the existing JUCE detector and gain-envelope primitives. Compare 0 ms against the original prototype and verify retrigger, stereo linking and repeated threshold crossings before exposing Hold.

JUCE DelayLine takes delay in samples. Evaluate Free time in milliseconds and Sync in musical note lengths using the existing Tracktion tempo sequence at the insert's edit time. Resolve the tempo at render/play boundaries and on tempo changes. Clamp targets to preallocated capacity and smooth or crossfade tap changes. Test tempo ramps, loop wrap, offline alignment and stable state across rate changes. The exact Sync divisions and Hold range remain for their respective review batches.

### Batch 1 owner acceptance and CB1

The owner passed all 16 Batch 1 checks on `002f3db` and authorized the CB1 GUI refinements. CB1 uses horizontal shared-style Inspector sliders in the existing binding and editing guard paths. It introduces no further effects. The owner passed 10/11 CB1 checks and accepted the GUI and effects refinements. TC1 closed REG03, W21 and W24 on Linux. The owner passed TC1 11/11 and authorized Batch 2 on baseline `8acd05e68b3c368893f90d63fecba94d6305ed9d`. [TC1 verification](../testing/wf5b-tc1.md) [Original acceptance](../testing/wf5b-batch1.md#original-owner-acceptance--1616-pass) · [CB1 retest](../testing/wf5b-batch1-cb1.md)


## Batch 2 implementation

The Parametric EQ is a user insert with the Tracktion four-band filter topology, separate storage and audio-owned filters. The Inspector track EQ retains its native path. The insert keeps the project frequency setting and limits the effective DSP frequency to 49% of the current sample rate. The factory presets are Flat, Clear and Warm.

The Limiter uses JUCE's sample-domain processor. Threshold sets the second compressor threshold and automatic makeup. The output is clamped at ±1.0 samples. Gain reduction reports the combined compression stages before makeup. Presets are Peak Control, Fast Peaks and Sustained.

The Noise Gate uses JUCE's RMS detector, envelope and expander. The meter reports applied attenuation. Native NoiseGate has no Hold stage or detector-state callback. Adding Hold at the detector threshold calls for extending its state machine and qualifying transitions, so this batch ships the approved four controls. Presets are Gentle Cleanup, Tight Drums and Guitar Pauses.

Use the existing Effects Editor, per-type user presets and insert metering for all three. Copy Effect and Paste Effect appear in the Inspector list context menu, with Paste Effect also available from Add Effect. Pasting creates a new ID in the current track and uses the existing track-settings snapshot behavior for automation and modifier links. [Batch 2 verification and checklist](../testing/wf5b-batch2.md)


## Combined Batch 3/4

The owner accepted Batch 2 at 14/14 on `cf1933aefd0775cabdb643c21767d4240890e85b` and consolidated the remaining seven native library effects into one production and acceptance cycle. The approved ranges and defaults above carry forward. Each new insert uses the same registered Tracktion plug-in state, shared editor, app-wide settings, copy/paste, meters and eight-slot limit.

Delay uses JUCE DelayLine with preallocated stereo storage, a 20 ms crossfade between old and new taps, smoothed mix and feedback and a 95% maximum feedback gain. Tempo sync is deferred. For an Nth note at quarter-note tempo BPM, a straight subdivision takes `240000 / (N * BPM)` ms. Dotted and triplet values multiply by 3/2 and 2/3 respectively. Tempo-map and ramp reads, sample-safe updates during transport and subdivisions exceeding the current 2-second buffer require separate design and qualification. Free time is the supported mode.

Chorus uses JUCE Chorus with separate preallocated mono and stereo processing states. JUCE applies its built-in rate, depth, feedback and mix smoothing. Centre-delay edits slew over 100 ms using short slices. Clean Boost uses an unclipped, smoothed gain.

The drive effects share gain staging and tone filtering. Soft Overdrive uses smooth symmetrical saturation. Mid-Boost Overdrive uses a fixed-Q 0.8 pre-emphasis bell and asymmetric saturation. Hard Distortion clips symmetrically at a harder knee. Fuzz uses asymmetrical exponential saturation with bias and DC rejection. Hard and Fuzz use 2x JUCE oversampling and report integer sample latency through the Tracktion graph. Their dry mix paths are delayed by the same reported amount. [Combined verification](../testing/wf5b-combined-3-4.md)


## WF5B closeout

The owner accepted Combined Batch 3/4 on `0b459513e44e72f372efd93b1191e6000560cf3b` with 12/12 PASS, completing the twelve-effect native library. No corrective build is required. Copy and paste remain available. WF5C research has an independent review gate before production. [Final acceptance](../testing/wf5b-combined-3-4.md#final-owner-result--1212-pass) · [WF5C proposed sequence](../research/wf5c-amplifier-research.md#implementation-sequence-and-acceptance-gate)
