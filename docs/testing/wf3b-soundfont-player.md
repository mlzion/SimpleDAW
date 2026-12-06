# WF3B owner acceptance preparation

All checks below are pending a WF3B build. The six original [MIDI fixtures](../../research/wf3b/midi) cover pitch bend, modulation, expression, sustain, channel pressure and polyphonic pressure. They contain no program changes and can be reused with different selected instruments. Each fixture is a single track at 120 BPM and 480 PPQ. The sustain example has three note-offs before pedal-up.

| ID | Owner check |
| --- | --- |
| SF01 | Discover the installed and user SF2 banks, including a non-GM bank. Browse by category and choose a different bank or instrument. |
| SF02 | Play two SoundFont tracks with independent instruments and dry stereo routing. Verify track EQ, effects, meters, mute, solo, volume and pan. |
| SF03 | Switch instruments during playback and check held notes, sustain, clean release and Panic. |
| SF04 | Check the seven adjustments, reset, stereo clipping and overload reset in the Inspector editor. |
| SF05 | Audition the on-screen keyboard, change its octave and velocity, and check incoming and clip-playback highlights. |
| SF06 | Save a preset and a cross-library favorite. Reopen the project and verify both instrument identities and the saved settings. |
| SF07 | Make a copy of the project, remove its SF2 from the search path, reopen, and relink it. Verify no other instrument plays before relinking. |
| SF08 | Check no-arm, one-arm and multiple-arm MIDI routing with a virtual MIDI source or the hosted injection fixture. Confirm only armed tracks record. |
| SF09 | Record or import the performance fixtures, reopen and play them. Confirm that the events are retained and report the audible response separately for each instrument. |
| SF10 | Export a mixed project containing SoundFont tracks and compare the rendered instrument, clip performance and existing track processing. |
| SF11 | Confirm the accepted RAT insert, Four Oscillator, Drum Master and existing project workflows remain available. |

Hosted and automated results will record build, software source, sample rate and buffer. Physical-device verification records interface, driver and glitches separately. Specialized MIDI hardware is optional for functional owner acceptance.

## Build publication prerequisite

Before presenting any WF3B build for these checks, complete the owner-approved publication gate and attach the delivery report to this checklist. Report **BLOCKED — NOT READY FOR OWNER ACCEPTANCE** if any required publication or verification check fails or remains unverified. [Mandatory Build Publication Standard](../specifications/build-publication-standard.md)

## Initial headless renderer check

Build with `-DSIMPLEDAW_TEST_SOUNDFONT=ON` and FluidSynth development headers. Set `SIMPLEDAW_TEST_SF2` to the path of the qualified FluidR3 GM bank before running `ctest -R '^soundfont_renderer$' --output-on-failure`. The test verifies one loaded bank with 24 instruments, dry stereo isolation on track 24, sustain across program selection and panic. Tracktion graph integration, application behavior and physical-device performance remain pending.
