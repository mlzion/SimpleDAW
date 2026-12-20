# The UI prepares the graph and recording contexts on the message thread.
# The device callback releases a prepared start after the last count-in block.
simpledaw_patch_midi("model/edit/tracktion_Edit.h"
    "    juce::CachedValue<juce::String> clickTrackDevice;" [=[
public:
    struct SimpleDawTransportStart
    {
        std::atomic<bool> preparing { false }, waitingForStart { false };
        std::atomic<uint64_t> started { 0 };
        bool loopSuspended = false; // Message-thread transport policy.
    } simpleDawTransportStart;

private:
    juce::CachedValue<juce::String> clickTrackDevice;]=])
set(tc "playback/tracktion_TransportControl.cpp")
simpledaw_patch_midi("${tc}" [=[
            const auto cursorPos = position.get();
            const auto loopRange = getLoopRange();

            if (cursorPos < loopRange.getStart()
                || cursorPos > loopRange.getEnd() - 0.1s)
            {
                position = loopRange.getStart();
            }

            transportState->startTime = loopRange.getStart();]=] [=[
            const auto loopRange = getLoopRange();
            transportState->startTime = loopRange.getStart();]=])
simpledaw_patch_midi("${tc}" [=[
        transportState->recording = false;
        transportState->safeRecording = false;
        playingFlag = std::make_unique<PlayingFlag> (engine);]=] [=[
        edit.simpleDawTransportStart.loopSuspended = looping && position.get() >= getLoopRange().getEnd();
        transportState->recording = false;
        transportState->safeRecording = false;
        playingFlag = std::make_unique<PlayingFlag> (engine);]=])
simpledaw_patch_midi("${tc}" [=[
            playHeadWrapper->play ({ transportState->startTime, transportState->endTime }, looping);

            // Post the position change to be dispatched otherwise what we're effectively doing is setting
            // the position for "this" block and it will get incremented the next block, actually starting
            // playback 1 block from the start
            playHeadWrapper->setPosition (position);]=] [=[
            const auto range = getLoopRange();
            const bool cycle = looping && ! edit.simpleDawTransportStart.loopSuspended;
            playHeadWrapper->setLoopTimes (cycle, cycle ? range : TimeRange {});
            if (cycle && position.get() < range.getStart())
                playbackContext->postRollInToLoop (position.get());
            else
                playHeadWrapper->setPosition (position);
            playHeadWrapper->postPlay();]=])
simpledaw_patch_midi("${tc}" [=[
        loopUpdateCounter = 10;

        if (looping)]=] [=[
        loopUpdateCounter = 10;

        if (looping && ! edit.simpleDawTransportStart.loopSuspended)]=])
simpledaw_patch_midi("${tc}" [=[
        else
        {
            playHeadWrapper->setLoopTimes (false, {});
        }
    }
}]=] [=[
        else
        {
            if (! looping)
                edit.simpleDawTransportStart.loopSuspended = false;
            playHeadWrapper->setLoopTimes (false, {});
        }
    }
}]=])
simpledaw_patch_midi("${tc}" [=[
    transportState->lastUserDragTime = juce::Time::getMillisecondCounter();
    position = t;]=] [=[
    transportState->lastUserDragTime = juce::Time::getMillisecondCounter();
    if (edit.simpleDawTransportStart.loopSuspended && looping && isPlaying() && getLoopRange().contains (t))
    {
        edit.simpleDawTransportStart.loopSuspended = false;
        playHeadWrapper->setLoopTimes (true, getLoopRange());
    }
    position = t;]=])
simpledaw_patch_midi("${tc}" [=[
                    playbackContext->prepareForRecording (prerollStart, transportState->startTime.get());]=] [=[
                    const auto captureStart = edit.recordingPunchInOut && prerollStart < loopRange.getStart()
                        ? loopRange.getStart() : transportState->startTime.get();
                    playbackContext->prepareForRecording (prerollStart, captureStart);]=])
simpledaw_patch_midi("${tc}" [=[
                const auto loopRange = getLoopRange();
                transportState->startTime   = position.get();]=] [=[
                edit.simpleDawTransportStart.loopSuspended = false;
                const auto loopRange = getLoopRange();
                transportState->startTime   = position.get();]=])
simpledaw_patch_midi("model/edit/tracktion_EditUtilities.cpp"
    "if (playStart < loopRange.getEnd() - 0.5s)"
    "if (playStart < loopRange.getStart() || playStart < loopRange.getEnd() - 0.5s)")
set(epc "playback/tracktion_EditPlaybackContext.cpp")
simpledaw_patch_midi("${epc}" [=[
    nodePlaybackContext->nextBlockStarted();
}]=] [=[
    auto& count = edit.simpleDawCountIn;
    auto& start = edit.simpleDawTransportStart;
    if (start.preparing.load (std::memory_order_acquire))
        return;
    auto generation = count.generation.load (std::memory_order_acquire);
    if ((generation & 1) != 0 && nodePlaybackContext->isPlayPending())
    {
        if (count.completed.load (std::memory_order_acquire) != generation
            || ! count.generation.compare_exchange_strong (generation, generation + 1, std::memory_order_acq_rel))
            return;

        // The completed block ended with a stationary playhead. Rebase that
        // position at the next input/output block's reference boundary.
        auto& head = nodePlaybackContext->playHead;
        const auto end = head.getReferenceSampleRange().getEnd();
        head.setReferenceSampleRange ({ end, end });
        nodePlaybackContext->nextBlockStarted();
        start.started.store (generation, std::memory_order_release);
        start.waitingForStart.store (false, std::memory_order_release);
        return;
    }
    nodePlaybackContext->nextBlockStarted();
}]=])
simpledaw_patch_midi("${epc}" [=[
    bool isPlayPending() const
    {
        return playPending.load (std::memory_order_acquire);
    }]=] [=[
    bool isPlayPending() const
    {
        return playPending.load (std::memory_order_acquire);
    }

    void cancelPendingPlay()
    {
        playPending.store (false, std::memory_order_release);
    }]=])
simpledaw_patch_midi("${epc}" [=[
    if (nodePlaybackContext)
        nodePlaybackContext->playHead.stop();]=] [=[
    if (nodePlaybackContext)
    {
        nodePlaybackContext->cancelPendingPlay();
        nodePlaybackContext->playHead.stop();
    }]=])
# The TransportControl wrapper normally stops the head directly.
simpledaw_patch_midi("${tc}" [=[
    void stop()
    {
        if (auto ph = getNodePlayHead())
            ph->stop();
    }]=] [=[
    void stop()
    {
        if (transport.playbackContext)
            transport.playbackContext->stop();
    }]=])
simpledaw_patch_midi("playback/tracktion_EditPlaybackContext.h"
    "    void postPosition (TimePosition positionToJumpTo, std::optional<TimePosition> whenToJump = {});"
    "    void postPosition (TimePosition positionToJumpTo, std::optional<TimePosition> whenToJump = {});
    void postRollInToLoop (TimePosition);")
simpledaw_patch_midi("${epc}" [=[
void EditPlaybackContext::postPosition (TimePosition positionToJumpTo, std::optional<TimePosition> whenToJump)]=] [=[
void EditPlaybackContext::postRollInToLoop (TimePosition position)
{
    if (nodePlaybackContext)
        nodePlaybackContext->postRollInToLoop (position.inSeconds());
}

void EditPlaybackContext::postPosition (TimePosition positionToJumpTo, std::optional<TimePosition> whenToJump)]=])
simpledaw_patch_midi("playback/devices/tracktion_MidiInputDevice.cpp" [=[
        const bool recording = isRecording();

        if (recording)
        {
            auto m1 = juce::MidiMessage]=] [=[
        const bool recording = isRecording()
            && ! edit.simpleDawTransportStart.waitingForStart.load (std::memory_order_acquire);

        if (recording)
        {
            auto m1 = juce::MidiMessage]=])

# Keep the native rewind for MIDI and mixed sessions only.
simpledaw_patch_midi("${tc}" [=[
                    if ((loopRange.getEnd() + 0.1s) <= transportState->startTime)
                        transportState->startTime = (loopRange.getStart() - 1.0s);]=] [=[
                    if ((loopRange.getEnd() + 0.1s) <= transportState->startTime)
                        for (auto* input : edit.getAllInputDevices())
                        {
                            const auto type = input->getInputDevice().getDeviceType();
                            if (type != InputDevice::waveDevice && type != InputDevice::trackWaveDevice
                                && input->isRecordingActive())
                            {
                                transportState->startTime = loopRange.getStart() - 1.0s;
                                break;
                            }
                        }]=])
