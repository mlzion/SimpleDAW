# The playback loop is half-open. Keep every cursor position inside it,
# including positions less than 100 ms from the end. Recording has its
# own start logic and retains its existing preroll and loop handling.
simpledaw_patch_midi("playback/tracktion_TransportControl.cpp" [=[
            if (cursorPos < loopRange.getStart()
                || cursorPos > loopRange.getEnd() - 0.1s)]=] [=[
            if (cursorPos < loopRange.getStart()
                || cursorPos >= loopRange.getEnd())]=])
