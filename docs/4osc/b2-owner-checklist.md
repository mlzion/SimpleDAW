# SimpleDAW v0.26.5 B2 owner checklist

Record the artifact name, source SHA, Linux distribution, desktop scale, audio device and MIDI controller. Verify the reported checksums before testing. Record pass, fail or unverified for each activity.

- Open Four Oscillator from the Inspector at 1920 × 1080. Toggle and resize the Inspector, select another versioned 4OSC track, then select a different instrument. Confirm the timeline returns and the track list, transport and Inspector remain accessible throughout.
- Resize below the preliminary content area. Confirm horizontal and vertical scroll access and readouts, including the keyboard, controls and meters. Check native editor titles and rename bound tracks.
- Start playback and recording with the 4OSC editor open. Play on-screen notes, close or switch while holding a note or pedal, and check that audition notes leave no stuck notes or recorded clip events.
- Record, monitor and replay a physical MIDI keyboard. Play polyphonically, then test mono glide and sustain. Exercise physical pitch bend, CC1 assignment, CC11 and CC64 during playing, recording and playback.
- Try the five oscillator shapes, PWM, static and modulated cutoff, both filter slopes, resonance, amp and filter ADSR, oscillator panning and dual LFO assignments. Listen for steps, clicks and audible aliasing in transitions and at high notes.
- Exercise headphone and speaker playback, then test at 48 kHz with 128, 256 and 512 frames. Record audio-interface driver, block size, count of 4OSC tracks, voices, LFOs, any reported underruns and how often they repeat.
- Overdrive the synth deliberately and check left/right peak, 0 dB reference, clip latch and reset. Reduce gain and confirm the latch persists until reset.
- Save, reopen, duplicate and export a versioned track with custom settings, then verify editor edits can be undone and redone. Open a legacy project and confirm its existing playback and state.
