# B2R1 technical handoff

This records the starting state for the 2026-12-08 recovery. The owner has since authorized recovery with a limit of two failed corrective build cycles.

## Current state

- PR #55 is open, draft and unmerged.
- Branch: `v0.26.5-4osc`.
- Tested head: `4ff921038e930d5a39323bb35bb8bcf8dec4c78c`.
- Latest Linux workflow: run #26, `47922390631` (push event). The pinned Linux container and application build completed; CTest reported 29/30 passing, with `four_osc_editor` failing in the hosted expression check. The remaining 29 tests passed.
- No corrective build should be started until the owner authorizes it.

## Implementation status

The B2R1 GUI redesign is present in the PR: vertical signal flow diagram and modulation sources, context-sensitive editing panels, oscillator/LFO focus selectors, audition-keyboard overlay, permanent master output/meter strip, reserved preset header area, and track heading/Zoom label corrections. No DSP, MIDI engine behavior, state schema, parameter ranges or synthesis features were changed for B2R1. B3 preset behavior is not implemented.

Run #26 passed the editor checks for block selection and visible parameter binding; independent oscillator and LFO editing; route updates; parameter and route persistence through project reopen; overlay visibility; held-note playback during block navigation; stereo meters and clipping reset; track switching, editor closure, undo/redo and project save/export. These checks precede the failing CC11 assertion in `four_osc_editor`.

## Test-harness corrections already committed to the PR

- Card visibility now walks to the owning editor-level card, accommodating nested controls and direct ComboBox children.
- Synthetic JUCE button clicks pump the message queue before checking focus and selector state.
- LFO2 route validation now uses observed enum/mask state: pan destination and oscillator mask 13 after clearing oscillator 2 from the default all-on mask. It no longer depends on the timer-refreshed node label in an editor that is not shown.
- The persisted route assertion matches the tested mask 13.
- Hosted keyboard open/close checks wait for the queued toggle callback.
- The clipping test captures and restores the original master level before the subsequent expression check.

These are test-only corrections; no application-code change was made in response to the remaining run #26 failure.

## Remaining failure and next investigation

The failing assertion is `muted < 0.00001f && render(20) > 0.001f` after setting Expression to 0, resetting the clipping latch and restoring the captured master level, then setting Expression to 127. The single assertion does not identify which conjunct fails. Do not change application code or the assertion without a diagnostic run authorized by the owner. If authorized, first report the two magnitudes separately and inspect the delivered CC11 value/host MIDI path before choosing a correction.

The full screenshot, AppImage, source archive, checksums and owner ZIP were not produced as workflow artifacts because `four_osc_editor` failed and upload/package steps were skipped. Screenshot files may have been generated earlier in the job workspace, but they were not uploaded and are not available for review. Inspector-hidden and Inspector-visible screenshots, package validation and owner acceptance remain outstanding.

## Modified implementation and delivery files

- `src/FourOscEditor.h` — B2R1 editor layout, block diagram, contextual panels, audition overlay and output strip.
- `src/MainGui.inc` — editor heading/track binding and nearby UI correction.
- `tests/FourOscEditor.inc` — GUI coverage and the test-harness corrections above.
- `.github/workflows/linux-b2.yml` — Linux regression, 1920×1080 screenshot and packaging workflow.
- `PROJECT_STATUS.md`, `docs/4osc/development-plan.md`, `docs/FEATURE_REGISTER.md`, `docs/specifications/v0.26.5-4osc-b2.md` — B2R1 project/specification status.
- `docs/4osc/b2r1-owner-checklist.md` — owner acceptance steps.
- `docs/4osc/b2r1-technical-handoff.md` — this handoff.

Existing PR changes also include B1/B1Q qualification evidence and supporting synthesis/test files; those accepted changes must remain intact.

## Startup failure investigation

GitHub run `47900851319` (run #13) failed with `startup_failure` before a job was created. The Actions page exposed only GitHub's generic unexpected-service-error notice, with no job logs or workflow-level diagnostic. GitHub refused retry from both owner UI and API. An empty commit on the same branch triggered a fresh push workflow (run #14), confirming that the failure was at Actions startup rather than application build or YAML execution. Subsequent runs started normally and exposed test results.

## Review gate

Keep PR #55 open, draft and unmerged. This handoff stops before the B2R1 owner/design review gate; do not begin B3. After owner authorization for further builds, resolve the expression check, run the complete Linux suite, capture and inspect all required screenshots, validate the AppImage/source/ZIP checksums and direct link, update this checklist with artifact data, and then present the result for owner review.
