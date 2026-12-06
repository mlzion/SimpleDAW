# WF3B Linux owner acceptance

Owner checks below are pending on the published Linux build. The six original [MIDI fixtures](../../research/wf3b/midi) cover pitch bend, modulation, expression, sustain, channel pressure and polyphonic pressure. They contain no program changes and can be reused with different selected instruments. Each fixture is a single track at 120 BPM and 480 PPQ. The sustain example has three note-offs before pedal-up.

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

The Linux application exposes the docked player from the MIDI track Inspector. It discovers external SF2 files under the configured SoundFonts folder and reads the instrument directory from the SF2 itself. Project state stores the library content hash, its resource-root-relative path when available, the original path, bank, program and seven settings. Same-library program requests can be submitted while playing. Applying adjustment changes or selecting a different library requires stopping playback in this build. Library and instrument references are also stored in user presets and favorites. Browse and Apply explicitly relink a missing library.

The first hosted application test saved and reopened a project, rendered its SoundFont notes to WAV, then verified silence with a missing library. The headless renderer test retained coverage of shared bank loading and stereo isolation at track 24. Physical controller and audio-device verification, track-count load tests in the application graph, and Linux acceptance packaging are pending.

Install FluidR3 GM, GeneralUser GS and MuseScore General HQ independently in the configured SoundFonts folder and retain it across application updates. [Acquisition, hashes and licensing](wf3b-library-acquisition.md)

The intermittent hosted count-in discrepancy remains an open qualification item. Passing a retry does not close it. [Original acceptance record](wf5c6b1-rat-pilot.md)

### Recorded development checks

Application revision `82d91f6480e572da3b724c9483876e270f8560f3` passed 26/26 hosted Linux CTests on Debian 13 x86-64 with GCC 14.2, Xvfb and FluidSynth 2.4.4. The application test reopened a two-instrument project, opened its Inspector editor, exported audible audio, then verified missing-bank silence. It passed five consecutive runs on the preceding revision after correcting test fixture lifetime. An earlier integration run reproduced the count-in discrepancy with 752 callbacks against 751 expected.

That Debian development executable imported glibc 2.38 symbols. The Ubuntu build below supersedes it for owner acceptance.


## Published Ubuntu 22.04 build

Application revision `09a43a357d1a63a4276d01f42f9a5ad211341ce8` passed 26/26 hosted CTests using GCC 12, Xvfb and pinned FluidSynth 2.4.4. The exact AppImage passed extract-and-run SoundFont and RAT checks on Ubuntu 22.04. Its highest executable glibc import is `GLIBC_2.35`. The matching source archive has 294 application entries verified against that Git revision by content or symlink target and Git executable flag. The package contains the test log, MIDI fixtures and checksums. [GitHub acceptance ZIP](https://raw.githubusercontent.com/mlzion/SimpleDAW/eefe505f3663b3677abc4a3aab26846f77f7178e/SimpleDAW-v0.26.4-Linux-x86_64-WF3B.zip) [SHA-256](https://raw.githubusercontent.com/mlzion/SimpleDAW/eefe505f3663b3677abc4a3aab26846f77f7178e/SimpleDAW-v0.26.4-Linux-x86_64-WF3B.zip.sha256) [Numbered owner checklist](https://raw.githubusercontent.com/mlzion/SimpleDAW/eefe505f3663b3677abc4a3aab26846f77f7178e/Owner-Acceptance.md)

The hosted test exercised the no-arm, one-arm and multiple-arm routing decisions. The one-arm run proved the nonselected armed track received MIDI and owned the recorded clip while the selected unarmed track recorded nothing. The reopened clip retained notes and velocity, pitch bend, CC1, CC11, CC64, channel pressure and polyphonic pressure. The test checked live and playback highlights, stereo peaks, offline export, relative resource-root resolution and silence before bank restoration. The owner checklist covers visual controls, overload reset, preset and favorite interactions, explicit Browse relinking and listening responses.

The production renderer completed a 60-case hosted matrix. It loaded one copy of FluidR3 GM per render context and released it on teardown. A targeted repeat with the build idle still missed 11 of 700 renderer deadlines at 96 kHz and 64 frames with 24 tracks. Mixed-project device callbacks and physical-controller qualification are open. The count-in discrepancy remains open after the passing suite. [Hosted measurements](../../research/wf3b/README.md) [Qualification notes](https://raw.githubusercontent.com/mlzion/SimpleDAW/eefe505f3663b3677abc4a3aab26846f77f7178e/Hosted-Qualification.md)
