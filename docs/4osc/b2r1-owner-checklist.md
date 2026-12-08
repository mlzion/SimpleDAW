# SimpleDAW v0.26.5 B2R1 owner and design review checklist

Record the artifact name, source SHA, Linux distribution, desktop scale, audio device and MIDI controller. Verify the ZIP, AppImage and source archive SHA-256 values before testing. The build is an owner/design review candidate; record pass, fail or unverified for every activity.

## Automated status — 2026-12-07

- Linux build succeeded at PR head `4ff921038e930d5a39323bb35bb8bcf8dec4c78c` (Actions run #26, `47922390631`). CTest passed 29/30 tests; `four_osc_editor` fails at the hosted CC11 expression check. See `docs/4osc/b2r1-technical-handoff.md` for the exact assertion and harness corrections.
- Earlier GUI checks in that test pass through block navigation during a sounding note, stereo overload display, and clipping reset. The remaining expression assertion checks silence at CC11=0 and restored audio at CC11=127 in one combined condition; the log does not show which side failed. The owner authorized B2R1 recovery on 2026-12-08. Use the build provenance and regression report included in the owner bundle for the delivery result.
- Run `47900851319` (Actions run #13) ended in `startup_failure` before job startup. The web page showed GitHub's generic unexpected-service-error notice with no job logs. Retry was refused by the UI and API. An empty commit on the same branch triggered a fresh push workflow; subsequent Actions runs started normally.
- The workflow stopped at CTest, so no screenshots, AppImage, source archive, checksums or durable owner ZIP were uploaded. There is no downloadable build artifact yet.

## Editor layout and navigation

- Open Four Oscillator from the Inspector at 1920 × 1080. Review every editing panel with the Inspector visible and hidden using the matching screenshots in the build bundle. Toggle and resize the Inspector. Confirm the timeline boundaries, track list, Inspector and transport remain usable.
- Select Oscillators, Stereo Mixer, Filter, Amplifier, Master Output, Filter ADSR, Amplitude ADSR, Global LFO 1, Global LFO 2 and MIDI Performance. Confirm the selected block is highlighted and only its contextual controls appear in the right panel.
- Use the four oscillator selectors and confirm each oscillator retains independent settings. Use both LFO selectors and confirm each global LFO retains independent settings.
- Change editing focus while a note is sounding and while playback/recording runs. Confirm navigation does not modify parameters, stop playback, reset notes or add history actions.
- Inspect solid directional oscillator → mixer → filter → amplifier → master audio paths and distinct dashed ADSR/LFO modulation paths. Change each LFO's destination and oscillator targets; confirm the schematic follows the saved routes and the two global LFO assignments remain independent.
- Confirm the master output level, stereo meters, left/right clipping indicators and clipping reset remain visible while every block is selected.

## Audition and project behavior

- Toggle the audition keyboard overlay open and closed. Play notes, use pitch bend, modulation, expression and sustain, close the overlay, switch tracks and close the editor. Confirm audition notes/controllers return to neutral and notes never enter an armed recording.
- Exercise track switching between versioned 4OSC tracks, a legacy 4OSC track and another instrument. Confirm titles and bound track names update, the timeline view returns on close and the Inspector remains visible and resizable.
- Edit parameters, switch blocks and oscillator/LFO focus, then undo and redo. Save and reopen the project; confirm parameter values and modulation routes persist.
- Continue the accepted B1/B1Q checks: waveforms, PWM, cutoff modulation, filter modes/slopes/resonance, envelopes, panning, voice modes, bend, CC1/CC11/CC64, save/export, legacy behavior, hosted audio and physical device qualification.

## Limitations and open checks

- Preset selection, previous/next and Save are reserved in the title bar and intentionally have no B3 behavior.
- This GUI redesign does not change synthesis, MIDI behavior, state format, parameter ranges or capabilities.
- Physical MIDI/audio, listening quality, high-DPI behavior and any workflow item marked unverified remain open until owner testing records results.
