# WF5B Batch 1 Linux acceptance

Baseline `e7ec4ca`. This candidate covers the standardized Compressor/Reverb editor, shared presets and meters, and Inspector/track meter refinements. Native insert routing and processing remain the baseline. W21 playback start, W24 engine-timed handoff, WF3 instruments and all existing deferred requirements carry forward.

## Original owner acceptance — 16/16 PASS

The owner accepted build `002f3db`. GUI01–GUI04, PRE01–PRE04, MET01–MET05, DSP01–DSP02 and REG01 all passed. This closes the functional acceptance of the original controls, DSP, presets and metering. The original package and checksums below remain the record for that build. [Separate CB1 retest](wf5b-batch1-cb1.md)

## GitHub owner download

[Linux acceptance bundle](https://raw.githubusercontent.com/mlzion/SimpleDAW/04cb268d3c8400a39d6c6c77e7d31431c4e6cc5b/SimpleDAW-v0.26.4-Linux-x86_64-WF5B-Batch1.zip) · [Bundle SHA-256](https://raw.githubusercontent.com/mlzion/SimpleDAW/04cb268d3c8400a39d6c6c77e7d31431c4e6cc5b/SimpleDAW-v0.26.4-Linux-x86_64-WF5B-Batch1.zip.sha256)

## Owner live checklist

| ID | Check | Expected |
| --- | --- | --- |
| B1-01 | Open two instances via the Inspector, switch tracks and switch editors. Resize the window and change display scaling. | The existing slide-up workflow and target identity are retained. Titles, vertical 28 px bars, hollow rectangular handles and numeric fields remain legible at normal and minimum size. Report geometry, spacing and color preferences. |
| B1-02 | Drag each effect's parameters and type values with units. Try Enter, click away, Escape, invalid text, an out-of-range value, and double-click reset. | Matching DSP effect and readout. Enter and valid focus loss commit once. Escape cancels. Invalid input restores the prior value and out-of-range values clamp. Reset returns to the native default. |
| B1-03 | Bypass while playing and edit parameters while bypassed. Re-enable, Stop, Undo and Redo. | BYPASSED is explicit and controls remain editable. Native values and per-effect identity persist. A drag, entry or reset is one history step. |
| B1-04 | Apply Factory settings for Compressor and Reverb, edit one control, then Undo and Redo. | Recall changes the relevant parameters together. A star marks changes from the selected settings. One Undo reverses one recall. Listen to the differences at matched output level. |
| B1-05 | Save a custom preset and try saving again under its name or a factory name. Create/open another project and recall the user preset. Reopen a saved project under a different application settings profile. | User preset is available across projects. Duplicate/factory name is protected. Saved project retains actual parameter values and shows the saved preset name and modified state from its own snapshot. |
| B1-06 | Drive Compressor above threshold, change makeup gain and bypass. Test mono and stereo sources. | Input and output respond at the selected insert and dry bypass matches. Gain reduction reacts to compression independent of makeup and reads zero in bypass. Native graph channel count governs mono/stereo display. |
| B1-07 | Change Reverb output using Wet and Dry. Bypass while signal is present and reopen the editor. | Input shows incoming audio, output reflects the mix or dry passthrough. Editor meters resume when opened. |
| B1-08 | Drive a loud signal, lower the level, and click the clip indicators in the Effects Editor, Inspector and track row. | Green/amber/red and 0 dBFS marker are clear. Red stays latched until reset and re-latches when overloaded again. Inspector remains horizontal; track layout is retained. |
| B1-09 | Save, reopen, play and export a project containing Compressor and Reverb. | Values, order, bypass and separation between instances persist. Check for discontinuities or performance issues while editing, metering and monitoring. |
| B1-10 | Verify checksums, launch the AppImage using the installed desktop environment, and check playback and audio setup. | Package opens and behaves consistently with the accepted baseline. Record Linux distribution, backend, rate, buffer and display setup. Use extract-and-run when FUSE is unavailable. |

Current factory snapshots use Gentle, Vocal and Firm for Compressor, and Small Room, Large Room and Hall for Reverb. The Reverb snapshots share the native algorithm. A distinct Plate requires a separate qualified backend. The new horizontal Inspector meter aggregates the existing track meter's channels. Track rows retain their compact size, so numerical readouts and scale labels are available in the Inspector rather than each track row. Meter retrofits for the deferred Mixer and instruments follow their respective scopes.

## Candidate build and automated verification

- Application and source revision `002f3dbe655c28b6ffc8bd39972bc428e7057a5b`. Built offline with the repository's Ubuntu 22.04 x86-64 packaging image, GCC 12.3, Release `-O1`, and the pinned JUCE and Tracktion revisions. The AppImage's embedded revision and archive's revision manifest match the tested commit.
- All 18 Linux CTests passed under Xvfb in 41.10 seconds. The expanded Effects Editor test exercised vertical control binding, logarithmic and bipolar scaling, dBFS peak latch/reset, typed value validation, preset protection and provenance, grouped Undo, hosted Compressor reduction/bypass, Reverb input/output, and meter deactivation on close. Existing effects foundation tests still passed.
- AppImage SHA-256 `92f625aab35cb5e3b8b0a7e9889b2792abd3a54e65d7b3bfbcdadd840bc067ac`.
- Corresponding source archive SHA-256 `52924539b69801b80ad8962f7d35f68dc2b291ac905c9457c06bf030634803a7`.
- Packaged X11 verification passed, including explicit extraction, extract-and-run, project round-trip, bundled drum render, editor and device regressions, native startup/shutdown, software ALSA output and duplex, 200 New/Open chooser cancellation cycles, and unchanged AppImage payload.
- Physical-device acceptance, direct FUSE mounting and Windows x64 verification remain open. Windows CI was not dispatched.

After verifying `SHA256SUMS`, launch the AppImage from a writable working directory. If FUSE is unavailable, use `APPIMAGE_EXTRACT_AND_RUN=1 ./SimpleDAW-v0.26.4-Linux-x86_64.AppImage`. Report the checklist IDs and any differences observed.
