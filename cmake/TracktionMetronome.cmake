# Keep clicks in Tracktion's live output graph. Runtime settings are separate
# from the edit state and read atomically by the existing click generator.
simpledaw_patch_midi("model/edit/tracktion_Edit.h" [=[
    juce::CachedValue<float> clickTrackGain;]=] [=[
    struct SimpleDawMetronome
    {
        std::atomic<bool> enabled { false }, playback { true }, recording { true }, accent { true };
        std::atomic<float> gain { 0.6f };
        std::atomic<int64_t> punchEndFrame { -1 };
        std::atomic<uint64_t> stopGeneration { 0 };
    } simpleDawMetronome;

    juce::CachedValue<float> clickTrackGain;]=])
simpledaw_patch_midi("model/edit/tracktion_Edit.h" [=[
    juce::ValueTree inputDeviceState;        ///< The ValueTree of the input device states.]=] [=[
    struct SimpleDawCountIn
    {
        // Even generations are inactive. The audio node publishes completion
        // separately so stale callbacks cannot complete a later request.
        std::atomic<uint64_t> generation { 0 }, completed { 0 };
        std::atomic<double> secondsPerBeat { 0.5 };
        std::atomic<int> beatsInBar { 4 }, beats { 0 }, remaining { 0 };
    } simpleDawCountIn;

    juce::ValueTree inputDeviceState;        ///< The ValueTree of the input device states.]=])
simpledaw_patch_midi("model/edit/tracktion_Edit.cpp" [=[
    if (auto out = dm.findOutputDeviceWithName (clickTrackDevice))
        return out == &dev;

    if (clickTrackDevice == DeviceManager::getDefaultMidiOutDeviceName (false))
        return dm.getDefaultMidiOutDeviceID() == dev.getDeviceID();

    return dm.getDefaultWaveOutDeviceID() == dev.getDeviceID();]=] [=[
    return dm.getDefaultWaveOutDeviceID() == dev.getDeviceID();]=])
simpledaw_patch_midi("playback/graph/tracktion_ClickNode.cpp" [=[
    if (isMutedAtTime (editTime.getEnd()))
        return;

    const bool emphasis = edit.clickTrackEmphasiseBars;]=] [=[
    if (isMutedAtTime (editTime.getEnd()))
    {
        reset();
        return;
    }

    const bool emphasis = edit.simpleDawMetronome.accent.load (std::memory_order_relaxed);]=])
simpledaw_patch_midi("playback/graph/tracktion_ClickNode.cpp"
    "auto gain = edit.getClickTrackVolume();" "auto gain = edit.simpleDawMetronome.gain.load (std::memory_order_relaxed);")
simpledaw_patch_midi("playback/graph/tracktion_ClickNode.cpp" [=[
    const bool clickEnabled = edit.clickTrackEnabled.get();

    auto range = edit.getClickTrackRange();
    if (! range.isEmpty() && time < range.getStart())
        return true;

    if (clickEnabled && edit.clickTrackRecordingOnly)
        return ! (edit.getTransport().isRecording() || context.getNumActivelyRecordingDevices() >= 1);

    if (! clickEnabled)
        return ! range.contains (time);

    return ! clickEnabled;]=] [=[
    const auto range = edit.getClickTrackRange();
    if (range.contains (time))
        return false;
    if (! range.isEmpty() && time < range.getStart())
        return true;

    const auto& settings = edit.simpleDawMetronome;
    if (! settings.enabled.load (std::memory_order_relaxed))
        return true;

    const bool recording = edit.getTransport().isRecording() || context.getNumActivelyRecordingDevices() >= 1;
    return recording ? ! settings.recording.load (std::memory_order_relaxed)
                     : ! settings.playback.load (std::memory_order_relaxed);]=])
simpledaw_patch_midi("playback/graph/tracktion_ClickNode.h" [=[
    void processBlock (choc::buffer::ChannelArrayView<float>*, MidiMessageArray*, TimeRange);

private:]=] [=[
    void processBlock (choc::buffer::ChannelArrayView<float>*, MidiMessageArray*, TimeRange);
    bool processCountIn (choc::buffer::ChannelArrayView<float>);

private:
    uint64_t lastStop = 0;
    uint64_t countInGeneration = 0;
    int countInBeat = 0;
    int64_t countInSample = 0;]=])
simpledaw_patch_midi("playback/graph/tracktion_ClickNode.cpp" [=[
bool ClickGenerator::isPlaying()]=] [=[
bool ClickGenerator::processCountIn (choc::buffer::ChannelArrayView<float> buffer)
{
    // Stop and immediate restart may both occur between graph callbacks.
    const auto stop = edit.simpleDawMetronome.stopGeneration.load (std::memory_order_acquire);
    if (stop != lastStop)
    {
        reset();
        lastStop = stop;
    }
    auto& count = edit.simpleDawCountIn;
    const auto generation = count.generation.load (std::memory_order_acquire);
    if ((generation & 1) == 0)
    {
        if (countInGeneration != 0)
            reset();
        countInGeneration = 0;
        return false;
    }

    if (count.completed.load (std::memory_order_acquire) == generation)
        return true;

    if (countInGeneration != generation)
    {
        countInGeneration = generation;
        countInBeat = 0;
        countInSample = 0;
        reset();
    }

    const auto beatSamples = sampleRate * count.secondsPerBeat.load (std::memory_order_relaxed);
    const auto beats = count.beats.load (std::memory_order_relaxed);
    const auto beatsInBar = count.beatsInBar.load (std::memory_order_relaxed);
    if (count.generation.load (std::memory_order_acquire) != generation)
        return true;
    auto frame = choc::buffer::FrameCount { 0 };
    while (frame < buffer.getNumFrames() && countInBeat < beats)
    {
        const auto beatStart = static_cast<int64_t> (std::llround (countInBeat * beatSamples));
        const auto beatEnd = static_cast<int64_t> (std::llround ((countInBeat + 1) * beatSamples));
        if (countInSample == beatStart)
        {
            const bool accent = edit.simpleDawMetronome.accent.load (std::memory_order_relaxed);
            auto& sample = accent && countInBeat % beatsInBar == 0 ? bigClick : littleClick;
            if (sample.getNumSamples() > 0)
                trigger (&sample);
        }
        const auto available = static_cast<choc::buffer::FrameCount> (std::min<int64_t> (
            buffer.getNumFrames() - frame, beatEnd - countInSample));
        if (isPlaying())
        {
            const auto frames = std::min (available, static_cast<choc::buffer::FrameCount> (samplesRemaining()));
            auto segment = buffer.getFrameRange ({ frame, frame + frames });
            render (segment);
        }
        countInSample += available;
        frame += available;
        if (countInSample == beatEnd)
            ++countInBeat;
    }
    if (count.generation.load (std::memory_order_acquire) == generation)
    {
        count.remaining.store (beats - countInBeat, std::memory_order_relaxed);
        if (countInBeat == beats)
            count.completed.store (generation, std::memory_order_release);
    }
    return true;
}

bool ClickGenerator::isPlaying()]=])
simpledaw_patch_midi("playback/graph/tracktion_ClickNode.cpp" [=[
    if (playHead.isUserDragging() || ! playHead.isPlaying())
        return;]=] [=[
    if (! generateMidi && clickGenerator.processCountIn (pc.buffers.audio))
        return;

    if (playHead.isUserDragging() || ! playHead.isPlaying())
        return;]=])
simpledaw_patch_midi("playback/graph/tracktion_ClickNode.h"
    "const Edit& edit;" "Edit& edit; // Count-in progress is published by the audio graph.")

# The writer can run beyond punch-out for post-roll and compensation. Gate
# beat onsets, not whole blocks, so a block straddling punch-out stays accurate.
simpledaw_patch_midi("playback/graph/tracktion_ClickNode.cpp" [=[
            if (b->getNumSamples() > 0 && t >= editTime.getStart() && ! isMutedAtTime (t))]=] [=[
            const auto endFrame = edit.simpleDawMetronome.punchEndFrame.load (std::memory_order_acquire);
            if ((endFrame < 0 || toSamples (t, sampleRate) < endFrame)
                && b->getNumSamples() > 0 && t >= editTime.getStart() && ! isMutedAtTime (t))]=])
