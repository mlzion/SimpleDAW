# WF3B CB2 Linux owner retest

Use the same SoundFonts folder and existing SF2s. Record PASS, FAIL or BLOCKED. Give the patch/library and audio configuration for any issue.

1. **CB2-01 / R01** — Switch among None, Four Oscillator and SoundFont Player in the Inspector. Verify Four Oscillator still plays and saves, and its Edit control is disabled. Verify the SoundFont Edit button opens its own editor and the Effects section still opens real effect editors.
2. **CB2-02 / R06** — At 1920×1080, check the taller dock, equal-width Library, Category and Instrument boxes on the left, and equal-width Preset and Favorite boxes on the right. Check Browse, Prev, Next, Save Preset, Favorite and Linux button text.
3. **CB2-03 / R02–R05, R07** — Alternate Audition and Adjustments. Confirm controls and stereo/clipping meters still work, patch selection is immediate, Stop clears sustain and active notes, and X closes the editor.
4. **CB2-04** — Try the existing three libraries. Note observed startup and patch-switching times, paths, and any interruption. The loading report describes the hosted comparison and future recommendation.

## Original acceptance checklist

1. **SF01** — Discover installed and user SF2 banks, including a non-GM bank. Browse by category and select another bank or instrument.
2. **SF02** — Play two instruments with independent dry stereo routing. Check track EQ, effects, meters, mute, solo, volume and pan.
3. **SF03** — Switch during playback and check held notes, sustain, release and Panic.
4. **SF04** — Check the seven adjustments, reset, stereo clipping and overload reset.
5. **SF05** — Audition the keyboard at different octaves and velocities. Check incoming and clip-playback highlights.
6. **SF06** — Save a preset and cross-library favorites. Reopen a project and verify instrument identities and saved settings.
7. **SF07** — Move a copy of a project to a new resource root. Remove its SF2 from the search path, reopen and relink using Browse. Confirm silence before relinking.
8. **SF08** — Exercise no-arm, one-arm and multiple-arm MIDI routing while stopped, playing and recording. Verify only armed tracks record. A virtual MIDI source is suitable for functional testing.
9. **SF09** — Record or import the performance MIDI fixtures, reopen and play them. Confirm that messages are retained and report the audible response separately for each instrument.
10. **SF10** — Export a mixed project and compare the instrument, performance and track processing with playback.
11. **SF11** — Check accepted RAT, Four Oscillator, Drum Master and existing project workflows.

The intermittent hosted count-in discrepancy and physical-device timing and MIDI qualification remain open.

Application source revision: 8998630bf1545a7438ee9511d7142df32dcc7e4d. [SoundFont loading](Research/loading-report.md) · [Four Oscillator](Research/four-oscillator.md)
