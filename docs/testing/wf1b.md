# SimpleDAW v0.26.4 WF1B musical editor workflow

## Accepted baseline

The accepted WF1A CB1 AppImage embeds `86e831f235aa356b6289c9ef3c50edab3dc97463`. The package checksum, corresponding source revision and branch ancestry were verified before editing. The branch already included the documentation-only follow-up `62d8cb2`. Draft PR #33 remains the integration vehicle.

The owner passed CB1 R01–R09 and R11. R10 was N/A because no crash occurred. JACK recording, playback and restart passed. ALSA operation and restart passed through the default PipeWire device at 44,100 Hz and 512 samples, with input and output channels 1 + 2 enabled. Independent mono and stereo capture and the Piano Roll `PITCH -` label passed. Direct ALSA hardware access is still unqualified. The original crash root cause remains unconfirmed, and the startup recovery system remains in the baseline. Linux VST3 qualification remains deferred.

The authoritative WF0 foundation audit and complete W01–W29 workflow register have been requested. The current repository register records historical material and partial reconciliation. The WF1B identifiers below follow the owner's WF1B authorization.

## Completion and playback restrictions

| ID | Implemented behavior | Transport |
| --- | --- | --- |
| W01 | A new drum hit uses the editor's last committed velocity. A group drag remembers the final velocity of the directly adjusted step. The preference survives clip and editor changes within the current project and resets to the existing drum default of 100 on project change. Subdivisions retain their step velocity. | Stopped, existing velocity guard |
| W02 | Plain double-click deletes the note or drum step targeted by the first click. A drum step includes its subdivisions. Shift+double-click retains the drum subdivision popup. The first click on an occupied target only performs ordinary selection and audition. An empty-space double-click has only the ordinary first-click behavior. | Stopped, existing edit guard |
| W03 | A light blue inner outline identifies the parent of selected clips or the focused editor clip. The active editing area retains its existing border, independent selection, Inspector context and UAT dispatch. | Passive display and existing focus behavior in all states |
| W04 | Drag from empty velocity-panel space to select visible bars and the underlying events. Dragging a bar retains velocity adjustment. Group changes use one bounded relative delta and one undo transaction. | Stopped, existing editing guard |
| W05 | Right-click the existing time window badge to fit selected clips to their exact outer bounds. Selection, cursor and focus are unchanged. The operation uses the existing stopped-state range setter and retains loop and punch rules. | Stopped |
| W06 | The pressed ruler control uses amber until release, cancellation or target loss. The independent playback cursor keeps its existing treatment. | Stopped for active ruler gestures; passive playback cursor unchanged |
| W07 | Opening the Drum Pattern Editor reveals its parent row above the dock and brings the clip into view where possible. Track List and Timeline remain vertically synchronized. Closing restores the previous arrangement zoom and scroll position. | Existing editor navigation and reveal behavior; no new model edits during playback or recording |

Note and hit mutations run on the message thread through the shared linked MIDI mutation model. Native interaction and current regression tests qualify the changed gestures while stopped. The existing audition test verifies note-off when switching editor context or starting playback. Playback qualification of structural mutations, including active MIDI note termination on deletion or linked modification, remains open for WF6. Recording protections stay in force.

## Owner acceptance checklist

1. Draw a drum hit, adjust it, and draw another. Change a group and verify new hits use the directly adjusted hit's final value. Close and reopen the editor, then open a different project to check the reset.
2. In both Draw and Select, double-click an existing note and an existing drum step. Verify only the targeted event is deleted, including subdivisions in the targeted drum step, and test Undo/Redo and a linked clip. Double-click empty space and drag the second press to check cancellation. Use Shift+double-click to open drum subdivisions.
3. Select a clip, open its editor, and click a track. Check the light blue parent outline, active area and Inspector context. Try UAT commands in each area.
4. Marquee two different-velocity bars from empty panel space. Drag one selected bar to each velocity limit and check both values, common delta, one Undo and linked propagation.
5. With a visible time window, right-click its badge for one and several off-grid selected clips. Verify exact bounds, unchanged cursor and focus, and no change when no clips are selected. Hold each ruler handle, then release or press Escape to check the amber indication.
6. Open a drum clip with the arrangement scrolled or zoomed in. Verify the Master row stays visible above the editor and closing restores the view. Check ordinary JACK or PipeWire recording, playback, and restart on the owner interface.

## Implementation revisions

- `87695ee` remembers drum velocity, adds velocity panel marquees, and introduces targeted Piano Roll deletion.
- `38e885f` adds parent context, exact time window fit, amber ruler states, and Drum Pattern Editor reveal.
- `9dd4ea4` and `170456b` add editor, focus, ruler, overlapping note and linked source regressions.
- `4ec62b8` and `e644bf9` implement targeted drum deletion, retain the modified subdivision gesture, and cover deletion of subdivided steps.

The AppImage, source archive and debug symbols were produced from `e644bf9072365afec4448557bdaa60574f2c5fb7`, GNU build ID `75d7f2a097206637d35f06b5643789805a3bc8e9`. The source and symbols match the packaged executable. GDB resolved `drumMouseUp`. SHA-256 checks passed.

## Linux verification

- **18/18** CTests passed on Ubuntu 22.04 with GCC 12 and the existing dependency revisions. Regression coverage includes editor focus and UAT, overlapping and linked note deletion, empty clicks and drag cancellation, drum subdivisions, group history, time window fit and cancellation, layout, audio routing, and MD0.
- Native X11 input exercised permanent UAT, window fit and amber press feedback, note and drum panel marquees, note and drum deletion, group editing, remembered drum velocity, linked edits, and Undo/Redo. The VST3 chooser opened and cancelled. Third-party plugin loading remains unqualified.
- Packaged startup recovery passed after SIGKILL during initialization, invalid saved settings and an unavailable endpoint. Explicit safe start and last-known-good restore passed.
- The packaged JACK dummy fixture captured separate asymmetric mono files and the ordered two-channel stereo file in one take, reopened and recorded through the saved routes, and verified monitoring, playback and restart. The packaged software PCM fixture passed ALSA output-only, duplex, and switching JACK → ALSA → JACK.
- At the upper bound, native X11 checks on the AppImage confirmed that both editors stopped the whole group at one common delta, preserved velocity differences and restored the prior values with one Undo. The packaged Drum Pattern Editor showed the Master row and clip above the panel with the contextual outline visible.
- The offline X11 package suite passed 100 New and 100 Open cancellation cycles, native startup/shutdown, Import Audio and MIDI, Save As, export, drum sample selection and relink, New/Open after a backend change, and read-only payload verification.

WF1B's direct ALSA hardware, Plasma Wayland, physical input and direct FUSE qualification remain open. The earlier owner's PipeWire-mediated CB1 acceptance and independently verified software fixtures are recorded above.
