# Recording finalisation bypasses GUI commands. Leave protected regions intact
# on replacement, and let MIDI input create a new clip if merge is unavailable.
simpledaw_patch_midi("model/clips/tracktion_ClipOwner.cpp" [=[
juce::Array<Clip*> deleteRegion (Clip& c, TimeRange range)
{
    juce::Array<Clip*> newClips;]=] [=[
juce::Array<Clip*> deleteRegion (Clip& c, TimeRange range)
{
    if (static_cast<bool> (c.state.getProperty ("simpleDawClipLocked", false)))
        return {};

    juce::Array<Clip*> newClips;]=])

simpledaw_patch_midi("model/tracks/tracktion_AudioTrack.cpp" [=[
            if (c->getPosition().time.overlaps ({ start, end }))
            {
                mc = dynamic_cast<MidiClip*> (c);]=] [=[
            if (c->getPosition().time.overlaps ({ start, end })
                && ! static_cast<bool> (c->state.getProperty ("simpleDawClipLocked", false)))
            {
                mc = dynamic_cast<MidiClip*> (c);]=])
