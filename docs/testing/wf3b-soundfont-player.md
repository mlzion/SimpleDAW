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

## Initial headless renderer check

Build with `-DSIMPLEDAW_TEST_SOUNDFONT=ON` and FluidSynth development headers. Set `SIMPLEDAW_TEST_SF2` to the path of the qualified FluidR3 GM bank before running `ctest -R '^soundfont_renderer$' --output-on-failure`. The test verifies one loaded bank with 24 instruments, dry stereo isolation on track 24, sustain across program selection and panic. Tracktion graph integration, application behavior and physical-device performance remain pending.

## Hosted integration

The Linux application exposes the docked player from the MIDI track Inspector. It discovers external SF2 files under the configured SoundFonts folder and reads the instrument directory from the SF2 itself. Project state stores the library content hash, its resource-root-relative path when available, the original path, bank, program and seven settings. Same-library program requests can be submitted while playing. Applying settings or selecting a different library requires stopping playback in this draft. Library and instrument references are also stored in user presets and favorites. Browse and Apply explicitly relink a missing library.

The first hosted application test saved and reopened a project, rendered its SoundFont notes to WAV, then verified silence with a missing library. The headless renderer test retained coverage of shared bank loading and stereo isolation at track 24. Physical controller and audio-device verification, track-count load tests in the application graph, and Linux acceptance packaging are pending.

Install FluidR3 GM, GeneralUser GS and MuseScore General HQ independently in the configured SoundFonts folder and retain it across application updates. [Acquisition, hashes and licensing](wf3b-library-acquisition.md)

The intermittent hosted count-in discrepancy remains an open qualification item. Passing a retry does not close it. [Original acceptance record](wf5c6b1-rat-pilot.md)

### Recorded development checks

Application revision `82d91f6480e572da3b724c9483876e270f8560f3` passed 26/26 hosted Linux CTests on Debian 13 x86-64 with GCC 14.2, Xvfb and FluidSynth 2.4.4. The application test reopened a two-instrument project, opened its Inspector editor, exported audible audio, then verified missing-bank silence. It passed five consecutive runs on the preceding revision after correcting test fixture lifetime. An earlier integration run reproduced the count-in discrepancy with 752 callbacks against 751 expected.

The development executable imports glibc 2.38 symbols. The existing Ubuntu 22.04 AppImage target uses glibc 2.35. Production packaging, the remaining interface controls and performance qualification are open.
