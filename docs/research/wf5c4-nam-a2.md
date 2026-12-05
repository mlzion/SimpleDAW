# SimpleDAW WF5C4 · NAM A2 feasibility

## Recommendation

Retain the five accepted native amps and develop adjustable, circuit-informed pedals as a separate phase. If the owner wants access to captures, qualify an optional offline **NAM Player** for user-supplied files. Start with A2 Lite for monitoring, optionally select Full, and preserve the selected mode for export and reopen. Treat A1 as compatibility rather than the monitoring default. Use NAM selectively as a voicing reference or optional fixed snapshot. Do not infer a hardware Plexi preference from these fixtures. [WF5C3 owner acceptance](../testing/wf5c3-amplifiers.md#final-owner-acceptance--1010-pass)

## Official engine

NAM released A2 in June 2026 with trainer 0.13.0, Core 0.5.2 and plug-in 0.7.14. The latest tagged core found for this research was **0.6.0**, MIT, C++20, at commit `0b3d3c97b0859a3a8c92a8628c4dd89a25eb5842` dated September 18. Playback has no training framework, GPU, network or plug-in SDK dependency. Its nlohmann JSON header is MIT. The Eigen pin is `bc3b39870ecb690a623a3f49149a358b95c5781d`. The probe defines EIGEN_MPL2_ONLY. The optional streaming SRC wrapper uses MIT AudioDSPTools `0827c6c2fc0deced568536142ea86f189e0b98a1`, plus iPlug2/WDL portions that carry their own notices. Training dependencies are a separate surface. [Release announcement](https://www.neuralampmodeler.com/post/a2-is-released) · [Pinned core and licenses](https://github.com/sdatkinson/NeuralAmpModelerCore/tree/v0.6.0)

The tested A2 file uses a SlimmableContainer with two options for the same capture. Full uses 8 channels and 12,146 weights, Lite uses 3 channels and 1,871 weights, and both use 23 dilations. In this file a size below 0.5 activates Lite. This changes inference cost at the captured hardware setting. The optimized path has shape checks and dedicated kernels, with generic WaveNet available. The pinned A1 Standard model loaded and rendered. Qualify older LSTM, custom and other versioned models separately. A1-only loaders may reject an A2 container. The test used a 665,758-byte A2 JSON for both modes and a 407,452-byte A1 JSON. [A2 guide](https://www.tone3000.com/guides/nam-a2-the-complete-guide) · [Fast path](https://github.com/sdatkinson/NeuralAmpModelerCore/blob/v0.6.0/NAM/wavenet/a2_fast.cpp) · [Slimmable NAM paper](https://openreview.net/pdf?id=hZJesTnnix)

The official engine built beside the pinned JUCE modules at `19edd538429c93d277bf95b55aaa7e3eb545f951`. Tracktion was outside the timing path. The planar-buffer interface and framework-independent lifetime fit the existing Tracktion insert model. A Windows candidate needs MSVC x64, platform macro isolation, dependency notice review, and its own runtime and latency tests. The upstream CMake has MSVC branches. Generic x86-64 with the official fast path worked without requiring AVX2. Kernel layout allows compiler vectorization, with ARM/NEON discussion in the source. Test ISA dispatch and output parity before shipping optional optimizations. [Core build configuration](https://github.com/sdatkinson/NeuralAmpModelerCore/blob/v0.6.0/CMakeLists.txt)

## Accuracy evidence

The developer/publisher reported 39 tones in objective tests and 37 tones in a blind MUSHRA-style study. I recalculated per-participant mean differences using the same tone and audio figure for both models. Of 1,184 raw participants, Full led Lite by **4.61** and A1 Standard by **3.80** points. After publisher screening, 262 retained participants gave differences of **4.52** and **5.82** points. Both documented formulations of the 15% screen retained the same participants in these data. Coverage varies across competitors and the study is publisher-led. These results are descriptive and do not compare SimpleDAW. [Published test](https://www.tone3000.com/blog/introducing-neural-amp-modeler-nam-architecture-2-a2) · [TONE3000 CC BY 4.0 data](https://github.com/tone-3000/a2-mushra-data/tree/ea1e9c52f2807dfe213b40e1bec6ca13bb8f71f8) · [Recalculation](../../research/wf5c4/listening.txt)

## Measured performance

The hosted Xeon Platinum 8573C ran Ubuntu 22.04 userspace, GCC 12.3 Release, `-O3 -DNDEBUG -march=x86-64 -mtune=generic`, with official A2 fast-path enabled. There are 143 runs at 44.1/48/96 kHz and 64/128/256/512 frames, mono and dual-mono stereo with independent state. Each run times 384 warmed blocks including planar input copies and DSP. The production Plexi and Modern cores compile directly from unchanged headers. The model names of the upstream benchmarks do not establish gear identity, and the A1 model is a different capture. Timing applies to the cores, excluding cabinets, Tracktion, device scheduling and GUI. Prepare includes parsing, prewarming and rate-wrapper setup. RSS delta is process-level after buffers are touched, with allocator retention and no attribution to individual heaps.

Stereo, 48 kHz/128 frames, deadline **2.667 ms**:

| Workload | P95 ms | P99 ms | Max ms | RSS delta MiB | Prepare ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| Native Plexi, one | 0.058 | 0.101 | 0.165 | 0.63 | 0.053 |
| Native Modern, one | 0.147 | 0.213 | 4.567 | 0.63 | 0.061 |
| A2 Lite, one | 0.139 | 0.302 | 0.424 | 8.33 | 22.236 |
| A2 Full, one | 0.422 | 0.639 | 0.795 | 2.69 | 31.005 |
| A1 Standard, one | 1.524 | 1.787 | 2.828 | 5.66 | 38.693 |
| 8 mixed tracks, native | 0.670 | 0.993 | 1.377 | 0.64 | 0.313 |
| 8 mixed tracks, two Lite | 0.620 | 0.979 | 2.806 | 15.64 | 45.393 |
| 8 mixed tracks, two Full | 1.941 | 2.661 | 4.049 | 4.59 | 75.615 |
| 16 mixed tracks, native | 1.022 | 1.264 | 2.034 | 0.72 | 0.403 |
| 16 mixed tracks, four Lite | 1.702 | 3.919 | 7.374 | 30.39 | 121.508 |
| 16 mixed tracks, four Full | 2.631 | 2.774 | 2.975 | 8.11 | 125.979 |

Every fourth guitar track substitutes NAM in the mixed cases and the rest use the native amps. The eight identical stereo amp case reached 1.517 ms P99 for Lite, 3.740 for Full and 18.073 for A1. Full exceeded the deadline at P99 in three of the six mixed rows across rates. Lite exceeded it in two. Hosted jitter affected results, including some native maxima. Physical hardware and whole-session graphs need separate tests, with no requirement for 24 NAM amplifiers. Lite reduces computation but its selected-child path retained more RSS than Full in this wrapper. It still constructs the full container and selects Lite before the final reset. Size actual allocations and investigate selected-child preparation before making a memory claim. [Raw CSV](../../research/wf5c4/fast.csv) · [Reproducer](../../research/wf5c4/README.md)

At 48 kHz the A2 core has no buffering delay. Use a model-rate bridge for other rates. The upstream Lanczos wrapper reported **27 samples at 44.1 kHz** and **42 at 96 kHz**, about 0.61 and 0.44 ms. The A1 fixture lacked rate metadata and used 48 kHz by explicit fallback. Native Plexi reports four samples and Modern six. Reported samples exclude converter/driver delay and model phase. Verify impulse alignment, rollback, image rejection, 96→48 anti-alias behavior and arbitrary block segmentation in production.

The glibc probe saw zero wrapped allocations, frees and locks across 32 steady-state callbacks per row. It excludes loader work, mode activation and other primitives. The official A2 container's callback loads an active child index. Reset and size changes may lock and prewarm. Other slimmable classes use different ownership, with a reported callback reclamation issue. Prepare engines and SRC off-thread, partition oversized host buffers, crossfade aligned paths briefly and reclaim on the worker. Cap file size, nesting, weights, channels, rate and prepared memory. Test cancellation, malformed files and repeat switches with allocator instrumentation on both supported platforms. [A2 container](https://github.com/sdatkinson/NeuralAmpModelerCore/blob/v0.6.0/NAM/container.cpp) · [Slimmable callback issue](https://github.com/sdatkinson/NeuralAmpModelerCore/issues/349) · [Oversize block issue](https://github.com/sdatkinson/NeuralAmpModelerCore/pull/311)

## Amp models, rights and the same-cab test

| Target | Lead and decision |
| --- | --- |
| Fender Twin | 1992 DI creator documents splitter and Fryette reactive load. User-import candidate pending exact payload inspection. [Capture](https://www.tone3000.com/tones/fender-twin-reverb-1992-di-106387) |
| Plexi | Marshall 1959HW lists jumped settings, a Suhr reactive load and calibration. Its T3K license permits rendering and restricts republishing weights. The builder's CC BY KT66 Plexi-style capture is an explicitly licensed candidate after recording exact bytes, attribution and architecture. It represents a custom build. [1959HW](https://www.tone3000.com/tones/marshall-1959-hand-wired--75136) · [CC BY KT66](https://www.tone3000.com/tones/1968-kt66-marshall-plexi-style-amp-v20-6806) |
| Vox AC30 | Chameleon Audio documents amp-only/loading options. Signal Theory lists calibrated direct 1964 Top Boost captures. Factory use requires a model-specific grant. [Chameleon](https://www.tone3000.com/tones/chameleon-audio-vox-ac30-81986) · [Signal Theory](https://signaltheoryaudio.com/product/nam-amp-collection/) |
| Mesa or Peavey | Peavey 5150 2001 documents a load box and head-only variants. Choose unboosted captures and keep a Mesa comparison separate by amp and channel. [5150](https://www.tone3000.com/tones/peavey-5150-2001-109911) |
| Ampeg SVT | Use the SVT-CL bass head candidate. Exclude the catalog's SVT/6×10 full rig from shared-cab tests. Treat the modified gain-stage pack separately. [Bass head](https://www.tone3000.com/tones/ampeg-svt-cl-bass-head-45809) · [Modified SVT](https://www.tone3000.com/tones/ampeg-svt-cl-gain-stages-84925) |

The Plexi model requires the publisher's download flow. The research run had no exact gear-identified Plexi capture paired with eligible recorded DI. The requested listening comparison remains **open**. I did verify the same-cab chain numerically using the upstream stimulus, official Full/Lite and A1 fixtures, native Plexi and the accepted Marshall 1960AX Emerald 01 IR. All paths were byte-identical on repeat. With latency correction and the same IR, the probe computed trims to −20 dBFS active RMS. A prepared Full→Lite 35 ms crossfade during active input matched the defined blend within about 1.2e−8 peak error. The stimulus starts with silence followed by a test signal. Its output is not evidence about picking dynamics, breakup or tone preference. [Render checks](../../research/wf5c4/render-check.txt) · [Accepted cabinet provenance](../../assets/CabinetIR/captured/PROVENANCE.md)

Use the supplied audition runner on rights-cleared recorded DI and an exact calibrated amp-only capture. Include clean arpeggios, harder picking, low-string sustained notes, palm mutes and dense chords. Save calibration and latency alignment, use Emerald 01 throughout, check integrated loudness within about 0.25 dB, preserve headroom, and blind the labels. Full/Lite from the same file isolates quality mode. For A1/A2 conclusions across architectures, train or obtain both from the same hardware take and include the reamped reference. [Audition tool](../../research/wf5c4/audition.py)

## Stomp boxes and control fidelity

| Target | Finding |
| --- | --- |
| Micro Amp | Combined MicroAmp/Supro capture does not isolate the boost. A native gain trim covers transparent use. Require a standalone recording where color matters. [Combined capture](https://www.tone3000.com/tones/supro-black-magick-tyler-bryant-mxr-microamp-102988) |
| BD-2 and TS808 | Banks provide fixed settings. The BD-2 has documented Tone/Gain positions and the TS808 three drive points. Good tonal references. [BD-2](https://www.tone3000.com/tones/boss-blues-driver-bd-2-pack-5054) · [TS808](https://www.tone3000.com/tones/ts808-93540) |
| RAT and DS-1 | Separate pedal candidates with distinct voicing. Keep RAT filter interaction and DS-1 tone topology distinct in native designs. [RAT](https://www.tone3000.com/tones/rat-102025) · [DS-1](https://www.tone3000.com/tones/boss-ds-1-83105) |
| Big Muff and Fuzz Face | Version and pickup/reamp impedance matter. A buffered Fuzz Face capture may miss volume-pot cleanup. [Russian Muff and germanium Fuzz Face](https://www.tone3000.com/tones/pedalz-part2-30231) |
| Dyna Comp and CS-3 | A2 Dyna Comp multi-setting captures exist with materially different per-file ESR. An exact CS-3 with clear provenance and usable rights was not confirmed. [Dyna Comp](https://www.tone3000.com/tones/mxr-dynacomp-102181) |

A fixed snapshot simplifies access to a particular sound. A bank exposes discrete settings. Crossfaded snapshots can blend levels and phases but do not recover circuit behavior between knobs. In a genuine conditioned model, knob values are input to a network trained across synchronized labeled settings, with withheld settings and moving controls validated. NAM's author demonstrated this in ParametricOD. Upstream discussions and community forks have different parameter conventions. A2's Full/Lite switch and internal FiLM support do not define a portable hardware-control schema. Conventional Input Trim, Level and EQ can surround a snapshot. Label them by their actual function so users can distinguish them from captured settings. [ParametricOD](https://www.neuralampmodeler.com/post/the-first-publicly-available-parametric-neural-amp-model) · [Official proposal](https://github.com/sdatkinson/neural-amp-modeler/issues/694) · [Experimental conditioned workflow](https://github.com/jojopas/parametric-nam)

For compressor/sustainer work, a fixed model may capture one envelope response, but finite history can miss slow/program-dependent recovery. Test gain curves, attack and release after notes and long control bursts, timing across levels, noise and held-out material. Conditioned compression literature demonstrates feasibility on other hardware, with specific datasets and architectures. Retain native envelope and gain-reduction feedback for adjustable dynamics until dedicated evidence supports an alternative. Snapshot NAM can reduce initial voicing work without replacing the ongoing circuit-informed phase. [DAFx conditioned compression](https://www.dafx.de/paper-archive/details/1iUC09PiIdeqD8hEE-xSsg)

## Libraries and proposed integration

TONE3000 lists A2 (both modes in one file where present), A1 and custom models, with variable provenance and exact license categories. ESR is an error metric for a particular source and validation input. It cannot prove gear identity or compare unrelated captures fairly. T3K terms allow rendering and publishing the output and withhold model redistribution absent author permission. Respect the separate API terms on user-triggered downloads and redistribution. An offline local importer avoids the service dependency. For factory assets pin exact digests, training/capture provenance, rights, license/attribution and supported architecture/rate. Ship with user-import only until each factory model clears that gate. No model weights or audio were bundled in this research. [TONE3000 API terms](https://www.tone3000.com/api/terms) · [Sharing guidelines](https://www.tone3000.com/guides/tone-sharing-guidelines) · [Example model terms](https://www.tone3000.com/tones/ts808-93540)

One native **NAM Player** insert could support an amp head, a pedal or a full rig. Retain the shared Effects Editor header and meters. Add a Model row with file/type/rate, Full/Lite for eligible formats, **Load / Relink**, and a status message for missing assets. Main vertical controls are **Input Trim** and **Output Trim** in dB, with optional clearly supplemental EQ. Display whether input calibration is known. Keep the existing independent cabinet row. Default it off for pedals, full rigs or unknown sources, with a shared cabinet option for documented amp heads. No added insert slot is needed.

Copy model bytes into project-managed, content-addressed media. Persist checksum, format, selected mode, calibration override, actual effect controls and cabinet separately from preset availability. Reuse the existing preset and cabinet media adoption patterns for Undo/Redo, copy/paste, Save As and relink. Clearly indicate missing or unsupported files and pass aligned dry audio while awaiting relink. Pin the project model and selected mode for deterministic offline export. Start with 48 kHz, both A2 modes and A1 Standard, then verify SRC, bypass delay, latency, cancellation, file validation and physical monitoring with realistic track graphs. Test cold loading and temporarily doubled processing during swaps. Windows and host CI are separate gates.

## Effort and maintenance trade-off

| Direction | Estimate and decision |
| --- | --- |
| Native exclusively | Lowest complexity, predictable cost and full controls. Retain all five amps. Circuit-informed drives are roughly 3–7 developer days each after reference and rights work, longer for dynamics. |
| Complementary NAM engine | Recommended optional direction if the owner wants file imports. About 8–13 developer days for an isolated Linux product pilot through media, RT handoff, latency, editor and export. Add 3–6 days for Windows and physical qualification. Factory licenses are separate. |
| NAM selectively in future modeling | Use snapshots as measured references and potentially as opt-in voiced presets. Estimate 2–4 days per capture family once the player and rights are in place. A true parametric pilot adds about 10–20 days plus measurement/capture and cross-platform qualification. |

These are estimates, not commitments. A rights-cleared, matched native/NAM Plexi listening test and representative audio-device deadline tests should precede a production decision. The accepted WF5C3 application is the baseline. This work changes no production source, build or artifacts and stops for owner review.


## Owner closeout

The owner accepted the feasibility research and deferred NAM Player integration and parametric neural modeling indefinitely. The five native amplifiers remain accepted. The owner prefers continuously adjustable effects over fixed hardware captures. This decision preserves the results and reproducers above. [WF5C5](../testing/wf5c5-modulation.md)
