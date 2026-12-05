# WF3 SoundFont Player — Master Design amendment

The owner moved WF3 ahead of WF5D. WF5C6B1 is accepted and RAT-Style Distortion is retained. Defer VST3 development, the remaining classic stomp boxes, NAM and the Four Oscillator editor revision. [RAT closeout](../testing/wf5c6b1-rat-pilot.md)

Each MIDI instrument track can select one SoundFont instrument and play it polyphonically. Keep independent per-track instrument selection, voices, MIDI controls and shaping. Support multiple SF2 files, and load complete banks once into shared sample memory wherever feasible. Switch quickly within loaded banks and release them after their last track and voice references retire. Keep SF2 files outside the executable under the existing configurable SoundFonts resource folder. Target a good-quality 100–200 MB starter library based on melodic usefulness per MB. Retain the Four Oscillator and existing native audio effects. Selective loading, streaming and advanced caching remain deferred unless measurements demonstrate a need.

WF3A produces research, headless evidence and licensed audition materials. WF3B requires an owner decision on the starter bank and review of the engine architecture, performance limits and proposed controls. Preserve each instrument’s original SoundFont programming at neutral settings. [WF3A findings and WF3B proposal](../../research/wf3a/README.md)
