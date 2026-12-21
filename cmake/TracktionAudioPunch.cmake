# Only wave inputs use the real playback start for Punch. MIDI still receives
# the transport's original punchIn parameter, including during live Record.
simpledaw_patch_midi("playback/tracktion_EditPlaybackContext.cpp" [=[
                inputAndContexts.push_back ({ wi, wi->prepareToRecord (getDefaultRecordingParameters (*this, start, punchIn)) });]=] [=[
            {
                InputDeviceInstance::RecordingParameters params;
                if (edit.recordingPunchInOut && ! transport.looping)
                {
                    params.punchRange = { start, std::max (start, transport.getLoopRange().getEnd()) };
                }
                else
                    params = getDefaultRecordingParameters (*this, start, punchIn);

                inputAndContexts.push_back ({ wi, wi->prepareToRecord (params) });
            }]=])

set(punch_wave "playback/devices/tracktion_WaveInputDevice.cpp")
simpledaw_patch_midi("${punch_wave}" [=[
        int adjustSamples = 0;]=] [=[
        int adjustSamples = 0;
        bool boundedPunch = false;
        int64_t nextFrame = 0, endFrame = 0;
        TimePosition sourceOrigin;
        TimeRange punchWindow;]=])

# Keep monitoring separate from the compensated file interval. The initial
# adjustment already includes graph latency for physical inputs.
simpledaw_patch_midi("${punch_wave}" [=[
                if (edit.recordingPunchInOut)
                {
                    rc->recordingWithPunch = true;]=] [=[
                if (edit.recordingPunchInOut && ! context.transport.looping)
                {
                    rc->boundedPunch = rc->recordingWithPunch = true;
                    const auto window = context.transport.getLoopRange();
                    const auto snap = [&] (TimePosition t)
                    {
                        return TimePosition::fromSamples (tracktion::toSamples (t, rc->sampleRate), rc->sampleRate);
                    };
                    rc->punchWindow = { snap (window.getStart()), snap (window.getEnd()) };
                    const auto out = rc->punchWindow.getEnd();
                    const auto first = std::max ({ TimePosition {}, punchRange.getStart(), rc->punchWindow.getStart() - 0.5s });
                    rc->muteTimes = { std::min (out, std::max (first, rc->punchWindow.getStart())), out };
                    // Targets armed during playback may supply an open-ended range.
                    punchRange = { first, first >= out ? first : out + 0.5s };
                    rc->nextFrame = tracktion::toSamples (first, rc->sampleRate);
                    rc->endFrame = tracktion::toSamples (punchRange.getEnd(), rc->sampleRate);
                }
                else if (edit.recordingPunchInOut)
                {
                    rc->recordingWithPunch = true;]=])
simpledaw_patch_midi("${punch_wave}" [=[
                rc->recordingBlockRange = rc->punchTimes.withEnd (rc->punchTimes.getEnd() + adjustSeconds);]=] [=[
                if (rc->boundedPunch)
                    rc->recordingBlockRange = { punchRange.getStart() + rc->adjustDurationAtStart,
                                                punchRange.getEnd() + rc->adjustDurationAtStart };
                else
                    rc->recordingBlockRange = rc->punchTimes.withEnd (rc->punchTimes.getEnd() + adjustSeconds);]=])

# Normal Record can start before the device has processed the stopped seek.
# Input precedes the graph's pending position update. Use the same reference
# boundary as bounded punch below, leaving native latency adjustment intact.
simpledaw_patch_midi("${punch_wave}" [=[
                const TimeRange blockRange (blockStart, TimeDuration::fromSamples (numSamples, recordingContext->sampleRate));]=] [=[
                auto inputStart = blockStart;
                if (recordingContext->firstRecCallback && ! recordingContext->recordingWithPunch
                    && ! context.isLooping() && ! getWaveInput().isTrackDevice())
                    if (const auto pending = context.getPendingPositionChange();
                        pending && *pending == recordingContext->punchTimes.getStart())
                        if (auto* head = context.getNodePlayHead())
                        {
                            const auto rate = recordingContext->sampleRate;
                            const auto offset = tracktion::graph::timeToSample (streamTime, rate)
                                              - head->getReferenceSampleRange().getEnd();
                            inputStart = *pending + TimeDuration::fromSamples (offset, rate);
                        }

                const TimeRange blockRange (inputStart, TimeDuration::fromSamples (numSamples, recordingContext->sampleRate));]=])

# Use half-open sample intervals. Never enter the native silence insertion
# branch for a late callback, late trigger or negative record adjustment.
simpledaw_patch_midi("${punch_wave}" [=[
                recordingContext->muteTargetNow = recordingContext->muteTimes.overlaps (blockRange);

                if (recordingContext->recordingBlockRange.overlaps (blockRange))]=] [=[
                recordingContext->muteTargetNow = recordingContext->muteTimes.overlaps (blockRange);

                if (recordingContext->boundedPunch)
                {
                    auto& rc = *recordingContext;
                    // Input runs before fillNextNodeBlock advances the reference
                    // range and process() applies the pending seek at its new start.
                    // Map this input timestamp back from that same sync point.
                    auto inputFrame = tracktion::toSamples (blockStart, rc.sampleRate);
                    if (rc.firstRecCallback)
                        if (const auto pending = context.getPendingPositionChange())
                            if (auto* head = context.getNodePlayHead())
                            {
                                const auto sync = head->getReferenceSampleRange().getEnd();
                                inputFrame = tracktion::toSamples (*pending, rc.sampleRate)
                                           + tracktion::graph::timeToSample (streamTime, rc.sampleRate) - sync;
                            }

                    const auto block = inputFrame - rc.adjustSamples;
                    // Also terminate a pass that never reached its trigger.
                    if (block >= rc.endFrame)
                    {
                        rc.finishedPunch.store (true);
                        continue;
                    }
                    const auto first = std::max (block, rc.nextFrame);
                    const auto last = std::min (block + numSamples, rc.endFrame);
                    if (first >= last)
                        continue;

                    const auto offset = static_cast<int> (first - block);
                    const auto count = static_cast<int> (last - first);
                    if (! rc.hasHitThreshold)
                    {
                        if (gainToDb (inputBuffer.getMagnitude (offset, count)) <= getWaveInput().recordTriggerDb)
                            continue;
                        rc.hasHitThreshold = true;
                    }

                    if (rc.firstRecCallback)
                    {
                        rc.firstRecCallback = false;
                        rc.sourceOrigin = TimePosition::fromSamples (first, rc.sampleRate);
                        if (rc.thumbnail != nullptr)
                            rc.thumbnail->punchInTime = rc.sourceOrigin;
                    }

                    rc.addBlockToRecord (inputBuffer, offset, count);
                    rc.nextFrame = last;
                    if (last == rc.endFrame)
                        rc.finishedPunch.store (true);
                    continue;
                }

                if (recordingContext->recordingBlockRange.overlaps (blockRange))]=])

# Resolve actual file coverage before project registration. Insert directly
# at the visible position so overlap processing never sees hidden material.
simpledaw_patch_midi("${punch_wave}" [=[
        if (rc->punchTimes.getStart() >= context.getUnloopedPosition())]=] [=[
        if (rc->boundedPunch && ! rc->firstRecCallback)
            rc->punchTimes = rc->punchTimes.withStart (rc->sourceOrigin);

        if (rc->boundedPunch ? (rc->firstRecCallback || unloopedEndTime <= rc->punchWindow.getStart()
                                  || unloopedEndTime <= rc->sourceOrigin)
                             : rc->punchTimes.getStart() >= context.getUnloopedPosition())]=])
simpledaw_patch_midi("${punch_wave}" [=[
        if (recordedFileLength <= 1ms)]=] [=[
        if (rc.boundedPunch)
        {
            const auto origin = rc.punchTimes.getStart();
            const auto start = std::max (origin, rc.punchWindow.getStart());
            const auto end = std::min ({ origin + recordedFileLength, recordedRange.getEnd(), rc.punchWindow.getEnd() });
            if (end <= start || start != rc.punchWindow.getStart() || end != rc.punchWindow.getEnd()
                || tracktion::toSamples (origin, rc.sampleRate) + tracktion::toSamples (recordedFileLength, rc.sampleRate) != rc.endFrame)
            {
                recordedFile.deleteFile();
                return {};
            }
            recordedRange = { origin, end };
        }

        if (recordedFileLength <= 1ms && ! rc.boundedPunch)]=])
simpledaw_patch_midi("${punch_wave}" [=[
        if (newClipLen <= 0.01s)]=] [=[
        if (newClipLen <= 0.01s && ! rc.boundedPunch)]=])
simpledaw_patch_midi("${punch_wave}" [=[
        if (isPunching || context.transport.looping)]=] [=[
        if (! rc.boundedPunch && (isPunching || context.transport.looping))]=])
simpledaw_patch_midi("${punch_wave}" [=[
        if (replaceOldClips && isPunching)]=] [=[
        if (rc.boundedPunch)
        {
            const auto origin = rc.punchTimes.getStart();
            const auto start = std::max (origin, rc.punchWindow.getStart());
            // Subtract in frames so an exact 500 ms left trim cannot
            // underflow the offset by a floating-point rounding error.
            const auto lead = tracktion::toSamples (start, rc.sampleRate) - tracktion::toSamples (origin, rc.sampleRate);
            const ClipPosition position { { start, endPos }, TimeDuration::fromSamples (lead, rc.sampleRate) };
            const auto replace = DeleteExistingClips::no;
            if (projectItem != nullptr)
                newClip = insertWaveClip (destClipOwner, getNameForNewClip (destClipOwner), projectItem->getID(), position, replace);
            else
                newClip = insertWaveClip (destClipOwner, getNameForNewClip (destClipOwner), recordedFile.getFile(), position, replace);
        }
        else if (replaceOldClips && isPunching)]=])
simpledaw_patch_midi("${punch_wave}" [=[
        if (isPunching)
        {
            if (newClip->getPosition().getStart() < loopRange.getStart())]=] [=[
        if (isPunching && ! rc.boundedPunch)
        {
            if (newClip->getPosition().getStart() < loopRange.getStart())]=])

# Poll each armed writer on the message thread. The audio thread only
# publishes completion after handing the final compensated block to the writer.
simpledaw_patch_midi("playback/devices/tracktion_InputDevice.h" [=[
    virtual juce::File getRecordingFile (EditItemID) const     { return {}; }]=] [=[
    enum class PunchStatus { missing, capturing, finished };
    virtual PunchStatus getPunchStatus (EditItemID) const { return PunchStatus::missing; }
    virtual juce::File getRecordingFile (EditItemID) const     { return {}; }]=])
simpledaw_patch_midi("${punch_wave}" [=[
    juce::File getRecordingFile (EditItemID targetID) const override]=] [=[
    PunchStatus getPunchStatus (EditItemID targetID) const override
    {
        const std::shared_lock sl (contextLock);
        for (const auto& rc : recordingContexts)
            if (rc->targetID == targetID && rc->boundedPunch)
                return rc->finishedPunch.load() ? PunchStatus::finished : PunchStatus::capturing;
        return PunchStatus::missing;
    }

    juce::File getRecordingFile (EditItemID targetID) const override]=])
simpledaw_patch_midi("${punch_wave}" [=[
        EditPlaybackContext& editPlaybackContext;]=] [=[
        std::atomic<bool> finishedPunch { false };
        EditPlaybackContext& editPlaybackContext;]=])
