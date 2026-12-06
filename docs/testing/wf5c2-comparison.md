# SimpleDAW v0.26.4 · WF5C2 amplifier and drive A/B

The owner accepted American Clean at application commit `794870ed749937c59afdf34ae2e526e44067d694` and authorized comparative British Plexi and drive evaluation. Accepted A processing and the 24-track limit carry forward. [American Clean acceptance](wf5c-pilot.md#owner-acceptance)

## Linux acceptance build

Application commit `e6d6189cb945f9aa07c813da2b92a71cd4a30873`. All 22 Linux automated checks, packaged X11 and separate software ALSA output and duplex passed. The AppImage and source archive embed the same application commit. The bundle and both packaged artifacts were checksum-verified after downloading from GitHub. [Acceptance bundle](https://raw.githubusercontent.com/mlzion/SimpleDAW/11c5829f3e92148b68e34f7984dd5b5bd8e3307d/SimpleDAW-v0.26.4-Linux-x86_64-WF5C2-DSP-Comparison.zip) · [Bundle SHA-256](https://raw.githubusercontent.com/mlzion/SimpleDAW/11c5829f3e92148b68e34f7984dd5b5bd8e3307d/SimpleDAW-v0.26.4-Linux-x86_64-WF5C2-DSP-Comparison.zip.sha256) · [Draft PR #42](https://github.com/mlzion/SimpleDAW/pull/42)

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

## Hosted Linux DSP and timing results

The Ubuntu 22.04 x86-64 build used GCC 12 Release with `-O1 -DNDEBUG -march=x86-64 -mtune=generic` on a hosted Intel Xeon Platinum 8573C. Signal checks ran at 44.1, 48 and 96 kHz. At 48 kHz the reference was a 375 Hz sine at 0.14 amplitude. The input-response column is the change in RMS for a 12.04 dB increase from 0.035 to 0.14 amplitude. Plexi harmonic measurements bypass the common cabinet. The folded component is one measured spectral bin relative to the fundamental during a separate high-frequency test at 9 kHz and 0.4 amplitude. It characterizes that fixture only. The full rate matrix is in the bundle.

| DSP | Path | RMS dBFS | Input response dB | H2 dBc | H3 dBc | Folded bin dBc | Latency samples |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| British Plexi | A | -22.29 | 8.90 | -30.13 | -16.96 | -116.77 | 4 |
| British Plexi | B | -22.03 | 4.16 | -35.08 | -13.94 | -126.49 | 4 |
| Soft Overdrive | A | -14.36 | 11.81 | -228.65 | -40.77 | -28.60 | 0 |
| Soft Overdrive | B | -14.26 | 11.91 | -228.75 | -45.58 | -30.72 | 0 |
| Hard Distortion | A | -8.11 | 12.04 | -234.90 | -157.08 | -54.99 | 4 |
| Hard Distortion | B | -8.09 | 10.90 | -234.91 | -26.15 | -51.14 | 4 |
| Fuzz | A | -4.17 | 4.93 | -22.37 | -12.99 | -32.40 | 4 |
| Fuzz | B | -4.56 | 3.39 | -160.93 | -3.56 | -35.98 | 4 |

All A/B pairs matched within 0.65 dB at the reference level and had identical latency at each tested rate. The Plexi measurements show stronger compression in B and different harmonic balances at matching reference levels. B reduced the folded component in this Plexi fixture. Hard Distortion B increased it relative to A, and both Fuzz paths retained appreciable folded energy. The comparison uses fixed 2× oversampling for Plexi, Hard Distortion and Fuzz, and base-rate processing for Soft Overdrive. Broader alias sweeps and physical monitoring remain open if a B path is selected.

Timing measured successive stereo blocks at 48 kHz and 128 samples, a 2.667 ms buffer period. Core timings include the Plexi oversampler and exclude convolution. Each mixed track contains one Plexi with its factory cabinet, EQ and Soft Overdrive. The mix benchmark runs those chains serially on one thread, and is an offline throughput measurement.

| Workload | P95 | P99 | Maximum |
| --- | ---: | ---: | ---: |
| Plexi core A | 94.39 µs | 225.25 µs | 380.59 µs |
| Plexi core B | 126.79 µs | 162.46 µs | 170.54 µs |
| Plexi core A+B | 283.87 µs | 519.63 µs | 600.24 µs |
| 1 mixed tracks | 0.294 ms | 0.332 ms | 0.595 ms |
| 8 mixed tracks | 1.804 ms | 1.991 ms | 2.117 ms |
| 24 mixed tracks | 5.133 ms | 6.153 ms | 9.842 ms |

The 24-amplifier stress case exceeds one serial buffer period. It does not set a live acceptance target. The wrapped allocation, deallocation and blocking lock probe recorded 0/0/0 in the measured processing window. The switched sine remained finite, with local peak sample steps of 0.015558 for Plexi, 0.013661 for Soft Overdrive, 0.031331 for Hard Distortion, 0.122792 for Fuzz. These steps include the underlying waveform slope. Live audibility remains an owner check.

Project reopen, B user-preset persistence, selection Undo and both Plexi paths in offline export through the same captured cabinet were verified in the regression suite. Packaged X11 and software ALSA output and duplex were verified on the host. The known intermittent hosted count-in discrepancy remains monitored. Physical-device behavior and subjective response await live acceptance.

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


## Owner acceptance · 10/10 PASS

The owner accepted `e6d6189cb945f9aa07c813da2b92a71cd4a30873`. Native British Plexi was preferred and sounded satisfactory. Extracted Airwindows LeadAmp sounded thin and tinny, and its derived drive alternatives offered no compelling improvement. Captured IRs significantly improved the amplifier sound, especially the Marshall 1960AX. The owner approved native JUCE for production and the remaining three amplifiers. [WF5C3 production transition](wf5c3-amplifiers.md)
