# SimpleDAW v0.26.4 · WF5C5 modulation and tempo synchronization

## Verified Linux build

Application commit `47641b9516a3550e0e7bed20e159a62391f55534`. The AppImage and source archive embed this same commit. Both artifacts and the parent ZIP passed checksum verification after downloading from GitHub. [Acceptance bundle](https://raw.githubusercontent.com/mlzion/SimpleDAW/74d87965c95417948b66c09d4d7760badc59f6f8/SimpleDAW-v0.26.4-Linux-x86_64-WF5C5-Modulation-and-Sync.zip) · [Bundle SHA-256](https://raw.githubusercontent.com/mlzion/SimpleDAW/74d87965c95417948b66c09d4d7760badc59f6f8/SimpleDAW-v0.26.4-Linux-x86_64-WF5C5-Modulation-and-Sync.zip.sha256) · [Draft PR #45](https://github.com/mlzion/SimpleDAW/pull/45)

## Owner acceptance closeout

The owner accepted application `47641b9516a3550e0e7bed20e159a62391f55534`. M01–M10 all passed. The owner rated all six new modulation effects Good and useful. No corrective build was requested. The artifact, checksum and historical hosted results above remain preserved.

## Baseline

WF5C4 NAM A2 feasibility is owner-accepted. NAM Player integration and parametric neural modeling are deferred indefinitely. Retain all five native amplifiers. The owner prefers continuously adjustable effects over fixed hardware snapshots. The WF5C4 research, benchmark data, sources and reproducer are preserved. [Research](../research/wf5c4-nam-a2.md)

## Native effects and controls

All six effects use the existing insert host, editor, meters, factory and user presets and project state. The DSP uses original bounded stages and the pinned JUCE DSP modules. JUCE DelayLine supplies fractional tap storage, and established all-pass and topology-preserving state-variable paths supply Phaser and Auto Wah. Existing Chorus retains JUCE Chorus. No additional library, model weights or external DSP assets are needed.

| Effect | Controls listed as range and default | Design |
| --- | --- | --- |
| Flanger | Rate 0.05–12 Hz (0.8), Depth 0–100% (25), Manual Delay 0.25–12 ms (2.5), Feedback ±85% (20), Spread 0–100% (35), Mix 0–100% (30), Output −24 to +12 dB (0) | Modulated short delay with signed bounded feedback and phase offset. |
| Phaser | Rate, Depth, Feedback, Spread, Mix and Output as above. Center 100–4000 Hz (750), 4/6/8/12 stages (6). | Up to 12 maintained all-pass stages. Crossfaded taps switch stage count without resetting state. |
| Tremolo | Rate, Depth, Spread and Output as above. Sine, Triangle or Square (Sine). | Phase-continuous amplitude modulation and smoothed wave selection. Square edges are rounded to limit transitions. |
| Vibrato | Rate, Spread and Output as above. Pitch Depth 0–50 cents (14), Mix 0–100% (100). | A fractional-delay pitch LFO. A fixed latency-aligned reference tap is 18 ms, with excursion limited to ±16 ms. The achieved pitch swing is capped at very slow rates. |
| Stereo Doubler | Delay 5–45 ms (18), Detune 0–20 cents (8), Width 0–100% (85), Mix 0–70% (32), Output as above. | Complementary windowed moving taps produce opposite detune in stereo. Width blends the doubled mid and sides. Mix caps at 70% to retain a dry anchor for mono fold. Delay is the base before the moving taps. |
| Auto Wah | Sensitivity ±24 dB (+8), Frequency 65–3500 Hz (330), Resonance 0.5–10 Q (3), Attack 1–100 ms (8), Release 10–800 ms (115), Up/Down (Up), Mix 0–100% (100), Output as above. | Linked peak follower drives a bounded TPT bandpass. Input level and the Attack/Release settings determine the sweep. |

Factory presets give three intensity/voicing choices per new effect. Delay adds Dotted Eighth and Chorus adds Beat Chorus. Free-time projects retain their existing time and rate. Old Delay/Chorus user presets retain their parameter values and open in Free. Sync mode, note choice and the independent free value persist and participate in presets and Undo/Redo.

## Tempo behavior and latency

Delay, Chorus, Flanger, Phaser, Tremolo and Vibrato support Free/Sync with straight, dotted (D), and triplet (T) whole through thirty-second notes. Free is the default, with a stored quarter-note sync choice. Sync follows local quarter-note BPM from the engine render position. A tempo snapshot is prepared off the callback and published atomically. Phase advances continuously during rate changes. Delay crossfades fixed taps over 20 ms to change time with a bounded feedback path. The maximum supported sync tap is 18 seconds at 20 BPM for a dotted whole note. Stereo float storage at 96 kHz is approximately 13.2 MiB per Delay, with one preallocated line. Free Delay still exposes 1–2000 ms. Stereo Doubler uses short milliseconds because beat-long doubling becomes discrete echo. Auto Wah follows the signal envelope.

Vibrato reports fixed 18 ms latency and aligns its internal dry and nominal wet taps. The other new effects report zero added track latency. Their short wet offsets or phase response are the intended audible effect. Tracktion retains its existing bypass and latency-compensation paths. Real-time rendering uses bounded samples, no file access and preallocated storage. Per-track and insert limits remain 24 user tracks excluding Drum Master and eight user audio inserts.

## Linux automated and hosted verification

Ubuntu 22.04 x86-64, GCC 12 Release (-O1), hosted Intel Xeon Platinum 8573C. All 23 Linux tests, packaged X11 regression and software ALSA output and duplex passed. The focused DSP suite uses mono and stereo at 44.1/48/96 kHz and 64/128/512 frames, measures the dotted Delay impulse before and after a tempo change and checks a new tempo region on an already prepared instance. It verifies Chorus rate changes, synced Tremolo phase, Vibrato's 18 ms reference latency, level-responsive Wah and Tracktion offline export. The project test verifies legacy preset migration, parameter entry, Undo, save/reopen, the eight-insert limit, copy/paste, reorder and bypass persistence. The full regression includes accepted transport, MIDI, Drum Master, amplifiers and effects. Monitoring was via software ALSA. Physical audio input, buffer deadlines, perceived mono fold and audible switching remain live owner checks.

Hosted serial offline timing on stereo 48 kHz/128 frames (2.667 ms nominal period). Each track has one of the six new effects, one in four adds native Plexi with cabinet, and the rest add EQ. Includes input copies and each chain, excludes graph scheduling and hardware I/O.

| Tracks | P95 ms | P99 ms | Max ms |
| --- | ---: | ---: | ---: |
| 8 | 0.298 | 0.373 | 0.573 |
| 16 | 0.614 | 0.693 | 0.731 |
| 24 | 0.851 | 0.962 | 1.080 |

The callback probe recorded zero wrapped allocation, free or blocking lock calls in the measured processing window. The default Stereo Doubler's dual-mono fold measured 0.6813× the dry RMS (-3.33 dB) on the two-tone fixture. The dry anchor retained useful level on this fixture. Other musical material can show frequency-dependent cancellation. The prior hosted count-in discrepancy remains recorded for monitoring.

## Owner acceptance checklist

| ID | Check |
| --- | --- |
| M01 | Flanger moves from a small sweep to a pronounced jet sound. Verify signed feedback and stereo Spread. |
| M02 | Phaser changes character across 4/6/8/12 stages while playing. Check Center Frequency, feedback and spread. |
| M03 | Tremolo gives distinguishable sine, triangle and square pulses. Check stereo spread and note sync. |
| M04 | Vibrato pitch depth is useful from subtle to pronounced. Listen for unwanted clicks with Sync and bypass, and assess monitoring latency. |
| M05 | Stereo Doubler adds width and a short double. Fold to mono and check for acceptable level and timbre. |
| M06 | Auto Wah responds to light and hard input. Check attack, release, resonance and opposite sweep directions. |
| M07 | Delay and Chorus open in legacy Free mode. Enter Sync and try straight, dotted and triplet subdivisions. Confirm playback through a tempo change, rapid mode switching and export. |
| M08 | Verify factory and user presets, edited numeric and choice values, double-click reset, Undo/Redo, bypass colors, input/output meters and overload reset. |
| M09 | Copy/paste, reorder and reopen effects and settings with a native amp/cab present. Confirm insert and track limits. |
| M10 | Record and monitor audio and MIDI, test normal/loop/punch/count-in behavior and export. Include Drum Master and a typical multi-track mix on a physical interface. |

## Deferred scope

WF5C6A will research adjustable circuit-based hardware families using repositories such as Guitarix, ChowDSP/BYOD, Airwindows, Rakarrack and Faust. Review licenses, exact control topology, dependencies and callback safety. WF5C6B implementation follows owner review of WF5C6A. Neither phase begins here. NAM, VST3 hosting, Windows qualification, vocal processing and mastering remain outside WF5C5.
