# 4OSC A02 feasibility matrix

The classifications apply to the specific behavior in each row. [A01 decisions](../specifications/v0.26.5-4osc-a01.md) · [Source and architecture references](a02-technical-investigation.md#source-references)

| A01 | Requirement | Classification | Evidence and remaining work |
| --- | --- | --- | --- |
| I01 | Four independent audio oscillators | Already implemented | `FourOscVoice::oscillators[4]` mixes independent banks per note. |
| I01 | Sine, triangle, saw, pulse and noise | Already implemented | `Oscillator::process` dispatches the shapes. Its square waveform is variable-width pulse. |
| I02 | Independent enable | Requires extension | Oscillator Off exists. Separate enable should retain the selected shape and ramp the path. |
| I02 | Octave, semitone and fine tune | Requires extension | `OscParams` supplies one integer ±36 st control and ±100 cents. Separate octave/semitone UI and stable mapping are needed. |
| I02 | Per-oscillator level and pan | Already implemented | `OscParams` provides both. `MultiVoiceOscillator::process` applies pan for the stock single-unison path. Bind editor controls and qualify behavior. |
| I03 | Independent pulse-width control | Already implemented | `OscParams::pulseWidth` spans 1–99%. `Oscillator::processSquare` applies it to separate saw phases. |
| I03 | Independent PWM | Available through existing dependencies | Mod matrix reaches each width through `FourOscVoice::paramValue`. Qualify moving-width aliasing, smoothing and bounds with both LFOs. |
| I04 | Retrigger and free-running phase | Requires extension | `noteStarted` randomizes oscillator starts, and inactive voices do not render. Add deterministic reset and continuous phase reference. |
| I05 | Independent amplitude and filter ADSRs | Already implemented | `FourOscVoice::noteStarted`, `noteStopped` and `updateParams` maintain separate envelopes. |
| I06 | Resonant LP/HP/BP and bypass | Already implemented | Stereo IIR stages in `updateParams` and `renderNextBlock`; expose supported subset and qualify transitions. |
| I06 | Cutoff, resonance, envelope amount, key tracking, filter velocity | Already implemented | `FourOscPlugin` registers the parameters. Filter velocity scales the envelope contribution. Confirm owner meaning and display units. |
| I07 | Two independent LFOs and requested waveforms | Available through existing dependencies | Two `SimpleLFO` instances per note voice have requested shapes. Correct second-depth asymmetry for new state. |
| I07 | Per-LFO enable, waveform, rate and depth controls | Requires extension | Off is a waveform. Native rate is 0–500 Hz and optional tempo sync. Shared control layer needs independent enable, retained shape, bounded rate and matching depth semantics. |
| I08 | One destination per LFO, multi-oscillator targeting and overlap | Requires extension | `ModAssign` supports multiple sources per parameter and a source per multiple parameters. Implement the restricted route model and single coherent publication. |
| I08–I09 | Pitch, amplitude, pan, PWM and global-base cutoff | Requires extension | Matrix can reach tune/fine tune, level, pan, pulse width and `filterFreq`. Pitch precision and normalized depth semantics need deliberate mapping. Cutoff changes each voice’s filter. |
| I10 | Initial 16-voice polyphony | Requires extension | Stock default is 32. Set 16 for new state, preserve agreed legacy behavior and preallocate the pool. |
| I11 | Mono and poly modes | Available through existing dependencies | `valueTreePropertyChanged` switches between one and many voices. Add explicit mono note priority and return behavior as agreed. |
| I11 | Glide | Requires extension | `activeNote` supports legato glide to 500 ms. Define overlapping, detached and return-note behavior. |
| I11 | Pitch bend, velocity and sustain | Available through existing dependencies | JUCE MPE legacy pitch bend and sustain plus Tracktion amplitude/filter velocity. Verify live, recorded and rendered response and reset. |
| I11 | Modulation wheel and expression | Requires extension | `handleController` supplies shared CC values for matrix use. Add intentional audible CC1 mapping and neutral-default CC11 gain with agreed channel scope. |
| I12 | Master output level | Already implemented | `masterLevel` applied after voice summation in `applyEffects`. |
| I12 | Stereo meters and latched clipping | Requires extension | Engine measures stereo, but `getLevel` clamps at 0 dB. Reuse `LevelMeter` and provide raw peak/overload data. |
| I13 | Dry synth and downstream track EQ/effects | Requires extension | Downstream graph exists. Native chorus, delay, reverb and distortion remain in the plugin and are normally off. Establish dry new-state behavior and agree on legacy treatment. |
| E01 | Dedicated schematic editor following editor conventions | Requires new implementation | Four Oscillator Edit is disabled. `editingPanelArea` and SoundFont dock patterns are available. |
| E02 | Timeline-only workspace with Track List, Inspector, toolbar and transport accessible | Requires extension | `MainGui::resized` defines host geometry. Preserve arrange/track ownership and constrain the synth overlay. |
| E03 | Reflow on Inspector hide/restore | Requires extension | The existing Inspector toggle recomputes the available area. Lay out the 4OSC component within those bounds. |
| E04 | Switch active 4OSC target or close on other tracks | Requires extension | `MainGui::selectTrack` closes the SoundFont dock on change. Add stable track/plugin ID rebind and invalidation. |
| E05 | Restore prior timeline view | Requires extension | Arrangement state already exists. Keep it intact with the overlay and verify clamp/follow behavior. |
| E06 | One page that uses available timeline space | Requires new implementation | Use the measured source geometry to retain readable controls and a single scrollable page at smaller sizes. |
| E07 | Left-to-right audio flow and distinct audio, envelope and LFO paths | Requires new implementation | Lay out functional blocks and draw distinct connections from the same route state the renderer uses. |
| E08 | Dynamic assignments, dimmed inactive paths and visual bypass | Requires new implementation | Bypass, enable, amount and target eligibility govern path appearance. |
| E09 | Waveform, envelope and response graphics follow settings | Requires new implementation | Use prepared waveform shapes, envelope parameter curves and matching filter coefficient math. |
| E10 | Live LFO and envelope position | Potentially incompatible or impractical | Stock `getLiveModulationPositions` gives target values rather than raw positions and traverses voices. Feasible via snapshots if the polyphonic display policy and performance checks pass. |
| E11 | Slider, peak and clipping conventions | Already implemented | `EffectParameterStyle`, `ParameterSlider`, `LevelMeter` and `MeterReading` exist. Reuse in the dedicated editor. |
| E12 | Audition keyboard | Available through existing dependencies | Reuse the JUCE keyboard approach and existing `AudioTrack::injectLiveMidiMessage` bridge, with per-target note cleanup. |
| E12 | Playback and recording while editing | Requires extension | Hybrid MIDI transport is already independent of editor display. New lifecycle, focus and parameter apply paths need qualification under transport. |
| E13 | Controls configure routing | Requires new implementation | Implement destination selectors and oscillator toggles. Draw routes from assignments. |
| P01 | Editable 40-patch factory bank and category counts | Requires new implementation | Tracktion supplies an initial patch. No synth-specific catalog exists in the baseline. |
| P02 | User preset save/load and favorites | Requires extension | `ParameterPresetStore` handles effects presets; `SoundFontEditor` has a separate favorites store. Add synth snapshot schema and stable favorites. |
| R18 | Track names in applicable title bars and live rename | Requires extension | `EffectsEditor` already reads the track name in its refresh path with a different title format. Other editors need owner-bound titles and rename coverage. |
| R19 | Confirmed user deletion, factory protection, favorite removal and active setting retention | Requires extension | `ParameterPresetStore` only saves/reads. SoundFont toggles off the current favorite through `storeEntry`; explicit removal and delete behavior need coverage across applicable editors. |
