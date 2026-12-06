# WF3B CB3 loading and memory comparison

CB3 prepares a small dynamic FluidSynth renderer per track patch. The worker publishes a ready renderer through an atomic slot. The render graph uses it for subsequent Note On messages and forwards release and performance events to the old synth while its voices remain. The audio thread never selects a FluidSynth preset, loads a bank, or deletes a prepared renderer. All patch instances keep their selected preset referenced until destruction, so the dynamic loader's last-voice callback does not unload samples from a live instance. Prepared engine disposal runs on the worker during playback. Tracktion's playback graph uses its non-real-time publication and retirement path.

The latest request generation wins. Each track has eight slots for the active patch, pending patch, and release tails. If the slots are occupied by held voices the newest request waits for space. Stop and Panic clear the voices. Failed preparation leaves the prior sound audible and displays a load error. Initial graph preparation selects the assigned instruments before publishing the graph. An explicit Play request waits for outstanding editor loads. Offline export builds a separate prepared graph from the saved/current assignments.

The FluidSynth default loader caches matching sample regions by file, modification time and sample bounds. Multiple synths share the actual cached sample regions, and each synth still parses and owns its own preset metadata and voice resources. Neither the benchmark nor the app edits any SF2.

## Hosted measurements

Each row in the CSV is a fresh Debian x86-64 process using FluidSynth 2.4.4 at 48 kHz and 128 frames. The CB2 path uses one whole-bank context. The CB3 path uses the production dynamic renderer per patch with 256 voices per isolated patch. Numbers below compare selected presets from the same exact three banks tested in CB2. The 24-track varied case cycles through eight programs. File caches were uncontrolled and MuseScore was staged in RAM. Figures are rounded and represent observed results, with no physical device or app GUI involved. Preparation timings exclude the worker’s first full-file content verification and the wait for the next audio block.

| Bank | First instrument ready, CB2 → CB3 | First-track RSS, CB2 → CB3 | 24-track varied RSS, CB2 → CB3 | 24-track varied ready, CB2 → CB3 | CB3 new-patch preparation |
| --- | ---: | ---: | ---: | ---: | ---: |
| GeneralUser GS | 195 → 19 ms | 56 → 25 MiB | 56 → 408 MiB | 42 → 474 ms | 18–58 ms |
| FluidR3 GM | 124 → 19 ms | 163 → 27 MiB | 163 → 340 MiB | 93 → 700 ms | 13–20 ms |
| MuseScore General HQ | 286 → 70 ms | 493 → 120 MiB | 493 → 671 MiB | 782 → 1,053 ms | 25–64 ms |

With 24 tracks on the same patch, CB3 process RSS was approximately 404 MiB, 327 MiB and 523 MiB respectively. This reflects sample sharing plus per-instance metadata and engine overhead. Diverse patches increase the sample working set. After destroying the renderers, process RSS in the varied cases was 408 MiB, 325 MiB and 442 MiB. RSS measures resident pages, including allocator-retained pages, so it cannot identify which allocations stay live. The 24-track overhead is a trade-off alongside the first-track savings.

CB2 cached program changes took only a few microseconds. CB3 new-patch preparation is more expensive and runs off the callback. The 400-block renderer timing loop per configuration had 0 total misses across 18 configurations. Physical-device timing, cross-device latency and xruns remain open. The app suite separately checks loop playback and unrelated track continuity while preparation is pending. The intermittent count-in investigation remains open.

To reproduce, compile measure-loading.cpp together with src/SoundFontRenderContext.cpp as C++20 and link FluidSynth 2.4.4. Arguments are SF2 path, mode (0 CB2 whole-bank or 1 CB3 dynamic), tracks (1 or 24), and patch diversity (0 same piano or 1 eight patches). Run one process per row.

[CB3 benchmark data](loading.csv) · [CB2 investigation](../wf3b-cb2/loading-report.md)
