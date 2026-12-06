# SimpleDAW v0.26.4 · WF5C3 amplifier completion

## Linux acceptance build

Application commit `8f4e78546ba4e22ce4b2eba45ad18e05fe22a881`. All 22 Linux automated tests and the packaged X11 and software ALSA output and duplex checks passed. The AppImage and source archive contain the same commit. The GitHub bundle and its two artifacts were checksum-verified after downloading. [Acceptance bundle](https://raw.githubusercontent.com/mlzion/SimpleDAW/1ee5f568016a616c76fe1971f94d3081c2186e4a/SimpleDAW-v0.26.4-Linux-x86_64-WF5C3-Amplifier-Completion.zip) · [Bundle SHA-256](https://raw.githubusercontent.com/mlzion/SimpleDAW/1ee5f568016a616c76fe1971f94d3081c2186e4a/SimpleDAW-v0.26.4-Linux-x86_64-WF5C3-Amplifier-Completion.zip.sha256) · [Draft PR #43](https://github.com/mlzion/SimpleDAW/pull/43)

## WF5C2 owner closeout

The owner accepted application commit `e6d6189cb945f9aa07c813da2b92a71cd4a30873` with 10/10 live checks passing. They preferred the native British Plexi, described the extracted LeadAmp as thin and tinny, and found no compelling improvement in the alternative pedal DSP. Captured cabinets sounded significantly better to the owner, particularly the Marshall 1960AX. Native JUCE DSP is the approved production direction. [Accepted WF5C2 report, artifacts and measurements](wf5c2-comparison.md)

The pinned WF5C2 commit, draft PR #42, package and checksums preserve the complete A/B source, embedded MIT notice, comparison DSP and test evidence. WF5C3 removes the temporary selector, Airwindows stage code, crossfade and simultaneous processing from ordinary inserts. Native American Clean and the drive algorithms remain unchanged. Native Plexi retains the accepted A stages and 2× oversampling. The persistent Plexi type identifier is unchanged for project and preset compatibility. [Archived comparison source](https://github.com/mlzion/SimpleDAW/tree/e6d6189cb945f9aa07c813da2b92a71cd4a30873)

## Production amp and cabinet behavior

| Model | Distinct signal path | New insert cabinet |
| --- | --- | --- |
| American Clean | High-headroom clean preamp, restrained asymmetry and mild power compression from the accepted pilot. | Modelled 1×12 Combo Cone. |
| British Plexi | Accepted A path, with capacitive coupling, two asymmetric stages and compressing power voicing. | Captured Marshall 1960AX Greenback, SM57. Older saves with no explicit choice still resolve to Modelled 4×12 Ceramic Cone. |
| British Class A | Chime pre-emphasis above a coupled input and asymmetrical breakup, interacting Bass/Treble, supply compression and post-drive high-frequency Cut. | Modelled 2×12 Alnico Cone. |
| Modern High Gain | Tight input filtering, three bounded nonlinear stages with frequency-dependent coupling, separate presence and low resonance paths, and restrained power compression. | Captured 4×12 Vintage 30, SM57. |
| Vintage Bass | Preserved low fundamental branch, frequency-selective upper-band saturation, bass-specific voicing, Depth enhancement and slower level-dependent power compression. | Modelled 1×15 Vintage. |

The VOX AC30 manual describes interacting Top Boost Bass and Treble plus a separate power-stage Tone Cut. Peavey's 6505+ manual distinguishes higher lead-stage pregain and post-EQ power-stage Presence/Resonance. The Dual Rectifier reference provides the high-gain articulation target. The Ampeg SVT-CL manual documents 40 Hz bass controls and the low boost/mid cut of Ultra Lo. The new DSP uses these as behavioral references with original processors. [VOX AC30 manual](https://voxamps.com/wp-content/uploads/support/AC30C2_X_AC15C2_OM_EFGS2.pdf#page=6) · [Peavey 6505+ manual](https://assets.peavey.com/literature/manuals/00575680.pdf#page=10) · [Mesa Dual Rectifier](https://legacy.mesaboogie.com/amplifiers/electric/rectifier-series/dual-rectifier/index.html) · [Ampeg SVT-CL manuals](https://ampeg.com/support/manuals/svt_cl/)

All models use the existing editor, preset store and independently bypassable cabinet in one of eight audio insert slots. The project retains actual parameter and cabinet values. All new models share Input and Output −24 to +12 dB, defaulting to 0 and −6 dB. Gain is 0–24 dB (7) for Class A, 0–36 dB (20) for Modern and 0–24 dB (6) for Vintage Bass. The 0–10 defaults are Class A Bass/Treble/Cut 4/6/3, Modern Bass/Mid/Treble/Presence/Resonance 4/5/5/5/4, and Vintage Bass Bass/Mid/Treble/Depth 5/5/4/3.

### Existing B projects and presets

Projects retain the original B marker and all settings. Affected inserts pass latency-aligned dry signal and the project status, Inspector and editor identify the unavailable DSP. Exact B playback remains available with the accepted WF5C2 build. In WF5C3, stop transport and choose **Convert to Native** in the individual effect to opt in to the native processor while keeping its parameters and cabinet. Conversion is undoable and detaches the unavailable selected B preset. B presets remain stored and labeled unavailable. Selecting one preserves the current settings. An existing B preset can be recalled in WF5C2 and its project can then be converted explicitly in WF5C3.

## Cabinet audit

WF5C3 retains all previously bundled cabinets and adds the original Emerald 04 Greenback e606 and Brutal 02 DV-77 SM57 CC0 captures. The Marshall already covers the British Greenback target and Brutal 01 covers the Vintage 30 target. The cabinet report records both original WAVs, microphones, ZIP and WAV SHA-256 digests and pre-taper energy. [Captured asset audit](../../assets/CabinetIR/captured/PROVENANCE.md)

| Target | Qualification outcome |
| --- | --- |
| American 1×12 and 2×12 | The publisher's CC BY Freesound Jensen/SM57 entry describes a cabinet but does not verify the specific Jensen driver or an American combo enclosure. The publisher's Felitronics free catalog is a useful source of modeled responses. Keep the accepted modeled 1×12 for the production default. [Jensen source](https://freesound.org/people/jesterdyne/sounds/116743/) · [Felitronics catalog](https://darwinscat.com/felitronics/ir/guitar-cab-free-irs) |
| Class A 2×12 Alnico Blue | No exact capture qualified for redistribution. The Origin Effects library identifies an AC30 Silver Alnico capture with download terms that do not grant redistribution. Keep the modeled 2×12 Alnico default. [Origin Effects cab library](https://origineffects.com/product/ir-cab-library/) |
| British 4×12 Greenback and modern 4×12 Vintage 30 | The original Jester Dyne handbooks explicitly grant CC0. Both factory defaults point to already qualified WAVs. [Emerald](https://www.jester-dyne-productions.com/emerald-ir-pack/) · [Brutal](https://www.jester-dyne-productions.com/brutal-ir-pack/) |
| Bass 1×15 or 8×10 | No exact rights-cleared capture qualified. Science Amplification offers documented captured bass cabs with different configurations and no explicit redistribution grant on the download page. Modeled 1×15 and 8×10 stay available. Users can load their own WAVs through **Load IR**. [Science Amplification](https://www.scienceamps.com/irs.html) |

## Linux verification and measurements

Hosted Intel Xeon Platinum 8573C with the Ubuntu 22.04 x86-64 GCC 12 Release build, `-O1 -DNDEBUG -march=x86-64 -mtune=generic`. Results below use 48 kHz stereo, preallocated 128-frame buffers, steady-clock timing and 256 blocks per timing row. Mono at 44.1 kHz, parameter changes, maximum gain, cabinet bypass and offline renders were also checked. The accepted shared cabinet suite exercises resampling, switching and missing asset handling. Packaged X11 and separate software ALSA output and duplex checks passed. Physical interface latency, audible switching, actual host scheduling and subjective amp response await live acceptance.

Core steady-state measurements bypass the cabinet. The 375 Hz sine increases from 0.045 to 0.18 peak for a 12.04 dB input step. H2/H3 are relative to the fundamental at the loud level. The low and high columns use 46.875 Hz and 4.5 kHz separately at 0.095 peak.

| Model | RMS dBFS | Output change dB | H2 dBc | H3 dBc | Low dBFS | High dBFS |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| ClassA | -19.24 | 10.34 | -46.58 | -32.12 | -30.36 | -19.84 |
| Modern | -11.29 | 3.21 | -34.23 | -12.02 | -21.04 | -11.05 |
| Bass | -19.93 | 10.85 | -41.39 | -36.01 | -25.33 | -32.99 |

Modern compresses the input step most strongly and produced the strongest third harmonic on this fixture. Vintage Bass has the strongest low-to-high balance, and the Class A Cut control materially attenuated 4.5 kHz with other controls fixed. Those are signal-fixture findings.

The folded metric is the 21 kHz bin relative to the fundamental from a 9 kHz, 0.45-peak maximum-gain sine. It is a selected alias indicator and does not characterize all input signals. For Class A and Modern, 4× materially lowered this bin versus 2× at two more samples of reported latency. Vintage Bass uses 2×, which reduced the bin substantially versus base rate. The extra 4× mitigation was weighed against CPU and monitoring with a bass-focused input. American Clean and native Plexi retain 2×. Cabinet convolution adds no algorithmic latency.

| Workload | P95 ms | P99 ms | Max ms | Amp latency in samples | Folded bin dBc |
| --- | ---: | ---: | ---: | ---: | ---: |
| ClassA-1x | 0.005 | 0.006 | 0.024 | 0 | -10.72 |
| ClassA-2x | 0.015 | 0.033 | 0.135 | 4 | -28.25 |
| ClassA-4x | 0.043 | 0.048 | 0.063 | 6 | -36.32 |
| Modern-1x | 0.022 | 0.036 | 0.039 | 0 | -15.42 |
| Modern-2x | 0.061 | 0.072 | 0.362 | 4 | -21.24 |
| Modern-4x | 0.113 | 0.125 | 0.134 | 6 | -30.53 |
| Bass-1x | 0.005 | 0.020 | 0.057 | 0 | -16.19 |
| Bass-2x | 0.014 | 0.044 | 0.057 | 4 | -34.50 |
| Bass-4x | 0.029 | 0.053 | 0.071 | 6 | -45.21 |
| Plexi-native | 0.060 | 0.071 | 0.073 | 4 | — |
| 1-mixed-tracks | 0.109 | 0.413 | 1.030 | — | — |
| 8-mixed-tracks | 0.389 | 0.595 | 0.873 | — | — |
| 24-mixed-tracks | 0.914 | 1.030 | 7.626 | — | — |
| 24-amp-stress | 2.510 | 2.722 | 3.851 | — | — |

Each mixed track runs EQ and Soft Overdrive. One in three also runs an amplifier and its default cabinet. The stress row runs 24 amplifiers and their cabinets in 24 such chains. Chains run in serial in an offline loop. A 48 kHz/128-frame buffer is 2.667 ms. The 24-amplifier case is an engineering stress measurement. The track limit remains 24 excluding Drum Master. Core Plexi timings now reflect only the native path, with the shared convolution outside the measurement. The prior A+B calibration is archived with its original methodology.

Wrapped callback allocation, deallocation and blocking lock instrumentation recorded 0/0/0 across the five amp callbacks during the tested parameter moves. The focused tests also exercised distinct nonzero offline renders, latency-aligned dry playback of legacy B inserts, retained legacy cabinet selection, refused B preset application, explicit conversion with Undo/Redo, five shared editors, and preset and project save/reopen. The known hosted count-in discrepancy remains a monitored qualification item.

## Live owner checklist

| ID | Verify |
| --- | --- |
| AC01 | American Clean and native British Plexi retain approved feel. Compare a new Plexi with an older save. Confirm the new insert opens on the captured Marshall and changes to existing saved cabs are explicit. |
| AC02 | Class A gives bright arpeggios, responsive breakup on hard chords and a useful reduction of treble as Cut increases. |
| AC03 | Modern gives tight palm mutes, useful sustain and intelligible chords. Presence and Resonance should affect different frequency ranges. |
| AC04 | Vintage Bass holds low notes under drive, leaves useful clean headroom and gives effect to Depth without losing definition. |
| AC05 | Compare both Marshall captures, the V30 and DV-77. Listen during cabinet switching and independent cabinet bypass on each amp. Check live monitoring for clicks or distracting delay. |
| AC06 | Check all shared editor controls, meters, overload reset, effect bypass, factory/user presets, numerical entry and Undo/Redo. |
| AC07 | Use a copy of a saved WF5C2 B project. Confirm the warning and dry signal. Convert one insert, Undo, Redo and reopen. Select an archived B preset and confirm the previous settings stay in place. |
| AC08 | Check copy/paste and a mixed insert chain. Use a user WAV, save/reopen, move the project, relink a missing file and export audio. |
| AC09 | Check unchanged native pedals, normal record/playback, count-in and loop/punch starts, MIDI instrument recording and Drum Master. |
| AC10 | Use a representative multi-track session on physical audio hardware and note CPU, buffer setting, underruns and subjective feel. |

The future circuit-informed stomp box work is a separate development phase. Live acceptance of WF5C3 precedes any further scope.


## Final owner acceptance · 10/10 PASS

The owner accepted application `8f4e78546ba4e22ce4b2eba45ad18e05fe22a881`. AC01–AC10 all passed. British Class A, Modern High Gain and Vintage Bass each sounded good. The owner especially liked the captured cabinets and the range of classic tones. Amp gain was preferred to the standalone gain pedals, which remain candidates for the deferred tonal improvement phase. All five native amplifiers are accepted. The original source, AppImage and checksums remain linked above.
