# Musical Editor Mouse Interaction Standard

Owner-approved Master Design addendum for SimpleDAW v0.26.4 WF1B. Applies to the Piano Roll and Drum Pattern Editor.

Both editors provide Draw and Select controls and permanent UAT, including Delete for selected groups. Use a standard three-button mouse without keyboard modifiers or context menus. Reserve middle-click and otherwise unspecified gestures.

| Grid gesture | Draw | Select |
| --- | --- | --- |
| Left-click empty space | Insert with remembered velocity | Clear selection |
| Left-click an event | Delete the targeted event | Select the targeted event |
| Left-drag empty space | Retain existing drawing behavior | Box-select events |
| Left-drag an event | Move the event using existing group rules | Move selection |
| Left-drag a Piano Roll note edge | Resize using existing sizing rules | Resize using existing sizing rules |
| Right-click an event | Toggle selection | Toggle selection |
| Right-drag an event | Adjust velocity | Adjust velocity |
| Double-click | Piano Roll reserved. Drum opens subdivisions on an occupied step. | Piano Roll reserved. Drum opens subdivisions on an occupied step. |

A drum hit includes its existing 64th-note subdivisions. Opening the popup leaves the pattern intact. An empty drum double-click has no action. Piano Roll double-click has no action beyond the ordinary first click.

| Velocity panel gesture in either mode | Action |
| --- | --- |
| Left-click bar | Select the event |
| Right-click bar | Toggle event selection |
| Left-drag empty space | Select events whose bars intersect the rectangle |
| Left- or right-drag bar vertically | Adjust velocity |
| Double-click or middle-click | Reserved |

Dragging a selected event adjusts the selected group. Dragging an unselected event adjusts only that event and preserves selection. Apply one relative adjustment bounded by 1–127 for every affected event. Preserve subdivision velocity relationships and existing value display conventions. Each editor remembers the last committed velocity, using the final velocity of the directly manipulated event.

Vertical and horizontal wheel movement are navigation, including over the velocity panels. Apply gesture thresholds to distinguish clicks, drags, resizing and marquee selection. A drag cannot also delete or toggle selection. Drum Draw defers a click through the platform double-click interval to distinguish insertion or deletion from subdivision access. Cancel pending actions on gesture cancellation or target loss.

Each completed mutation uses one Undo transaction and propagates atomically to linked clips. Selection-only gestures do not add project history. Existing transport protections remain until runtime qualification.

This addendum supersedes conflicting historical mouse gestures in WF1B W02 and W04. Historical acceptance records remain part of the project record. [WF1B specification and acceptance procedure](../testing/wf1b.md)
