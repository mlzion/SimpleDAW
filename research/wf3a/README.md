# WF3A SoundFont Player research and qualification

## Rendering architecture

Prefer FluidSynth provisionally. Its standard SoundFont loader transfers ownership to a synth. Use one renderer per Edit render context with one in-memory load per content hash, one MIDI channel and one dry stereo output pair per track, and explicit SoundFont ID/bank/program selection. Set the audio groups and audio channels to the same capacity. Reserve spare channels for switching tails. Keep track insert effects, output gain and metering downstream. Global engine polyphony and serial rendering are tradeoffs. Start with admission control, then qualify whether a strict per-track sample-voice cap needs separate voice pools. Never attach the same stock fluid_sfont_t to multiple owners.

For TinySoundFont, tsf_copy explicitly shares the bank while creating separate channel and voice state. Serialize copy/close and preallocate voices and channels. Its source documents missing SF2 modulators and effect sends. Compare dry timbre, envelopes, stereo layers and default modulator behavior before selecting it. Tracktion's sampler and sfizz are alternatives only with a content conversion and fidelity audit. An external plugin would add deployment and sharing dependencies.

Sources: https://www.fluidsynth.org/api/group__soundfont__management.html
https://www.fluidsynth.org/api/group__audio__rendering.html
https://www.fluidsynth.org/api/settings_synth.html
https://github.com/schellingb/TinySoundFont/blob/main/tsf.h

## Resource state

Persist a schema version, SoundFonts-root-relative path, content digest, numeric bank and program, display names and neutral-by-default overrides. Keep absolute local paths as optional relink hints. A missing or mismatched bank leaves the track silent and editable. Require confirmation for substituting different content. Track duplication copies performance and shaping state and acquires a reference to existing loaded data. Export snapshots the edit and resolves all resources before starting its own deterministic render context. Project and user presets record references and settings without embedding bank data. Reopen and sample-rate changes prepare a replacement context off the audio thread. Load on a worker and hand over at a graph boundary. Unload after the last track and tail retire and the audio thread has acknowledged the change.

## Recommended controls

Core: SF2 browser, bank and preset names from metadata, matching numerical IDs, user preset save/load, Reset, output gain −60 to +12 dB (0 dB default), transpose ±24 semitones (0), tuning ±100 cents (0), bend range 0–24 semitones (follow native by default), stereo peak/overload, audition keyboard with ±3 octaves and note-off on focus loss. Use the existing slide-up editor and vertical sliders with numerical readouts. Evaluate read-only voice count after measuring API overhead.

Envelope controls should be offsets, with attack, decay and release initially ±2400 timecents (quarter to four times the programd time), sustain ±120 centibels of attenuation, cutoff ±2400 cents, resonance ±12 dB of generator offset within engine limits. Display the native state at zero. Every region can have a distinct baseline, key scaling, velocity blend, modulated value and clamp, so a single absolute instrument ADSR is generally misleading. Verify held-note behavior and automation separately. Preserve original velocity at neutral. Later audition a per-track velocity curve, 8–128-note admission cap, mono mode and portamento. FluidSynth supports channel modes and portamento but legato, layering and retrigger semantics need explicit tests. Keep wet effects in SimpleDAW’s existing effects chain.

## WF3B estimate

Allow 16–24 engineer-days after owner tonal and architecture review. Budget 4–6 for engine dependencies and render graph, 3–5 for resource/state lifecycle, 4–6 for editor and MIDI behavior, and 5–7 for offline/physical device testing and packaging. Risks include serial rendering under small device buffers, SF2 event quantization, global voice contention, tail lifetime during switching and unloading, Windows runtime dependency resolution and preserving original instrument programming. Prove dry channel isolation, render-once graph scheduling, edit/export determinism and replacement-context handoff before implementing optional controls.

## Engine comparison and integration

| Engine | Fidelity and controls | Concurrency, RAM and integration | Distribution and maintenance |
| --- | --- | --- | --- |
| FluidSynth 2.4.4 tested | SF2 generators, modulators, stereo samples, MIDI CC, sustain, expression, pitch bend and sensitivity, channel tuning and modes. Dry output lets existing SimpleDAW effects handle the mix. | One stock synth per graph context with independent MIDI channels and dry outputs. Global sample voice pool. MIDI scheduling and per-track insert integration need a shared Tracktion graph node so the graph renders every channel once. Output should be identical for equivalent event segmentation in playback and export, which requires a graph-level test. | Mature C API, Linux packages and upstream Windows builds. Pin a version, prefer a replaceable shared binary, audit dynamic dependencies, and ship notices and required corresponding source or compliant access. Test Windows x64 loading without SDK or FluidSynth system installation. |
| TinySoundFont v0.9 tested | SF2 playback, MIDI presets, common controllers and low-pass filtering. Missing general SF2 modulators can materially alter programd instruments such as GeneralUser GS. | 16 copies shared exact sample and preset pointers with separate channel state. Instrument switching via channel preset. Preallocate voice and channel state before processing. Owner-thread lifetime management must serialize copy and close. Float sample storage used ~286 MiB for FluidR3 here. | MIT, single header, portable C/C++. Smaller build dependency surface. Implementing missing playback behavior would increase maintenance cost. |
| Tracktion sampler / sfizz | Tracktion’s sampler is intended for native sample instruments. sfizz plays SFZ. Neither is an identified drop-in for unmodified layer, generator and modulator behavior of arbitrary SF2 files. | Conversion would bring an asset preparation pipeline and fidelity validation. A third-party plugin instance also gives SimpleDAW limited control over cross-track memory ownership. | Compare only if requirements expand beyond SF2 or FluidSynth’s graph integration fails. |

The resource loader can read preset names once from the SF2 metadata and publish immutable catalogue entries. Program requests use the bank’s runtime ID and stored bank/program. During playback, optionally route new notes to a spare channel and preserve note-offs and sustain for notes already sounding. Test audible switches, repeated notes, seek, loop wrap, project close, preset replacement, multiple files and channel reuse before enabling background unload. Explicitly route each MIDI type at the graph boundary. Document FluidSynth’s 64-frame internal quantum and measure the resulting MIDI timing. Use native MIDI CC11 for expression and CC64 for sustain. Treat any patch-specific factory chorus or reverb suppression as a documented dry-mode choice during owner comparison.

[FluidSynth Windows builds](https://github.com/FluidSynth/fluidsynth/releases) · [FluidSynth licensing FAQ](https://github.com/FluidSynth/fluidsynth/blob/master/doc/wiki/LicensingFAQ.md) · [Tracktion Engine](https://github.com/Tracktion/tracktion_engine) · [sfizz](https://github.com/sfztools/sfizz)

## Hosted results

Debian 13 x86-64 Linux on AMD EPYC 9V74 with two CPU-equivalents of quota. FluidSynth 2.4.4, native C++17 harness at -O3. Each row uses a fresh process and eight seconds of simulated callbacks. Times include event dispatch, render and buffer clearing. Mixed rows add deterministic resident audio and gain/sum for 16 stereo audio tracks alongside eight SoundFont tracks. The mixed fixture excludes application graph, device, decoding, disk I/O and inserts. Benchmarks used one synthesis core, 256 global voices and dry output. Dense repeating six-note figures, varying velocity, layered GM programs, sustain and overlaps routinely hit the global cap, so timings do not establish capacity at a higher polyphony setting.

- All 60 all-synth runs and 12 mixed runs passed bank count, mono-source stereo-pair isolation, nonfinite sample and voice-retirement checks. All rows retired to zero voices after pedal-up and note release. Saturation exercised the voice ceiling but the harness did not identify the victim note or test perceptual continuity.
- The FluidR3 bank added **156,588–156,644 KiB** RSS across all-synth runs and the same range in the mixed runs. At 48 kHz/128 frames, active RSS was 167,112 KiB with one track and 167,324 KiB with 24 tracks (212 KiB incremental total, about 9 KiB per extra track in that pair). These Linux RSS differences include engine/allocator effects and have page-level reporting noise. Routing each track from the same bank within one owner avoids attaching a stock SoundFont object to several synths.
- Across all-synth rows there were 1,710 budget overruns among 220,425 simulated callbacks. P99 ranged from 0.145 to 5.051 ms, with a worst P99/deadline ratio of 3.79. Mixed rows had 89 overruns among 44,085 callbacks and a worst P99/deadline ratio of 0.87. **This workload fails a zero-overrun qualification.** Results include Cloud scheduler effects. A third matrix uses the same mixed routing with a slower musical pattern and tracked note durations. Across its 12 rows, peak voices were 190–191 and P99 used at most 41.5% of its callback budget, with 37 overruns across 44,085 callbacks. All three matrices exercised 44.1, 48 and 96 kHz at 64, 128, 256 and 512 frames.
- FluidR3 initial loads took 66–538 ms in the all-synth runs with no cache flushing. The single midrun in-bank select took 1.9–88.5 µs. That is API call time. Audible switch continuity, cross-bank switching under load and multiple-bank retirement require further qualification.
- At 48 kHz/128 frames, the separate Linux interposer detected zero intercepted allocation-like calls, frees and pthread mutex locks across the five all-synth and two mixed runs. The callback thread recorded zero voluntary context switches and 3–18 involuntary ones per run. The interposer observes malloc, calloc, realloc, free and pthread_mutex_lock only. System-call tracing was blocked by the hosted ptrace policy. Hidden allocator calls and other forms of blocking remain unqualified.
- TinySoundFont with FluidR3 used 294,224 KiB loaded RSS, 294,288 KiB after 16 copies and 4,912 KiB after all copies closed. The lifetime test closed the originating instance before a copied instance rendered authentic sample output while a second instance remained silent. This tests single-threaded copy, render and destruction.

| 48 kHz / 128 frames | Mean µs | P95 µs | P99 µs | Max µs | Overruns |
| --- | ---: | ---: | ---: | ---: | ---: |
| 1 SoundFont | 150 | 263 | 549 | 1,778 | 0 |
| 4 SoundFont | 227 | 434 | 575 | 3,303 | 1 |
| 8 SoundFont | 241 | 457 | 805 | 1,486 | 0 |
| 16 SoundFont | 262 | 521 | 1,219 | 4,262 | 2 |
| 24 SoundFont stress | 286 | 427 | 1,680 | 10,897 | 5 |
| 24-track mixed fixture | 243 | 491 | 811 | 4,315 | 1 |

No physical device or Windows machine was used. Record device model, driver, buffer, XRUN diagnostics, MIDI-to-audio latency, underruns and capture-vs-export continuity in WF3B. Use a repeatable realistic transport fixture alongside the saturation workload and budget the rest of the application graph before offering a supported track count.

## Reproduction

Use a Linux C++17 toolchain, Python 3 and FluidSynth runtime and development headers. For the reference results use Debian’s 2.4.4 package. Verify bank bytes against [banks.json](banks.json). `bash matrix.sh /path/FluidR3_GM.sf2 /path/new-output` produces all three matrices. Run the generated bench executable individually with the bank, rate, frames and count, and use `mixed` or `musical` as a fifth argument for the corresponding eight-synth mixed fixture. [All-synth](fluidr3.csv) · [Mixed](fluidr3-mixed.csv) · [Musical mixed](fluidr3-musical.csv) · [Memory samples](candidate-memory.csv)

For callback counts, compile `cc -O2 -shared -fPIC callback-probe.c -o probe.so` on glibc x86-64 and set `LD_PRELOAD=$PWD/probe.so` on a bench invocation. [Recorded probe](callback-probe.txt)

For TinySoundFont, obtain upstream `tsf.h` at `a3621a19c6504885cd9583e6e26c35bc954fc8ec` (SHA-256 `70d55963c98f60ebb81518eaa1f25d46888d5180eb5f5289fd6b74ffc177d197`). Run `c++ -O3 -std=c++17 -I/path/to/header tsf-share.cpp -o tsf-share` followed by `./tsf-share /path/FluidR3_GM.sf2`. [Recorded RSS](tsf-share.csv)

Use `python inspect_sf2.py bank.sf2 …` to inspect bank files and `python audition.py /path/auditions bank.sf2 …` to reproduce the listening set. The audition renderer uses aligned 64-frame MIDI dispatch, renders each original performance at 48 kHz stereo and applies a single scalar trim for −24 dBFS RMS in the first 2.5 seconds with a −2 dBFS peak ceiling. The package records raw peak and applied trim. There is no dynamics processing, chorus or reverb. [Library audit](libraries.md)

The separate [lifecycle probe](lifecycle.py) loaded FluidR3 and GeneralUser together, switched to electric piano while sustain held the FluidR3 piano note, then released the pedal and unloaded the old bank. The held-note capture was sample-identical to the no-switch reference and the remaining bank played correctly after unloading. A separate eight-voice probe confirmed a newer piano note displaced a previously held note at saturation and that all voices retired. Two independent render contexts produced sample-identical output at 64- and 512-frame blocks with events at common boundaries. These experiments use a single caller thread per context. It does not cover asynchronous reclamation, transport discontinuity, simultaneous new notes during a switch, or device-level continuity. [Probe output](lifecycle.txt)

WF3B sequencing is resource/state and graph integration first, then MIDI and controls, editor and audition keyboard, and finally export, compatibility, packaging and physical interface qualification. WF3A also leaves open whether a hard per-track sample-voice quota is necessary. Measure voice contention by instrument family and compare admission policy with any upstream channel-allocation capability before choosing a policy.


## Branch and review

This research branch uses the published WF5C6A research head `65dcd6f79a969970893e7d0289f2df8c44fa3ee8` as its comparison base. The accepted RAT application tree was available as a checksum-verified source archive, while its original Git commit could not be fetched. The branch records owner acceptance and contains research and documentation only. [WF5C6B1 closeout](../../docs/testing/wf5c6b1-rat-pilot.md)

Before WF3B production work, confirm the selected starter bank and review held-note switch behavior and the proposed per-track voice policy. Stage an Edit-owned graph prototype with deterministic offline export and resource relinking. Move to the slide-up browser, core controls and metering once graph timing and tail retirement work on Linux and Windows. Then verify existing projects, track duplication, transport seek and record, missing banks, export, and real-device behavior across the target rate/buffer matrix. The production support floor depends on a representative graph with margin below its deadline and verified continuity in a sustained run.
