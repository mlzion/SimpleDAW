# SimpleDAW v0.26.4 · WF5B Batch 2

TC1 application `8acd05e68b3c368893f90d63fecba94d6305ed9d` passed 11/11 owner checks and is the accepted Linux baseline. This closes W21, W24 and CB1 REG03. Preserve earlier builds and checksums. [TC1 acceptance](wf5b-tc1.md#owner-result--1111-pass)

## Owner checklist

| ID | Live retest |
| --- | --- |
| B201 | Insert Parametric EQ, Limiter and Noise Gate on an audio and a MIDI instrument track. Open each through the Inspector. Verify independent per-insert bypass and the eight-insert limit. |
| B202 | Confirm EQ defaults of 100/400/2500/8000 Hz, 0 dB and Q 0.70. Audition both shelves and bells. Verify logarithmic frequency travel, bipolar gain and the independent Inspector track EQ. |
| B203 | Confirm Limiter threshold −1 dB and release 100 ms. Feed peaks and verify reduction feedback and level behavior. Threshold controls the second stage and automatic makeup. It is a sample-domain processor with a 0 dBFS sample clamp. |
| B204 | Confirm Gate defaults of −48 dB, 10:1, 2 ms and 120 ms. Audition transitions between louder material and quieter input. Verify attenuation feedback. |
| B205 | Verify vertical sliders, editable readouts, default reset and Undo/Redo. While bypassed, verify the flashing yellow button, gray Inspector row and editable controls. |
| B206 | Load factory presets, modify a value, check the modified indicator, and save a new user preset. Recall it in another project. Confirm factory names are protected and preset recall is one Undo step. |
| B207 | Verify input/output meters, overload latch and click reset, 0 dBFS reference and dry-path metering while bypassed. Verify accepted Inspector and timeline meter geometry. |
| B208 | Copy and paste an individual effect and apply track settings. Change a copy independently. Reorder a mixed chain, reopen the project and export audio. |
| B209 | Check drum routing and the previously accepted Compressor and Reverb workflows. |
| B210 | Repeat TC1 loop starts, punch recording and record with count-in. Check the edit-cursor start, actual captured boundaries and recording alignment. |

Batch 3 awaits live owner acceptance and separate authorization.
