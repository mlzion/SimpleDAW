// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

    static bool testMixerB1(te::Engine& engine)
    {
        const auto check = [](bool passed, const char* step) {
            if (!passed)
                std::fprintf(stderr, "Mixer B1: %s\n", step);
            return passed;
        };
        const ju::TemporaryFile file(".tracktionedit"), preferences(".settings");
        MainGui gui(engine, preferences.getFile());
        auto project = te::createEmptyEdit(engine, file.getFile());
        project->ensureNumberOfAudioTracks(maxTracks - 1);
        auto* drum = drumMaster::provision(*project, true);
        if (!check(drum != nullptr, "create MD0 fixture"))
            return false;
        gui.setProject(std::move(project), file.getFile());

        auto ordinary = audioRouting::arrangementTracks(*gui.edit);
        ordinary.removeIf([](auto* track) { return drumMaster::isDrum(*track); });
        if (!check(ordinary.size() == maxTracks - 1, "create ordinary track fixtures"))
            return false;
        auto* firstTrack = ordinary[0];
        auto* secondTrack = ordinary[1];
        const auto firstID = firstTrack->itemID;
        const auto secondID = secondTrack->itemID;
        firstTrack->setName("B1 MIDI fixture");
        firstTrack->setColour(ju::Colours::cornflowerblue);

        auto clip = te::insertMIDIClip(*firstTrack, "Workspace fixture",
            { te::TimePosition::fromSeconds(1.0), te::TimePosition::fromSeconds(2.0) });
        if (!check(clip != nullptr, "create Piano Roll fixture"))
            return false;
        gui.pianoRollClip = clip->itemID;
        gui.pianoRoll.setVisible(true);
        gui.resized();
        gui.focusPianoRoll();
        const auto selectedClips = gui.actionSelection.clips;
        const auto editState = gui.edit->state.createCopy();
        const auto cursor = gui.edit->getTransport().getPosition();

        gui.mixerButton->onClick();
        if (!check(gui.mixerPanel.isVisible() && gui.mixerButton->getToggleState() && !gui.inspector.isVisible()
                   && !gui.editingPanelArea.isVisible() && gui.pianoRoll.clip.get() == clip.get()
                   && (gui.arrangement.isVisible() && gui.arrangement.getHeight() == rulerHeight) && gui.mixerPanel.getWidth() == gui.getWidth() - 10
                   && gui.mixerTimeline.getHeight() > 0
                   && gui.mixerAutomation.getY() >= gui.mixerTimeline.getBottom()
                   && gui.mixerViewport.getY() >= gui.mixerAutomation.getBottom(),
                   "R01/R08 full-width Mixer replaces the editing workspace"))
            return false;

        const auto matchesArrangement = [&gui] {
            auto tracks = gui.visibleTracks();
            tracks.removeIf([](auto* track) { return drumMaster::isLane(*track); });
            return std::equal(tracks.begin(), tracks.end(), gui.mixerStrips.begin(), gui.mixerStrips.end(),
                [&gui](auto* track, const auto& strip) {
                    return strip->id == track->itemID && strip->name == track->getName()
                        && strip->colour == gui.trackColour(*track);
                });
        };
        if (!check(gui.mixerStrips.size() == maxTracks && matchesArrangement()
                   && gui.mixerStrips.front()->id == drum->itemID
                   && gui.mixerStrips.front()->detail == "Drum Master",
                   "R05/R07 channel identity, order and Drum Master match MD0"))
            return false;

        const auto firstStrip = std::find_if(gui.mixerStrips.begin(), gui.mixerStrips.end(),
            [firstID](const auto& strip) { return strip->id == firstID; });
        if (!check(firstStrip != gui.mixerStrips.end(), "overview uses the same ordered tracks as the Mixer"))
            return false;
        const auto row = static_cast<int>(std::distance(gui.mixerStrips.begin(), firstStrip));
        const auto range = clip->getPosition().time;
        const auto segment = gui.mixerTimeline.segmentBounds(range, row);
        if (!check(gui.mixerTimeline.getWidth() == gui.arrangement.getWidth()
                   && segment.getX() == gui.timeX(range.getStart())
                   && segment.getRight() == gui.timeX(range.getEnd())
                   && segment.getY() == row * MixerOverview::rowHeight
                       + (MixerOverview::rowHeight - MixerOverview::lineHeight) / 2
                   && segment.getHeight() == MixerOverview::lineHeight,
                   "overview segment follows the shared timeline and Mixer row order"))
            return false;
        const auto viewStart = gui.viewStart;
        const auto scale = gui.pixelsPerSecond;
        gui.viewStart = 1.25;
        gui.pixelsPerSecond = scale * 1.5;
        const auto clipped = gui.mixerTimeline.segmentBounds(range, row);
        gui.viewStart = viewStart;
        gui.pixelsPerSecond = scale;
        if (!check(clipped.getX() == headerWidth
                   && clipped.getRight() == headerWidth + ju::roundToInt((range.getEnd().inSeconds() - 1.25) * scale * 1.5),
                   "overview follows shared horizontal scroll and zoom and clips at the timeline edge"))
            return false;

        const auto fixedMaster = gui.mixerMaster.getBounds();
        const auto fixedFX1 = gui.mixerFX1.getBounds();
        const auto fixedFX2 = gui.mixerFX2.getBounds();
        ju::MouseWheelDetails wheel {};
        wheel.deltaY = -1;
        const auto now = ju::Time::getCurrentTime();
        auto* viewport = &gui.mixerViewport;
        const ju::MouseEvent event(ju::Desktop::getInstance().getMainMouseSource(), {}, {},
            0, 0, 0, 0, 0, viewport, viewport, now, {}, now, 1, false);
        viewport->mouseWheelMove(event, wheel);
        if (!check(viewport->getViewPositionX() > 0 && viewport->getHorizontalScrollBar().isVisible()
                   && gui.mixerMaster.getBounds() == fixedMaster && gui.mixerFX1.getBounds() == fixedFX1
                   && gui.mixerFX2.getBounds() == fixedFX2 && fixedMaster.getRight() == gui.mixerPanel.getWidth()
                   && gui.mixerFX1.detail == "Unavailable" && gui.mixerFX2.detail == "Unavailable"
                   && !gui.mixerFX1.isEnabled() && !gui.mixerFX2.isEnabled(), "R03/R04 scroll with pinned inactive returns"))
            return false;

        gui.setSize(1060, 580);
        if (!check((gui.arrangement.isVisible() && gui.arrangement.getHeight() == rulerHeight) && !gui.heightButton->isVisible()
                   && !gui.inspectorButton->isVisible() && !gui.actionGroups.front().frame.isVisible()
                   && gui.autoRecButton.isVisible() && !gui.autoRecButton.isEnabled()
                   && gui.historySummary.getY() >= gui.mixerPanel.getBottom()
                   && gui.mixerStrips.front()->getWidth() == MixerStrip::width
                   && gui.playButton->isVisible() && gui.playButton->isEnabled()
                   && gui.recordButton->isVisible() && gui.recordButton->isEnabled()
                   && gui.playButton->getBottom() <= gui.mixerPanel.getY(),
                   "R09 transport stays accessible in the Mixer at minimum window size"))
            return false;

        gui.mixerButton->onClick();
        if (!check(!gui.mixerPanel.isVisible() && !gui.mixerButton->getToggleState()
                   && gui.inspector.isVisible() && gui.editingPanelArea.isVisible() && gui.arrangement.isVisible()
                   && gui.pianoRoll.isVisible() && gui.pianoRoll.clip.get() == clip.get()
                   && gui.activeEditingArea() == EditingArea::window && gui.actionSelection.clips == selectedClips,
                   "R01/R08 close and restore the previous workspace"))
            return false;
        if (!check(gui.edit->state.isEquivalentTo(editState) && gui.edit->getTransport().getPosition() == cursor
                   && !gui.edit->getTransport().isPlaying() && !gui.edit->getTransport().isRecording(),
                   "R10 switching workspace preserves saved edit and transport state"))
            return false;

        gui.setSize(1440, 850);
        gui.closePianoRoll();
        if (!check(insertBuiltIn<te::ReverbPlugin>(*firstTrack), "create Effects Editor fixture"))
            return false;
        const auto effects = gui.audioInserts(firstTrack);
        if (!check(!effects.empty() && gui.openEffectsEditor(firstID, effects.front()->itemID),
                   "open Effects Editor fixture"))
            return false;
        const auto effectID = effects.front()->itemID;
        gui.mixerButton->onClick();
        gui.selectTrack(gui.visibleTracks().indexOf(secondTrack));
        if (!check(!gui.editingPanelArea.isVisible(), "R08 editor stays hidden as track selection changes"))
            return false;
        gui.mixerButton->onClick();
        if (!check(gui.editingPanelArea.isVisible() && gui.effectsEditor.isVisible()
                   && gui.effectsEditor.target && gui.effectsEditor.target->plugin == effectID,
                   "R08 restore Effects Editor after selecting another track in Mixer mode"))
            return false;
        gui.closeEffectsEditor();
        gui.inspectorButton->onClick();
        gui.mixerButton->onClick();
        gui.seek(1.5, false);
        if (!check(gui.editCursor == te::TimePosition::fromSeconds(1.5)
                   && gui.edit->getTransport().getPosition() == gui.editCursor, "R09 transport can seek with Mixer open"))
            return false;
        gui.selectTrack(gui.visibleTracks().indexOf(firstTrack));
        gui.dispatchAction(UniversalAction::down);
        if (!check(matchesArrangement() && gui.mixerStrips[1]->id == secondID && gui.mixerStrips[2]->id == firstID,
                   "R06 reorder updates visible strips"))
            return false;

        gui.addTrack(false);
        const auto added = gui.actionSelection.singleTrack();
        if (!check(added.isValid() && added != firstID && gui.mixerStrips.size() == maxTracks + 1 && matchesArrangement(),
                   "R06 create updates visible strips"))
            return false;
        gui.edit->deleteTrack(gui.trackForID(added));
        gui.updateControls();
        if (!check(gui.mixerStrips.size() == maxTracks && matchesArrangement()
                   && std::none_of(gui.mixerStrips.begin(), gui.mixerStrips.end(),
                                   [added](const auto& strip) { return strip->id == added; }),
                   "R06 delete removes the strip"))
            return false;

        firstTrack->setName("Renamed B1 track");
        firstTrack->setColour(ju::Colours::orange);
        gui.updateControls();
        if (!check(matchesArrangement(), "R05 open Mixer reflects metadata edits"))
            return false;
        gui.mixerButton->onClick();
        if (!check(!gui.inspector.isVisible(), "R08 an Inspector that started closed stays closed"))
            return false;

        auto& undo = gui.edit->getUndoManager();
        undo.clearUndoHistory();
        const auto seconds = [](double value) { return te::TimePosition::fromSeconds(value); };
        gui.snap.setSelectedId(snapOff, ju::dontSendNotification);
        if (!check(gui.snappedMarkerPosition(1.234) == seconds(1.234) && !gui.songMarkers().isValid(),
                   "markers are optional and Snap Off preserves exact time"))
            return false;
        gui.snap.setSelectedId(snapBar, ju::dontSendNotification);
        if (!check(gui.snappedMarkerPosition(1.234) == gui.snapRulerPosition(1.234, false),
                   "markers use the shared timeline snap grid"))
            return false;

        const auto initialLength = gui.edit->getLength();
        const auto oldTimeWindow = gui.timeSelection;
        const auto at = seconds(1.25);
        auto marker = gui.addSongMarker(at, "C1", ju::Colours::gold, 3);
        if (!check(marker.isValid() && markerPosition(marker) == at && gui.nextMarkerNumber(3) == 2,
                   "marker creation stores its position and supplies the next section number"))
            return false;
        const auto editingFlags = gui.markerRow.flags();
        gui.mixerButton->onClick();
        const auto mixingFlags = gui.markerRow.flags();
        if (!check(editingFlags.size() == 1 && mixingFlags.size() == 1 && mixingFlags.front().marker == marker
                   && mixingFlags.front().anchor == editingFlags.front().anchor && mixingFlags.front().anchor == gui.timeX(at)
                   && gui.markerRow.getY() == timelineHeaderHeight && gui.markerRow.getHeight() == markerHeight,
                   "both workspaces share marker identity, time coordinates and header position"))
            return false;

        gui.useHistory(false);
        if (!check(!gui.songMarkers().isValid() && !undo.canUndo(), "one undo removes the first marker and its container"))
            return false;
        gui.useHistory(true);
        if (!check(gui.songMarkers().getChild(0) == marker, "redo restores the marker"))
            return false;

        gui.moveSongMarker(marker, seconds(30));
        if (!check(markerPosition(marker) == seconds(30) && gui.edit->getLength() == initialLength
                   && gui.timeSelection == oldTimeWindow, "moving a marker leaves song length and loop range intact"))
            return false;
        gui.useHistory(false);
        if (!check(markerPosition(marker) == at, "one undo restores the marker's original position"))
            return false;
        gui.useHistory(true);
        if (!check(markerPosition(marker) == seconds(30), "redo restores the marker move"))
            return false;

        gui.editSongMarker(marker, "C2", ju::Colours::coral);
        gui.useHistory(false);
        if (!check(marker["designation"].toString() == "C1"
                   && ju::Colour::fromString(marker["colour"].toString()) == ju::Colours::gold,
                   "one undo restores both designation and colour"))
            return false;
        gui.useHistory(true);
        gui.deleteSongMarker(marker);
        if (!check(gui.songMarkers().getNumChildren() == 0, "delete removes the marker"))
            return false;
        gui.useHistory(false);
        if (!check(gui.songMarkers().getChild(0) == marker && gui.save(), "undo restores the deleted marker for save"))
            return false;
        auto reopened = te::loadEditFromFile(engine, file.getFile());
        if (!check(reopened != nullptr, "reopen the marked project"))
            return false;
        const auto restored = reopened->state.getChildWithName(songMarkersType).getChild(0);
        return check(restored.isValid() && markerPosition(restored) == seconds(30)
                     && restored["designation"].toString() == "C2"
                     && ju::Colour::fromString(restored["colour"].toString()) == ju::Colours::coral,
                     "marker time, designation and colour persist through project save and reopen");
    }
