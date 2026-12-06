# SimpleDAW v0.26.4 WF1B musical editor workflow

## Starting baseline (WF1A CB1)

The accepted WF1A CB1 AppImage embeds `86e831f235aa356b6289c9ef3c50edab3dc97463`. The package checksum, corresponding source revision and branch ancestry were verified before editing. The branch already included the documentation-only follow-up `62d8cb2`. Draft PR #33 remains the integration vehicle.

The owner passed CB1 R01–R09 and R11. R10 was N/A because no crash occurred. JACK recording, playback and restart passed. ALSA operation and restart passed through the default PipeWire device at 44,100 Hz and 512 samples, with input and output channels 1 + 2 enabled. Independent mono and stereo capture and the Piano Roll `PITCH -` label passed. Direct ALSA hardware access is still unqualified. The original crash root cause remains unconfirmed, and the startup recovery system remains in the baseline. Linux VST3 qualification remains deferred.

The authoritative WF0 foundation audit and complete W01–W29 workflow register have been requested. The current repository register records historical material and partial reconciliation. The WF1B identifiers below follow the owner's WF1B authorization.

## Accepted W01–W07 and playback restrictions

| ID | Accepted behavior | Transport | Status |
| --- | --- | --- | --- |
| W01 | A new drum hit uses the editor's last committed velocity. A group drag remembers the final velocity of the directly adjusted step. The preference survives clip and editor changes within the current project and resets to the existing drum default of 100 on project change. Subdivisions retain their step velocity. | Stopped, existing velocity guard | Accepted |
| W02 | Draw left-click inserts or deletes the targeted event. Left-drag moves or resizes. Select left-click selects. Plain drum double-click opens subdivisions without changing hits. Piano Roll double-click is reserved. | Stopped, existing edit guard | Accepted |
| W03 | Exclusive track or clip focus, including groups. Selected tracks and clips flash with a white focus border regardless of Inspector or editor activity. Selected-clip parents show a faint, steady contextual border. | Selection and indication are UI-only. Existing mutation guards apply. | Accepted |
| W04 | Both modes support left-click selection, right-click toggle, either-button velocity drag and left-drag marquee from empty velocity panel space. Group changes use one bounded relative delta and one Undo transaction. | Stopped, existing editing guard | Accepted |
| W05 | Right-click the existing time window badge to fit selected clips to their exact outer bounds. Selection, cursor and focus are unchanged. The operation uses the existing stopped-state range setter and retains loop and punch rules. | Stopped | Accepted |
| W06 | The pressed ruler control uses amber until release, cancellation or target loss. The independent playback cursor keeps its existing treatment. | Stopped for active ruler gestures; passive playback cursor unchanged | Accepted |
| W07 | Opening the Drum Pattern Editor reveals its parent row above the dock and brings the clip into view where possible. Track List and Timeline remain vertically synchronized. Closing restores the previous arrangement zoom and scroll position. | Existing editor navigation and reveal behavior; no new model edits during playback or recording | Accepted |

Note and hit mutations run on the message thread through the shared linked MIDI mutation model. Native interaction and current regression tests qualify the changed gestures while stopped. The existing audition test verifies note-off when switching editor context or starting playback. Playback qualification of structural mutations, including active MIDI note termination on deletion or linked modification, remains open for WF6. Recording protections stay in force.

## Owner acceptance checklist

1. Draw a drum hit, adjust it, and draw another. Change a group and verify new hits use the directly adjusted hit's final value. Close and reopen the editor, then open a different project to check the reset.
2. In Draw, single-click an event to delete it, then confirm Undo/Redo and linked propagation. Drag instead and verify movement or edge resizing. In both modes, double-click an occupied drum step without modifiers and verify that subdivisions open with the pattern intact. Verify that Select clicks leave events intact.
3. Select a clip, open its editor, and click a track. Check the faint, steady parent border, the selected item’s white border and flash, the active area and Inspector context. Try UAT commands in each area.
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

## Approved mouse standard verification amendment

The verification above records the preceding candidate. The owner-approved [Master Design addendum](../specifications/musical-editor-mouse-interaction.md) is implemented in the candidate at `4a3988dbe3657ae624ba6055780155b0ce000fc0`. A native test exposed a rapid click-then-drag regression in the earlier build. This candidate lets a successive press become a velocity drag even when JUCE reports a multi-click count. The automated fixtures and packaged UI both exercised the corrected gesture.

| Gesture family | Piano Roll results | Drum Pattern Editor results |
| --- | --- | --- |
| Draw insert and targeted deletion | Automated snapped insertion, overlapping-note targeting and history. Native targeted single-click deletion and Undo. | Native insert, delete and Undo. Rapid clicks at different targets each committed. Automated subdivided-step deletion and Undo. |
| Move, resize and Select | Native group direct movement and edge sizing. Automated Select grid marquee, focus and UAT dispatch. | Native direct group movement and history. Automated step movement and lane protection. |
| Double-click and cancellation | Native Select double-click leaves notes intact. Automated reserved second press and edit-focus cancellation. | Native unmodified subdivision popup in both modes leaves hits intact. Empty double-click and Escape leave the pattern unchanged. Automated subdivision commands and atomic Undo. |
| Right-click and right-drag | Native relative group adjustment and common velocity ceiling. Automated isolated-note adjustment, toggling and readout. | Native relative velocity and ceiling. Automated unselected-step isolation and subdivision velocity preservation. |
| Velocity panel | Native marquee. In both modes, native left-click selection, right-click toggle, isolated left-drag and immediate right-drag group adjustment with Undo. | Native marquee. In both modes, native left-click selection, right-click toggle, isolated left-drag and immediate right-drag group adjustment with Undo. |
| Wheel and middle button | Native vertical navigation over the velocity panel, plus reserved middle button and no velocity mutation. | Automated vertical navigation and native no velocity mutation from wheel and middle input. |
| Remembered velocity and history | Automated remembered velocity, linked edits and Undo/Redo. Native linked mutation. | Native remembered velocity, group movement and Undo/Redo. Automated linked edits and history. |
| Transport | Existing stopped-only structural mutation guards. Playback mutation qualification remains open. | Existing stopped-only structural mutation guards. Playback mutation qualification remains open. |

The pinned JUCE X11 event handler emits vertical wheel events for X11 buttons 4 and 5. Buttons 6 and 7 did not deliver horizontal events to either editor. The editor handlers accept a horizontal delta when the platform supplies one. Native horizontal wheel qualification remains open.

### Drum Draw click responsiveness

Three isolated clicks for insertion repainted in 484, 488 and 505 ms. Three clicks for deletion repainted in 477, 493 and 501 ms. Measurements ran from X11 mouse-up injection to the first sampled frame with the changed cell, so they include input dispatch and capture overhead. The JUCE interval is 400 ms and the application timer adds 25 ms. The visible wait is about half a second for an isolated click. A second click on another target can commit the pending first click early. An occupied-target double-click opens subdivisions with no intermediate insertion or deletion.

### Candidate and recovery evidence

- Ubuntu 22.04 and GCC 12.3 ran all 18 CTests successfully with the pinned JUCE and Tracktion revisions. Docker VFS could not create a new container with about 210 MiB free. Removing a single identified 702.2 MB shared BuildKit cache record did not increase free disk space. Both original image layers were checked against Docker's uncompressed layer hashes and used from temporary RAM storage in a network-isolated Bubblewrap session. The original Docker image, source repositories and earlier artifact ZIPs were preserved.
- The offline packaged X11 suite passed startup and shutdown, 100 New and 100 Open cancellation cycles, Save As, media import and export, sample selection and relinking, New/Open after a persisted backend change, and the read-only payload check.
- Packaged native software fixtures passed JACK monitoring, asymmetric mono and ordered stereo recording, playback, project reopen, backend switching and restart. ALSA output-only and duplex fixture tests passed. Startup recovery passed interrupted initialization, invalid and unavailable settings, safe start and last-known-good restore. These tests do not qualify direct hardware ALSA or third-party VST3 loading.
- The [Linux acceptance ZIP](https://raw.githubusercontent.com/mlzion/SimpleDAW/d441f27a8bcabda0014cdd3256287c3475bdc79a/SimpleDAW-v0.26.4-Linux-x86_64-WF1B-Mouse.zip) contains the AppImage, matching source archive, diagnostic symbols, payload checksums and owner checklist. The AppImage and symbols share GNU build ID `a6871c1325865742280b2c635e41cc7a3f45326d`. ZIP SHA-256 is `0ef5f4b17a6b350b2c005327a2cb54642cb70bd111481b1a93a43813967271ca`.

For acceptance, repeat the velocity panel gestures in both modes. Check that each drag changes only the intended event or selected group, then verify that one Undo restores the values. Confirm middle-click has no editing effect and that both wheel axes navigate over the grid and velocity panel. Cancel a pending drum Draw click with Escape and a velocity drag by leaving editor focus.

## WF1B CB1 acceptance closeout

The original candidate `4a3988d` passed 26/27 owner live checks. W03 alone failed. The owner accepted the Drum Draw click delay. On CB1 build `63e0d7e`, the owner passed functional focus, selection, UAT dispatch and ruler isolation and accepted W01–W07. The owner explicitly accepted two visual deviations as the final W03 design. Selected tracks and clips flash and show a white focus border regardless of Inspector or editor activity. Contextual parent tracks show a faint, steady border in place of a background highlight. [Final W03 Master Design](../specifications/wf1b-w03-editing-focus.md)

The corrective AppImage was built from `63e0d7e5f0a47924b71d40fa0b08d91f874b3470`. Linux CTest passed 18/18. Packaged X11 testing verified both focus directions, group selection across tracks, contextual parent outlines, Inspector association and visibility, both musical editor associations, and closing an inactive editor. A cross-track clip group moved through permanent UAT and one Undo restored the original clips. The original CB1 automated and native visual assertions sampled repaint colors and checked pulse ownership and Inspector visibility against the pre-closeout expectation. Those checks remain historical execution evidence. The owner’s live acceptance governs the final visual conventions. No test code changed and no application build or runtime tests ran for the closeout.

Track List right-click uses group toggle. Track-targeted actions that require one target stay disabled for track groups. Timeline UAT operates on the clip group. Existing ruler gestures preserve the active selection. The accepted editor gesture timers and velocity arbitration retain their prior implementation.

The packaged offline suite passed 100 New and 100 Open cancellation cycles, import and export, sample relinking, and New/Open after backend switching. The packaged native regression also covered editor movement and sizing, remembered drum velocity, linked editing, group velocity limits, both velocity panel modes, subdivision arbitration, Undo/Redo, ruler isolation and the VST3 chooser. JACK dummy-device tests passed monitoring, asymmetric mono and stereo recording, playback, project reopen, backend switching and restart. Software ALSA output-only and duplex tests and startup recovery passed. The earlier limits for direct hardware ALSA, third-party VST3 loading, structural editing during playback and horizontal wheel events on pinned JUCE X11 still apply.

The [Linux CB1 ZIP](https://raw.githubusercontent.com/mlzion/SimpleDAW/d5dc44697953534b14c84f528d330b8d54623dcc/SimpleDAW-v0.26.4-Linux-x86_64-WF1B-CB1.zip) includes the AppImage, matching source, debug symbols, checksums and a focused owner checklist. The packaged executable and symbols share GNU build ID `7661f6b2f6ce680223944cf577e1ede8a890a937`. The ZIP SHA-256 is `8493ebdf4afb118dc67d3f2c69952f548b3b2bc09b29479d9a6136dac7607f78`.

[Accepted source revision](https://github.com/mlzion/SimpleDAW/tree/63e0d7e5f0a47924b71d40fa0b08d91f874b3470) · [Previous CB1 retest record](https://github.com/mlzion/SimpleDAW/blob/6637ff7/docs/testing/wf1b.md#wf1b-cb1-owner-retest)
