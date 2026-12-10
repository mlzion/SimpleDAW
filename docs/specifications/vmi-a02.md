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
Mixer base = zero-based index within channel × 10. Offsets: 0 volume, 1 pan, 2 mute, 3 solo, 4 arm, 5 FX1 send, 6 FX2 send, 7 low EQ, 8 mid EQ, 9 high EQ. Only 0/1 implemented; remaining reserved. CC120–127 ignored. Missing destinations ignored.
Proposed implementation convention: current displayed order within category; reorder changes addresses. Verify drum lane and Drum Master availability; report unsupported controls.
Channel 6: CC0 Play, CC1 Stop, CC2 Record (127 press, ignore release); CC3 Pause and CC4 Loop reserved; CC5 recording mode (0 Normal, 127 Punch). Preserve application transport semantics and mode restrictions. Feedback 0/127 actual state, not command echo.
Volume: native mixer range and taper, midpoint approximately -12 dB. Pan: 0 left, 64 exact center, 127 right. Inverse conversions for feedback. VMI handles reverse learn; no DAW learn UI.
