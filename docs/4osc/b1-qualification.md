# 4OSC B1 qualification

## Baseline procedure

The baseline run used the accepted v0.26.4 source `13b012fb7c48324479fcf32d120159086369873d`. Apply the [baseline fixture patch](evidence/baseline-benchmark.patch) to a detached worktree at that tag. Use matching pinned Tracktion, JUCE and FluidSynth revisions, compiler flags and test host for the candidate. The benchmark calls the existing 4OSC plugin render callback directly and measures its stereo output before the track chain. Run the edit graph regressions separately.

The fixture prepares each plugin before measuring. It feeds channel 1 with contiguous MIDI notes starting at 48 and velocity 0.75, one or four pulse oscillators at −18 dB each, a 35% pulse-width base, five-cent detune increments and an active 12 dB low-pass and filter ADSR. The active LFOs use 2 and 4 Hz and modulate pulse width. The baseline uses its normal matrix and therefore its original LFO depth mapping. Match physical settings where the candidate’s routing and depth units differ and record the effective modulation depths.

Render at 48 kHz with 256-frame blocks for 256 warm-up blocks and 2,048 measured blocks per scenario. Record median, p95, p99, max and block-budget misses from a monotonic clock. The four-instance cases time sequential renders in the same measurement window and report maximum raw individual channel peaks. Linux peak RSS is the cumulative process high-water mark, including engine initialization. Direct render timings and their budget misses describe this fixture. Audio-engine callback timing, graph contention and hardware underruns require separate runs.

Run the callback timing pass without instrumentation. Repeat under the existing Linux glibc audit shim to count allocations, releases and lock calls on the measured thread. Those counts include warmup and note-on. A lock call count does not measure wait duration or identify competing threads. Document audio-thread safety under edit contention separately.

```sh
xvfb-run -a /path/to/SimpleDAW --4osc-benchmark
cc -shared -fPIC -O2 tests/Wf5cRealtimeProbe.c -ldl -o /tmp/4osc-realtime-probe.so
xvfb-run -a env LD_PRELOAD=/tmp/4osc-realtime-probe.so /path/to/SimpleDAW --4osc-benchmark
xvfb-run -a ctest --test-dir /path/to/build --output-on-failure
```

## Candidate comparisons

Measure oscillator aliasing and DC, high notes, PWM sweeps, filter response and resonance, stereo balance, transitions and envelope behavior. Use the same raw test stimuli on the accepted and candidate DSP wherever the behavior exists on both. Compare callback times independently of waveform evaluation counts. Assess note stealing and release tails with MIDI streams that exceed the voice count, including sustained and released voices.

Use separate fixtures for legacy and versioned state. Exercise save/reopen, duplication, undo/redo and edit WAV export. Compare consecutive renders using matching MIDI, sample rate and phase policy, and check changes in block size. Capture dry engineering auditions and report the rendered settings, peaks and format separately from the future factory bank. [Risk and verification gates](development-plan.md#risk-and-verification-gates)

## Evidence status

The baseline was built under Ubuntu 22.04 on an AMD EPYC 9V74 cloud VM with three logical CPUs, GCC 12.3 and the repository's `-O1 -DNDEBUG -march=x86-64 -mtune=generic` release flags. The host had no physical ALSA device. CTest reported 24 passes and two SoundFont skips because `SIMPLEDAW_TEST_SF2` was unset. [Baseline CTest log](evidence/baseline-ctest.txt)

At 48 kHz and 256 frames, the block budget was 5,333 µs. The single-instance median rose from 25.6 µs with one oscillator and one note to 485.0 µs with four oscillators, 16 notes and no active LFO routes. With two routes the single-instance median was 494.9 µs and the four-instance median was 2,037.3 µs. Four-instance high-water RSS was 30,344 KiB and raw peaks exceeded unity. Across the individual scenarios, 0–19 calls exceeded budget. The allocation audit counted 2–7 allocations and about 39,000 observed mutex calls per single-instance scenario over 2,304 callbacks. These measurements describe the direct synth fixture. [Raw baseline timings](evidence/baseline-48000-256.csv) · [Baseline audit](evidence/baseline-callback-audit.txt)

## B1 comparison

The B1 fixture used the same host, compiler, pins, sample rate and block size. Run it with `--4osc-benchmark-b1`. The PWM route depths of 19.6% and 9.8% reproduce the baseline's nominal width deltas of 9.8 and 4.9 percentage points after the legacy LFO 2 scaling. Both builds measured separate stereo instrument outputs. The benchmark sets master gain to 0 dB so the default B1 headroom trim does not bias the comparison. Envelope and phase behavior still differ by design.

| Tracks | Oscillators | Notes per track | LFO routes | Baseline p50/p99 µs | B1 p50/p99 µs | Over budget baseline/B1 |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 1 | 1 | 1 | 0 | 26 / 77 | 15 / 43 | 0 / 0 |
| 1 | 4 | 1 | 0 | 34 / 108 | 26 / 132 | 0 / 2 |
| 1 | 4 | 4 | 0 | 121 / 315 | 93 / 115 | 0 / 0 |
| 1 | 4 | 8 | 0 | 237 / 386 | 185 / 224 | 0 / 0 |
| 1 | 4 | 16 | 0 | 485 / 912 | 380 / 1,017 | 3 / 5 |
| 1 | 4 | 16 | 1 | 496 / 1,027 | 384 / 628 | 5 / 0 |
| 1 | 4 | 16 | 2 | 495 / 669 | 378 / 518 | 0 / 0 |
| 4 | 4 | 16 | 0 | 2,028 / 5,143 | 1,519 / 4,172 | 19 / 13 |
| 4 | 4 | 16 | 1 | 2,022 / 4,894 | 1,543 / 4,247 | 16 / 16 |
| 4 | 4 | 16 | 2 | 2,037 / 4,017 | 1,545 / 6,224 | 8 / 22 |

Median times were lower in every measured scenario. Tail timing was mixed. The four-instance two-LFO p99 was 6.22 ms in B1 compared with 4.02 ms in the baseline, and 22 B1 calls exceeded the 5.33 ms budget compared with eight in the baseline. The largest process peak RSS was 22,036 KiB for B1 and 30,344 KiB for the baseline. Both exceeded unity at 0 dB master in the high-voice cases. These are individual hosted runs with scheduling outliers. [Raw B1 timings](evidence/b1-48000-256.csv)

At 16 voices, the legacy implementation evaluates active LFO waveforms within each voice's control update. B1 evaluates them once per instrument slice, up to two waveform evaluations independently of the number of voices. Voice starts and MIDI splits affect the exact ratio. The measured total callback change also includes the fixed scratch buffer, direct MIDI traversal, omission of legacy effects setup and voice parameter differences.

The glibc probe counted 2 allocations and 2,352 lock calls in a one-instance, 16-note B1 run. The baseline counted 7 allocations, 1 release and 39,216 lock calls over the same number of callbacks. The B1 four-instance case counted 8 allocations and 9,408 lock calls. The audit includes note-on and warmup. B1 uses a prepared oscillator and voice pool, stereo scratch buffer and fixed-capacity mono held-note storage. JUCE's note tracking can still allocate and uses locks. No lock-wait measurements, callback stress with concurrent edits, full audio-engine timing or device underrun measurements were made. [B1 callback audit](evidence/b1-callback-audit.txt)

## DSP observations

A coherent 4,096-point FFT at 48 kHz measured the 7,898.44 Hz steady-state waveforms using B1's versioned and legacy render paths. Relative energy outside ±1 bin of the harmonics, excluding DC, was approximately −71 dBc for sine, pulse and triangle and −69 dBc for saw in both paths. This metric includes spectral leakage and other off-harmonic artifacts. It is one test point, with fixed pulse width, and does not establish an aliasing limit over the full range. The exact accepted source was used for the callback baseline. The spectral legacy reference used the legacy path in the candidate build.

The dry render fixture covers waveform output, layering, PWM, stereo pan, each filter mode, envelope release, dual modulation, mono glide/fallback, a polyphonic chord, velocity, bend, expression and sustain. Additional direct assertions cover CC1, retrigger versus free-running phase, aligned 128/256-frame periodic output, 20 simultaneous note-ons with eventual release, clip latch/reset, route undo/redo and legacy/versioned save and reopen with edit export.

One 20 Hz PWM and 9 Hz cutoff-modulation stress fixture swept cutoff, pan, filter mode and slope with maximum resonance and a pulse-to-saw switch. It remained finite at 44.1, 48 and 96 kHz. Raw peaks were 1.192, 1.159 and 1.157 respectively, so the stress case exceeds full scale at all three rates. Maximum adjacent sample steps were 0.484, 0.451 and 0.436, including the source waveform itself. Use those observations when reviewing resonant-patch headroom and transition audibility. The hard-left test measured a peak of 0.166 left and zero right. [Synthesis and stress log](evidence/b1-synthesis.txt)

## Automated results

The Linux x86-64 build of [implementation commit `7a18966`](https://github.com/mlzion/SimpleDAW/commit/7a18966) passed 26 tests, including both B1 suites. The two SoundFont suites skipped because their SF2 fixture was absent. The first candidate run exposed a stereo test using the wrong buffer API overload and exhausted the container filesystem during regression testing. The test now checks the channels independently. The clean rerun and final three-rate run passed with temporary files on tmpfs. [Final CTest log](evidence/b1-ctest.txt)

## Audition bundle

The B1 test command generated 18 stereo 48 kHz, 24-bit PCM WAVs, each 1.5 seconds. Readback checked file format, channel peaks and per-file SHA-256. No delivered sample reaches full scale. The separate overload and high-resonance stress fixtures intentionally exercise raw peaks above unity. Set `SIMPLEDAW_4OSC_AUDITION_DIR` to an absolute output directory and run `SimpleDAW --4osc-test` to regenerate the audition set. [Audition manifest](evidence/b1-audition-manifest.csv)

## Open qualification for design review

- Extend the high-note, wide pitch excursion, PWM depth/rate and cutoff/resonance measurements beyond the recorded test points. Agree on tolerances for folded energy, discontinuities, headroom and both filter slopes before treating them as fully qualified. Extreme wavetable ranges above the final Tracktion band and dynamic PWM warrant specific tests.
- Quantify spectral/filter and waveform transition artifacts under edits, release quality on voice steals, repeated-note and pedal edge cases and the exact monitored-versus-exported result across differing block partitions. The current render comparison covers a periodic waveform at aligned block sizes. Noise uses the inherited generator lifetime.
- Qualify physical MIDI capture/playback and audio, transport/seek on device, graph callback contention, underruns and Windows. Verify GUI track duplication and legacy audio against a golden project with internal effects, matrix and automation. Current duplication evidence covers re-created plugin state rather than GUI track duplication.
- Review upper-percentile timing on reference hardware with multiple tracks, concurrent parameter changes and real devices. Review any need to preallocate JUCE note tracking after the event-path audit. No full editor, factory presets or new release are part of this review.
