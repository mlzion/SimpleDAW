// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

    // Real punch result after deleting T1. Leave the caller's Original/T2
    // selection and transaction stack in place for the B3 flatten checks.
    bool testTakeEdits(te::AudioTrack& track, const ju::File& path)
    {
        using Action = UniversalAction;
        const auto fail = [](int line) {
            std::fprintf(stderr, "Audio take edit failed at line %d\n", line);
            return false;
        };
        const auto source = selectedClip()->itemID;
        const auto original = alternativesFor(selectedClip());
        const auto cursor = editCursor;
        const auto row = selection;
        selection = visibleTracks().indexOf(&track);
        if (selectedClips().size() != 2 || !original.contains(0) || !original.contains(2)
            || canDispatch(Action::split) || canDispatch(Action::trim) || canDispatch(Action::glue)
            || canDispatch(Action::clone) || canDispatch(Action::endPlus) || clipMute.isEnabled())
            return fail(__LINE__);

        const auto blocked = [&] {
            PunchDestinations destinations;
            destinations[track.itemID].inputs = 1;
            return !preparePunch(destinations, selectedClip()->getPosition().time);
        };
        const auto shift = te::TimeDuration::fromSeconds(8);
        const auto start = selectedClip()->getPosition().getStart();
        const auto move = movePlan(selectedClips(), 0, shift);
        if (move.size() != 2 || applyClipChanges({ move.front() }, "Partial move")
            || !applyClipChanges(move, "Move takes") || !blocked())
            return fail(__LINE__);
        for (const auto& change : move)
            if (change.clip->getPosition() != change.position || !crossingEdges({ change.clip->itemID }).empty())
                return fail(__LINE__);
        useHistory(false);
        if (selectedClip()->getPosition().getStart() != start)
            return fail(__LINE__);
        useHistory(true);
        if (selectedClip()->getPosition().getStart() != start + shift)
            return fail(__LINE__);
        useHistory(false);

        editCursor = te::TimePosition::fromSeconds(16);
        dispatchAction(Action::duplicate);
        const auto copies = alternativesFor(selectedClip());
        if (!copies.contains(0) || !copies.contains(2) || copies.size() != 2
            || selectedClip()->itemID == source || !blocked())
            return fail(__LINE__);
        const auto duplicateID = selectedClip()->itemID;
        const auto group = selectedClip()->state["simpleDawTakeGroup"].toString();
        for (const auto& [key, members] : copies)
        {
            auto* old = original.at(key).front();
            auto* copy = members.front();
            if (members.size() != 1 || old->state["simpleDawTakeGroup"].toString() == group
                || old->state["simpleDawTakeAlternative"] == copy->state["simpleDawTakeAlternative"]
                || old->getPosition().getOffset() != copy->getPosition().getOffset()
                || old->isMuted() != copy->isMuted() || visibleTake(*copy) != (key == 0))
                return fail(__LINE__);
        }

        const auto recorded = copies.at(2).front()->getPosition();
        const auto inside = copies.at(0).front()->getPosition();
        const auto roundTrip = [&](bool exploded) {
            if (!save())
                return false;
            auto reopened = te::loadEditFromFile(engine, path);
            if (!reopened)
                return false;
            for (const auto& [key, members] : copies)
            {
                auto* clip = members.front();
                auto* saved = dynamic_cast<te::WaveAudioClip*>(te::findClipForID(*reopened, clip->itemID));
                if (!saved || !saved->getOriginalFile().existsAsFile() || saved->getPosition() != clip->getPosition()
                    || saved->getPosition() != (key == 0 ? inside : recorded)
                    || saved->getName() != clip->getName() || saved->isMuted() != (key != 0)
                    || clipLock::locked(*saved) == exploded || visibleTake(*saved) != (exploded || key == 0))
                    return false;
                for (auto property : { "simpleDawTakeGroup", "simpleDawTakeAlternative", "simpleDawTakeNumber",
                                       "simpleDawTakeActive", "simpleDawPunchOriginalMuted" })
                    if (exploded ? saved->state.hasProperty(property)
                                 : saved->state[property].toString() != clip->state[property].toString())
                        return false;
                if (exploded && (!ordinaryClip(*saved) || (key == 2 && !saved->getName().endsWith(" (T2)"))))
                    return false;
            }
            return true;
        };
        itemLock.onClick();
        if (canDispatch(Action::cut) || canDispatch(Action::remove) || canDispatch(Action::right)
            || explodeTakes.isEnabled() || keepTake.isEnabled() || clipLock::locked(*original.at(0).front())
            || !roundTrip(false))
            return fail(__LINE__);
        useHistory(false);
        if (!explodeTakes.isEnabled())
            return fail(__LINE__);
        useHistory(true);
        if (explodeTakes.isEnabled())
            return fail(__LINE__);
        useHistory(false);
        const auto oldView = viewStart;
        viewStart = editCursor.inSeconds();
        const auto point = clipBounds(selectedClip()->getPosition().time, rowTop(selection), rowHeight(selection)).getCentre();
        if (arrangementClipAt(point, duplicateID) != selectedClip())
            return fail(__LINE__);
        explodeTakes.onClick();
        if (arrangementClipAt(point, duplicateID) != copies.at(2).front())
            return fail(__LINE__);
        viewStart = oldView;
        if (selectedClips().size() != 1 || !roundTrip(true))
            return fail(__LINE__);
        if (!applyClipChanges(movePlan(selectedClips(), 0, shift), "Move exploded Original")
            || copies.at(2).front()->getPosition() != recorded || selectedClip()->getPosition() == inside)
            return fail(__LINE__);
        useHistory(false);
        useHistory(false);
        if (selectedClips().size() != 2 || !explodeTakes.isEnabled())
            return fail(__LINE__);
        useHistory(true);
        if (selectedClips().size() != 1)
            return fail(__LINE__);
        useHistory(false);

        dispatchAction(Action::cut);
        if (te::findClipForID(*edit, duplicateID) || !canDispatch(Action::paste))
            return fail(__LINE__);
        useHistory(false);
        if (!te::findClipForID(*edit, duplicateID))
            return fail(__LINE__);
        useHistory(true);
        dispatchAction(Action::paste);
        if (selectedClips().size() != 2 || !selectedClip()
            || selectedClip()->state["simpleDawTakeGroup"].toString() == group)
            return fail(__LINE__);
        useHistory(false); // Paste
        useHistory(false); // Cut
        useHistory(false); // Duplicate
        if (te::findClipForID(*edit, duplicateID))
            return fail(__LINE__);
        useHistory(true);
        if (!te::findClipForID(*edit, duplicateID))
            return fail(__LINE__);
        useHistory(false);
        // Exercise track duplication without changing hosted input assignments.
        auto snapshot = snapshotTrack(track);
        snapshot.inputs.clear();
        pasteTrack(track, snapshot);
        auto* cloned = actionTrack();
        if (!cloned || cloned == &track)
            return fail(__LINE__);
        int grouped = 0;
        for (auto* clip : cloned->getClips())
            if (clipLock::takeMember(*clip))
            {
                ++grouped;
                if (alternativesFor(clip).size() != 2
                    || clip->state["simpleDawTakeGroup"] == original.at(0).front()->state["simpleDawTakeGroup"]
                    || visibleTake(*clip) != (takeNumber(*clip) == 0))
                    return fail(__LINE__);
            }
        if (grouped != 2)
            return fail(__LINE__);
        useHistory(false);
        editCursor = cursor;
        selection = row;
        actionSelection.requestedArea = EditingArea::timeline;
        actionSelection.selectClip(source, false);
        updateControls();
        return selectedClip() && selectedClip()->itemID == source;
    }
