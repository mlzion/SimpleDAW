// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

    ju::Label takeCount, activeTakeLabel { {}, "Active Take" };
    ju::ComboBox activeTake;
    std::vector<int> displayedTakes;
    ju::TextButton deleteTake { "Delete Active Take" }, keepTake { "Keep Active Take" };

    static bool visibleTake(const te::Clip& clip)
    {
        // B2 groups start with just the newest recording unmuted. Once
        // selected, even a fully muted Original must remain visible.
        return !clipLock::takeMember(clip)
            || static_cast<bool>(clip.state.getProperty("simpleDawTakeActive", !clip.isMuted()));
    }

    static int takeNumber(const te::Clip& clip) { return clip.state["simpleDawTakeNumber"]; }

    // B2 assigns one stable number per alternative, including multi-input
    // passes. The ordered keys also give deletion order across gaps.
    using Alternatives = std::map<int, std::vector<te::Clip*>>;

    static Alternatives alternativesFor(te::Clip* member)
    {
        Alternatives result;
        if (member && clipLock::takeMember(*member))
            if (auto* track = dynamic_cast<te::AudioTrack*>(member->getTrack()))
                for (auto* clip : track->getClips())
                    if (clip->state["simpleDawTakeGroup"] == member->state["simpleDawTakeGroup"])
                        result[takeNumber(*clip)].push_back(clip);
        return result;
    }

    bool canSelectTake() const
    {
        return edit && !recordActive() && punchDestinations.empty();
    }

    enum class TakeAction { select, remove, keep };

    void changeTake(TakeAction action, int number = -1)
    {
        auto* member = inspectorContext == EditingArea::timeline ? selectedClip() : nullptr;
        if (!member || !canSelectTake() || (action != TakeAction::select && !editingStopped()))
            return;
        const auto takes = alternativesFor(member);
        const auto current = takes.find(takeNumber(*member));
        if (current == takes.end() || !visibleTake(*member))
            return;
        auto target = current;
        if (action == TakeAction::select)
        {
            target = takes.find(number);
            if (target == takes.end() || target == current)
                return;
        }
        if (action == TakeAction::remove)
        {
            if (takes.size() == 1)
                return;
            target = current == takes.begin() ? std::next(current) : std::prev(current);
        }

        auto& undo = edit->getUndoManager();
        undo.beginNewTransaction(action == TakeAction::select ? "Select active take"
            : action == TakeAction::remove ? "Delete active take" : "Keep active take");
        const auto selected = target == current ? member->itemID : target->second.front()->itemID;
        for (const auto& [key, clips] : takes)
        {
            const bool active = key == target->first;
            for (auto* clip : clips)
            {
                if ((action == TakeAction::keep && !active)
                    || (action == TakeAction::remove && key == current->first))
                {
                    clip->removeFromParent();
                    continue;
                }
                clip->setMuted(!active || (key == 0 && static_cast<bool>(clip->state["simpleDawPunchOriginalMuted"])));
                if (action == TakeAction::keep)
                {
                    for (auto property : { "simpleDawTakeGroup", "simpleDawTakeAlternative", "simpleDawTakeNumber",
                                           "simpleDawTakeActive", "simpleDawPunchOriginalMuted" })
                        clip->state.removeProperty(property, &undo);
                }
                else
                    clip->state.setProperty("simpleDawTakeActive", active, &undo);
            }
        }
        undo.beginNewTransaction();
        actionSelection.selectClip(selected, false);
        edit->markAsChanged();
        edit->restartPlayback();
        updateControls();
    }

    void configureTakes()
    {
        inspectorControls.addChildComponent(takeCount);
        inspectorControls.addChildComponent(activeTakeLabel);
        inspectorControls.addChildComponent(activeTake);
        activeTake.setName("Active Take");
        activeTake.onChange = [this] { changeTake(TakeAction::select, activeTake.getSelectedId() - 1); };
        for (auto* button : { &deleteTake, &keepTake })
        {
            configureStatusButton(*button, muteColour);
            inspectorControls.addChildComponent(*button);
        }
        deleteTake.onClick = [this] { changeTake(TakeAction::remove); };
        keepTake.onClick = [this] { changeTake(TakeAction::keep); };
    }

    void syncTakes(te::Clip* clip)
    {
        const auto takes = alternativesFor(clip);
        const bool show = !takes.empty();
        takeCount.setVisible(show);
        activeTakeLabel.setVisible(show);
        activeTake.setVisible(show);
        deleteTake.setVisible(show);
        keepTake.setVisible(show);
        if (!show)
            return;
        const int recorded = static_cast<int>(takes.size() - takes.count(0));
        takeCount.setText("Recorded takes: " + ju::String(recorded), ju::dontSendNotification);
        // Keep an open menu intact across transport refreshes. JUCE reserves ID zero.
        std::vector<int> numbers;
        for (const auto& entry : takes)
            numbers.push_back(entry.first);
        if (numbers != displayedTakes)
        {
            activeTake.clear(ju::dontSendNotification);
            for (int number : numbers)
                activeTake.addItem(number ? "T" + ju::String(number) : "Original", number + 1);
            displayedTakes = std::move(numbers);
        }
        activeTake.setSelectedId(takeNumber(*clip) + 1, ju::dontSendNotification);
        activeTake.setEnabled(canSelectTake() && takes.size() > 1);
        keepTake.setEnabled(canSelectTake() && editingStopped());
        deleteTake.setEnabled(keepTake.isEnabled() && takes.size() > 1);
    }
