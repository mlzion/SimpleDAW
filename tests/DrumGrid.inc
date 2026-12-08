// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

    static bool testDrumGrid(te::Engine& engine)
    {
        const auto check = [](bool ok, const char* message) {
            if (!ok)
                std::fprintf(stderr, "Drum grid: %s\n", message);
            return ok;
        };
        const ju::TemporaryFile editFile(".tracktionedit"), settings(".settings");
        MainGui gui(engine, settings.getFile());
        auto project = te::createEmptyEdit(engine, editFile.getFile());
        auto* master = drumMaster::provision(*project, true);
        if (!master)
            return false;
        gui.setProject(std::move(project), editFile.getFile());
        gui.snap.setSelectedId(1, ju::dontSendNotification);
        gui.selectTrack(0);
        if (!check(gui.insertMidi(1), "one-bar insertion"))
            return false;
        gui.updateControls();
        auto* first = dynamic_cast<te::MidiClip*>(gui.selectedClip());
        if (!check(first && !gui.drumEditor.isVisible(), "insertion selects without opening the editor"))
            return false;
        gui.openDrumEditor(*first);
        const auto priorName = first->getTrack()->getName();
        first->getTrack()->setName("Renamed drums");
        gui.refreshNativeEditors();
        const bool updated = gui.drumEditor.getTitle() == nativeEditorTitle("Drum Pattern Editor", "Renamed drums");
        first->getTrack()->setName(priorName);
        if (!check(updated, "R18 drum heading follows track rename"))
            return false;
        auto model = gui.makeDrumEditor(*first);
        const DrumPattern oneBar(*first, model);
        int oneBarCells = 0;
        gui.forDrumCells(*first, oneBar, *gui.trackAt(1), drumHeaderHeight, drumRowHeight,
                         [&](const DrumCell&) { ++oneBarCells; });
        if (!check(oneBarCells == 16, "one 4/4 bar displays 16 sixteenths"))
            return false;
        gui.closeDrumEditor();

        gui.editCursor = gui.barTime(2);
        gui.menuItemSelected(midiLengthMenuBase + 4, 2);
        auto* clip = dynamic_cast<te::MidiClip*>(gui.selectedClip());
        if (!check(clip && clip != first && gui.midiInsertBars == 4, "shared selector stores the chosen length"))
            return false;

        auto* lane = gui.trackAt(1);
        const auto cells = [&](te::MidiClip& target) {
            auto editor = gui.makeDrumEditor(target);
            const DrumPattern pattern(target, editor);
            std::vector<DrumCell> result;
            gui.forDrumCells(target, pattern, *lane, drumHeaderHeight, drumRowHeight,
                [&](const DrumCell& cell) { result.push_back(cell); });
            return result;
        };
        const auto event = [&](ju::Point<int> point, ju::Point<int> start, int button, int clicks = 1, ju::Component* surface = nullptr) {
            if (!surface) surface = &gui.drumEditor;
            const auto now = ju::Time::getCurrentTime();
            return ju::MouseEvent(ju::Desktop::getInstance().getMainMouseSource(), point.toFloat(),
                ju::ModifierKeys(button), 0, 0, 0, 0, 0, surface, surface,
                now, start.toFloat(), now, clicks, point != start);
        };
        const auto gesture = [&](ju::Point<int> a, ju::Point<int> b, int button, int clicks = 1) {
            gui.drumEditor.mouseDown(event(a, a, button, clicks));
            if (a != b)
                gui.drumEditor.mouseDrag(event(b, a, button, clicks));
            gui.drumEditor.mouseUp(event(b, a, button, clicks));
        };
        const auto settle = [] {
            ju::MessageManager::getInstance()->runDispatchLoopUntil(ju::MouseEvent::getDoubleClickTimeout() + 50);
        };
        constexpr int left = ju::ModifierKeys::leftButtonModifier;
        constexpr int right = ju::ModifierKeys::rightButtonModifier;
        gui.setViewStart(gui.barTime(1).inSeconds());
        const auto savedView = gui.viewStart;
        const auto savedScale = gui.pixelsPerSecond;
        const auto clipPoint = gui.clipBounds(clip->getPosition().time, gui.rowTop(0), gui.rowHeight(0)).getCentre();
        const auto arrangerClick = [&](ju::Point<int> point, int clicks) {
            const auto mouse = event(point, point, left, clicks, &gui.arrangement);
            gui.arrangement.mouseDown(mouse);
            gui.arrangement.mouseUp(mouse);
            if (clicks > 1)
                gui.arrangement.mouseDoubleClick(mouse);
        };
        arrangerClick(clipPoint, 1);
        if (!check(gui.selectedClip() == clip && !gui.drumEditor.isVisible()
            && gui.viewStart == savedView && gui.pixelsPerSecond == savedScale, "single click preserves the arrangement view"))
            return false;
        arrangerClick(clipPoint, 2);
        if (!check(gui.selectedDrumPattern() == clip && gui.drumGridHasFocus() && !gui.pianoRoll.isVisible(),
                   "double click opens the focused Drum Pattern Editor"))
            return false;
        if (!check(gui.arrangement.getBottom() == gui.editingPanelArea.getY()
                && gui.rowTop(0) + gui.rowHeight(0) <= gui.arrangement.getHeight()
                && gui.trackHasClipContext(*master) && gui.drumGridHasFocus(),
                "master row and clip remain above the dock with editor focus"))
            return false;
        auto visible = cells(*clip);
        if (!check(visible.size() == 32 && visible.front().step.index == 0 && visible.back().step.index == 31,
                   "four bars initially display 32 steps aligned to the timeline"))
            return false;
        gui.setSize(gui.getWidth(), 700);
        if (!check(gui.drumEditor.horizontal.isVisible() && gui.drumEditor.vertical.isVisible()
            && gui.clipPulse(clip->itemID, 500.0) == 1.0f, "scrollbars and timeline pulse are active"))
            return false;
        gui.selectTrack(1);
        if (!check(gui.actionSelection.clips.empty() && gui.trackIsHighlighted(*lane)
                && !gui.trackHasClipContext(*master) && !gui.clipPulse(clip->itemID, 500.0)
                && !gui.drumGridHasFocus(), "track focus clears the drum clip association and pulse"))
            return false;
        gui.focusDrumEditor();
        if (!check(gui.actionSelection.tracks.empty() && gui.trackHasClipContext(*master)
                && gui.clipPulse(clip->itemID, 500.0) == 1.0f && gui.drumGridHasFocus(),
                "editor refocus restores only the associated drum clip and its pulse"))
            return false;
        gui.drumEditor.vertical.onMove(1);
        if (!check(gui.drumFirstLane == 1, "vertical scrollbar scrolls the lanes"))
            return false;
        gui.drumEditor.vertical.onMove(0);
        gui.drumEditor.horizontal.onMove(gui.drumLeftQuarter + 8.0);
        visible = cells(*clip);
        if (!check(visible.size() == 32 && visible.front().step.index == 32 && visible.back().step.index == 63,
                   "horizontal page scroll reveals the remaining 32 steps"))
            return false;
        gui.navigateTime(-1, true);
        visible = cells(*clip);


        const auto cell = visible[0].bounds.getCentre();
        const auto next = visible[1].bounds.getCentre();
        gesture(cell, cell, left);
        gesture(next, next, left);
        settle();
        if (!check(clip->getSequence().getNotes().size() == 2, "rapid single clicks insert both hits"))
            return false;

        gesture(cell, cell, left);
        gesture(cell, cell, left, 2);
        settle();
        if (!check(gui.drumPopup.isVisible() && gui.drumSubdivisionButtons[0].getToggleState()
            && !gui.drumSubdivisionButtons[1].getToggleState(), "Double-click opens subdivisions without deleting the hit"))
            return false;
        gui.drumSubdivisionButtons[1].onClick();
        const auto hitState = [&] {
            auto editor = gui.makeDrumEditor(*clip);
            return DrumPattern(*clip, editor).hits({ 36, 0 });
        };
        auto hits = hitState();
        if (!check(hits.size() == 2 && hits[0].length == DrumPattern::subdivision
            && hits[1].start == DrumPattern::subdivision && hits[0].velocity == hits[1].velocity,
            "subdivision splits into standard 64th MIDI hits with the parent velocity"))
            return false;
        gui.useHistory(false);
        if (!check(hitState().size() == 1 && hitState().front().length == DrumPattern::step, "subdivision undo is atomic"))
            return false;
        gui.useHistory(true);

        gui.drumEditor.mode.setToggleState(true, ju::dontSendNotification);
        gesture(cell, cell, left);
        gesture(cell, cell, left, 2);
        if (!check(gui.drumPopup.isVisible() && hitState().size() == 2,
                   "Select double-click opens subdivisions without changing hits"))
            return false;
        gui.closeDrumPopup();
        gui.drumEditor.mode.setToggleState(false, ju::dontSendNotification);
        gesture(cell, cell, left);
        settle();
        if (!check(hitState().empty() && clip->getSequence().getNotes().size() == 1,
                   "Draw click deletes only the targeted step and its subdivisions"))
            return false;
        gui.useHistory(false);
        if (!check(hitState().size() == 2, "one Undo restores both subdivisions"))
            return false;
        gesture(cell, cell, left);
        gui.drumEditor.keyPressed(ju::KeyPress(ju::KeyPress::escapeKey));
        settle();
        if (!check(hitState().size() == 2, "Escape cancels a pending Draw deletion"))
            return false;
        const auto emptyStep = visible[4].bounds.getCentre();
        gesture(emptyStep, emptyStep, left);
        gesture(emptyStep, emptyStep, left, 2);
        settle();
        if (!check(clip->getSequence().getNotes().size() == 3,
                   "double-click on an empty drum step leaves the pattern intact"))
            return false;
        gui.drumEditor.mode.setToggleState(true, ju::dontSendNotification);

        const auto unchanged = gui.makeDrumEditor(*clip).notes();
        gui.drumEditor.mouseWheelMove(event(next, next, 0), { 0.05f, 1.0f, false, false, false });
        if (!check(gui.makeDrumEditor(*clip).notes() == unchanged, "wheel scrolls without adjusting velocity"))
            return false;

        gesture(next, next, left);
        gesture(cell, cell.translated(0, -8), right);
        if (!check(hitState()[0].velocity == 108 && hitState()[1].velocity == 108
                && clip->getSequence().getNotes().getLast()->getVelocity() == 100
                && gui.drumSteps == std::set<DrumStep> { {36, 1} },
                "right drag adjusts an unselected step independently without toggling selection"))
            return false;
        gui.useHistory(false);
        gesture(cell, cell, left);
        gesture(cell, cell.translated(0, -12), right);
        if (!check(hitState()[0].velocity == 112 && hitState()[1].velocity == 112
            && clip->getSequence().getNotes().getLast()->getVelocity() == 100,
            "right drag adjusts a selected hit and all subdivisions"))
            return false;
        gesture(next, next, right);
        gesture(cell, cell.translated(0, 4), right);
        if (!check(gui.drumSteps.size() == 2
            && hitState()[0].velocity == 108 && hitState()[1].velocity == 108
            && clip->getSequence().getNotes().getLast()->getVelocity() == 96,
            "right drag applies one relative delta to the group"))
            return false;
        const auto rememberedCell = visible[3].bounds.getCentre();
        gui.drumEditor.mode.setToggleState(false, ju::dontSendNotification);
        gesture(rememberedCell, rememberedCell, left);
        settle();
        gui.drumEditor.mode.setToggleState(true, ju::dontSendNotification);
        const auto rememberedNotes = gui.makeDrumEditor(*clip).notes();
        if (!check(std::any_of(rememberedNotes.begin(), rememberedNotes.end(), [](const auto& note) {
                    return note.start == .75 && note.velocity == 108;
                }), "new hit uses the directly adjusted drum velocity"))
            return false;
        gui.useHistory(false);
        const auto bottom = gui.drumEditor.velocityBottom();
        gesture({cell.x - 10, bottom - NoteGrid::lane + 2}, {next.x + 5, bottom - 6}, left);
        if (!check(gui.drumSteps == std::set<DrumStep> { {36, 0}, {36, 1} },
                "empty velocity-lane drag selects both visible hit bars"))
            return false;
        const auto beforePanelDrag = gui.makeDrumEditor(*clip).notes();
        const ju::Point<int> bar { cell.x, bottom - 10 };
        for (const auto button : { left, right })
        {
            gesture(bar, bar.translated(0, 6), button, 2);
            const auto adjusted = gui.makeDrumEditor(*clip).notes();
            if (!check(adjusted.size() == beforePanelDrag.size()
                && adjusted[0].velocity < beforePanelDrag[0].velocity
                && adjusted.back().velocity - beforePanelDrag.back().velocity
                    == adjusted[0].velocity - beforePanelDrag[0].velocity,
                "rapid second press over a velocity bar still adjusts the group with either button"))
                return false;
            gui.useHistory(false);
        }
        using Action = UniversalAction;
        const auto beforeMoves = gui.makeDrumEditor(*clip).notes();
        gesture(cell, next, left);
        const auto directGroup = gui.makeDrumEditor(*clip).notes();
        if (!check(directGroup.size() == 3 && directGroup[0].start == .25 && directGroup[1].start == .3125
            && directGroup[2].start == .5 && gui.drumSteps.contains({36, 1}) && gui.drumSteps.contains({36, 2}),
            "group drag preserves notes in selected cells vacated by the same gesture"))
            return false;
        gui.useHistory(false);
        if (!check(gui.makeDrumEditor(*clip).notes() == beforeMoves, "one Undo restores the full direct move"))
            return false;
        if (!check(!gui.canDispatch(Action::left) && !gui.canDispatch(Action::up)
            && !gui.canDispatch(Action::endPlus) && !gui.canDispatch(Action::clone),
            "grid edges, SIZE and MODIFY disable their commands"))
            return false;
        gui.dispatchAction(Action::right);
        gui.dispatchAction(Action::down);
        const auto movedHits = gui.makeDrumEditor(*clip).notes();
        if (!check(movedHits.size() == 3 && movedHits[0].pitch == 38 && movedHits[1].pitch == 38
            && movedHits[2].pitch == 38 && movedHits[0].start == 0.25 && movedHits[1].start == 0.3125
            && movedHits[2].start == 0.5 && movedHits[0].velocity == 108 && movedHits[2].velocity == 96
            && gui.drumSteps.contains({ 38, 1 }) && gui.drumSteps.contains({ 38, 2 }),
            "drum MOVE preserves subdivisions, spacing, velocity and destination selection"))
            return false;
        gui.useHistory(false);
        if (!check(gui.drumSteps.contains({ 36, 1 }), "Undo restores the prior lane and selection"))
            return false;
        gui.useHistory(true);
        if (!check(gui.makeDrumEditor(*clip).notes() == movedHits && gui.drumSteps.contains({ 38, 2 }),
                   "Redo restores lane movement and selection"))
            return false;
        gui.useHistory(false);
        gui.useHistory(false);
        if (!check(gui.makeDrumEditor(*clip).notes() == beforeMoves, "Undo restores original timing and lane"))
            return false;
        gesture(next, next, right);
        if (!check(gui.drumSteps.size() == 1 && gui.drumSteps.contains({ 36, 0 }), "right-click toggles selection"))
            return false;
        if (!check(!gui.canDispatch(Action::right), "an occupied destination blocks movement without merging hits"))
            return false;
        auto layered = drumMaster::sampler(*gui.trackAt(3))->state.getChildWithName(drumMaster::laneType);
        const auto originalPitch = layered[drumMaster::noteProperty];
        layered.setProperty(drumMaster::noteProperty, 36, nullptr);
        const auto ambiguousMove = gui.canDispatch(Action::down);
        layered.setProperty(drumMaster::noteProperty, originalPitch, nullptr);
        if (!check(!ambiguousMove, "a shared pitch with ambiguous lane ownership blocks vertical movement"))
            return false;
        gesture(cell, next, left);
        if (!check(clip->getSequence().getNotes().size() == 2 && hitState().empty()
            && gui.drumSteps.contains({36, 1}), "direct drag replaces an occupied destination atomically"))
            return false;
        gui.useHistory(false);
        if (!check(gui.makeDrumEditor(*clip).notes() == beforeMoves && hitState().size() == 2,
            "one Undo restores displaced hit and both moving subdivisions"))
            return false;
        gesture(cell, cell, left);
        const ju::Point<int> velocityPoint(cell.x, gui.drumVelocityY(82));
        const auto previous = velocityPoint.withY(gui.drumVelocityY(108));
        gui.drumEditor.mouseDown(event(previous, previous, left));
        gui.drumEditor.mouseDrag(event(velocityPoint, previous, left));
        if (!check(gui.drumEditor.velocityStep.has_value() && gui.drumEditor.velocityAnchor == velocityPoint
            && hitState().front().velocity == 108, "velocity drag previews the value beside the cursor"))
            return false;
        gui.drumEditor.mouseUp(event(velocityPoint, previous, left));
        if (!check(std::abs(hitState().front().velocity - 82) <= 2
            && hitState()[0].velocity == hitState()[1].velocity, "velocity panel changes all subdivisions"))
            return false;
        gui.useHistory(false);
        if (!check(hitState().front().velocity == 108, "one Undo restores the velocity panel edit"))
            return false;
        if (!check(!gui.canDispatch(UniversalAction::duplicate) && !gui.canDispatch(UniversalAction::trim)
            && gui.canDispatch(UniversalAction::copy), "drum editor offers only applicable content commands"))
            return false;
        gui.dispatchAction(UniversalAction::cut);
        if (!check(hitState().empty() && gui.canDispatch(UniversalAction::paste), "Cut captures the subdivided hit"))
            return false;
        const auto pastePoint = cell.withY(38);
        gesture(pastePoint, pastePoint, left);
        gui.dispatchAction(UniversalAction::paste);
        if (!check(hitState().size() == 2 && hitState().front().velocity == 108, "Paste preserves subdivisions and velocity"))
            return false;
        gui.dispatchAction(UniversalAction::remove);
        if (!check(hitState().empty(), "Delete removes the pasted selection"))
            return false;
        gui.useHistory(false);
        const auto laneHeader = ju::Point<int>(15, gui.rowTop(2) + gui.rowHeight(2) / 2);
        arrangerClick(laneHeader, 1);
        if (!check(gui.selectedDrumPattern() == clip && gui.actionTrack() == gui.trackAt(2)
            && gui.drumLaneID == gui.trackAt(2)->itemID && !gui.clipPulse(clip->itemID, 500.0),
            "track selection changes the velocity lane and stops the open pattern pulse"))
            return false;

        gui.mouseDown(event({ 5, 5 }, { 5, 5 }, left, 1, &gui.drumEditor.close));
        gui.drumEditor.close.onClick();
        if (!check(!gui.drumEditor.isVisible() && !gui.selectedClip() && gui.viewStart == savedView
            && gui.pixelsPerSecond == savedScale && gui.activeEditingArea() == EditingArea::tracks,
            "X restores the arrangement without stealing track focus from an inactive editor"))
            return false;
        gui.openDrumEditor(*clip);
        gui.drumEditor.close.onClick();
        if (!check(!gui.drumEditor.isVisible() && gui.selectedClip() == clip && gui.viewStart == savedView
            && gui.pixelsPerSecond == savedScale && gui.activeEditingArea() == EditingArea::timeline
            && gui.clipPulse(clip->itemID, 500.0).has_value() == gui.panels.inspectorOpen,
            "X returns the focused clip to the unchanged arrangement and any visible Clip Inspector"))
            return false;
        const auto originalPosition = clip->getPosition();
        const auto correctionAction = [&](UniversalAction action) {
            gui.actionSelection.requestedArea = EditingArea::timeline;
            gui.dispatchAction(action);
        };
        correctionAction(UniversalAction::right);
        if (!check(clip->getPosition().getStart() > originalPosition.getStart() && !gui.drumEditor.isVisible(),
                   "timeline UAT Move works after closing the editor"))
            return false;
        gui.useHistory(false);
        if (!check(clip->getPosition() == originalPosition, "move undo restores position"))
            return false;
        gui.useHistory(true);
        gui.useHistory(false);
        gui.inspectorContext = EditingArea::timeline;
        gui.editCursor = gui.barTime(8);
        correctionAction(UniversalAction::clone);
        auto* clone = dynamic_cast<te::MidiClip*>(gui.selectedClip());
        if (!check(clone && clone != clip && gui.cloneRole(*clip) == CloneRole::parent
            && gui.cloneRole(*clone) == CloneRole::child, "linked drum patterns identify parent and child"))
            return false;
        auto cloneEditor = gui.makeDrumEditor(*clone);
        if (!check(DrumPattern(*clone, cloneEditor).velocity({ { 36, 0 } }, 1)
            && hitState().front().velocity == 109, "linked editor mutations propagate"))
            return false;
        gui.useHistory(false);
        if (!check(hitState().front().velocity == 108, "undo restores the linked original"))
            return false;
        gui.useHistory(true);
        if (!check(hitState().front().velocity == 109, "redo re-applies the linked edit"))
            return false;

        correctionAction(UniversalAction::clone);
        if (!check(gui.cloneMembers(*clip).size() == 1 && gui.cloneMembers(*clone).size() == 1,
                   "Unclone separates the linked source"))
            return false;
        gui.useHistory(false);
        if (!check(gui.cloneMembers(*clone).size() == 2, "Unclone undo restores the link"))
            return false;
        gui.useHistory(true);
        gui.editCursor = gui.barTime(14);
        correctionAction(UniversalAction::duplicate);
        auto* independent = dynamic_cast<te::MidiClip*>(gui.selectedClip());
        if (!check(independent && independent != clone && gui.cloneMembers(*independent).size() == 1,
                   "Duplicate creates an independent drum pattern"))
            return false;
        auto independentEditor = gui.makeDrumEditor(*independent);
        if (!check(DrumPattern(*independent, independentEditor).velocity({ { 36, 0 } }, -10)
                   && hitState().front().velocity == 109, "editing a duplicate leaves the original untouched"))
            return false;
        const auto independentID = independent->itemID;
        const auto untrimmed = independent->getPosition().time;
        gui.timeSelection = te::TimeRange(untrimmed.getStart(), untrimmed.getEnd() - te::TimeDuration::fromSeconds(0.5));
        correctionAction(UniversalAction::trim);
        if (!check(independent->getPosition().time == *gui.timeSelection, "timeline Trim works on the drum clip"))
            return false;
        const auto trimmed = independent->getPosition().time;
        correctionAction(UniversalAction::endPlus);
        if (!check(independent->getPosition().getEnd() > trimmed.getEnd(), "timeline Resize extends the drum clip"))
            return false;
        gui.useHistory(false);
        if (!check(independent->getPosition().time == trimmed, "Resize Undo restores the trimmed clip"))
            return false;
        independent->state.setProperty(loopCountProperty, 2, nullptr);
        gui.updateControls();
        if (!check(gui.clipLoop.isVisible() && gui.clipLoop.getButtonText() == "LOOP OFF",
                   "Inspector shows the loop toggle beside the count"))
            return false;
        gui.clipLoop.onClick();
        if (!check(independent->isLooping() && independent->getLoopLengthBeats().inBeats() > 0
                   && gui.clipLoop.getButtonText() == "LOOP ON",
                   "Resize undo and Inspector drum Loop"))
            return false;
        gui.clipLoop.onClick();
        if (!check(!independent->isLooping() && independent->getPosition().time == trimmed
            && gui.clipLoop.getButtonText() == "LOOP OFF", "Inspector Loop OFF restores the source length"))
            return false;
        gui.useHistory(false);
        if (!check(independent->isLooping() && independent->getLengthInBeats() > independent->getLoopLengthBeats(),
                   "loop repeats one source"))
            return false;

        gui.addTrack(true);
        gui.editCursor = {};
        if (!check(gui.insertMidi() && !gui.selectedDrumPattern(), "ordinary MIDI uses the same remembered selector"))
            return false;
        auto* ordinary = dynamic_cast<te::MidiClip*>(gui.selectedClip());
        if (!check(ordinary && std::abs(ordinary->getLengthInBeats().inBeats() - 16.0) < 1.0e-7,
                   "ordinary MIDI insert keeps four complete bars"))
            return false;

        auto& history = gui.edit->getUndoManager();
        ordinary->setMidiChannel(te::MidiChannel(3));
        const auto onset = te::BeatPosition::fromBeats(0.75);
        const auto duration = te::BeatDuration::fromBeats(0.125);
        ordinary->getSequence().addNote(38, onset, duration, 75, 0, &history);
        const auto preserved = [&](const te::MidiClip& transferred) {
            const auto* note = transferred.getSequence().getNotes().getFirst();
            return transferred.getMidiChannel() == te::MidiChannel(10) && note && note->getNoteNumber() == 38
                && note->getVelocity() == 75 && note->getStartBeat() == onset && note->getLengthBeats() == duration;
        };
        gui.editCursor = gui.barTime(20);
        if (!check(gui.snapshotClips({ ordinary }), "copy ordinary MIDI source"))
            return false;
        gui.selectTrack(0);
        gui.pasteClips(gui.pastePlan());
        auto* transferred = dynamic_cast<te::MidiClip*>(gui.selectedClip());
        if (!check(transferred && preserved(*transferred) && ordinary->getMidiChannel() == te::MidiChannel(3),
                   "ordinary MIDI paste converts channel while preserving the note and source"))
            return false;
        const auto rows = gui.visibleTracks();
        const auto drumRow = rows.indexOf(master);
        const auto sourceRow = rows.indexOf(dynamic_cast<te::AudioTrack*>(ordinary->getTrack()));
        const auto ordinaryID = ordinary->itemID;
        const auto findOrdinary = [&] { return dynamic_cast<te::MidiClip*>(te::findClipForID(*gui.edit, ordinaryID)); };
        const auto changes = gui.movePlan({ ordinary }, drumRow - sourceRow, {});
        if (!check(gui.applyClipChanges(changes, "Move MIDI into Drum Master"), "move ordinary MIDI to drum master"))
            return false;
        auto* moved = findOrdinary();
        if (!check(moved && preserved(*moved) && moved->getTrack() == master,
                   "ordinary MIDI move converts channel 10 and preserves note data"))
            return false;
        gui.useHistory(false);
        auto* reverted = findOrdinary();
        if (!check(reverted && reverted->getTrack() != master && reverted->getMidiChannel() == te::MidiChannel(3),
                   "move undo restores the ordinary MIDI channel"))
            return false;
        gui.useHistory(true);
        if (!check(findOrdinary() && preserved(*findOrdinary()), "move redo restores channel 10"))
            return false;

        gui.selectTrack(0);
        gui.editCursor = gui.barTime(25);
        if (!check(gui.insertMidi(3), "insert a three-bar pattern"))
            return false;
        auto* threeBars = dynamic_cast<te::MidiClip*>(gui.selectedClip());
        if (!threeBars)
            return false;
        gui.openDrumEditor(*threeBars);
        auto threeVisible = cells(*threeBars);
        if (!check(threeVisible.size() == 32 && threeVisible.front().step.index == 0,
                   "three-bar pattern starts with 32 cells"))
            return false;
        gui.navigateTime(1, true);
        threeVisible = cells(*threeBars);
        if (!check(threeVisible.size() == 32 && threeVisible.front().step.index == 16
            && threeVisible.back().step.index == 47, "three-bar scrolling reaches the final sixteenth"))
            return false;
        gui.closeDrumEditor();
        if (!check(gui.save(), "save corrected drum clip operations"))
            return false;
        const auto reopened = te::loadEditFromFile(engine, editFile.getFile());
        auto* savedCopy = reopened ? dynamic_cast<te::MidiClip*>(te::findClipForID(*reopened, independentID)) : nullptr;
        if (!check(savedCopy && savedCopy->isLooping() && savedCopy->getSequence().getNotes().getFirst()
            && savedCopy->getSequence().getNotes().getFirst()->getVelocity() == 99,
            "project reopen preserves independent drum edits and loop"))
            return false;

        gui.edit->tempoSequence.getTimeSigAt(te::TimePosition{}).setStringTimeSig("7/8");
        gui.selectTrack(0);
        gui.editCursor = {};
        if (!check(gui.insertMidi(1), "one bar of 7/8 inserts"))
            return false;
        auto* odd = dynamic_cast<te::MidiClip*>(gui.selectedClip());
        if (!odd)
            return false;
        auto oddEditor = gui.makeDrumEditor(*odd);
        return check(DrumPattern(*odd, oddEditor).count() == 14, "7/8 has fourteen sixteenth-note steps");
    }
