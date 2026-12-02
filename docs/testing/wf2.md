# SimpleDAW v0.26.4 WF2 owner acceptance

WF2 continues from documentation closeout `932e200` and accepted WF1B application baseline `63e0d7e`. The baseline remains the reference for the approved mouse gestures and focus behavior. [WF2 design and parameter reset inventory](../specifications/wf2-interface-cleanup.md)

| ID | Coverage | Owner check |
| --- | --- | --- |
| W08 | Menu inventory, native recording fixture using Inspector arming | Verify ARM menu entries are gone. Assign and arm inputs in the Track Inspector and check monitoring while recording. |
| W09 | Settings menu inventory, native Devices and backend-switch checks | Open Devices and Monitoring Report from Settings. Toggle Enable Drum Master and verify the checked state. |
| W10 | Menu order and About command | Confirm Help is last and opens About. |
| W11 | Inspector synth insertion, instrument eligibility, VST3 chooser and project persistence paths | Add the built-in synth on a MIDI track, reopen the project and verify it remains first in the chain. A second synth must be unavailable. Use the VST3 chooser with a compatible installed plugin if available. |
| W12 | Reverb placement in the Inspector, existing Effects Editor suite | Add Reverb, reopen a project with existing Reverb and verify settings, bypass and effect order. |
| W13 | Button bounds, activation, ordinary track limit and Insert menu commands | Add each track type from both entry points. Verify the controls disable at 24 ordinary tracks and while transport prevents creation. |
| W14 | Single-track, track-group, clip, clip-group, drum and empty selection insertion | Check each insertion reference, including a collapsed Drum Master. Confirm only the new track has editing focus. Undo and redo creation, then save and reopen. |
| W15 | Left bottom bounds and native MIN/MAX toggle | Toggle twice in the arrangement and with the Inspector, Piano Roll and Drum Pattern Editor visible. Confirm rows stay aligned. |
| W16 | Model mutation, reset arbitration, history and default inventory | Change each listed parameter, double-click the slider track or thumb, and check its default. Undo once, redo, save and reopen. Repeat playback-safe adjustments during playback. Verify excluded controls and fade protections retain their interactions. |

For regression acceptance, repeat the previously approved musical editor click, drag, velocity and selection gestures. Check ruler isolation, linked edits, exclusive focus, the selected-item flash, and the steady contextual parent outline. Use a disposable project.
