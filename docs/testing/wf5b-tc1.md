# SimpleDAW v0.26.4 · WF5B TC1

The owner accepted the CB1 GUI, effects and normal recording/playback on `ec7a0e57a6aad2d5864af96b884c3358609514a1`. The result was 10/11. REG03, the intermittent playback start before punch-in, is the scoped transport exception. [Original Batch 1 acceptance](wf5b-batch1.md) · [CB1 acceptance and package](wf5b-batch1-cb1.md)

## Cause analysis

W21 had two explicit loop substitutions. The app passed the loop start to count-in for a cursor outside the window. Tracktion also replaced an outside playback position with the loop start. TC1 removes those substitutions and configures leading roll-in or a forward pass according to the owner-approved cursor policy.

W24's audio callback counted the samples, then waited for the GUI timer to call Play or Record. The new path prepares the engine on the message thread, releases the existing playback request at the next audio buffer after the final count-in samples, and uses the same callback boundary for the recording timebase. The GUI displays and cancels the countdown.

The stopped Record path previously used Tracktion's mutable position, whereas the edit cursor was separately owned by the app. TC1 assigns the edit cursor explicitly and separates the punch capture boundary from the playback start in the engine. A stale engine position is a demonstrated input to the old control path. This identifies a vulnerability in the old path, with physical reproduction of the owner's intermittent incident tracked separately. The W21 loop rewrite and W24 GUI handoff are distinct findings.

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

W21, W24 and REG03 remain subject to TC1 live owner acceptance. WF3 and the other outstanding requirements carry forward. Batch 2 awaits owner acceptance and separate authorization.
