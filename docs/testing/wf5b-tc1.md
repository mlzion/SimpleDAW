# SimpleDAW v0.26.4 · WF5B TC1

The owner accepted the CB1 GUI, effects and normal recording/playback on `ec7a0e57a6aad2d5864af96b884c3358609514a1`. The result was 10/11. REG03, the intermittent playback start before punch-in, is the scoped transport exception. [Original Batch 1 acceptance](wf5b-batch1.md) · [CB1 acceptance and package](wf5b-batch1-cb1.md)

## Linux x86-64 owner build

Exact application and source archive commit `8acd05e68b3c368893f90d63fecba94d6305ed9d`. The bundle contains the AppImage, matching source archive, SHA-256 manifest and owner checklist. The downloaded GitHub ZIP matched its published SHA-256. Validate the extracted files with `sha256sum -c SHA256SUMS`. Launch the AppImage as an executable, using `--appimage-extract-and-run` if FUSE is unavailable. [Download acceptance bundle](https://raw.githubusercontent.com/mlzion/SimpleDAW/68241166baf139ab59a51c65e0c73f451fa3ae98/SimpleDAW-v0.26.4-Linux-x86_64-WF5B-TC1.zip) · [ZIP SHA-256](https://raw.githubusercontent.com/mlzion/SimpleDAW/68241166baf139ab59a51c65e0c73f451fa3ae98/SimpleDAW-v0.26.4-Linux-x86_64-WF5B-TC1.zip.sha256)

## Cause analysis

W21 had two explicit loop substitutions. The app passed the loop start to count-in for a cursor outside the window. Tracktion also replaced an outside playback position with the loop start. TC1 removes those substitutions and configures leading roll-in or a forward pass according to the owner-approved cursor policy.

W24's audio callback counted the samples, then waited for the GUI timer to call Play or Record. The new path prepares the engine on the message thread, releases the existing playback request at the next audio buffer after the final count-in samples, and uses the same callback boundary for the recording timebase. The GUI displays and cancels the countdown.

The stopped Record path previously used Tracktion's mutable position, whereas the edit cursor was separately owned by the app. TC1 assigns the edit cursor explicitly and separates the punch capture boundary from the playback start in the engine. A stale engine position is a demonstrated input to the old control path. This identifies a vulnerability in the old path, with physical reproduction of the owner's intermittent incident tracked separately. The W21 loop rewrite and W24 GUI handoff are distinct findings.

## Verification

The Linux Release build used Ubuntu 22.04, GCC 12.3 and the repository's generic x86-64 `-O1 -DNDEBUG` profile, with pinned JUCE and Tracktion revisions. All 18 CTests passed. Packaged X11 verification under Xvfb on Ubuntu 22.04 passed explicit extraction, immutable resources, project round-trip, bundled drum playback, correction, editing, effects and device regressions, chooser workflows, and normal startup and shutdown. The unchanged ALSA fixture ran separately under X11 on Debian 13 with ALSA 1.2.14. Output-only passed at 48 kHz/256 frames with two outputs. Duplex passed with two inputs and two outputs.

Hosted transport fixtures checked playback-context positions against edit cursor targets and recorded clip ranges against punch settings. They covered 44.1 kHz/512 and 48 kHz/128, 108 and 144 BPM, multiple count-in lengths and a deliberately stale engine position before punch. The count-in fixture pauses GUI dispatch through the audio handoff. Audio punch boundaries use a one-buffer tolerance in the hosted fixture. The packaged correction suite repeated these checks.

The Ubuntu 22.04 build container exposed zero capture channels in the software ALSA duplex fixture for both CB1 and TC1. The Ubuntu 26.04 runtime image built, but its container could not start because the Docker filesystem ran out of space. The split X11 and ALSA checks above completed with the same packaged binary.

The original CB1 AppImage's hosted correction test failed in two of three fresh runs at Record with count-in, once each with the metronome on and off. The original intermittent owner punch incident remains for live retest on the owner's setup. The hosted fixtures exercise the stale-position condition independently. Physical audio and MIDI timing, direct FUSE launch and Windows remain outside the measured TC1 results.

## Owner acceptance

| ID | Retest |
| --- | --- |
| TC01 | Start playback at several edit positions with Loop off and verify the first audible material. Pause/resume and Stop preserve the independent edit cursor. |
| TC02 | Enable Loop and start before, inside, exactly at the end and after the window. Each starts at the edit cursor. |
| TC03 | Starts before/inside the window cycle at its end. At/after the end, playback goes forward until Stop or a seek into the loop. |
| TC04 | Record audio at a nonzero cursor. Verify the new audio clip begins at the selected time. |
| TC05 | Record MIDI at a nonzero cursor, with note-on and note-off after start. Confirm playback and note alignment. |
| TC06 | Start Punch Record before the window. Hear the existing lead-in from the edit cursor. |
| TC07 | Verify the recorded clip's punch-in and punch-out boundaries and material outside the interval. Verify existing post-punch playback. |
| TC08 | Test the 1–4 bar countdown at different tempos, rates and buffers. Verify metronome options, stationary timeline and consistent handoff. |
| TC09 | Repeat punch recording with count-in enabled. Compare lead-in material and clip boundaries with TC06 and TC07. |
| TC10 | Repeat Stop/Play/Record and cancel a running count-in. Check for unintended starts or empty recordings. |
| TC11 | Verify accepted Effects Editor, Inspector and timeline interactions. |

## Owner result — 11/11 PASS

The owner passed TC01–TC11 on application commit `8acd05e68b3c368893f90d63fecba94d6305ed9d` and reported “All looks good.” W21, W24 and REG03 are functionally accepted on Linux. TC1 is the accepted application baseline. The owner separately authorized WF5B Batch 2. WF3 and other deferred requirements carry forward.
