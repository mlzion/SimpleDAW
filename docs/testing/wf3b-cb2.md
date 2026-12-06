# WF3B CB2 Linux owner retest

Use the same SoundFonts folder and existing SF2s. Record PASS, FAIL or BLOCKED. Give the patch/library and audio configuration for any issue.

1. **CB2-01 / R01** — Switch among None, Four Oscillator and SoundFont Player in the Inspector. Verify Four Oscillator still plays and saves, and its Edit control is disabled. Verify the SoundFont Edit button opens its own editor and the Effects section still opens real effect editors.
2. **CB2-02 / R06** — At 1920×1080, check the taller dock, equal-width Library, Category and Instrument boxes on the left, and equal-width Preset and Favorite boxes on the right. Check Browse, Prev, Next, Save Preset, Favorite and Linux button text.
3. **CB2-03 / R02–R05, R07** — Alternate Audition and Adjustments. Confirm controls and stereo/clipping meters still work, patch selection is immediate, Stop clears sustain and active notes, and X closes the editor.
4. **CB2-04** — Try the existing three libraries. Note observed startup and patch-switching times, paths, and any interruption. The loading report describes the hosted comparison and future recommendation.

Complete [SF01–SF11](wf3b-cb1.md#original-acceptance-checklist) after the corrections. WF3B remains unaccepted pending owner verification. Physical-device qualification and intermittent hosted count-in timing remain open.

[SoundFont loading benchmark](../../research/wf3b-cb2/loading-report.md) · [Four Oscillator capability report](../../research/wf3b-cb2/four-oscillator.md)


## Published Linux verification

Application revision 8998630bf1545a7438ee9511d7142df32dcc7e4d passed 26/26 regressions in Ubuntu 22.04. The native X11 SoundFont fixture passed at 1920×1080 with both selector columns and the 410-pixel dock. The AppImage passed SoundFont and RAT smoke checks with glibc 2.35. The corresponding-source archive matched 305 Git application entries. The downloaded GitHub ZIP matched its published SHA-256. [Linux CB2 ZIP](https://raw.githubusercontent.com/mlzion/SimpleDAW/84bd86c24ab3369d3128d6aea9b371750b2d0f43/SimpleDAW-v0.26.4-Linux-x86_64-WF3B-CB2.zip) · [SHA-256](https://raw.githubusercontent.com/mlzion/SimpleDAW/84bd86c24ab3369d3128d6aea9b371750b2d0f43/SimpleDAW-v0.26.4-Linux-x86_64-WF3B-CB2.zip.sha256) · [Exact application source](https://github.com/mlzion/SimpleDAW/commit/8998630bf1545a7438ee9511d7142df32dcc7e4d) · [Verification log](https://raw.githubusercontent.com/mlzion/SimpleDAW/84bd86c24ab3369d3128d6aea9b371750b2d0f43/Corrective-Verification.txt) · [Owner checklist](https://raw.githubusercontent.com/mlzion/SimpleDAW/84bd86c24ab3369d3128d6aea9b371750b2d0f43/Owner-Acceptance.md)

## Owner acceptance

The owner passed R01–R07 on CB2 and successfully used the SoundFont Player, guitar amplifiers and built-in effects together in a practical music recording. R08 is a new issue. The SoundFont category resets to All after closing and reopening the editor. WF3B remains open for CB3. [CB3 retest](wf3b-cb3.md)
