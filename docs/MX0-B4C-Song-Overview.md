# MX0-B4C — Song Overview and Timeline Markers

Version: v0.26.6
Branch: feature/mx0-integration
Status: Design agreed; implementation deferred until B4B-R1 owner acceptance.

## B4C1 — Flattened arrangement timeline

Replace the Master waveform placeholder with a vertically compressed, read-only representation of the regular arrangement. One arrangement, two representations: reuse existing project data and timeline drawing/navigation where practical. No background rendering, audio buffers, MIDI synthesis or duplicate arrangement data.

- Thin unlabeled horizontal lines matching track colors, with segments at actual clip positions and durations for audio, MIDI and drum patterns.
- Track order matches Tracklist and Mixer channels. Selected channels' segments flash using the existing track/clip selection style, not a new animation. All tracks remain visible subject to viewport scrolling.
- Selection is performed through Mixer strips; overview lines are visual aids, not selection or clip-editing targets.
- Share existing timeline header, zoom, horizontal position, edit/playback cursor and time window. Existing time window handles looping; no separate section-loop mechanism.
- Support existing horizontal and vertical mouse-wheel navigation; vertical scrolling of compressed rows when needed. Header remains stationary vertically; automation lane independent of row scrolling.
- Target approximately one maximized track height, with consistent thin line spacing. Exact dimensions subject to owner evaluation.
- Reserve automation lane below; no automation implementation in this stage.

## B4C2 — Shared timeline markers

Markers belong to the timeline header and appear in both editing and mixing workspaces. Add a narrow dedicated marker row (approximately 20 pixels, subject to evaluation) to avoid conflicts with existing scrub, cursor and time-window mouse commands.

- Small colored flags with short letter/number designations, e.g. C1 for Chorus 1. Offer Intro, Verse, Chorus, Bridge, Solo, Outro and custom designation at creation; default colors by section type are proposed, not fixed.
- Agreed interaction proposal: left-click empty marker row creates marker; left-click existing flag navigates; left-drag flag repositions; right-click flag deletes; double-click flag renames/recolors. Distinguish click, drag and double-click reliably. Preserve existing header commands outside marker row.
- Respect current Snap setting for placement and movement. Save markers with project; support Undo/Redo. Shared marker data across workspaces.
- Marker row scrolls horizontally with timeline, not vertically with tracks. Existing time window remains the sole loop mechanism.

## Verification and boundaries

B4C1 and B4C2 are separate narrowly scoped assignments. Owner evaluates layout, flashing, navigation and usability. Use deterministic checks where practical for marker persistence, positions and undo, and shared timeline state; avoid elaborate simulated GUI tests. Review existing source and native engine capabilities before implementation. Exact marker storage and layout dimensions remain engineering decisions subject to review. FX sends/returns and automation remain deferred. No implementation or build authorized by this design record.
