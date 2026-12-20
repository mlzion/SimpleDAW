// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

    ju::Label takeCount, activeTakeLabel { {}, "Active Take" };
    ju::ComboBox activeTake;
    std::vector<int> displayedTakes;
    bool displayedOverdub = false;
    ju::TextButton deleteTake { "Delete Active Take" }, keepTake { "Keep Active Take" },
                   explodeTakes { "Explode Takes" };

    ju::TextButton muteTake { "Mute" }, soloTake { "Solo" }, mergeTakes { "Merge" };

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

    static bool overdubTake(const te::Clip& clip)
    {
        return midiTake(clip) && static_cast<bool>(clip.state["simpleDawTakeOverdub"]);
    }

    static ju::String takeLabel(int number, bool overdub)
    {
        return (overdub ? "D" : "T") + ju::String(number);
    }

    static ju::String takeName(const te::Clip& clip, const ju::String& base)
    {
        if (!clipLock::takeMember(clip) || takeNumber(clip) == 0)
            return base;
        const auto suffix = " (" + takeLabel(takeNumber(clip), overdubTake(clip)) + ")";
        return base.endsWith(suffix) ? base : base + suffix;
    }

    // B1/B2 did not store the recording mode. Count alternatives, not
    // fragments of Original. Never change playback just by opening a project.
    static void restoreTakeModes(te::AudioTrack& track)
    {
        std::map<ju::String, std::set<int>> audible;
        for (auto* clip : track.getClips())
            if (midiTake(*clip) && !clip->isMuted())
                audible[clip->state["simpleDawTakeGroup"].toString()].insert(takeNumber(*clip));
        for (auto* clip : track.getClips())
            if (midiTake(*clip) && !clip->state.hasProperty("simpleDawTakeOverdub"))
            {
                const auto group = clip->state["simpleDawTakeGroup"].toString();
                clip->state.setProperty("simpleDawTakeOverdub", audible[group].size() > 1, nullptr);
            }
    }

    static bool exclusiveTakeMuted(const te::Clip& clip, bool active)
    {
        return !active || (takeNumber(clip) == 0 && static_cast<bool>(clip.state["simpleDawPunchOriginalMuted"]));
    }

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
        return canEditClips();
    }

    bool canChangeTakes(const Alternatives& takes) const
    {
        if (!canSelectTake() || takes.empty() || !takesUnlocked(takes))
            return false;
        if (!editingStopped())
            for (const auto& entry : takes)
                for (auto* member : entry.second)
                    if (!liveClipSupported(*member))
                        return false;
        return true;
    }

    bool canEditNotes(te::MidiClip& clip) const
    {
        return midiTake(clip) ? pianoRollWritable(clip) && canChangeTakes(alternativesFor(&clip))
                              : canEditFamily(clip);
    }

    bool pianoRollWritable(te::MidiClip& clip) const
    {
        if (!midiTake(clip))
            return familyWritable(clip);
        return selectedClip() == &clip && visibleTake(clip) && canSelectTake()
            && !clip.isLinked() && cloneMembers(clip).size() == 1 && takesUnlocked(alternativesFor(&clip));
    }

    // A saved B2 foreground choice could differ from the audible pass.
    // Reconcile it on the first explicit selection, never during refresh.
    static bool needsMidiAudition(te::Clip& target)
    {
        if (overdubTake(target))
            return false;
        for (const auto& [number, clips] : alternativesFor(&target))
            for (auto* clip : clips)
                if (clip->isMuted() != exclusiveTakeMuted(*clip, number == takeNumber(target)))
                    return true;
        return false;
    }

    bool selectMidiMember(te::Clip& target)
    {
        if (!midiTake(target) || !canSelectTake())
            return false;
        const auto takes = alternativesFor(&target);
        if (!canChangeTakes(takes))
            return false;
        auto& undo = edit->getUndoManager();
        undo.beginNewTransaction("Select MIDI take");
        const bool exclusive = !overdubTake(target);
        for (const auto& [number, clips] : takes)
            for (auto* clip : clips)
            {
                // Audition the entire alternative, but edit only the clicked fragment.
                if (exclusive)
                    clip->setMuted(exclusiveTakeMuted(*clip, number == takeNumber(target)));
                clip->state.setProperty("simpleDawTakeActive", clip == &target, &undo);
            }
        undo.beginNewTransaction();
        actionSelection.selectClip(target.itemID, false);
        edit->markAsChanged();
        if (exclusive)
            edit->restartPlayback();
        updateControls();
        return true;
    }

    // During Solo the native mute drives playback. Keep each fragment's own
    // mix in its undoable clip state, including mixed-mute Originals.
    inline static const ju::Identifier mixMute { "simpleDawTakeMuteBeforeSolo" };

    static bool takeMuted(const te::Clip& clip)
    {
        return static_cast<bool>(clip.state.getProperty(mixMute, clip.isMuted()));
    }

    static bool takeSoloed(const te::Clip& clip)
    {
        return clip.state.hasProperty(mixMute) && !clip.isMuted();
    }

    static bool alternativeMuted(const std::vector<te::Clip*>& clips)
    {
        return std::all_of(clips.begin(), clips.end(), [](auto* clip) { return takeMuted(*clip); });
    }

    void toggleTakePlayback(bool soloing)
    {
        auto* member = inspectorContext == EditingArea::timeline ? selectedClip() : nullptr;
        if (!member || !overdubTake(*member) || !visibleTake(*member) || !canSelectTake())
            return;
        const auto takes = alternativesFor(member);
        const auto current = takes.find(takeNumber(*member));
        if (current == takes.end() || !canChangeTakes(takes))
            return;
        auto& undo = edit->getUndoManager();
        undo.beginNewTransaction(soloing ? "Solo MIDI take" : "Mute MIDI take");
        const bool release = takeSoloed(*member);
        const bool newMute = !alternativeMuted(current->second);
        for (const auto& [number, clips] : takes)
            for (auto* clip : clips)
            {
                if (soloing && release)
                {
                    clip->setMuted(takeMuted(*clip));
                    clip->state.removeProperty(mixMute, &undo);
                }
                else if (soloing)
                {
                    clip->state.setProperty(mixMute, takeMuted(*clip), &undo);
                    clip->setMuted(number != current->first);
                }
                else if (number == current->first)
                {
                    if (clip->state.hasProperty(mixMute))
                        clip->state.setProperty(mixMute, newMute, &undo);
                    else
                        clip->setMuted(newMute);
                }
            }
        undo.beginNewTransaction();
        edit->markAsChanged();
        edit->restartPlayback();
        updateControls();
    }

    enum class TakeAction { select, remove, keep, explode };

    void changeTake(TakeAction action, int number = -1)
    {
        auto* member = inspectorContext == EditingArea::timeline ? selectedClip() : nullptr;
        if (!member || !canSelectTake())
            return;
        const auto takes = alternativesFor(member);
        const auto current = takes.find(takeNumber(*member));
        if (current == takes.end() || !visibleTake(*member) || !canChangeTakes(takes))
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
        const bool removingSolo = takeSoloed(*member);
        const bool midi = midiTake(*member);
        const bool exclusive = !overdubTake(*member);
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
                if (clip->state.hasProperty(mixMute)
                    && (action != TakeAction::remove || removingSolo))
                {
                    clip->setMuted(takeMuted(*clip));
                    clip->state.removeProperty(mixMute, &undo);
                }
                if (action == TakeAction::explode)
                {
                    if (key > 0)
                        clip->state.setProperty(te::IDs::name, takeName(*clip, clip->getName()), &undo);
                }
                else if (exclusive)
                    clip->setMuted(exclusiveTakeMuted(*clip, active));
                if (action == TakeAction::keep || action == TakeAction::explode)
                {
                    for (auto property : { "simpleDawTakeGroup", "simpleDawTakeAlternative", "simpleDawTakeNumber",
                                           "simpleDawTakeActive", "simpleDawPunchOriginalMuted", "simpleDawTakeOverdub" })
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
        for (auto* button : { &deleteTake, &keepTake, &explodeTakes, &muteTake, &soloTake, &mergeTakes })
        {
            configureStatusButton(*button, button == &soloTake ? soloColour : muteColour);
            inspectorControls.addChildComponent(*button);
        }
        muteTake.onClick = [this] { toggleTakePlayback(false); };
        soloTake.onClick = [this] { toggleTakePlayback(true); };
        mergeTakes.onClick = [this] { mergeMidiTakes(); };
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
        muteTake.setVisible(show && overdubTake(*clip));
        soloTake.setVisible(show && overdubTake(*clip));
        mergeTakes.setVisible(show && midiTake(*clip));
        if (!show)
            return;
        const int recorded = static_cast<int>(takes.size() - takes.count(0));
        takeCount.setText("Recorded takes: " + ju::String(recorded), ju::dontSendNotification);
        // Keep an open menu intact across transport refreshes. JUCE reserves ID zero.
        std::vector<int> numbers;
        for (const auto& entry : takes)
            numbers.push_back(entry.first);
        const bool overdub = overdubTake(*clip);
        if (numbers != displayedTakes || overdub != displayedOverdub)
        {
            activeTake.clear(ju::dontSendNotification);
            for (int number : numbers)
                activeTake.addItem(number ? takeLabel(number, overdub) : "Original", number + 1);
            displayedTakes = std::move(numbers);
            displayedOverdub = overdub;
        }
        activeTake.setSelectedId(takeNumber(*clip) + 1, ju::dontSendNotification);
        const bool enabled = canChangeTakes(takes);
        activeTake.setEnabled(enabled && takes.size() > 1);
        keepTake.setEnabled(enabled);
        muteTake.setEnabled(enabled && overdub);
        soloTake.setEnabled(enabled && overdub);
        muteTake.setToggleState(overdub && alternativeMuted(takes.at(takeNumber(*clip))), ju::dontSendNotification);
        soloTake.setToggleState(overdub && takeSoloed(*clip), ju::dontSendNotification);
        mergeTakes.setEnabled(keepTake.isEnabled() && mergeSource(takes) != nullptr);
        explodeTakes.setEnabled(keepTake.isEnabled());
        deleteTake.setEnabled(keepTake.isEnabled() && takes.size() > 1);
    }
