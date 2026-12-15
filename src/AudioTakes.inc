// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

    ju::Label takeCount, activeTakeLabel { {}, "Active Take" };
    ju::ComboBox activeTake;
    std::vector<int> displayedTakes;
    ju::TextButton deleteTake { "Delete Active Take" }, keepTake { "Keep Active Take" },
                   explodeTakes { "Explode Takes" };

    static bool midiTake(const te::Clip& clip)
    {
        return clipLock::takeMember(clip) && dynamic_cast<const te::MidiClip*>(&clip);
    }

    // The foreground ID represents the group in the timeline selection.
    // B1 projects without an explicit choice start on the newest pass.
    static bool visibleTake(const te::Clip& clip)
    {
        if (midiTake(clip) && !clip.state.hasProperty("simpleDawTakeActive"))
        {
            if (auto* track = dynamic_cast<const te::AudioTrack*>(clip.getTrack()))
                for (auto* other : track->getClips())
                    if (other->state["simpleDawTakeGroup"] == clip.state["simpleDawTakeGroup"]
                        && takeNumber(*other) > takeNumber(clip))
                        return false;
            return true;
        }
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

    // UI selection holds visible IDs. Whole-group operations also need the
    // hidden alternatives, exactly once even for a multi-fragment Original.
    static std::vector<te::Clip*> expandTakes(const std::vector<te::Clip*>& selection)
    {
        std::vector<te::Clip*> result;
        std::set<ju::String> groups;
        for (auto* clip : selection)
        {
            if (!clipLock::takeMember(*clip))
                result.push_back(clip);
            else if (groups.insert(clip->state["simpleDawTakeGroup"].toString()).second)
                for (const auto& entry : alternativesFor(clip))
                    result.insert(result.end(), entry.second.begin(), entry.second.end());
        }
        return result;
    }

    static bool takesUnlocked(const Alternatives& takes)
    {
        for (const auto& entry : takes)
            if (!clipLock::unlocked(entry.second))
                return false;
        return true;
    }

    // One mapping per insertion, never stored on the clipboard.
    struct TakeCopies
    {
        std::map<ju::String, ju::String> groups, alternatives;

        void remap(ju::ValueTree state)
        {
            if (!state.hasProperty("simpleDawTakeGroup"))
                return;
            const auto replace = [&](const ju::Identifier& property, auto& ids) {
                auto& id = ids[state[property].toString()];
                if (id.isEmpty())
                    id = ju::Uuid().toString();
                state.setProperty(property, id, nullptr);
            };
            replace("simpleDawTakeGroup", groups);
            replace("simpleDawTakeAlternative", alternatives);
        }
    };

    bool canSelectTake() const
    {
        return edit && !recordActive() && punchDestinations.empty();
    }

    bool pianoRollWritable(te::MidiClip& clip) const
    {
        if (!midiTake(clip))
            return familyWritable(clip);
        return selectedClip() == &clip && visibleTake(clip) && canSelectTake()
            && !clip.isLinked() && cloneMembers(clip).size() == 1 && takesUnlocked(alternativesFor(&clip));
    }

    bool selectMidiMember(te::Clip& target)
    {
        if (!midiTake(target) || !canSelectTake())
            return false;
        const auto takes = alternativesFor(&target);
        if (takes.empty() || !takesUnlocked(takes))
            return false;
        auto& undo = edit->getUndoManager();
        undo.beginNewTransaction("Select MIDI take");
        for (const auto& entry : takes)
            for (auto* clip : entry.second)
                clip->state.setProperty("simpleDawTakeActive", clip == &target, &undo);
        undo.beginNewTransaction();
        actionSelection.selectClip(target.itemID, false);
        edit->markAsChanged();
        updateControls();
        return true;
    }

    enum class TakeAction { select, remove, keep, explode };

    void changeTake(TakeAction action, int number = -1)
    {
        auto* member = inspectorContext == EditingArea::timeline ? selectedClip() : nullptr;
        if (!member || !canSelectTake() || (action != TakeAction::select && !editingStopped()))
            return;
        const auto takes = alternativesFor(member);
        const auto current = takes.find(takeNumber(*member));
        if (current == takes.end() || !visibleTake(*member) || !takesUnlocked(takes))
            return;
        auto target = current;
        if (action == TakeAction::select)
        {
            target = takes.find(number);
            if (target == takes.end() || target == current)
                return;
            if (midiTake(*member))
            {
                selectMidiMember(*target->second.front());
                return;
            }
        }
        if (action == TakeAction::remove)
        {
            if (takes.size() == 1)
                return;
            target = current == takes.begin() ? std::next(current) : std::prev(current);
        }

        auto& undo = edit->getUndoManager();
        undo.beginNewTransaction(action == TakeAction::select ? "Select active take"
            : action == TakeAction::remove ? "Delete active take"
            : action == TakeAction::explode ? "Explode takes" : "Keep active take");
        const auto selected = target == current ? member->itemID : target->second.front()->itemID;
        const bool midi = midiTake(*member);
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
                if (action == TakeAction::explode)
                {
                    if (key > 0)
                        clip->state.setProperty(te::IDs::name, clip->getName() + " T" + ju::String(key), &undo);
                }
                else if (!midi)
                    clip->setMuted(!active || (key == 0 && static_cast<bool>(clip->state["simpleDawPunchOriginalMuted"])));
                if (action == TakeAction::keep || action == TakeAction::explode)
                {
                    for (auto property : { "simpleDawTakeGroup", "simpleDawTakeAlternative", "simpleDawTakeNumber",
                                           "simpleDawTakeActive", "simpleDawPunchOriginalMuted" })
                        clip->state.removeProperty(property, &undo);
                }
                else
                    clip->state.setProperty("simpleDawTakeActive", midi ? clip->itemID == selected : active, &undo);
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
        for (auto* button : { &deleteTake, &keepTake, &explodeTakes })
        {
            configureStatusButton(*button, muteColour);
            inspectorControls.addChildComponent(*button);
        }
        deleteTake.onClick = [this] { changeTake(TakeAction::remove); };
        explodeTakes.onClick = [this] { changeTake(TakeAction::explode); };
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
        explodeTakes.setVisible(show);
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
        const bool enabled = canSelectTake() && takesUnlocked(takes);
        activeTake.setEnabled(enabled && takes.size() > 1);
        keepTake.setEnabled(enabled && editingStopped());
        explodeTakes.setEnabled(keepTake.isEnabled());
        deleteTake.setEnabled(keepTake.isEnabled() && takes.size() > 1);
    }
