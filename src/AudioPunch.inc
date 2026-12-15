    struct PunchDestination
    {
        int inputs = 0, retained = 0;
        bool midi = false, overdub = false;
        std::map<te::EditItemID, ju::ValueTree> originalProperties;
        std::map<te::EditItemID, bool> previousMutes;
        ItemSelection prepared, latest;
        ju::String group = ju::Uuid().toString();
        ItemSelection originals, outsideFragments, members;
    };

    using PunchDestinations = std::map<te::EditItemID, PunchDestination>;
    PunchDestinations punchDestinations;
    te::TimePosition punchCursor;
    te::TimeRange punchWindow;
    int completedPasses = 0;
    bool repeatPunch = false;
    // Stop can cancel repetition without changing the user's playback loop.
    bool suspendedPlaybackLoop = false;

    static void registerAlternative(te::Clip& clip, const PunchDestination& destination,
                                    const ju::String& alternative, int number)
    {
        auto* undo = &clip.edit.getUndoManager();
        clip.state.setProperty("simpleDawTakeGroup", destination.group, undo);
        clip.state.setProperty("simpleDawTakeAlternative", alternative, undo);
        // Zero is reserved for all preserved Original fragments on this track.
        clip.state.setProperty("simpleDawTakeNumber", number, undo);
        if (destination.midi)
            clip.state.setProperty("simpleDawTakeOverdub", destination.overdub, undo);
    }

    void warnPunch(const ju::String& message)
    {
        report(message);
        if (isShowing())
            ju::AlertWindow::showMessageBoxAsync(ju::MessageBoxIconType::WarningIcon, "Punch recording", message);
    }

    static bool midiOverdub(const te::AudioTrack& track)
    {
        return static_cast<bool>(track.state.getProperty("simpleDawMidiOverdub", false));
    }

    void closePunch()
    {
        auto& undo = edit->getUndoManager();
        // A silent destination shares the transaction with successful tracks.
        // Split only changes the left clip's properties and creates new siblings.
        if (completedPasses > 0)
            for (const auto& [id, destination] : punchDestinations)
                if (!destination.retained)
                {
                    for (const auto* fragments : { &destination.members, &destination.outsideFragments })
                        for (auto item : *fragments)
                            if (!destination.originals.count(item))
                                if (auto* clip = te::findClipForID(*edit, item))
                                    clip->removeFromParent();
                    for (const auto& [item, properties] : destination.originalProperties)
                        if (auto* clip = te::findClipForID(*edit, item))
                            clip->state.copyPropertiesFrom(properties, &undo);
                }
        // Store a single foreground member in the session transaction, even
        // when every pass is audible. Empty destinations have been restored.
        for (const auto& [id, destination] : punchDestinations)
            if (destination.midi && destination.retained && !destination.latest.empty())
                for (auto item : destination.members)
                    if (auto* clip = te::findClipForID(*edit, item))
                        clip->state.setProperty("simpleDawTakeActive", item == *destination.latest.begin(), &undo);
        undo.holdPunchTransaction(false);
        if (completedPasses == 0)
            undo.undoCurrentTransactionOnly();
        undo.beginNewTransaction();
        edit->simpleDawMetronome.punchEndFrame.store(-1, std::memory_order_release);
        punchDestinations.clear();
        edit->midiPunchResults = {};
        repeatPunch = false;
        if (suspendedPlaybackLoop)
        {
            edit->getTransport().looping = true;
            suspendedPlaybackLoop = false;
        }
        editCursor = punchCursor;
    }

    // Completion controls repetition. Retention depends on actual content.
    bool finishPunch(bool complete, bool* insertionFailed = nullptr)
    {
        std::map<te::EditItemID, ItemSelection> inserted;
        bool audioValid = complete;
        for (const auto& [id, destination] : punchDestinations)
        {
            if (destination.midi)
                continue;
            auto& added = inserted[id];
            if (auto* track = te::findAudioTrackForID(*edit, id))
                for (auto* clip : track->getClips())
                    if (!destination.prepared.count(clip->itemID) && dynamic_cast<te::WaveAudioClip*>(clip))
                        added.insert(clip->itemID);
            audioValid &= static_cast<int>(added.size()) == destination.inputs;
        }

        auto& results = edit->midiPunchResults;
        for (const auto& [target, item] : results.inserted)
        {
            const auto dest = punchDestinations.find(target);
            auto* clip = dynamic_cast<te::MidiClip*>(te::findClipForID(*edit, item));
            if (dest == punchDestinations.end() || !dest->second.midi || dest->second.prepared.count(item)
                || !clip || clip->getTrack() != te::findAudioTrackForID(*edit, target))
            {
                results.failed = true;
                continue;
            }
            if (!clip->hasValidSequence() || clip->getPosition().time.isEmpty())
                results.failed = true;
            else if (!clip->getSequence().isEmpty())
            {
                inserted[target].insert(item);
                continue;
            }
            clip->removeFromParent();
        }
        if (insertionFailed)
            *insertionFailed = results.failed;
        repeatPunch &= audioValid && !results.failed;
        results = {};
        bool retained = false;
        for (auto& [id, destination] : punchDestinations)
        {
            auto& added = inserted[id];
            if (!added.empty() && (destination.midi || audioValid))
            {
                retained = true;
                ++destination.retained;
                const auto alternative = ju::Uuid().toString();
                destination.latest = added;
                for (auto item : added)
                {
                    // A single punch is T1 even without an Original. Only
                    // retained passes advance this destination's numbering.
                    auto& clip = *te::findClipForID(*edit, item);
                    registerAlternative(clip, destination, alternative, destination.retained);
                    if (destination.midi)
                        clip.setMuted(false);
                    destination.prepared.insert(item);
                    destination.members.insert(item);
                }
            }
            else
            {
                for (auto item : added)
                    if (auto* clip = te::findClipForID(*edit, item))
                        clip->removeFromParent();
                for (const auto& [item, muted] : destination.previousMutes)
                    if (auto* clip = te::findClipForID(*edit, item))
                        clip->setMuted(muted);
            }
            destination.previousMutes.clear();
        }
        if (retained)
            ++completedPasses;
        editCursor = punchCursor;
        if (!repeatPunch)
            closePunch();
        return retained;
    }

    // Punch windows are snapped to device frames. Compare both endpoints
    // on that same grid, including edges reconstructed from start + length.
    static bool sharesPunchFrame(te::TimeRange range, te::TimeRange window, double rate)
    {
        return rate > 0 ? tracktion::toSamples(range, rate).intersects(tracktion::toSamples(window, rate))
                        : range.overlaps(window);
    }

    bool prepareNextPass(const PunchDestinations& destinations, te::TimeRange window)
    {
        if (!repeatPunch || window != punchWindow || destinations.size() != punchDestinations.size())
            return false;
        const auto rate = engine.getDeviceManager().getSampleRate();
        for (const auto& [id, destination] : punchDestinations)
        {
            auto* track = te::findAudioTrackForID(*edit, id);
            const auto next = destinations.find(id);
            if (!track || next == destinations.end() || next->second.inputs != destination.inputs
                || next->second.midi != destination.midi
                || !destinationAvailable(track, destination.inputs))
                return false;
            ItemSelection present;
            for (auto* clip : track->getClips())
            {
                const auto range = clip->getPosition().time;
                if (!sharesPunchFrame(range, window, rate))
                    continue;
                if (clip->state["simpleDawTakeGroup"].toString() != destination.group)
                    return false;
                present.insert(clip->itemID);
            }
            if (present != destination.members)
                return false;
        }
        for (auto& [id, destination] : punchDestinations)
            if (!destination.overdub)
                for (auto item : destination.latest)
                    if (auto* clip = te::findClipForID(*edit, item))
                    {
                        destination.previousMutes[item] = clip->isMuted();
                        clip->setMuted(true);
                    }
        return true;
    }

    bool preparePunch(PunchDestinations destinations, te::TimeRange window)
    {
        const auto reject = [this](const ju::String& message) { warnPunch(message); return false; };
        const auto rate = engine.getDeviceManager().getSampleRate();
        const auto margin = te::TimeDuration::fromSeconds(0.001);
        for (auto& [id, destination] : destinations)
        {
            auto* track = te::findAudioTrackForID(*edit, id);
            destination.overdub = destination.midi && midiOverdub(*track);
            int added = destination.inputs;
            for (auto* clip : track->getClips())
            {
                const auto range = clip->getPosition().time;
                if (!sharesPunchFrame(range, window, rate))
                    continue;
                if (clip->state.hasProperty("simpleDawTakeGroup"))
                    return reject("Punch overlaps an existing take group on an armed track.");
                if (clipLock::locked(*clip))
                    return reject("Unlock overlapping clips on armed tracks before recording.");
                auto* audio = dynamic_cast<te::WaveAudioClip*>(clip);
                if ((destination.midi ? !dynamic_cast<te::MidiClip*>(clip) : !audio)
                    || !ordinaryClip(*clip) || cloneMembers(*clip).size() > 1)
                    return reject("Punch requires independent clips matching the armed track type.");

                auto left = range.getStart();
                for (const auto edge : { window.getStart(), window.getEnd() })
                    if (edge > left && edge < range.getEnd())
                    {
                        if (edge <= left + margin || edge >= range.getEnd() - margin
                            || (audio && (edge < range.getStart() + audio->getFadeIn()
                                          || edge > range.getEnd() - audio->getFadeOut())))
                            return reject("Move the punch boundaries clear of fades and short clip edges.");
                        left = edge;
                        ++added;
                    }
                destination.originals.insert(clip->itemID);
                ju::ValueTree properties(clip->state.getType());
                properties.copyPropertiesFrom(clip->state, nullptr);
                destination.originalProperties.emplace(clip->itemID, properties);
            }
            if (!destinationAvailable(track, added))
                return reject("An armed track is frozen or has insufficient room for punch clips.");
        }

        edit->midiPunchResults = {};
        punchCursor = editCursor;
        punchWindow = window;
        completedPasses = 0;
        suspendedPlaybackLoop = edit->getTransport().looping.get();
        repeatPunch = suspendedPlaybackLoop;
        edit->getTransport().looping = false;
        punchDestinations = std::move(destinations);
        auto& undo = edit->getUndoManager();
        undo.beginNewTransaction("Record punch takes");
        undo.holdPunchTransaction(true);
        for (auto& [id, destination] : punchDestinations)
        {
            auto* track = te::findAudioTrackForID(*edit, id);
            const auto original = ju::Uuid().toString();
            for (auto item : destination.originals)
            {
                auto* inside = te::findClipForID(*edit, item);
                if (inside && inside->getPosition().getStart() < window.getStart())
                {
                    destination.outsideFragments.insert(inside->itemID);
                    inside = track->splitClip(*inside, window.getStart());
                }
                if (inside && inside->getPosition().getEnd() > window.getEnd())
                {
                    if (auto* right = track->splitClip(*inside, window.getEnd()))
                        destination.outsideFragments.insert(right->itemID);
                    else
                        inside = nullptr;
                }
                if (!inside)
                {
                    closePunch();
                    return reject("Could not split clips at the punch boundaries.");
                }
                destination.members.insert(inside->itemID);
                registerAlternative(*inside, destination, original, 0);
                inside->state.setProperty("simpleDawPunchOriginalMuted", inside->isMuted(), &undo);
                if (!destination.overdub)
                    inside->setMuted(true);
            }
            for (auto* clip : track->getClips())
                destination.prepared.insert(clip->itemID);
        }
        return true;
    }

    using PunchStatus = te::InputDeviceInstance::PunchStatus;

    PunchStatus punchStatus() const
    {
        auto result = PunchStatus::finished;
        const auto devices = edit->getAllInputDevices();
        for (const auto& [id, destination] : punchDestinations)
        {
            int active = 0;
            for (auto* device : devices)
            {
                const auto status = device->getPunchStatus(id);
                if (status == PunchStatus::missing)
                    continue;
                ++active;
                if (status == PunchStatus::capturing)
                    result = status;
            }
            if (active != destination.inputs)
                return PunchStatus::missing;
        }
        return result;
    }

    void servicePunch()
    {
        if (edit && !punchDestinations.empty()
            && (!edit->getTransport().isRecording() || !hasPlaybackOutput()
                || punchStatus() != PunchStatus::capturing))
            stop(true);
    }
