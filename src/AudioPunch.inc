    struct PunchDestination
    {
        int inputs = 0;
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

    static void registerAlternative(te::Clip& clip, const PunchDestination& destination,
                                    const ju::String& alternative, int number)
    {
        auto* undo = &clip.edit.getUndoManager();
        clip.state.setProperty("simpleDawTakeGroup", destination.group, undo);
        clip.state.setProperty("simpleDawTakeAlternative", alternative, undo);
        // Zero is reserved for all preserved Original fragments on this track.
        clip.state.setProperty("simpleDawTakeNumber", number, undo);
    }

    void warnPunch(const ju::String& message)
    {
        report(message);
        if (isShowing())
            ju::AlertWindow::showMessageBoxAsync(ju::MessageBoxIconType::WarningIcon, "Punch recording", message);
    }

    void closePunch()
    {
        auto& undo = edit->getUndoManager();
        undo.holdPunchTransaction(false);
        if (completedPasses == 0)
            undo.undoCurrentTransactionOnly();
        undo.beginNewTransaction();
        punchDestinations.clear();
        repeatPunch = false;
        editCursor = punchCursor;
    }

    bool finishPunch(bool keep)
    {
        // Stop closes writers synchronously. Validate every destination before
        // committing any part of this pass, including multi-input tracks.
        std::map<te::EditItemID, ItemSelection> inserted;
        for (const auto& [id, destination] : punchDestinations)
        {
            auto& added = inserted[id];
            if (auto* track = te::findAudioTrackForID(*edit, id))
                for (auto* clip : track->getClips())
                    if (!destination.prepared.count(clip->itemID) && dynamic_cast<te::WaveAudioClip*>(clip))
                        added.insert(clip->itemID);
            keep &= static_cast<int>(added.size()) == destination.inputs;
        }

        if (keep)
            ++completedPasses;
        for (auto& [id, destination] : punchDestinations)
        {
            if (keep)
            {
                const auto alternative = ju::Uuid().toString();
                destination.latest = inserted[id];
                for (auto item : destination.latest)
                {
                    registerAlternative(*te::findClipForID(*edit, item), destination, alternative, completedPasses);
                    destination.prepared.insert(item);
                    destination.members.insert(item);
                }
            }
            else if (completedPasses > 0)
            {
                for (auto item : inserted[id])
                    if (auto* clip = te::findClipForID(*edit, item))
                        clip->removeFromParent();
                for (auto item : destination.latest)
                    if (auto* clip = te::findClipForID(*edit, item))
                        clip->setMuted(false);
            }
        }
        editCursor = punchCursor;
        if (!keep || !repeatPunch)
            closePunch();
        return keep;
    }

    bool prepareNextPass(const PunchDestinations& destinations, te::TimeRange window)
    {
        if (!repeatPunch || window != punchWindow || destinations.size() != punchDestinations.size())
            return false;
        const auto rate = engine.getDeviceManager().getSampleRate();
        const auto samples = tracktion::toSamples(window, rate);
        for (const auto& [id, destination] : punchDestinations)
        {
            auto* track = te::findAudioTrackForID(*edit, id);
            const auto next = destinations.find(id);
            if (!track || next == destinations.end() || next->second.inputs != destination.inputs
                || !destinationAvailable(track, destination.inputs))
                return false;
            ItemSelection present;
            for (auto* clip : track->getClips())
            {
                const auto range = clip->getPosition().time;
                if (!range.overlaps(window))
                    continue;
                // Tracktion reconstructs split edges from start + length. An
                // outside fragment may cross the edge by a rounding error.
                // Only our own ungrouped splits may touch without sharing a frame.
                if (destination.outsideFragments.count(clip->itemID)
                    && !clip->state.hasProperty("simpleDawTakeGroup")
                    && !samples.intersects(tracktion::toSamples(range, rate)))
                    continue;
                if (clip->state["simpleDawTakeGroup"].toString() != destination.group)
                    return false;
                present.insert(clip->itemID);
            }
            if (present != destination.members)
                return false;
        }
        for (const auto& entry : punchDestinations)
            for (auto item : entry.second.latest)
                if (auto* clip = te::findClipForID(*edit, item))
                    clip->setMuted(true);
        return true;
    }

    bool preparePunch(PunchDestinations destinations, te::TimeRange window)
    {
        const auto reject = [this](const ju::String& message) { warnPunch(message); return false; };
        const auto margin = te::TimeDuration::fromSeconds(0.001);
        for (auto& [id, destination] : destinations)
        {
            auto* track = te::findAudioTrackForID(*edit, id);
            int added = destination.inputs;
            for (auto* clip : track->getClips())
            {
                const auto range = clip->getPosition().time;
                if (!range.overlaps(window))
                    continue;
                if (clip->state.hasProperty("simpleDawTakeGroup"))
                    return reject("Punch overlaps an existing take group on an armed track.");
                if (clipLock::locked(*clip))
                    return reject("Unlock overlapping clips on armed tracks before recording.");
                auto* audio = dynamic_cast<te::WaveAudioClip*>(clip);
                if (!audio || !ordinaryClip(*clip) || cloneMembers(*clip).size() > 1)
                    return reject("Punch requires independent audio clips on armed tracks.");

                auto left = range.getStart();
                for (const auto edge : { window.getStart(), window.getEnd() })
                    if (edge > left && edge < range.getEnd())
                    {
                        if (edge <= left + margin || edge >= range.getEnd() - margin
                            || edge < range.getStart() + audio->getFadeIn()
                            || edge > range.getEnd() - audio->getFadeOut())
                            return reject("Move the punch boundaries clear of fades and short clip edges.");
                        left = edge;
                        ++added;
                    }
                destination.originals.insert(clip->itemID);
            }
            if (!destinationAvailable(track, added))
                return reject("An armed track is frozen or has insufficient room for punch clips.");
        }

        punchCursor = editCursor;
        punchWindow = window;
        completedPasses = 0;
        repeatPunch = loopEnabled();
        punchDestinations = std::move(destinations);
        auto& undo = edit->getUndoManager();
        undo.beginNewTransaction("Record audio takes");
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
                    finishPunch(false);
                    return reject("Could not split clips at the punch boundaries.");
                }
                destination.members.insert(inside->itemID);
                registerAlternative(*inside, destination, original, 0);
                inside->state.setProperty("simpleDawPunchOriginalMuted", inside->isMuted(), &undo);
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
