# 4OSC B1Q engine qualification

B1Q starts at `d7e08bd` on `v0.26.5-4osc` after approval of the B1 architecture. The accepted reference is v0.26.4 at `13b012fb7c48324479fcf32d120159086369873d`. The branch remains in draft PR #55. [B1 contract](../specifications/v0.26.5-4osc-b1.md) · [B1 measurements](b1-qualification.md)

## Repeat procedure

1. Build the branch with the repository's pinned Linux container and `-O1 -DNDEBUG -march=x86-64 -mtune=generic`. Use the same flags and dependency pins in a detached v0.26.4 worktree.
2. For the accepted worktree apply [the original benchmark entry-point patch](evidence/baseline-benchmark.patch) followed by [the B1Q entry-point patch](evidence/b1q/accepted-harness.patch). Copy `tests/FourOscQualificationBenchmark.inc` and `tests/FourOscQualificationDsp.inc` from this branch into the accepted worktree. `SIMPLEDAW_B1Q_ACCEPTED` compiles the common harness without the versioned APIs.
3. Run `scripts/linux/qualify-four-osc.sh ACCEPTED_BINARY B1_BINARY OUTPUT_DIR` in the build container. Run `python3 scripts/linux/summarize-four-osc.py OUTPUT_DIR REPORT_DIR` to check the five-run coverage and combine the raw CSVs. Avoid running other builds or profiles during the timing pass.
4. Run each binary with `--4osc-qualify-dsp`. For the legacy comparison set `SIMPLEDAW_B1Q_LEGACY=1` on the branch binary. Set `SIMPLEDAW_B1Q_GOLDEN` to the same absolute test-project path for both binaries, invoking the accepted binary first. To write additional audition WAVs set `SIMPLEDAW_B1Q_WAV_DIR` to an absolute directory on the versioned run. Capture stdout and stderr separately.
5. Obtain `fluid-soundfont-gm_3.1-5.3_all.deb` using the pinned Debian link and verify the extracted SF2 against the documented SHA-256. Set `SIMPLEDAW_TEST_SF2` to its absolute path and run `xvfb-run -a ctest --test-dir BUILD_DIR --output-on-failure` with `SIMPLEDAW_TEST_SOUNDFONT=ON`. [SoundFont acquisition and license](../testing/wf3b-library-acquisition.md)

The direct path times four oscillators and 16 held notes per instance, with the equivalent pulse-width and filter controls used in B1. The graph path uses a Tracktion edit with a MIDI clip and track processing per instrument and the master chain. A single graph render thread permits render-thread CPU time to be compared with wall time. Both fixtures run against a nominal 48 kHz block budget. The graph fixture uses the render graph and has no physical device or OS audio callback. Peak output can exceed unity because the stress fixture uses 0 dB master gain for comparability.

The matrix covers one, two and four instances, zero, one and two LFOs, and 128, 256 and 512 frames. Both paths also measure four instances with two LFOs while the message thread updates cutoff and pulse width about every 4 ms. The versioned run additionally changes a route mask. The legacy modulation matrix stays fixed while rendering. Setup, MIDI/PCM buffers and chronology are equivalent within each path. After 96 warmup calls, each cell reports 768 callbacks, or 2,048 for four instances, two LFOs and 256 frames. Each run records p50, p95, p99, maximum and deadline misses. A miss means wall time exceeded the nominal block budget in the fixture. CPU time includes instrumentation around the measured render and still reflects on-core CPU and VM frequency variation.

## Performance and callback audit

The two Linux binaries used Ubuntu 22.04, GCC 12.3 and the pinned JUCE, Tracktion and FluidSynth versions. The AMD EPYC 9V74 guest exposed three logical CPUs with a two-CPU cgroup quota. Each executable ran in a new process per measurement. Trial order alternated accepted-first and candidate-first. The completed matrix has 600 scenario results. [Raw runs](evidence/b1q/callback-runs.csv) · [All scenario summaries](evidence/b1q/callback-summary.csv) · [Host](evidence/b1q/lscpu.txt)

The table isolates the original outlier scenario with four instances, two LFOs, 256 frames and a 5.33 ms budget. Percentiles are medians of the five per-run percentiles. Max is the greatest observed elapsed callback. Misses are summed over 10,240 callbacks per row. An off-CPU miss means wall time was past the budget while measured thread CPU time remained within it. This can reflect descheduling or blocking.

| Build | Path | Editing | p50 ms | p95 ms | p99 ms | CPU p99 ms | Max ms | Misses | Off-CPU misses |
| --- | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | direct | no | 2.09 | 2.39 | 3.08 | 3.08 | 42.49 | 21 | 3 |
| baseline | direct | yes | 2.14 | 2.58 | 3.43 | 3.29 | 10.38 | 15 | 4 |
| baseline | graph | no | 2.12 | 2.42 | 3.08 | 3.09 | 19.10 | 11 | 0 |
| baseline | graph | yes | 2.19 | 2.62 | 3.58 | 3.37 | 16.47 | 29 | 7 |
| candidate | direct | no | 1.59 | 1.79 | 2.01 | 2.01 | 6.60 | 1 | 0 |
| candidate | direct | yes | 1.64 | 1.96 | 2.48 | 2.45 | 15.79 | 9 | 4 |
| candidate | graph | no | 1.63 | 1.93 | 2.98 | 2.99 | 23.95 | 23 | 1 |
| candidate | graph | yes | 1.69 | 2.02 | 2.70 | 2.54 | 17.90 | 13 | 5 |

The historical 6.22 ms B1 p99 did not recur. In the five current direct runs without edits, accepted p99 ranged from 2.68 to 4.19 ms and candidate p99 from 1.90 to 2.23 ms. Both engines still had isolated wall-clock overruns. Some occurred with thread CPU time below the deadline and some exceeded both budgets. The paired data support keeping the approved callback architecture. [Paired 256-frame traces](evidence/b1q/deadline-traces.csv.gz)

The steady graph candidate accumulated 23 misses versus 11 for accepted. Seventeen candidate misses were in one trial, and in 22 of 23 cases render-thread CPU time also exceeded budget. These data do not support attributing all overruns to off-CPU scheduling. Across the full matrix, each build had four individual scenarios with a p99 above budget. All four candidate cases were at 128 frames, each in a different scenario and each seen once. Device and sustained-contention testing remain relevant at that block size.

The glibc audit counts allocation and lock calls on the render thread, including warmup and note-on. It does not measure wait duration and cannot prove an allocation-free callback. At 256 frames under edits, the counters were:

| Build | Path | Allocations | Releases | Lock calls |
| --- | --- | ---: | ---: | ---: |
| candidate | direct | 8 | 0 | 8768 |
| candidate | graph | 73 | 25 | 17352 |
| accepted | direct | 28 | 4 | 145984 |
| accepted | graph | 93 | 29 | 154568 |

The instrument still uses JUCE note tracking and the voice lock. Versioned parameter and route publication avoids mutation of the legacy matrix in the callback. The render graph adds automation, MIDI and graph processing, with additional synchronization and allocations. The counters cannot attribute every call to an individual component. Physical-device underruns and scheduling with concurrent graph rebuilds remain unverified. [All audit results](evidence/b1q/callback-audit.csv)

## Quality metrics

The steady periodic probe tunes to a coherent 8,192-frame FFT bin at or just below the requested register, subject to the engine's high-frequency limit. It computes energy outside ±1 bin of positive-frequency harmonics as dBc relative to harmonic energy. It excludes DC from the spectral metric and reports DC separately. Residual includes aliases, numerical error and leakage. Dynamic modulation reports raw levels and steps because intentional sidebands invalidate a simple off-harmonic alias score. The filter sweep covers all five modes and both slopes. The transition fixture combines waveform changes, oscillator disable/enable, filter changes, voice steals and repeated notes. Its maximum adjacent sample delta includes the underlying musical waveform.

## Corrective changes

- The versioned synth selects additional high-pitch tables built by the existing band-limited oscillator code. The highest versioned band retains the fundamental below Nyquist. Legacy instances still select from the original 42 bands. The gain and clipping path remains as approved in B1.
- The versioned MIDI dispatcher converts Tracktion's block-relative seconds to sample positions using the graph's sample rate. It rounds and clamps offsets to the current block following Tracktion's external-plugin convention. The direct fixtures now use the graph's timestamp unit for versioned renders. The original playback-versus-offline graph probe exposed the error because different block sizes moved note edges by different amounts. Relative to the 128-frame playback reference, the two offline probes initially differed by up to 0.165 and 0.113 full scale. The corrected probes measured zero difference. Legacy timing remains on its original path.

## Proposed review thresholds

- Require finite stereo output in the recorded steady, swept, transition and MIDI stress cases at all three sample rates. Keep periodic mean/DC below 0.0001 full scale in the coherent window and steady off-harmonic energy at or below −40 dBc for the recorded probes. Use −45 dBc at the 96 kHz upper-band regression point.
- Use a maximum absolute sample difference of 0.00001 full scale for deterministic versioned partition comparisons in the recorded direct and edit-graph fixtures. Evaluate legacy chorus, reverb, unison and per-voice modulation using phase-insensitive levels and tails because the legacy oscillator starts are randomized.
- Require the final 11,000 frames of the repeated-note/steal fixture to stay below 0.001 full scale. Require engineering audition files to have at least 1 dB of headroom. Keep raw overload observable in the stress tests.
- For the hosted timing check, require the per-run p99 at the previously disputed four-instance, two-LFO, 256-frame point to stay within the 5.33 ms callback budget across the five repeats. Report both CPU and wall time, individual deadline misses, and the complete matrix. Device qualification will need its own timing evidence.

## DSP and project results

The accepted and versioned runs covered oscillator registers 36, 69 and 108 and requests equivalent to MIDI notes 131 and 142, with upper probes bounded by the rate-dependent pitch limit. Each run measured sine, saw, triangle and pulse. Pulse used 5%, 50% and 95% duty. The final branch run recorded finite output in all 149 rows. In its 90 coherent periodic windows, the largest mean/DC magnitude was 0.00000005 full scale. The worst recorded off-harmonic ratio was −41.22 dBc at 48 kHz in the low-register narrow pulse. [Accepted metrics](evidence/b1q/dsp-accepted.csv) · [Versioned metrics](evidence/b1q/dsp-versioned.csv)

At 96 kHz and approximately 29.8 kHz fundamental, the original upper table retained harmonics above Nyquist. The third harmonic folded to about 6.5 kHz, within the audible band. The narrow pulse dropped from +2.81 to −60.92 dBc measured residual and the saw from −4.42 to −60.92 dBc. Triangle changed from −19.09 to −60.92 dBc. The versioned check fails above −45 dBc at this probe. The accepted result and the branch's legacy render both retain the original upper-band behavior.

The rapid cutoff probe exercised bypass, low-pass, high-pass, band-pass and notch at both slope settings and three rates. All outputs stayed finite. Peak in the −26 dB fixture was 0.104 full scale for the versioned path and 0.098 for the accepted engine. Tests used 0.01, 0.8 and 20 Hz dual modulation at zero and maximum depth. The slowest case checks finite boundary behavior over the test segment. It does not span a full 100-second cycle. Adjacent-sample steps are reported for PWM and switching. The combined steal, repeat and transition probe measured a maximum step of about 0.056 full scale and passed the tail-silence check. The sample-step metric includes the underlying waveform. Perceptual scoring of PWM and transitions remains open.

The saved project comparison reopens an accepted-engine edit with three unison components, detune and spread, chorus, reverb and a pulse-width modulation-matrix entry. Accepted and branch legacy RMS were 0.02529 and 0.02686 in the chord window, then 0.000248 and 0.000230 after release. The randomized legacy oscillator starts limit this comparison to signal-level and tail observations. Across the 90 periodic probes, the largest accepted versus branch-legacy RMS difference was less than 0.001 dB. [Golden project](evidence/b1q/legacy-golden.tracktionedit) · [Branch legacy metrics](evidence/b1q/dsp-legacy.csv)

The corrected versioned project rendered with zero measured sample difference between hosted playback at 128 frames and offline graph renders at 256 and 512 frames. The direct mono, sustain and CC121 fixture also matched at those partitions and passed its restored-expression and final-release checks. The regression suite includes B1 state save/reopen, routing undo/redo and stereo edit export. Physical MIDI controller behavior and other sequences of reset messages remain open. [Graph and direct parity](evidence/b1q/render-parity.txt)

## Regression results

The corrected Linux x86-64 build at `17b8c15` passed all 29 CTest cases in 84.74 seconds, with zero failures or skips. Both SoundFont cases passed. [CTest log](evidence/b1q/ctest.txt)

The SoundFont tests used the extracted FluidR3 GM bank from Debian's MIT-licensed `fluid-soundfont-gm_3.1-5.3_all.deb`. Its SHA-256 was `74594e8f4250680adf590507a306655a299935343583256f3b722c48a1bc1cb0`. The fixture is available from the upstream package and the audition ZIP contains only SimpleDAW renders and their manifests. [Pinned acquisition and license](../testing/wf3b-library-acquisition.md)

## Audition bundle

The downloadable ZIP contains 32 dry stereo 48 kHz, 24-bit PCM WAVs. It preserves the original 18 B1 files byte-for-byte and adds 14 B1Q files covering high-register oscillators, PWM, a resonant sweep, transitions and steals, mono sustain/reset, strings, brass, bass, lead and pads. Readback verified format, signal above the fixture floor and every manifest checksum. The largest channel peak was 0.158 full scale. [Descriptive manifest](evidence/b1q/audition-manifest.csv)


## Remaining qualification and B2 readiness

The hosted cases use a prepared graph with one processing thread and no physical audio interface. Keep device underruns, multi-worker device graphs, physical MIDI and owner interaction for B2 qualification as authorized. Windows remains a separate qualification track. Perceptual PWM and transition review, other legacy project combinations, GUI track duplication and longer controller/pass-through sequences remain open. The approved raw peak and clipping indication continues to expose stress overloads.

Recommend moving to B2 after the owner and design reviewer accept the hosted evidence and authorize the next stage. Bind the editor to the existing atomic route, continuous parameter and stereo meter interfaces. Use the audition keyboard and physical controls to verify event timing, sustain and expression against the recorded engine fixtures. [B2 binding contract](../specifications/v0.26.5-4osc-b1.md#b2-binding)
