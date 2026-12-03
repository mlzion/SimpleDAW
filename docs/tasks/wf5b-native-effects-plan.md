# WF5B Native Effects Library implementation plan

**For owner approval before production coding.** The approved visual direction and revised roadmap are recorded in the [Master Design amendment](../specifications/effects-and-instruments-supplement-2026-11-21.md#wf5b-and-wf5c-master-design-amendment). This task sheet proposes the implementation batches, controls and acceptance criteria. The application baseline is `e7ec4ca`, with WF4 documentation at `e956f4c`. The review branch descends from WF5A solely to retain its documentation and evidence.

## Batch 1 · Standardized Compressor and Reverb editor

- Extract a reusable JUCE parameter control from the existing binding pattern. Separate presentation and unit conversion from the Tracktion/Undo binding. Keep the current slide-up panel, Inspector selection, track and plugin identity resolution, close behavior and workspace/UAT focus. Apply the style to Compressor and Reverb first.
- Start with a 28 logical-pixel horizontal bar, centered title above, and centered numerical readout/editor below. Use a hollow outlined rectangular handle inset within the bar, with colored fill from the minimum for unipolar values and from zero for bipolar values. Use the application palette, keyboard focus outlines and text status. Test scaling and minimum-height layout before locking spacing or colors. Repaint on changes only and use JUCE vector primitives.
- Drag, arrow keys, direct entry and double-click all use the same parameter mapping. Preserve existing default semantics and Group Undo behavior. Double-click resets to the native default in one transaction. Enter commits typed input once, Escape cancels, and valid focus-loss commits once. Proposed parsing accepts plain numbers or the displayed unit, rejects invalid/nonfinite text, restores the last value on error and clamps finite out-of-range numbers. Preserve displayed special endpoints such as mute and infinity. Keep wheel editing disabled in this editor.
- Show ACTIVE and BYPASSED separately from unavailable controls. Proposal: retain editing of bypassed settings where currently supported, with muted fill and an explicit BYPASSED header. Use disabled styling only for unavailable interactions, including the current recording guard on bypass. Reuse the same bypass and preset placements throughout WF5B. The existing panel has no preset selector. Proposal: introduce a shared header selector only when actual reviewed preset data is available. Keep edited values and avoid inserting an empty or misleading control. Review shared selector layout in Batch 1 and functional preset behavior with the first approved preset set.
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

These are product-facing proposals. Ranges and defaults remain reviewable. Pin exact DSP source and notices when the implementation is selected. Use the Tracktion graph and existing JUCE/bundled modules, with small effect processors where a matching native insert is unavailable.

| Batch | Effect and backend | Proposed controls and starting defaults |
| --- | --- | --- |
| 2 | EQ · Tracktion four-band Equaliser | Low/high shelves, two bells. Frequency 20 Hz–20 kHz with effective Nyquist guard and logarithmic travel, gain ±20 dB with 0 dB defaults, Q 0.1–4 where applicable. Propose frequency defaults 100/400/2500/8000 Hz and bell Q 0.7. Use 1 Hz, 0.1 dB, 0.01 Q readouts. |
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

Each expansion batch verifies independent instances, graph order, accepted slot rules, Undo/Redo, supported clipboard operations, project reopen and offline export. Check representative mixed workloads, physical-device monitoring and stable callback operation on Linux. Windows x64 /MD compatibility is maintained in code and dependencies. Windows build dispatch requires separate authorization. Packaging and acceptance records are additive. W21, W24, WF3 and other deferred work remain tracked separately.

## Decisions requested for coding approval

1. Approve the Batch 1 entry, bypass editing and reset behavior and the proposed handling of presets. If functional preset selection is required for Batch 1, approve which Compressor and Reverb factory settings to include.
2. Approve the core parameter proposals and staged acceptance order. Confirm the proposed initial sample-domain limiter scope, gate without hold, and free-time delay. Final geometry, palette and spacing remain subject to live acceptance.
