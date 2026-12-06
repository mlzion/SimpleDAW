# Normalise the original WF4 guard in clean dependency trees. A reused checkout
# may already contain WF4 or the TC1 replacement.
set(tc_source "${tracktion_SOURCE_DIR}/modules/tracktion_engine/playback/tracktion_TransportControl.cpp")
file(READ "${tc_source}" tc_text)
if(tc_text MATCHES "cursorPos > loopRange.getEnd")
    simpledaw_patch_midi("playback/tracktion_TransportControl.cpp"
        "cursorPos > loopRange.getEnd() - 0.1s)" "cursorPos >= loopRange.getEnd())")
endif()
