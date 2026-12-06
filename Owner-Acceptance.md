# SimpleDAW v0.26.4 WF3B Linux owner acceptance

Copy the AppImage to your applications folder and make it executable. Set the SoundFonts resource folder under Settings. Acquire the three auditioned libraries once using Library-Acquisition.md. Keep that folder when updating the AppImage.

Record PASS, FAIL or BLOCKED beside each ID. Identify the SF2, instrument, audio driver, sample rate and buffer when reporting a problem. A virtual MIDI source can be used for functional acceptance.

1. **SF01 — Discover and select.** Open the SoundFont Player from a MIDI track’s Inspector. Discover the three auditioned libraries and a user-supplied non-GM SF2. Check bank and instrument names, category browsing and previous/next navigation.
2. **SF02 — Stereo routing.** Play two tracks with different instruments. Check stereo output and verify independent track EQ, effects, meters, mute, solo, volume and pan.
3. **SF03 — Play and switch.** Change programs within a loaded bank during playback. Try overlapping notes and sustain. Check that held notes release cleanly and Panic stops the player.
4. **SF04 — Editor and neutral sound.** Check the wide vertical controls and readouts for Gain, Attack, Release, Cutoff, Resonance, Velocity Sensitivity and Pitch Bend Range. Confirm that Reset to Instrument Defaults restores neutral settings. Raise the level to light either stereo overload indicator and click to reset it.
5. **SF05 — Audition and highlights.** Check the three-octave keyboard, octave navigation, velocity and collapse. Try spring-return bend, modulation, expression, sustain and Panic. Check highlights from a MIDI source and from a playing clip.
6. **SF06 — Presets and favorites.** Save a preset with adjusted settings. Add favorites from two banks and browse them in another project. Reopen the original project and verify the bank, instrument and settings.
7. **SF07 — Portability and relinking.** Open a copy of a project with its bank located at the same relative path under a different SoundFonts root. Then remove that bank from the search path, reopen, verify the missing indication and silence, and relink using Browse and Apply.
8. **SF08 — Hybrid routing.** With no arms, send live MIDI to the selected instrument track. With one arm, repeat while another track is selected. With multiple arms, use the tracks’ MIDI input assignments. Confirm monitoring while stopped, playing and recording, and that only armed tracks record.
9. **SF09 — Performance events.** Record or import the included MIDI files. Save, reopen and play them. Check notes and velocity, pitch bend, CC1, CC11, CC64, and channel and polyphonic pressure. Record audible instrument response separately because it depends on the patch.
10. **SF10 — Export.** Export a mixed project to WAV and compare instrument identities, MIDI performance and existing track processing against playback.
11. **SF11 — Accepted workflows.** Check the retained RAT-Style Distortion, Four Oscillator, Drum Master and existing project workflows.

The intermittent hosted count-in discrepancy remains open. A passing retry leaves that item open. Physical audio timing and MIDI hardware qualification are tracked separately from these functional checks.
