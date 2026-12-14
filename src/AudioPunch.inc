    struct PunchDestination
    {
        int inputs = 0;
        ItemSelection before, prepared;
        std::map<te::EditItemID, ju::ValueTree> originals;
    };

    using PunchDestinations = std::map<te::EditItemID, PunchDestination>;
    PunchDestinations punchDestinations;
    te::TimePosition punchCursor, punchOut;

    void warnPunch(const ju::String& message)
    {
        report(message);
        if (isShowing())
            ju::AlertWindow::showMessageBoxAsync(ju::MessageBoxIconType::WarningIcon, "Punch recording", message);
    }

    bool finishPunch(bool keep)
    {
        // Tracktion closes the writers and inserts the recorded clips synchronously in Stop.
        for (const auto& [id, destination] : punchDestinations)
        {
            int inserted = 0;
            if (auto* track = te::findAudioTrackForID(*edit, id))
                for (auto* clip : track->getClips())
                    if (!destination.prepared.count(clip->itemID) && dynamic_cast<te::WaveAudioClip*>(clip))
                        ++inserted;
            keep &= inserted == destination.inputs;
        }

        if (!keep)
        {
            auto& undo = edit->getUndoManager();
            undo.beginNewTransaction("Restore cancelled punch");
            for (const auto& [id, destination] : punchDestinations)
                if (auto* track = te::findAudioTrackForID(*edit, id))
                {
                    const auto clips = track->getClips();
                    for (auto* clip : clips)
                        if (!destination.before.count(clip->itemID))
                            clip->removeFromParent();
                    for (const auto& [original, state] : destination.originals)
                        if (auto* clip = te::findClipForID(*edit, original))
                            clip->state.copyPropertiesAndChildrenFrom(state, &undo);
                }
            undo.beginNewTransaction();
        }
        punchDestinations.clear();
        editCursor = punchCursor;
        return keep;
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
                destination.before.insert(clip->itemID);
                const auto range = clip->getPosition().time;
                if (!range.overlaps(window))
                    continue;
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
                destination.originals.emplace(clip->itemID, clip->state.createCopy());
            }
            if (!destinationAvailable(track, added))
                return reject("An armed track is frozen or has insufficient room for punch clips.");
        }

        punchCursor = editCursor;
        punchOut = window.getEnd();
        punchDestinations = std::move(destinations);
        auto& undo = edit->getUndoManager();
        undo.beginNewTransaction("Prepare punch");
        for (auto& [id, destination] : punchDestinations)
        {
            auto* track = te::findAudioTrackForID(*edit, id);
            for (const auto& entry : destination.originals)
            {
                auto* inside = te::findClipForID(*edit, entry.first);
                if (inside && inside->getPosition().getStart() < window.getStart())
                    inside = track->splitClip(*inside, window.getStart());
                if (!inside || (inside->getPosition().getEnd() > window.getEnd()
                                && !track->splitClip(*inside, window.getEnd())))
                {
                    finishPunch(false);
                    return reject("Could not split clips at the punch boundaries.");
                }
                // B2 needs the prior mute state even for a wholly enclosed clip.
                inside->state.setProperty("simpleDawPunchOriginalMuted", inside->isMuted(), &undo);
                inside->setMuted(true);
            }
            for (auto* clip : track->getClips())
                destination.prepared.insert(clip->itemID);
        }
        undo.beginNewTransaction();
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
            stop();
    }
