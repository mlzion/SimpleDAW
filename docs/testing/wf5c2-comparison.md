# SimpleDAW v0.26.4 · WF5C2 amplifier and drive A/B

The owner accepted American Clean at application commit `794870ed749937c59afdf34ae2e526e44067d694` and authorized comparative British Plexi and drive evaluation. Accepted A processing and the 24-track limit carry forward. [American Clean acceptance](wf5c-pilot.md#owner-acceptance)

## DSP and comparison design

British Plexi A is an original native implementation with capacitive input coupling, two frequency-selective asymmetric stages, interactive voicing and envelope-dependent power compression. The earlier Bostone design establishes a useful comparison topology, with source reuse still pending an explicit grant. This build uses no Bostone code or assets.

British Plexi B uses the Airwindows LeadAmp preamp extracted before the first speaker low-pass. It retains the staggered ultrasonic biquads, interstage high-pass, nonlinear sine stages and interstage averaging. Speaker bleed and delay taps, nonlinear cabinet taps, rate interpolation and float dither are absent from the extracted path. The common host applies the same Bass, Mid, Treble, Presence and Output mapping, power stage and selectable cabinet for both. Input and Gain feed their respective nonlinear stages. The reference trim is fixed. RMS matching is at the stated reference, and the two gain curves will diverge as input strength changes.

Both Plexi signals run inside one prepared 2× oversampler and switch with a 35 ms crossfade before one shared zero-algorithmic-latency cabinet. The fixed amp latency is reported to Tracktion. A and B keep their states warm for switching. The button is available while playing and guarded while recording. Defaults are Input 0 dB, Gain 12 dB, Bass 5, Mid 6, Treble 5, Presence 5 and Output −6 dB, with Modelled 4×12 Ceramic Cone. Input and Output range −24 to +12 dB, Gain 0–30 dB, tone controls 0–10. Cabinet selection and bypass are independent.

| Effect | Temporary B path |
| --- | --- |
| Soft Overdrive | Density-style bounded sine curve. Retains the accepted host Tone, Level, Mix and base-rate latency. |
| Hard Distortion | Drive-derived bounded cubic stage and input clamp. Retains accepted 2× processing, dry/wet gain and latency. |
| Fuzz | Fracture-derived folded sine stage. The existing bias and DC rejection keep zero input quiet, and the existing 2× stage and mix maintain alignment. |
| Clean Boost | A only. A transparent gain multiplier already fills this role. Nonlinear coloration would change the meaning of Clean Boost. |
| Mid-Boost Overdrive | A only. The review did not establish an independent Airwindows equivalent with a controllable mid emphasis and a distinct contribution beyond adding another general saturation curve. |

LeadAmp, Density, Drive and Fracture are from the MIT-licensed Airwindows collection at `3db867bb543dc19a334e77736873a3010e7ffa97`. The pedal alternatives adapt the nonlinear stages and use SimpleDAW's accepted surrounding controls and filters. They are not full plug-in ports. The source and binary notices include the upstream MIT grant. Existing native pedal DSP is the default A reference. Projects and new user presets preserve A/B state. Factory and older presets without an A/B field preserve the current selection so the same controls can be auditioned on both. [Pinned upstream DSP](https://github.com/airwindows/airwindows/tree/3db867bb543dc19a334e77736873a3010e7ffa97/plugins/WinVST) · [License](../../src/airwindows/LICENSE)

## Captured cabinet set

Emerald 01, Brutal 01 and Brutal 03 appear as **Captured** choices in the existing cabinet control. The original handbooks grant CC0 and the original ZIP CRCs and all WAVs were verified. The selected captures remain separate from the nine Modelled factory IRs and use the same 170.7 ms processing window. The record provides microphones, speakers, source links, archive checksums and matching original WAV digests. [Captured IR provenance](../../assets/CabinetIR/captured/PROVENANCE.md)

## Live owner checklist

| ID | Check |
| --- | --- |
| AB01 | Recheck American Clean settings, playing response, cabinet choices and shared workflows. |
| AB02 | Start British Plexi with the default Modelled 4×12 and bypass any other effect. Play clean arpeggios, hard chords and single notes through A and B. |
| AB03 | Compare A/B on identical settings, at matched listening levels. Check gain, note decay, tone and picking response at quiet and loud inputs. |
| AB04 | Switch A/B during live monitoring and playback. Check for clicks, time shifts and distracting level changes. |
| AB05 | Compare Modelled 4×12 with Captured Emerald and Brutal choices. Verify cabinet bypass leaves both amp paths available. |
| AB06 | Compare Soft Overdrive, Hard Distortion and Fuzz A/B, including at low gain and with chord fundamentals. Clean Boost and Mid-Boost remain native. |
| AB07 | Save a B user preset and project, reopen, and verify B, cabinet and controls. Exercise Undo/Redo, bypass and copy/paste. |
| AB08 | Verify a realistic mixed chain and export, then check previously accepted effects, Inspector, timeline and TC1 transport. |

Remaining amplifier models, Windows qualification and any permanent replacement of accepted pedals await separate authorization.
