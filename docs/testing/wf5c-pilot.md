# SimpleDAW v0.26.4 · WF5C American Clean and cabinet pilot

The owner accepted WF5B closeout and WF5C research in draft PR #40. Production authorization covers American Clean and the common cabinet processor. WF5B application `0b459513e44e72f372efd93b1191e6000560cf3b` remains the accepted baseline pending this live review. [Research and model targets](../research/wf5c-amplifier-research.md)

## Qualified Linux acceptance build

Application and source revision `794870ed749937c59afdf34ae2e526e44067d694`. The direct download below was retrieved from GitHub and matched its published SHA-256. The ZIP includes the AppImage, matching source archive, acceptance checklist, raw DSP results, and license and provenance records. From its extracted directory run `sha256sum -c SHA256SUMS`. If FUSE is unavailable, run the AppImage with `--appimage-extract-and-run`. [Download the acceptance ZIP](https://raw.githubusercontent.com/mlzion/SimpleDAW/bc7f52ee464721c338012cd8be959fcb8578b363/SimpleDAW-v0.26.4-Linux-x86_64-WF5C-American-Clean-Pilot.zip) · [ZIP SHA-256](https://raw.githubusercontent.com/mlzion/SimpleDAW/bc7f52ee464721c338012cd8be959fcb8578b363/SimpleDAW-v0.26.4-Linux-x86_64-WF5C-American-Clean-Pilot.zip.sha256)

## Pilot behavior

- American Clean uses frequency-selective input voicing, restrained asymmetric preamp saturation, a three-band tone stack and envelope-dependent power-stage softening. The editor uses Input −24 to +12 dB (0), Drive 0–18 dB (4), Bass/Mid/Treble 0–10 (5/4/6), Bright Off/On (Off) and Output −24 to +12 dB (−6).
- The nine audited CC0 IRs are embedded and identified by their Modelled names. Modelled 1×12 Combo Cone is the default. Stereo WAVs map left to left and right to right, and mono kernels are applied independently to the existing channels. Mono input uses the left kernel of a stereo WAV.
- User WAVs are limited to 32 MiB, mono or stereo and 8–384 kHz. Imports preserve the original WAV in `Samples/CabinetIR` under a project-relative content-derived ID. Processing uses up to 8192 frames at 48 kHz or the equivalent 170.7 ms at other rates. A truncated IR gets a 5 ms end taper and a visible notice. JUCE resamples processing data to the active rate. No automatic peak boost is applied, exceptional IR levels are attenuated, and leading silence is retained. Save As copies existing referenced IRs into the new project.
- Cabinet bypass crosses to the amp output with a 20 ms ramp. Cabinet changes prepare a complete JUCE kernel off the audio thread, publish it to a block-boundary mailbox and crossfade over 25 ms. The cabinet uses JUCE zero algorithmic latency. The amp reports oversampling latency to Tracktion.
- Factory presets recall the default cabinet. App-wide user presets include the cabinet ID, display name and bypass. User preset WAVs are copied next to the existing GUI settings in `Preset Cabinet Media/Samples/CabinetIR`. Back up that folder with the settings file. Recall into another project copies the WAV into project media. A missing file keeps the saved selection, passes the amp output through and exposes Relink IR. Project settings are independent of the user preset store.

## Hosted verification and measured performance

All 21 Linux CTests passed, including the twelve accepted effects and TC1 transport. Packaged X11 verified the new fixture, earlier effects, editor/device workflows, file chooser, startup and shutdown, and read-only payload. The unchanged packaged software ALSA fixture ran separately under X11 on Debian 13 at 48 kHz/256, with two output and two duplex channels. This is hosted verification. Physical round-trip latency, audible tails and pick response on a real device remain for owner acceptance.

The pilot fixture checked headroom using a calibrated input step, the direction and extent of tone-control response in sampled bands, and alias measurements at increased Drive. It verified the impulse response of each of the nine embedded factory kernels, stereo channel isolation, 44.1→48 kHz WAV conversion, mono selection of the left kernel, long-file window and missing-file passthrough. It checked bounded sample increments during a cabinet change and alignment of the cabinet dry path after the bypass ramp. It also covered cold Tracktion export, Undo/Redo, preset cabinet/amp separation, Save As, missing-file relink, cross-project user preset recall, and independent copy/paste in a mixed chain.

### Oversampling comparison

The folded third of a hot high-frequency sine is relative to the corresponding output fundamental. Timings are P95 per stereo 128-frame call of the isolated amp core. The fixed 2× choice substantially reduced this alias with four samples of latency, about 0.083 ms at 48 kHz. 4× further reduced it and used more than three times the measured CPU in this fixture. These single-tone measurements describe the test stimulus and its settings.

| Rate (Hz) | Oversampling | Folded third (dBc) | Latency (samples) | P95 (µs) |
| ---: | --- | ---: | ---: | ---: |
| 44100 | 1x | -13.66 | 0 | 8.00 |
| 44100 | 2x | -51.64 | 4 | 16.00 |
| 44100 | 4x | -71.35 | 6 | 54.00 |
| 48000 | 1x | -13.67 | 0 | 5.00 |
| 48000 | 2x | -51.61 | 4 | 16.00 |
| 48000 | 4x | -71.33 | 6 | 51.00 |
| 96000 | 1x | -13.66 | 0 | 6.00 |
| 96000 | 2x | -51.43 | 4 | 16.00 |
| 96000 | 4x | -71.24 | 6 | 51.00 |

### Actual JUCE convolution

The following is the packaged JUCE processor, with the full Modelled 4×12 Room IR and pilot wet-path management. It is independent of the earlier Python partition proxy. All twelve cells reported zero convolution latency. These are 240 stereo blocks per cell on a virtual Xeon Platinum 8573C, Ubuntu 22.04, GCC 12.3 Release with `-O1 -DNDEBUG`, one processing thread. Measurements include DSP and buffer handoff but exclude audio-device, graph and GUI performance.

| Sample rate (Hz) | Frames | P95 (µs) | P99 (µs) | Max (µs) |
| ---: | ---: | ---: | ---: | ---: |
| 44100 | 64 | 18.07 | 40.06 | 174.09 |
| 44100 | 128 | 96.93 | 185.22 | 341.70 |
| 44100 | 256 | 112.78 | 350.22 | 472.58 |
| 44100 | 512 | 127.04 | 244.07 | 388.94 |
| 48000 | 64 | 31.93 | 74.76 | 187.14 |
| 48000 | 128 | 45.96 | 88.51 | 140.01 |
| 48000 | 256 | 79.26 | 221.68 | 729.24 |
| 48000 | 512 | 88.53 | 148.80 | 201.28 |
| 96000 | 64 | 47.17 | 129.12 | 175.52 |
| 96000 | 128 | 102.45 | 120.50 | 175.31 |
| 96000 | 256 | 117.34 | 209.31 | 236.09 |
| 96000 | 512 | 224.15 | 3893.46 | 10258.17 |

### Mixed workloads and callback audit

Each amp used the default cabinet with a native EQ and Compressor, at 48 kHz and 128 frames. The test fed independent chains and measured 256 blocks with a nominal period of 2.667 ms. Treat the maximum observed timing as host-dependent. In the focused run, 24 amps plus 48 effects reached P99 2.305 ms and a 5.448 ms maximum. This stress case exceeded the proposed headroom gate and is outside pilot capacity qualification.

| Amps | Other effects | P95 (ms) | P99 (ms) | Max (ms) |
| ---: | ---: | ---: | ---: | ---: |
| 1 | 2 | 0.085 | 0.133 | 0.339 |
| 8 | 16 | 0.529 | 0.633 | 0.790 |
| 24 | 48 | 2.531 | 4.821 | 11.177 |

A Linux glibc interposer observed zero wrapped allocations, frees or blocking mutex/spin-lock calls in the tested switching and amp callback windows. It measures the wrapped functions on the calling thread. It does not certify every lock path on other systems or give an xrun guarantee. Setup, decoding and graph preparation occur outside those callback windows. The known intermittent TC1 hosted callback-count discrepancy remains monitored.

## Owner checklist

| ID | Live retest |
| --- | --- |
| A01 | Insert American Clean on an audio track. Verify seven controls, ranges, defaults, numerical editing, reset and Undo/Redo. |
| A02 | Audition low- and high-output pickups at matched levels. Check clean headroom, a gentle nonlinear transition and responsiveness to different picking strengths. |
| A03 | Audition Bass/Mid/Treble and Bright across contrasting time and frequency material. |
| A04 | Select all nine Modelled cabinets. Verify Modelled 1×12 defaults and that selecting a cabinet during playback maintains stable output. |
| A05 | Load mono and stereo user WAVs at a different project rate. Verify channel routing, missing/invalid-file response and long-file notice. |
| A06 | Bypass only the cabinet, then bypass the insert. Check level, transition, meter, overload and click-reset behavior. |
| A07 | Save and reopen with the original WAV source unavailable. Move or delete the managed copy, verify dry-cab indication, then relink. Save As and repeat. |
| A08 | Save a user preset with a user cabinet. Recall it in another project, verify matching values and media, and Undo it in one step. Verify factory preset name protection. |
| A09 | Reorder and copy/paste the insert in a mixed chain. Verify it occupies one slot, track settings persist, and offline export reproduces the chosen cabinet. |
| A10 | Check TC1 loop/punch/count-in, existing effects, Inspector and timeline. Verify playing response on a physical audio device at 64 and 128 frames. |

The other four amplifier models, standalone cabinet insert, Airwindows extraction and stomp box comparison, Delay Sync, Gate Hold, WF3, optional effects, Windows qualification and production ySFX remain deferred. The hosted TC1 count-in discrepancy remains monitored. External VST3 development follows WF5C.

## Owner acceptance

The owner accepted application commit `794870ed749937c59afdf34ae2e526e44067d694`. All live-tested functions passed. A05 user IR loading and the offline export portion of A09 were accepted using Codex verification. The owner found American Clean reasonably good, its playing response and monitoring latency satisfactory, and some factory-cabinet tones useful. Existing drive pedals were functional and tonally underwhelming in the owner's initial evaluation. Subjective evaluation continues. No corrective build is required. The accepted package and its checksums above remain available.
