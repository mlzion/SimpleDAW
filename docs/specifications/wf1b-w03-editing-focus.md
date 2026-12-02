# WF1B W03 exclusive editing focus

Final Master Design conventions for owner-accepted WF1B CB1, build `63e0d7e`. The owner passed 26 of 27 live checks on `4a3988d`, with W03 the sole failure. The CB1 functional retest passed, and the two visual conventions below supersede the previous W03 indication requirements. [Acceptance record](../testing/wf1b.md#wf1b-cb1-acceptance-closeout)

- Selecting one or more tracks clears the clip selection and clip editing focus. Selecting one or more clips clears the track selection and track editing focus. A musical editor takes its associated clip as the clip editing context on open or refocus.
- Track List left-click replaces selection. Right-click toggles a track, including adding to or removing from a group. Timeline selection retains its established click, right-click and marquee rules. Ruler interaction preserves selection and focus.
- Selected tracks and clips flash and show a white focus border regardless of Inspector visibility or active editor. The indication is visual only. Inspector and editor associations continue to follow editing focus.
- Every selected clip’s parent track shows a faint, steady contextual border. The parent keeps its normal background and gains no Track Inspector, track command, or editing focus. Clear the contextual border with the corresponding clip selection. Selecting a track does not select or highlight its clips.
- UAT follows the active area and its exclusive selection. Existing track actions that require one target are available for a single selected track. Inserting or importing a new clip may still use the arrangement row as its destination. That row does not confer track selection or enable track editing.
