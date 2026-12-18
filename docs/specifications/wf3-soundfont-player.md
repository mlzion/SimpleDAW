# WF3 SoundFont Player — Master Design amendment

The owner moved WF3 ahead of WF5D. WF5C6B1 is accepted and RAT-Style Distortion is retained. Defer VST3 development, the remaining classic stomp boxes, NAM and the Four Oscillator editor revision. [RAT closeout](../testing/wf5c6b1-rat-pilot.md)

Each MIDI instrument track can select one SoundFont instrument and play it polyphonically. Keep independent per-track instrument selection, voices, MIDI controls and shaping. Support multiple SF2 files, and load complete banks once into shared sample memory wherever feasible. Switch quickly within loaded banks and release them after their last track and voice references retire. Keep SF2 files outside the executable under the existing configurable SoundFonts resource folder. Target a good-quality 100–200 MB starter library based on melodic usefulness per MB. Retain the Four Oscillator and existing native audio effects. Selective loading, streaming and advanced caching remain deferred unless measurements demonstrate a need.

WF3A produces research, headless evidence and licensed audition materials. The owner auditioned all three WF3A banks and approved them for further WF3B evaluation. Preserve each instrument’s original SoundFont programming at neutral settings. [WF3A findings and WF3B proposal](../../research/wf3a/README.md)

## WF3B approved production design

### Accepted baseline

The original accepted commit `95f3420c7c0ac55c043f542da295f6d71fbba132` was unavailable. The owner authorized reconstruction from its corresponding-source archive. Recovery commit `714f0eae2f83b7c763a93a086db5a06e93db4171` matches all archived application entries, including the RAT implementation. Use it as the implementation parent. [Recovery evidence](../testing/wf5c6b1-baseline-recovery.md) [Accepted archive and checksums](../testing/wf5c6b1-rat-pilot.md#final-owner-acceptance--r01r10-pass)

### Engine and resources

Use FluidSynth with one instrument per MIDI track and one bank load per shared render context where feasible. Allocate independent MIDI routing, channel state and dry stereo outputs for the existing 24-track architecture. Route each output through existing track EQ, inserts, meters, mute, solo, volume and pan, and through offline export. Prepare on-demand banks away from the audio callback and reclaim them after the final track and voice references retire. Qualify held notes and switches during playback, including uncached selections and tail retirement.

Discover SF2 files in the configurable SoundFonts resource folder, including non-GM banks. Use actual bank and program identifiers. A missing library must remain identifiable and relinkable without silent substitution. Keep banks external and reusable across application upgrades. Qualify FluidR3 GM, GeneralUser GS and MuseScore General HQ. Release each bank separately only where redistribution rights are verified. Provide upstream acquisition instructions for the remainder. [WF3A bank audit and upstream links](../../research/wf3a/libraries.md)

### Inspector and performance controls

Use a dedicated SoundFont Player editor from the Inspector, with the established Effects Editor styling. Provide library, category and instrument selectors, previous/next instrument, favorites browsing and toggle, preset selector and Save, stereo clip meters with overload reset, and Reset to Instrument Defaults. Use wide vertical bars with hollow handles, titles above and numerical readouts below.

| Adjustment | Default |
| --- | --- |
| Gain | 0 dB |
| Attack | Original instrument |
| Release | Original instrument |
| Filter cutoff | Original instrument |
| Resonance | Original instrument |
| Velocity sensitivity | Normal |
| Pitch bend range | ±2 semitones |

The Linux implementation allows gain from −60 to +12 dB, attack and release offsets from −2,400 to +2,400 timecents, cutoff offsets from −2,400 to +2,400 cents, resonance offsets from −12 to +12 dB, velocity sensitivity from 0% to 200%, and pitch bend range from 0 to 24 semitones. Envelope and filter controls apply offsets to FluidSynth generators, so each SF2 layer retains its programmed baseline and generator limits. An offset of zero preserves the instrument value. Save the bank identity and these seven settings in user instrument presets and project state. Favorites persist across projects and banks. Presets reference the library and exclude track EQ and effects.

The three-octave keyboard has octave navigation and adjustable audition velocity. Highlight incoming physical MIDI and clip notes. Space permitting, add spring-return pitch bend, modulation, expression, sustain and Panic, and make the keyboard collapsible. Virtual performance controls emit MIDI messages. Transpose, octave and fine tuning, and dedicated EQ, compression, reverb and chorus controls are outside this player.

### Live routing and ownership

With no MIDI tracks armed, monitor the selected MIDI instrument track. With one armed, monitor that track regardless of selection. With multiple armed, route by MIDI input assignments. Only armed tracks record. Live monitoring operates in stopped, playback and recording transport states. Apply the same policy across existing and future MIDI instruments.

Preserve note on/off with velocity, pitch bend, CC1, CC11, CC64, channel pressure and polyphonic pressure where supported in recorded MIDI and playback. Qualify preservation separately from the response of each tested instrument. MIDI performance belongs to the clip and travels through editing, duplication, cloning and export. Future DAW parameter automation is track-owned.

### Sequencing and qualification

1. Use the verified recovery commit and carry forward the hosted transport monitoring record.
2. Qualify the shared render graph, existing track processing, transport and offline output. Investigate the WF3A overruns in hosted and physical-interface contexts.
3. Implement resource discovery, missing-library recovery, preset and favorites persistence and the dedicated editor. Verify reopening and project exchange without silent fallback.
4. Implement and exercise common live MIDI routing and recording across the SoundFont Player and existing instruments. Use MIDI fixture playback and virtual input for functional owner acceptance without specialized hardware.
5. Run regression, memory, callback and switching verification. Record automated, hosted and physical-device results independently. Deliver the Linux AppImage, corresponding source archive, hashes, test records and numbered owner checklist.

The Linux acceptance build completed hosted sequencing through packaging. The numbered owner checks and pending physical-device qualification are tracked in the acceptance record. [WF3B qualification and acceptance](../testing/wf3b-soundfont-player.md)

### Deferred workflow

Defer controller overdubbing, re-recording individual performance parameters, selectable Piano Roll performance lanes and manual controller drawing. Defer DAW-wide MIDI Learn, VST3 hosting and editor integration, and outstanding WF3 and platform qualification items outside the approved scope.

The future instrument-independent Piano Roll composition tool will port ChordMidi’s musical logic for key and scale, chord qualities, inversions, voicings, chromatic chords and transposition. It will generate ordinary editable MIDI notes and leave room for step sequencing and arpeggiation. The browser audio engine stays outside that port. [ChordMidi reference](https://github.com/mlzion/small-apps/tree/main/chordmidi)

## WF3B CB1 corrections

The Inspector has an Instrument section with None, Four Oscillator, and SoundFont Player for ordinary MIDI tracks. Edit opens the selected instrument editor. Effects retain their own insert controls. Existing projects identify the instrument from their saved synth or SoundFont state. The instrument selector reserves an extension point for future instrument types.

The SoundFont Player applies selected patches and previous/next requests immediately. The renderer receives adjustment and patch changes at audio block boundaries. A different bank is prepared through the graph before use. Stop clears voices and sustain. The dock includes a titlebar with an X, stereo peak/overload indication, and Audition and Adjustments views sharing the same area. Pitch bend, modulation, expression, Sustain, and Panic stay visible in both views. [Correction verification and owner retest](../testing/wf3b-cb1.md)

## WF3C MIDI Performance and Expression Editing

WF3C is approved as a design direction. Schedule it after the dedicated Four Oscillator work and before VST3 hosting. CB1 does not implement WF3C.

The Piano Roll remains the primary MIDI editor. Its Notes view retains note placement, note editing and velocity editing. Its interchangeable Expression view occupies the full note workspace and lets the user choose a performance data type. It supports drawing, including freehand drawing, selecting, moving, modifying and deleting controller events using existing SimpleDAW interaction conventions.

Initial types are pitch bend, modulation (CC1), expression (CC11), sustain (CC64), channel aftertouch and polyphonic aftertouch. Events belong to the MIDI clip and are independent of its assigned instrument. Future DAW parameter automation remains track-owned.

Expression recording captures movements for the chosen controller type while existing MIDI notes play. It preserves notes and unrelated controller data, works independently of general note overdubbing, and supports undo per recording pass. Physical MIDI keyboards and controllers are the preferred live input.

The following require design approval before implementation.

- Controller re-recording and replacement rules
- Loop recording behavior
- Clip boundary behavior
- Cloned clip behavior
- Polyphonic aftertouch editing and note association
- On-screen controller recording integration

[Development plan](../tasks/wf3-development-plan.md)

## WF3B CB2 refinement

The SoundFont dock is 410 pixels high at the target resolution, about 12% taller than CB1. Library, Category and Instrument share aligned widths on the left. Preset and Favorite share aligned widths on the right. Audition and Adjustments share the central workspace. Performance controls and stereo metering remain accessible in both views. The Inspector keeps Four Oscillator selectable, with its editor control unavailable until the dedicated editor is implemented. [Owner CB1 results](../testing/wf3b-cb1.md#owner-results-on-f137a10) · [CB2 retest](../testing/wf3b-cb2.md)

The loading study retains whole-bank playback for CB2. A future worker-based preparation design and audited bank-variation categories require owner approval for substantial changes. Existing SF2s and bank/program identities are preserved. [Loading report](../../research/wf3b-cb2/loading-report.md)

## Dedicated Four Oscillator instrument development

Schedule after WF3B acceptance. The aim is a useful self-contained simple synth, with a dedicated editor, intuitive synthesis controls and existing SimpleDAW conventions. Provide instrument preset save/load, stereo metering and clipping indication, and standard MIDI performance support. The initial target is 40–60 quality factory presets for bass, leads, pads, strings, brass, plucked sounds, bells, keys, vintage analog and experimental sounds. Avoid unnecessary duplication of the DAW's effects. The final specification and preset target require owner approval following the capability review. [Tracktion capability report](../../research/wf3b-cb2/four-oscillator.md)

## Deferred percussion collection refinement

After instrument development and VST3 integration, inventory the three libraries' percussion and retain the widest practical variety of distinct acoustic, orchestral, Latin, ethnic, electronic and special sounds. Render individual stereo WAVs in the workspace with FluidSynth and global reverb/chorus off. Preserve natural decay and appropriate level consistency and dynamics. Retain Soft, Mid and Hard variants where strike intensity changes timbre. Remove duplicates and variants that only change level. Use Master Drum filename-based categories and record library, bank, kit, MIDI note and strike intensity. Verify licensing and redistribution before delivery. Do not set an arbitrary sample-count cap. Preserve the extraction script and deliver a separate resource package. A GUI utility and Master Drum engine changes are outside this refinement. No extraction occurs during CB2.

## Development sequence

See the [Master Development Roadmap](../MASTER_DEVELOPMENT_ROADMAP.md) for current phase ordering, and [formal acceptance](../acceptance/v0.26.4-wf3b-cb3.md) for WF3B closure.

## WF3B CB3 category and dynamic loading

Store the browser category independently with each SoundFont track, defaulting to All. Category filtering reads preset metadata and does not request samples. The selected bank and program stay assigned to the track.

A worker prepares the newest selected patch. Once ready, the audio graph adopts it at the next block, independent of musical position. New notes use the new patch. Already sounding voices keep their earlier patch, with note-off and controller events reaching those voices until they finish. The worker reclaims obsolete voices and samples. Multiple instances reuse matching sample regions via FluidSynth's default sample cache. Loading and sample reclamation stay off the callback. A pending selection is indicated in the editor. The arranged instrument remains a track setting. Arrange concurrent instruments on separate tracks. MIDI program changes are outside WF3B.

## Pre-v1.0 project compatibility policy

See the [project-wide compatibility policy](../../AGENTS.md#pre-v10-project-compatibility).

[CB3 restored SoundFont lifecycle audit](../audits/v0.33.0-b2-z1-cb3-soundfont.md)

## B2-CB4 live preparation

[Cold live restoration and editor verification audit](../audits/v0.33.0-b2-cb4-soundfont.md) covers the shared worker, cache validity, and independent offline preparation. The owner accepted CB3 renderer reuse and CB4-R1 responsiveness, including approximately 14 seconds for initial preparation of the large bank with loading indication and a responsive GUI. [B2 acceptance](../acceptance/v0.33.0-B2.md)
