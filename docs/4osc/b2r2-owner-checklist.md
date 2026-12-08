# SimpleDAW v0.26.5 B2R2 Linux owner acceptance

Starting revision `9424dbc9e6395fa101b63a411b44d56d5b445546` on draft [PR #55](https://github.com/mlzion/SimpleDAW/pull/55).

The Linux build workflow records the exact tested source, CTest results, 1920 × 1080 captures, package checksums, AppImage smoke test and the verified direct owner ZIP link. Use the provenance and checksum files included with the candidate.

## Live owner checks

| Check | Expected result | Owner |
| --- | --- | --- |
| Timeline workspace | Inspector toggles in both directions. Track list, toolbar and transport stay operable. Close returns to the same timeline view. | Pending |
| Six panels | Oscillators, Stereo Mixer, Filter, Amplifier, Modulation and MIDI Performance fit and remain legible with the Inspector visible or hidden. | Pending |
| Shared controls | Mixer levels and pans follow oscillator edits and vice versa. Filter and Filter ADSR open the same panel. Amplifier and Amplitude ADSR open the same panel. Both LFOs share a panel with independent controls. | Pending |
| Schematic | Solid arrows trace audio. Dashed arrows show active modulation destinations. Paired blocks highlight together. Navigation preserves a held note and its settings. | Pending |
| Output | Master fader and numerical readout stay visible with the keyboard shown or hidden. L/R levels respond independently and the clip latch clears on Reset. | Pending |
| Keyboard | Four octaves fill the width. Octave buttons move by one octave. White and black keys play softly at the top and loudly at the bottom. Hide and Close release notes and controllers. Audition notes are excluded from recording. | Pending |
| Preset selection | Category, factory and user choices load the expected patch and display its name. Favorites shows starred presets. | Pending |
| Preset save and recall | Save As copies an edited factory patch. Save user preset updates that user patch. User library and favorites persist after restarting. Project reopen retains active settings and displayed preset identity. | Pending |
| R18 | The 4OSC title displays the associated track and follows a live rename. | Pending |
| R19 | Factory entries cannot be overwritten or deleted. Removing a favorite leaves the preset intact. Cancel preserves a user preset and confirmed deletion leaves the active sound intact. | Pending |
| Accepted playback | Listen to existing projects and test physical audio/MIDI devices, transport and held-note behavior. | Pending |

The B2R2 factory library includes Init and two verification patches. B3 sound design remains at the owner authorization gate.
