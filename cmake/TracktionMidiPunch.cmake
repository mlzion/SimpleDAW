# Option C disables transport looping for each pass. Keep the policy on the
# recording context so normal recording and device preferences are untouched.
set(punch_midi "playback/devices/tracktion_MidiInputDevice.cpp")
simpledaw_patch_midi("${punch_midi}" [=[
        const TimeRange punchRange;]=] [=[
        const TimeRange punchRange;
        bool managedPunch = false;]=])
simpledaw_patch_midi("${punch_midi}" [=[
                                                                      params.punchRange);]=] [=[
                                                                      params.punchRange);
            recContext->managedPunch = edit.recordingPunchInOut && ! context.transport.looping
                                      && findAudioTrackForID (edit, targetID) != nullptr;]=])
simpledaw_patch_midi("${punch_midi}" [=[
        return getContextForID (t.itemID) != nullptr
            && ! getMidiInput().mergeRecordings;]=] [=[
        const std::shared_lock sl (contextLock);
        for (const auto& rc : recordingContexts)
            if (rc->targetID == t.itemID)
                return ! rc->managedPunch && ! getMidiInput().mergeRecordings;
        return false;]=])

# Use the same stream clock and adjustment as applyRecording. Positive
# adjustment must never end the transport before the actual punch-out.
simpledaw_patch_midi("${punch_midi}" [=[
    TimePosition getPunchInTime (EditItemID targetID) override]=] [=[
    double recordingAdjustmentMs() const
    {
        auto ms = getMidiInput().getManualAdjustmentMs();
        if (context.getNodePlayHead() != nullptr)
            ms -= 1000.0 * tracktion::graph::sampleToTime (context.getLatencySamples(), edit.engine.getDeviceManager().getSampleRate());
        return ms;
    }

    PunchStatus getPunchStatus (EditItemID targetID) const override
    {
        const std::shared_lock sl (contextLock);
        for (const auto& rc : recordingContexts)
            if (rc->targetID == targetID && rc->managedPunch)
            {
                if (edit.simpleDawTransportStart.waitingForStart.load() || ! context.getNodePlayHead() || context.getPendingPositionChange())
                    return PunchStatus::capturing;
                const auto tail = TimeDuration::fromSeconds (std::max (0.0, -recordingAdjustmentMs()) * 0.001);
                return context.getUnloopedPosition() >= context.transport.getLoopRange().getEnd() + tail
                         ? PunchStatus::finished : PunchStatus::capturing;
            }
        return PunchStatus::missing;
    }

    TimePosition getPunchInTime (EditItemID targetID) override]=])
simpledaw_patch_midi("${punch_midi}" [=[
        auto timeAdjustMs = mi.getManualAdjustmentMs();

        if (context.getNodePlayHead() != nullptr)
            timeAdjustMs -= 1000.0 * tracktion::graph::sampleToTime (context.getLatencySamples(), edit.engine.getDeviceManager().getSampleRate());

        applyTimeAdjustment (recorded, timeAdjustMs);]=] [=[
        applyTimeAdjustment (recorded, recordingAdjustmentMs());
        if (recContext->managedPunch && (unloopedEndTime <= recContext->punchRange.getStart()
                                         || recContext->punchRange.getStart() >= loopRange.getEnd()))
            return createdClips;]=])
simpledaw_patch_midi("${punch_midi}" [=[
                    endPos    = juce::jlimit (startPos + 0.1s, loopRange.getEnd(), endPos);]=] [=[
                    endPos = recContext->managedPunch ? std::min (loopRange.getEnd(), endPos)
                                                      : juce::jlimit (startPos + 0.1s, loopRange.getEnd(), endPos);]=])
simpledaw_patch_midi("${punch_midi}" [=[
                                                         std::move (recorded), { startPos, endPos },
                                                         MidiInputDevice::MergeMode::optional,]=] [=[
                                                         std::move (recorded), { startPos, endPos },
                                                         recContext->managedPunch ? MidiInputDevice::MergeMode::never
                                                                                  : MidiInputDevice::MergeMode::optional,]=])

# Message-thread results of synchronous Stop, separate from unrelated edits.
simpledaw_patch_midi("model/edit/tracktion_Edit.h" [=[
    const EditRole editRole;]=] [=[
public:
    struct MidiPunchResults
    {
        std::vector<std::pair<EditItemID, EditItemID>> inserted;
        bool failed = false, keepPartial = false;
    } midiPunchResults;
private:
    const EditRole editRole;]=])
simpledaw_patch_midi("${punch_midi}" [=[
                                                         channelToApply))
                {
                    createdClips.add (clip);
                }
            }
        }

        for (juce::ScopedLock sl (consumerLock); auto c : consumers)]=] [=[
                                                         channelToApply))
                {
                    createdClips.add (clip);
                    if (recContext->managedPunch)
                        edit.midiPunchResults.inserted.emplace_back (recContext->targetID, clip->itemID);
                }
                else if (recContext->managedPunch)
                    edit.midiPunchResults.failed = true;
            }
        }

        for (juce::ScopedLock sl (consumerLock); auto c : consumers)]=])

# An unmatched release or filtered-out message can produce an empty MidiList.
# A configured program must not turn that into a performance.
simpledaw_patch_midi("${punch_midi}" [=[
            if (programToUse > 0)
                mc->getSequence().addControllerEvent]=] [=[
            if (programToUse > 0 && (merge != MergeMode::never || ! ed.recordingPunchInOut
                                    || ! mc->getSequence().isEmpty()))
                mc->getSequence().addControllerEvent]=])

# Punch intervals are half-open. Preserve note-offs at the right boundary,
# but do not turn a note-on there into an unmatched note in this pass.
simpledaw_patch_midi("${punch_midi}" [=[
            const auto isOutsideClipAndNotNoteOff = [startPos, maxEndPos] (const juce::MidiMessage& m)
            {
                return (m.getTimeStamp() < startPos.inSeconds() || m.getTimeStamp() > maxEndPos.inSeconds()) && ! m.isNoteOff();]=] [=[
            const auto isOutsideClipAndNotNoteOff = [startPos, maxEndPos, managed = recContext->managedPunch] (const juce::MidiMessage& m)
            {
                const bool pastEnd = managed ? m.getTimeStamp() >= maxEndPos.inSeconds()
                                             : m.getTimeStamp() > maxEndPos.inSeconds();
                return (m.getTimeStamp() < startPos.inSeconds() || pastEnd) && ! m.isNoteOff();]=])

# Keep the transport's discard flag for wave writers. Only a managed MIDI
# context can opt into finalisation on an incomplete, non-cancelled Stop.
simpledaw_patch_midi("${punch_midi}" [=[
        if (! recContext || discardRecordings)]=] [=[
        if (! recContext || (discardRecordings && ! (recContext->managedPunch && edit.midiPunchResults.keepPartial)))]=])

# Stray releases before punch-in otherwise extend the new clip to the left
# in mergeInMidiSequence, shifting its end when the duration is reset.
simpledaw_patch_midi("${punch_midi}" [=[
            recorded.sort();
            recorded.updateMatchedPairs();
            recorded.addTimeToMessages (-startPos.inSeconds());]=] [=[
            if (recContext->managedPunch)
                for (int i = recorded.getNumEvents(); --i >= 0;)
                {
                    const auto& message = recorded.getEventPointer (i)->message;
                    if (message.isNoteOff() && message.getTimeStamp() < startPos.inSeconds())
                        recorded.deleteEvent (i, false);
                }

            recorded.sort();
            recorded.updateMatchedPairs();
            recorded.addTimeToMessages (-startPos.inSeconds());]=])
