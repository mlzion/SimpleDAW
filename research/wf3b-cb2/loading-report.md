# SoundFont loading investigation

Keep whole-bank loading for CB2. Dynamic loading materially reduces memory and startup time, but selecting an uncached large patch can miss audio deadlines. The next design should move verification and graph preparation off the GUI, then qualify the handoff on physical audio before considering dynamic samples.

## Measurements

Three fresh processes per configuration on hosted Debian x86-64, FluidSynth 2.4.4, 48 kHz, 128 frames, one shared synth, dry stereo groups and 256 voices. The exact SF2s match the existing acquisition hashes. OS file caches were uncontrolled and MuseScore was staged in RAM. Times are medians across runs. Switch maximum is the worst select call across both track counts. RSS is process RSS after selecting the patch set. [Acquisition hashes](../../docs/testing/wf3b-library-acquisition.md)

| Library | Mode | Load ms, 1 / 24 tracks | First piano ms, 1 / 24 | Typical switch ms, 1 / 24 | Worst switch ms | RSS MiB, 1 / 24 |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| GeneralUser GS 2.0.3 | Whole | 57 / 34 | .003 / .004 | <.001 / .001 | .003 | 56 / 56 |
| FluidR3 GM | Whole | 230 / 71 | .004 / .003 | <.001 / .001 | .002 | 163 / 163 |
| MuseScore General HQ 0.2.1 | Whole | 424 / 643 | .003 / .003 | <.001 / .001 | .003 | 493 / 493 |
| GeneralUser GS 2.0.3 | Dynamic | 15 / 16 | .597 / .593 | .156 / .002 | 1.003 | 25 / 30 |
| FluidR3 GM | Dynamic | 11 / 11 | 2.909 / 2.931 | .493 / .003 | 2.564 | 27 / 43 |
| MuseScore General HQ 0.2.1 | Dynamic | 21 / 22 | 45.915 / 44.987 | 1.901 / .004 | 84.211 | 120 / 269 |

The 24-track workload warmed patches by cycling through eight programs. Dynamic MuseScore on one track missed 22 of 72 simulated switch-block deadlines at the 2.667 ms budget. All whole-bank switch blocks completed within budget. FluidR3 and MuseScore each produced six zero-output first blocks across 72 switches in each mode and track count. This includes patch attack and deliberate old-voice clearing. The maximum absolute left-channel boundary step was 0.0246–0.0334 and consistent between modes for each bank. These are renderer measurements, with no listening or click threshold. Cross-library graph replacement, physical interruptions and the owner's end-to-end two-to-three-second wait are unmeasured here.

The RIFF directory probe read preset headers in under 0.4 ms without reading samples. It counted 287, 189 and 311 headers for GeneralUser, FluidR3 and MuseScore. Full SHA-256 reads took 29, 110 and 371 ms. The app uses an equivalent directory-first approach, then verifies content when resolving or replacing a bank. File I/O, hashing and graph preparation contribute to total wait beyond a bare FluidSynth load.

## Architecture

The app loads each resolved bank once per render graph into a single FluidSynth instance. Track channels and dry stereo groups are independent. Offline export builds its own graph. Bank replacement can briefly retain both graphs and banks. The GUI verifies identity and requests a graph rebuild, and synth and bank preparation runs outside the rendering callback. Switching within a prepared bank uses a block-boundary request.

In dynamic mode the default SF2 loader skips the bulk sample chunk. Program selection synchronously loads its sample zones. Shared zones can serve multiple track channels. Selected presets and active voices hold references. Unused samples can be freed on deselection or when the last voice ends, and a pin retains its preset samples until unpinned. In the dynamic 24-track test, deselection reduced median RSS to 30 MiB for GeneralUser, 31 MiB for FluidR3 and 50 MiB for MuseScore. Whole-bank mode releases at synth teardown. Allocator retention affects RSS.

The active graph owns its synth exclusively and disables FluidSynth API locks. Background calls into that active synth would race rendering. Enabling dynamic mode in the existing callback would allow file reads and allocation during selection and reclamation during voice retirement. Prewarming and pins can help, but unpinning and retirement need safe ownership. Prototype a worker that verifies files and prepares a separate render graph, publishes it at a block boundary and retires old graphs off the callback. Measure temporary memory, MIDI/controller continuity, audible transitions and device xruns. Evaluate a bounded prewarmed patch set before adopting dynamic loading. Keep live and offline IDs stable.

Splitting SF2s can duplicate shared zones and adds identity migration, maintenance and redistribution concerns. Prefer directory indexing. CB2 leaves all bank files intact.

## Bank variation categories

All three banks have 128 GM bank-0 programs. Outside bank 0 and percussion bank 128 the probe counted 146, 30 and 145 presets respectively. Retain All Instruments and raw bank filters. For audited libraries use a display-only category map keyed by library fingerprint, bank and program. GM family comes from the bank-0 program number. Extra-bank variations belong in the same family only where documentation or audited metadata establishes their relationship. MuseScore's documented expressive banks are an example. Keep percussion separate. Display ambiguous and unknown libraries by actual bank or Other. Preserve original names and IDs for projects, presets and favorites.

Compile measure-loading.cpp with a C++20 compiler and FluidSynth 2.4.4 from pkg-config. Run with arguments SF2 path, dynamic flag (0/1), and track count (1/24). Repeat each in a fresh process. Run read-directory.py with the three SF2 paths.

[Raw timings and audio counters](loading.csv) · [Directory and hash results](directory.csv) · [FluidSynth default loader](https://github.com/FluidSynth/fluidsynth/blob/8a76c4f8c1cfa1476bbb3106dbfae5a6fc047fff/src/sfloader/fluid_defsfont.c)
