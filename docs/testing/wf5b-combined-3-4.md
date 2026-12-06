# SimpleDAW v0.26.4 · WF5B Combined Batch 3/4

The owner passed 14/14 Batch 2 checks on Linux commit `cf1933aefd0775cabdb643c21767d4240890e85b`. The seven approved native effects are delivered in one combined acceptance cycle. [Batch 2 acceptance](wf5b-batch2.md)

## Verified Linux x86-64 build

Application and matching source revision `0b459513e44e72f372efd93b1191e6000560cf3b`. The GitHub ZIP matched its published SHA-256 after a fresh download. Verify its extracted artifacts with `sha256sum -c SHA256SUMS`. Launch the AppImage as an executable. Use `--appimage-extract-and-run` in environments without FUSE. [Combined Linux acceptance bundle](https://raw.githubusercontent.com/mlzion/SimpleDAW/85ab2141e21224531b7c00c80573fd933ca22516/SimpleDAW-v0.26.4-Linux-x86_64-WF5B-Combined-Batch3-4.zip) · [ZIP SHA-256](https://raw.githubusercontent.com/mlzion/SimpleDAW/85ab2141e21224531b7c00c80573fd933ca22516/SimpleDAW-v0.26.4-Linux-x86_64-WF5B-Combined-Batch3-4.zip.sha256)

## DSP and regression verification

All 20 Linux CTests passed, including combined effects, the five previously accepted inserts and TC1. Packaged X11 passed as a separate run. The packaged software ALSA output and duplex fixture passed on Debian 13 at 48 kHz/256 frames. The intermittent hosted TC1 callback-count discrepancy remains monitored. Its assertion still runs in the correction suite.

- A stereo Delay impulse verified the 100 ms tap, subsequent 50% feedback repeat and channel isolation. A 95% feedback impulse decayed. Mono and stereo sweeps at 44.1 and 48 kHz changed settings during successive 128-frame processing blocks, including delay length, chorus centre delay and both feedback polarities. Outputs remained finite and bounded.
- Clean Boost was unity at 0 dB and tracked the +12 dB gain law. The four nonlinear processors had pairwise distinct normalized harmonic signatures. The biased Fuzz remained silent for zero input and rejected settled DC. The high-tone alias probe used an input at 3/16 of the base sample rate and measured its folded third at 7/16.
- Hard Distortion and Fuzz reported four samples of integer latency at 44.1 and 48 kHz. Direct tests confirmed dry alignment at that delay. A rendered mixed chain verified equal dry timing with bypass, with the oversampled inserts at zero wet mix, and after deleting the inserts.
- The integration fixture checked native IDs, parameter ranges, units, reset defaults, factory protection, saving presets by effect, copying presets through the settings backup, and reopening a project without its user library. Shared editing, meters and transport regressions retained their existing coverage. The Linux default settings file was checked through JUCE at runtime. Windows path and portability are source-verified, with Windows execution outside this cycle.

| Base rate (Hz) | Measured folded third |
| ---: | --- |
| 44100 | hard clip folded third -27.0 dB vs base-rate reference |
| 44100 | fuzz folded third -14.3 dB vs base-rate reference |
| 44100 | Soft Overdrive folded third -22.9 dBc |
| 44100 | Mid-Boost Overdrive folded third -22.1 dBc |
| 48000 | hard clip folded third -27.0 dB vs base-rate reference |
| 48000 | fuzz folded third -14.4 dB vs base-rate reference |
| 48000 | Soft Overdrive folded third -23.0 dBc |
| 48000 | Mid-Boost Overdrive folded third -22.2 dBc |

## Offline performance and memory

Packaged Release build on Intel Xeon Platinum 8573C virtual CPU with GCC 12.3, Ubuntu 22.04, `-O1 -DNDEBUG` and pinned JUCE/Tracktion. The fixture rotated the seven new processors, with groups of up to eight, for 160 stereo blocks at 48 kHz and 128 frames on one thread. Timings include the input copies and omit graph, device and GUI overhead. The nominal period was 2.667 ms. RSS is a process-wide incremental measurement and reflects existing allocator reuse. The preallocated stereo Delay buffer alone uses about 750 KiB per instance at 48 kHz.

| Inserts | Mean ms | P95 ms | Maximum ms | RSS delta KiB |
| ---: | ---: | ---: | ---: | ---: |
| 7 | 0.032 | 0.049 | 0.131 | 172 |
| 32 | 0.144 | 0.226 | 0.324 | 860 |
| 96 | 0.451 | 0.593 | 0.908 | 4720 |

The new callback paths use prepared DSP and fixed-capacity state. The code review covered allocation, blocking, file I/O and GUI access. Allocator tracing and physical-device deadlines remain outside the measured results.

## Preset library

The GUI stores user presets in the JUCE properties file under the XML-valued `parameterPresetsV1` property. The inner document is a `SimpleDAWPresets` ValueTree with stable effect type, preset identifier, display name and numeric parameter entries. Project files store actual effect parameter values and retain them independently of the settings file.

| Platform | Settings file |
| --- | --- |
| Linux | `$HOME/.SimpleDAW/SimpleDAW.settings`, as resolved by the application's pinned JUCE options. |
| Windows | `%APPDATA%\SimpleDAW\SimpleDAW.settings`, using JUCE's per-user roaming application-data folder. This path is verified from the pinned Windows implementation. |

Back up `SimpleDAW.settings` with the app closed to preserve all GUI preferences and the user presets. The preset property can be copied on its own between compatible settings files by preserving the entire XML property entry, including escaping, with both apps closed. This keeps platform-specific directories and other preferences on the destination system. The format contains IDs and numeric values for these effects. No presets refer to a filesystem asset. Store location, key and schema are version independent within this release series. Presets require the destination build to support the referenced effect and its parameter IDs.

A configurable folder is feasible through an alternate backing file for the existing store. Migration, selection of a writable folder, failure recovery and concurrent settings writes need separate design. This build keeps the existing path and format.

## Owner checklist

| ID | Live retest |
| --- | --- |
| C01 | Add all seven new effects on audio or instrument tracks. Confirm short labels, expected units, direct entry and default reset. Verify the eight-insert limit. |
| C02 | Delay. Try short and long times, stereo material, 95% feedback and live time changes. Verify decay, crossfade and bypass. |
| C03 | Chorus. Try low and high rate, both feedback polarities and centre-delay changes while playing. Verify mono and stereo use. |
| C04 | Clean Boost. Check unity at 0 dB and increasing gain with clean input below overload. |
| C05 | Compare Soft, Mid-Boost, Hard and Fuzz at matched output level. Check mid emphasis, harder clipping, fuzz bias, DC behavior and stability at scale endpoints. |
| C06 | For representative effects verify presets, modified indicator, Undo/Redo, bypass and meters. Save a user preset and load it from another project. |
| C07 | Copy/paste an effect, reorder a chain, save and reopen, and compare export. Test independent settings on copies. |
| C08 | Check the five previously accepted effects, Inspector and timeline behavior. |
| C09 | Check TC1 loop starts, punch start and count-in. The intermittent hosted callback-count discrepancy remains a monitored qualification item. |

The checklist above describes the original retest scope. The final owner result follows. Gate Hold, WF3, remaining optional effects, amplifiers and external VST3 work remain deferred.

## Final owner result — 12/12 PASS

The owner passed all 12 checks on application commit `0b459513e44e72f372efd93b1191e6000560cf3b` and accepted all twelve native effects. Delay decay is governed by Feedback. The Chorus Centre Delay control is present and accepted. The owner reported no outstanding defects and required no corrective build. Individual effect copy and paste remain available pending further owner evaluation. The accepted artifacts and historical results above remain available.
