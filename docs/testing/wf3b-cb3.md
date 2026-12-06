# WF3B CB3 owner retest

Use the existing SoundFonts directory. Save test projects with CB3 and reopen them in CB3. The pre-v1.0 policy permits breaking changes between builds. CB3 adds a track category preference and changes live patch replacement to preserve held notes.

1. **R08** — Give two tracks different categories. Close and reopen both editors, then save and reopen the project. Each track should restore its own category and assigned patch. A new SoundFont track should start with All.
2. **CB3-02** — Browse categories and verify playback and the current patch continue. Select several instruments quickly, including from a larger bank. Verify the newest request becomes active and the editor indicates loading.
3. **CB3-03** — While looping with a held note or sustain, select a new patch. The held note should finish with the original sound and subsequent notes should use the new sound. Confirm the transport and other tracks continue.
4. **CB3-04** — Reopen a project with more than one SoundFont track, play from the beginning, and compare WAV export. Verify Stop and Panic clear held notes and metering and adjustments still respond.
5. **CB3-05** — Repeat the live music workflow with amplifiers and effects. Note the bank, patch, driver, sample rate and buffer size for any issue.

Physical-device qualification and the intermittent hosted count-in timing investigation remain open. The owner subsequently closed WF3B and v0.26.4. See the [formal owner acceptance](../acceptance/v0.26.4-wf3b-cb3.md) for the final A–F results.


## Published Linux verification

Application revision 13b012fb7c48324479fcf32d120159086369873d passed all 26 Ubuntu 22.04 regressions and the packaged SoundFont and RAT checks. The native hosted SoundFont fixture passed R08 and checked rapid switching, looped playback, held voices, unrelated-track output and project restoration. The source archive matched 309 application entries at this revision. The downloaded GitHub ZIP matched the published SHA-256. Physical-device qualification and intermittent count-in timing remain open.

[Linux CB3 ZIP](https://raw.githubusercontent.com/mlzion/SimpleDAW/472a2d0d04df9626112b6e190d52278c6088e8ce/SimpleDAW-v0.26.4-Linux-x86_64-WF3B-CB3.zip) · [SHA-256](https://raw.githubusercontent.com/mlzion/SimpleDAW/472a2d0d04df9626112b6e190d52278c6088e8ce/SimpleDAW-v0.26.4-Linux-x86_64-WF3B-CB3.zip.sha256) · [Exact application source](https://github.com/mlzion/SimpleDAW/commit/13b012fb7c48324479fcf32d120159086369873d) · [Corrective verification](https://raw.githubusercontent.com/mlzion/SimpleDAW/472a2d0d04df9626112b6e190d52278c6088e8ce/Corrective-Verification.txt) · [Loading benchmark](../../research/wf3b-cb3/loading-report.md)
