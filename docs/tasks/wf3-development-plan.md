# WF3 development plan

1. Deliver WF3B CB2. Preserve CB1 owner passes and retest the Instrument section and SoundFont editor layout. Complete SF01–SF11 for WF3B acceptance.
2. WF3B is closed on CB3. The dedicated Four Oscillator phase has an [A01 decision record](../specifications/v0.26.5-4osc-a01.md) and a [proposed development and verification plan](../4osc/development-plan.md). Implementation requires owner and design reviewer review and explicit authorization.
3. Implement WF3C MIDI performance and expression editing after the synth work. Resolve recording and editing details under separate approval. Keep clip-owned MIDI data separate from track-owned DAW automation.
4. Develop VST3 instrument and effect hosting, including plugin editor integration.
5. Generate the standalone SoundFont percussion sample collection as a refinement after instrument development and VST3 integration.

The intermittent count-in investigation, physical hardware qualification and previously approved deferred features remain tracked. [WF3 Master Design](../specifications/wf3-soundfont-player.md)

CB2 acceptance moved WF3B to CB3 for R08 and owner-approved dynamic loading. Close WF3B and v0.26.4 only after successful CB3 owner acceptance. The next task is a comprehensive project documentation and roadmap reorganization. Four Oscillator development does not start in CB3.

Backward compatibility and migration between pre-v1.0 development builds are not required. Identify breaking changes in delivery notes. Verify saving, loading and restoration in the current build.
