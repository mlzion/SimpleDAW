# SimpleDAW v0.26.4 WF3B CB1 owner retest

WF3B remains unaccepted. Record PASS, FAIL or BLOCKED for each item. Keep the configured SoundFonts resource folder and existing SF2 files when replacing the AppImage. Record the bank and patch, audio driver, rate and buffer for any failure.

## Corrective retest

1. **R01** — On a MIDI track, switch among None, Four Oscillator and SoundFont Player. Open the chosen instrument with Edit, check that effects are separate, and reopen a project from the initial WF3B build.
2. **R02** — In Adjustments, vary each of the seven sliders. Use a sustained bright patch for envelope and filter checks, a strong note for velocity, and the Pitch Bend slider to compare bend ranges. Reset to Instrument Defaults and listen again.
3. **R03** — Watch both meter channels during clip playback, live MIDI and virtual keyboard audition. Raise gain or play a chord until a channel clips, release the notes, then click the meter to reset overload.
4. **R04** — Select an instrument and use Previous/Next during playback. Listen for the new instrument on subsequent notes and check for stuck notes. Try a different installed library.
5. **R05** — Stop playback while a sustained note is sounding. The output should stop and playback should resume normally without using Panic. Check Panic separately.
6. **R06** — Switch between Audition and Adjustments and confirm the dock stays the same size. Check the three-octave keyboard, octave controls and velocity. Pitch Bend, Modulation, Expression, Sustain and Panic should work in both views.
7. **R07** — Close the SoundFont Player with the X in its titlebar. Reopen it from the instrument’s Edit button.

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


## Published Linux verification

The Ubuntu 22.04 x86-64 build at `f137a1091475300acc994b015e2aa78109833e89` passed 26/26 regression checks. The AppImage passed its SoundFont and RAT checks in extract-and-run mode and the executable's highest glibc import is `GLIBC_2.35`. The source archive matched all 298 application entries by content or symlink target and executable bit. [GitHub acceptance ZIP](https://raw.githubusercontent.com/mlzion/SimpleDAW/907b8fcc66a49ef891997857ba289f123394e908/SimpleDAW-v0.26.4-Linux-x86_64-WF3B-CB1.zip) · [SHA-256](https://raw.githubusercontent.com/mlzion/SimpleDAW/907b8fcc66a49ef891997857ba289f123394e908/SimpleDAW-v0.26.4-Linux-x86_64-WF3B-CB1.zip.sha256) · [Exact source](https://github.com/mlzion/SimpleDAW/commit/f137a1091475300acc994b015e2aa78109833e89)

R01–R07 passed using hosted Tracktion audio at 48 kHz and 128 frames and an X11 GUI fixture. Widget input produced measurable audio changes for all seven adjustments. The fixture measured both displayed meter channels for clip playback, simulated live MIDI and keyboard audition, drove the overload indicator with a clipping chord, and reset it by clicking the meter. It exercised immediate selection and navigation, the shared editor area and titlebar, same-bank switching during playback, and silence followed by audible replay after Stop. Cross-library listening and physical hardware qualification remain owner and device checks. [Corrective verification](https://raw.githubusercontent.com/mlzion/SimpleDAW/907b8fcc66a49ef891997857ba289f123394e908/Corrective-Verification.txt) · [Owner checklist](https://raw.githubusercontent.com/mlzion/SimpleDAW/907b8fcc66a49ef891997857ba289f123394e908/Owner-Acceptance.md)

## Owner results on f137a10

| ID | Result | Owner finding |
| --- | --- | --- |
| R01 | PARTIAL | Instrument selection works. The Four Oscillator editor is inappropriate for the synth. |
| R02 | PASS | Instrument adjustment sliders. |
| R03 | PASS | Metering and clipping. |
| R04 | PASS | Immediate instrument selection. |
| R05 | PASS | Stuck notes resolved. |
| R06 | PARTIAL | Improved layout requires further refinement. |
| R07 | PASS | Editor closing. |

WF3B remains open for CB2 and SF01–SF11. [CB2 retest](wf3b-cb2.md)
