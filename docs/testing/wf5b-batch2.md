# SimpleDAW v0.26.4 · WF5B Batch 2

TC1 application `8acd05e68b3c368893f90d63fecba94d6305ed9d` passed 11/11 owner checks and is the accepted Linux baseline. This closes W21, W24 and CB1 REG03. Preserve earlier builds and checksums. [TC1 acceptance](wf5b-tc1.md#owner-result--1111-pass)

## Linux x86-64 acceptance build

Application and matching source archive commit `cf1933aefd0775cabdb643c21767d4240890e85b`. The downloaded GitHub ZIP passed its published SHA-256. After extracting, run `sha256sum -c SHA256SUMS` to check the AppImage and source archive. Launch the AppImage as an executable. If FUSE is unavailable, use `--appimage-extract-and-run`. [Download acceptance bundle](https://raw.githubusercontent.com/mlzion/SimpleDAW/d6cb29d92f53a420c1ec5f079b5a47a4cd950c22/SimpleDAW-v0.26.4-Linux-x86_64-WF5B-Batch2.zip) · [ZIP SHA-256](https://raw.githubusercontent.com/mlzion/SimpleDAW/d6cb29d92f53a420c1ec5f079b5a47a4cd950c22/SimpleDAW-v0.26.4-Linux-x86_64-WF5B-Batch2.zip.sha256)

## DSP and regression results

- All 19 Linux CTests passed. The packaged X11 run passed the Batch 2 and TC1 regressions, project and media chooser checks, editing and effects regressions, normal shutdown and immutable payload checks. The unchanged software ALSA output and duplex fixtures passed separately under X11 on Debian 13 with ALSA 1.2.14 at 48 kHz/256 frames.
- Mono and stereo signal checks at 44.1 kHz and 48 kHz verified transparent flat EQ and +12 dB center-frequency gain with an active bell. A 20 kHz shelf setting produced finite output at 32 kHz with the frequency guard. EQ keeps the requested frequency in project state and caps the DSP value at 49% of the active sample rate.
- The Limiter matched the pinned JUCE output, including automatic makeup and the ±1.0 sample clamp. Gain-reduction observation measured the combined compression before makeup and matched unmetered output. The Loud and Quiet fixtures checked the clamp and makeup respectively.
- The Noise Gate attenuated a quiet tone and opened on a louder tone. The step test exercised attack and release extremes with 64- and 512-frame buffers. Native JUCE does not expose Hold. A Hold stage would change detector and envelope semantics, so it is deferred. The shared selected-insert meter reports attenuation without changing output.
- The editor test exercised direct entry, Undo/Redo, factory preset Undo, per-effect user preset saving, bypass, copy and paste with independent IDs, the eight-insert limit, mixed-order changes and project reopening on a MIDI track with an instrument. Offline audio export exercised the three processors together and confirmed bypass matched removal after settling. Existing Drum Master, Inspector, Compressor and Reverb tests also passed.

The EQ uses Tracktion's four-band topology and JUCE single-threaded IIR filters in an insert-only render path. The Inspector track EQ retains the shared native filter/curve path. Limiter and Gate use the pinned JUCE DSP modules. DSP setup is outside the audio callback. The new processing paths were reviewed for heap allocation, locks, filesystem and GUI access. This was a code audit without allocator tracing. Physical device timing, Windows and live owner review remain outside these measurements.

The first full Batch 2 run reported three extra hosted callbacks for one TC1 count-in. The requested start position passed. The accepted TC1 AppImage independently reported two extra callbacks in one of three runs in the same environment. The rerun and packaged verification use the unchanged regression assertions. This inherited intermittent hosted timing observation remains recorded separately from the 11/11 live TC1 acceptance.

## Offline mixed-insert performance

Intel Xeon Platinum 8573C virtual CPU, Ubuntu 22.04 Release build, GCC 12.3, generic x86-64 `-O1 -DNDEBUG`, pinned JUCE and Tracktion. The packaged fixture measured 240 stereo blocks at 48 kHz/128 frames, one processing thread, with groups of up to eight inserts. It rotated active EQ, Limiter, Gate, Compressor and Reverb. Timing includes copying a fixture block for each chain and processing the inserts. It excludes the transport graph and physical devices. The reference buffer period was 2.667 ms.

| Inserts | Mean ms | P95 ms | Maximum ms |
| ---: | ---: | ---: | ---: |
| 8 | 0.036 | 0.132 | 0.326 |
| 32 | 0.113 | 0.146 | 2.372 |
| 96 | 0.306 | 0.441 | 0.627 |

## Owner checklist

| ID | Live retest |
| --- | --- |
| B201 | Insert Parametric EQ, Limiter and Noise Gate on an audio and a MIDI instrument track. Open each through the Inspector. Verify independent per-insert bypass and the eight-insert limit. |
| B202 | Confirm EQ defaults of 100/400/2500/8000 Hz, 0 dB and Q 0.70. Audition both shelves and bells. Verify logarithmic frequency travel, bipolar gain and the independent Inspector track EQ. |
| B203 | Confirm Limiter threshold −1 dB and release 100 ms. Feed peaks and verify reduction feedback and level behavior. Threshold controls the second stage and automatic makeup. It is a sample-domain processor with a 0 dBFS sample clamp. |
| B204 | Confirm Gate defaults of −48 dB, 10:1, 2 ms and 120 ms. Audition transitions between louder material and quieter input. Verify attenuation feedback. |
| B205 | Verify vertical sliders, editable readouts, default reset and Undo/Redo. While bypassed, verify the flashing yellow button, gray Inspector row and editable controls. |
| B206 | Load factory presets, modify a value, check the modified indicator, and save a new user preset. Recall it in another project. Confirm factory names are protected and preset recall is one Undo step. |
| B207 | Verify input/output meters, overload latch and click reset, 0 dBFS reference and dry-path metering while bypassed. Verify accepted Inspector and timeline meter geometry. |
| B208 | Copy and paste an individual effect and apply track settings. Change a copy independently. Reorder a mixed chain, reopen the project and export audio. |
| B209 | Check drum routing and the previously accepted Compressor and Reverb workflows. |
| B210 | Repeat TC1 loop starts, punch recording and record with count-in. Check the edit-cursor start, actual captured boundaries and recording alignment. |

Batch 3 awaits live owner acceptance and separate authorization.

## Batch 2 owner result — 14/14 PASS

The owner passed 14/14 live acceptance checks on Linux application commit `cf1933aefd0775cabdb643c21767d4240890e85b`, now the accepted application baseline. The owner authorized one combined Batch 3/4 production and acceptance cycle. Individual effect copy and paste remain available pending a future owner decision.
