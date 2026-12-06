# Tracktion Four Oscillator capability report

CB1 routed Four Oscillator through the shared Effects Editor with a small list of synth parameters. Its factory preset builder reached the Reverb fallback and showed Small Room, Large Room and Hall. CB2 removes that route and the effect definitions for Four Oscillator. Its synth engine and project state remain available.

| Capability | Pinned Tracktion implementation and work needed |
| --- | --- |
| Oscillators and waveforms | Four independent oscillator banks per synth voice. Audio waveforms are sine, square/pulse, saw, triangle and noise, plus Off. The default patch enables oscillator 1. LFO waveform choices are separate. GUI exposure. |
| Level and tuning | Per oscillator level, coarse tuning ±36 semitones, fine tuning ±100 cents, pulse width, unison count, detune, stereo spread and pan. Master level is independent. GUI exposure with validated unison bounds. |
| Amplitude envelope | One voice ADSR after the combined oscillators, analog/digital envelope option and velocity sensitivity. Separate oscillator envelopes require engine work. |
| Filter | Bypass, low-pass, high-pass, band-pass and notch. Stereo IIR with 12/24 slope selection, cutoff, resonance, keyboard tracking and velocity sensitivity. One post-oscillator path per synth voice. Display cutoff in Hz while retaining native state. |
| Filter envelope | Per-voice ADSR, bipolar amount and velocity influence. GUI exposure. |
| LFO and modulation | Two LFOs per voice, free rate or tempo sync, with Off, sine, triangle, rising/falling saw, square and random shapes. Two extra ADSRs. Matrix sources include LFOs, envelopes, MPE pressure/timbre, note, velocity and CC values. GUI exposure to registered destinations. |
| Voice modes and glide | Poly defaults to 32 voices with stealing. Mono and legato use one voice. Legato pitch smoothing is 0–500 ms, and overlapping notes retrigger ADSRs in the pinned code. Independent poly glide and true no-retrigger mode need engine work. |
| Performance MIDI | JUCE MPE synthesizer runs in legacy mode by default. Pitch bend feeds note frequency and sustain uses the JUCE MIDI voice path. Optional lower-zone MPE supplies pressure and timbre. CC1 and CC11 are available as matrix sources. Qualify audible controller defaults and channel/poly pressure in legacy and MPE modes before specifying automatic mappings. |
| Internal effects | Distortion, stereo chorus, tempo-relative delay and reverb are post-synth. The dedicated specification should choose which to expose and prioritize existing SimpleDAW inserts. |
| Persistence | Continuous controls use Tracktion automatable parameters. Discrete controls such as shape, unison, voice mode, filter type/slope and MPE use cached ValueTree properties. Modulation assignments are saved children. State restore copies them. Dedicated editor and presets can use those interfaces. |
| Factory presets | The constructor defines a default patch. No Four Oscillator factory catalog was found in the pinned engine or SimpleDAW assets. A synth-specific preset pipeline and owner-auditioned collection need application development. |
| CPU and memory | No sample libraries. CPU scales with active note voices, oscillator unison and enabled processing. The audio path renders in 32-sample segments under a voice lock, with per-voice state and scratch buffers. Its stereo delay allocates two 5.1-second float lines, about 1.87 MiB at 48 kHz before chorus, reverb and voices. Verify worst-case callback CPU and total RSS in its dedicated work package. CB2 includes the existing WAV render regression. |

A useful self-contained synth is feasible largely through GUI work. Its level producer exists, but the pinned readout clamps at 0 dB. Provide an accurate peak and clipping path for the dedicated editor. Engine changes for expanded synthesis, modulation destinations or controller behavior should follow approval of the final instrument specification.

[FourOscPlugin](https://github.com/Tracktion/tracktion_engine/blob/0a5f4e6a5f53d09c89b414a44386a12df7fa1ec6/modules/tracktion_engine/plugins/effects/tracktion_FourOscPlugin.cpp) · [Oscillator implementation](https://github.com/Tracktion/tracktion_engine/blob/0a5f4e6a5f53d09c89b414a44386a12df7fa1ec6/modules/tracktion_engine/utilities/tracktion_Oscillators.cpp)
