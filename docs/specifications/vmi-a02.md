# VMI-A02 — Fixed MIDI protocol
Owner-approved channel groups and zero-based ten-CC blocks; transport and recording mode approved. Commands and feedback use identical addresses on independent ports. Standard 7-bit values only.
| Channel | Destination |
|---|---|
| 1 | Standard tracks 1–12 |
| 2 | Standard tracks 13–24 |
| 3 | Drum lanes 1–12 |
| 4 | Drum lanes 13–16 |
| 5 | Master, FX1, FX2, Drum Master |
| 6 | Transport/global |
| 7–16 | Reserved |
Mixer base = zero-based index within channel × 10. Offsets: 0 volume, 1 pan, 2 mute, 3 solo, 4 arm, 5 FX1 send, 6 FX2 send, 7 low EQ, 8 mid EQ, 9 high EQ. All ten offsets implemented in B2, subject to destination support. CC120–127 ignored. Missing destinations ignored.
Implementation convention: current displayed order within category; reorder changes addresses. Verify drum lane and Drum Master availability; report unsupported controls.
Channel 6: CC0 Play, CC1 Stop, CC2 Record (127 press, ignore release); CC3 Pause (127 press), CC4 Loop (0 off, 127 on); CC5 recording mode (0 Normal, 127 Punch). Preserve application transport semantics and mode restrictions. Feedback 0/127 actual state, not command echo.
Volume: native mixer range and taper, midpoint approximately -12 dB. Pan: 0 left, 64 exact center, 127 right. Inverse conversions for feedback. VMI handles reverse learn; no DAW learn UI.

B2: Mute, Solo and Arm accept absolute 0/127. Volume range -60 to +6 dB with native taper; FX sends -100 to +6 dB, midpoint -18 dB, rounded to 0.1 dB; EQ gains -12 to +12 dB, CC64 exactly zero, rounded to 0.1 dB. Arm applies to standard tracks with enabled input and stopped transport. Master has no Solo, Arm or sends; FX returns use audition Solo and have no Arm or sends. Drum lanes share Drum Master sends. Unsupported controls are ignored. Feedback reflects actual state; occupied addresses refresh on detected reconnect and destination changes. Empty slot identity and dynamic metadata are not implemented. Full physical qualification deferred.
