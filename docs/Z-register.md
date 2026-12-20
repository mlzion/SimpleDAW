# Z register

| ID | Status | Scope |
| --- | --- | --- |
| Z-001 | Owner accepted v0.32.0 | Audio and MIDI Item Inspectors show Explode beside Loop Count. The existing loop command controls eligibility and Undo. |
| Z-002 | Owner accepted v0.34.0-Z1 | Remaining take-management Inspector integration. |
| Z-009 | Owner accepted v0.32.0 | Display numbered Recording labels as Rec, retaining track prefixes, numbers, take suffixes and underlying names. |
| Z-010 | Owner accepted v0.32.0 | Bottom toolbar single horizontal arrows scroll a bar, double arrows a visible page. Vertical arrows scroll one track in Arrangement or Mixer overview, one pitch or lane in a focused Piano Roll or Drum Grid. Keep wheel scrolling and viewport bounds. |

| Z-003–008 | Previously completed | Historical cleanup items. |
| Z-010 refinement | Owner accepted v0.34.0-Z1 | Replace navigation arrow icons with drawn solid triangles; page icons use two horizontally adjacent triangles within one button. Preserve existing row and behavior. |
| Z-011 | Owner accepted v0.34.0-Z1 | Drum Master Inspector: replace Drum Lanes popup with Add Lane and Collapse buttons; remove redundant FX1/FX2 menu entries and associated dialogs, retain existing send sliders below Master Send. |

[MA1 owner evaluation](acceptance/v0.32.0-MA1.md)

The owner accepted the v0.33.0 B2-Z1 cleanup and Diagnostic Recorder. [B2 acceptance](acceptance/v0.33.0-B2.md)

## v0.34.0-Z1 — Approved cleanup

| ID | Status | Scope |
| --- | --- | --- |
| Z-012 | Owner accepted v0.34.0-Z1 | Correct malformed menu characters, remove unnecessary ellipses, review all menu labels; preserve commands. |
| Z-013 | Owner accepted v0.34.0-Z1 | Correct Piano Roll X, match Drum/Export Editor close button; review other editors. |
| Z-014 | Owner accepted v0.34.0-Z1 | Add existing UAT editing commands to Edit menu with shared handlers and dynamic eligibility; retain toolbar and undo behavior. |

Z-002, Z-010 refinement and Z-011 also selected. Z-002 unresolved design decisions must be reported rather than invented. One Linux L2 evaluation build, targeted owner acceptance and incremental delta audit before integration. AE1 audit maintenance findings deferred; no unrelated refactoring.

## Z1 acceptance

Owner accepted all six items (Z-002, Z-010 refinement, Z-011–014): 6 PASS, 0 FAIL, 0 UNVERIFIED. Application SHA f7ef3920c5be174f917a34aba324abe0914a645d. Codex reports L2 8/8 PASS plus packaging and packaged export checks; not independently verified. Cumulative AE1 and Z1 owner acceptance 34/34 PASS. Incremental delta audit pending; merge not performed.
