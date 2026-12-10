# VMI-A01 — Research
Baseline: main after TU1. Source inspection: src/Main.cpp, src/Mixer.inc, src/MainGui.inc, src/BusInspector.inc, CMakeLists.txt, docs/feasibility.md.
JUCE MIDI input enumeration and musical routing exist. No application-level remote CC feedback was identified. Tracktion has control-surface infrastructure; exact integration at pinned revision remains unverified.
Mixer reads/writes existing VolumeAndPanPlugin parameters via audioRouting::fader; existing mixer helpers depend on GUI strip objects. Remote addressing must not depend on visible widgets. Reuse underlying track/bus parameters and existing application transport actions, including count-in and punch.
Mixer volume uses setSkewFactorFromMidPoint(-12), pan range -100..100 UI and -1..1 engine. Preserve native range and taper.
Preferred preliminary approach: small JUCE MIDI module, independent selected input/output, application-thread dispatch, changed-value feedback at ~25 Hz. Verify device ownership and avoid musical routing conflicts. No engine redesign. Investigate existing Tracktion infrastructure only as needed; do not build a general control surface framework.
Open checks: pinned API compatibility, bus/drum parameter availability, recording restrictions, track reorder semantics, device reconnect and feedback loops. Source inspection is not runtime verification.
