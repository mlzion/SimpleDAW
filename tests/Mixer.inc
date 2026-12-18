// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

    static bool testMixerB1(te::Engine& engine)
    {
        const auto check = [](bool passed, const char* step) {
            if (!passed)
                std::fprintf(stderr, "Mixer B1: %s\n", step);
            return passed;
        };
        if (!check(WorkMonitor::utilisation(0.5, 0.5, 4) == 25.0
                   && WorkMonitor::utilisation(2.0, 0.5, 4) == 100.0
                   && WorkMonitor::utilisation(0.0, 0.5, 4) == 0.0,
                   "process time is normalized to total logical CPU capacity"))
            return false;
        const ju::TemporaryFile file(".tracktionedit"), preferences(".settings");
        MainGui gui(engine, preferences.getFile());
        gui.setVisible(true); // JUCE hit testing requires a visible root component.
        auto project = te::createEmptyEdit(engine, file.getFile());
        ensureTypedAudioTracks(*project, maxTracks - 1);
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
        firstTrack->state.setProperty(trackTypeProperty, "MIDI", nullptr);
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
        if (!check(gui.mixerPanel.isVisible() && gui.mixerButton->getToggleState() && gui.inspector.isVisible()
                   && !gui.editingPanelArea.isVisible() && gui.pianoRoll.clip.get() == clip.get()
                   && (gui.arrangement.isVisible() && gui.arrangement.getHeight() == rulerHeight) && gui.mixerPanel.getRight() == gui.inspectorDivider.getX()
                   && gui.mixerTimeline.getHeight() > 0
                   && gui.mixerAutomation.getY() >= gui.mixerTimeline.getBottom()
                   && gui.mixerViewport.getY() >= gui.mixerAutomation.getBottom(),
                   "R01/R08 Mixer and Bus Inspector replace the editing workspace"))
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

        auto& expand = gui.mixerStrips.front()->expandDrums;
        const auto lanes = drumMaster::lanes(*drum);
        const auto arrangementBeforeExpansion = gui.visibleTracks();
        if (!check(expand.isVisible() && expand.getButtonText() == ">>" && !lanes.isEmpty(),
                   "Drum Master starts collapsed"))
            return false;
        expand.onClick();
        gui.pollMeters();
        if (!check(expand.getButtonText() == "<<" && gui.visibleTracks() == arrangementBeforeExpansion
                   && gui.mixerStrips.size() == static_cast<size_t>(maxTracks + lanes.size()),
                   "Mixer expansion leaves arrangement visibility unchanged"))
            return false;
        size_t laneIndex = 1;
        for (auto* lane : lanes)
        {
            const auto& strip = *gui.mixerStrips[laneIndex++];
            if (!check(strip.id == lane->itemID && strip.getWidth() == MixerStrip::width
                       && strip.volume.isEnabled() && strip.pan.isEnabled()
                       && strip.controls[MixerStrip::mute].isEnabled() && strip.controls[MixerStrip::solo].isEnabled()
                       && std::all_of(strip.eq.begin(), strip.eq.end(), [](const auto& band) { return band.isEnabled(); })
                       && !strip.masterSendButton.isEnabled() && !strip.sends[0].isEnabled() && !strip.sends[1].isEnabled()
                       && gui.meters.contains(strip.id), "ordered drum lanes expose local mixing and meters only"))
                return false;
        }
        expand.onClick();
        if (!check(matchesArrangement() && expand.getButtonText() == ">>", "collapse restores Mixer order"))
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
        if (!check(clipped.getX() == 0
                   && clipped.getRight() == ju::roundToInt((range.getEnd().inSeconds() - 1.25) * scale * 1.5),
                   "overview follows shared horizontal scroll and zoom and clips at the timeline edge"))
            return false;

        const auto viewportWidth = gui.mixerViewport.getWidth();
        gui.busSelectors[1].onClick();
        const auto selectedBus = gui.inspectorBus;
        gui.inspectorButton->onClick();
        if (!check(!gui.inspector.isVisible() && !gui.inspectorDivider.isVisible()
                   && gui.mixerViewport.getWidth() > viewportWidth && gui.timeAt(0) == gui.viewStart,
                   "hiding the Bus Inspector expands the strips and preserves the timeline origin"))
            return false;
        gui.inspectorButton->onClick();
        if (!check(gui.inspector.isVisible() && gui.inspectorBus == selectedBus && gui.busSelectors[1].getToggleState()
                   && gui.mixerViewport.getWidth() == viewportWidth, "restore the selected bus and strip viewport"))
            return false;
        gui.busSelectors[0].onClick();
        const auto fixedInspector = gui.inspector.getBounds();
        const auto fixedMasterSelector = gui.busSelectors[0].getBounds();
        ju::MouseWheelDetails wheel {};
        wheel.deltaY = -1;
        const auto now = ju::Time::getCurrentTime();
        auto* viewport = &gui.mixerViewport;
        const ju::MouseEvent event(ju::Desktop::getInstance().getMainMouseSource(), {}, {},
            0, 0, 0, 0, 0, viewport, viewport, now, {}, now, 1, false);
        viewport->mouseWheelMove(event, wheel);
        if (!check(viewport->getViewPositionX() > 0 && viewport->getHorizontalScrollBar().isVisible()
                   && gui.inspector.getBounds() == fixedInspector
                   && gui.busSelectors[0].getBounds() == fixedMasterSelector
                   && gui.busSelectors[1].isEnabled() && gui.busSelectors[2].isEnabled(),
                   "R03/R04 scroll with fixed Bus Inspector selectors"))
            return false;

        gui.setSize(1060, 580);
        if (!check((gui.arrangement.isVisible() && gui.arrangement.getHeight() == rulerHeight) && !gui.heightButton->isVisible()
                   && gui.inspectorButton->isVisible() && std::all_of(gui.actionButtons.begin(), gui.actionButtons.end(),
                       [](const auto& slot) { return slot.button->isVisible(); })
                   && !gui.autoRecButton.isVisible() && gui.mixerButton->getButtonText() == "MIXER"
                   && gui.historySummary.getBottom() <= gui.arrangement.getY()
                   && gui.navigation.front()->getY() >= gui.mixerPanel.getBottom()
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
        const auto wheelAt = [&](int y, int modifiers = 0) {
            const auto point = gui.arrangement.getPosition() + ju::Point<int>{ headerWidth + 20, y };
            auto* target = gui.getComponentAt(point);
            if (target != &gui.arrangement && target != &gui.markerRow)
                return false;
            const auto local = target->getLocalPoint(&gui, point).toFloat();
            const ju::MouseEvent input(ju::Desktop::getInstance().getMainMouseSource(), local,
                ju::ModifierKeys(modifiers), 0, 0, 0, 0, 0, target, target, now, local, now, 1, false);
            ju::MouseWheelDetails detent {};
            detent.deltaY = -0.125f;
            target->mouseWheelMove(input, detent);
            return true;
        };
        gui.setViewStart(0.0);
        const auto firstVisibleRow = gui.firstRow;
        const auto expectedPan = gui.visibleSeconds() * 0.125;
        if (!check(wheelAt(12) && gui.viewStart == expectedPan && gui.firstRow == firstVisibleRow
                   && wheelAt(timelineHeaderHeight + 1) && gui.viewStart == expectedPan * 2
                   && gui.firstRow == firstVisibleRow, "ordinary wheel pans the ruler and its marker child"))
            return false;
        const auto panned = gui.viewStart;
        if (!check(wheelAt(rulerHeight + 4) && gui.firstRow > firstVisibleRow && gui.viewStart == panned,
                   "ordinary wheel scrolls rows over the timeline content"))
            return false;
        const auto scrolledRow = gui.firstRow;
        if (!check(wheelAt(rulerHeight + 4, ju::ModifierKeys::leftButtonModifier) && gui.firstRow == scrolledRow,
                   "wheel leaves the view in place during a left-button gesture"))
            return false;
        gui.setViewStart(0.0);
        gui.scrollRows(-gui.firstRow);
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
        const auto gainDestination = gui.mixerStrips[1]->destinationFor(gui.mixerStrips[1]->volume);
        gui.dispatchAction(UniversalAction::down);
        if (!check(matchesArrangement() && gui.mixerStrips[1]->id == secondID && gui.mixerStrips[2]->id == firstID
                   && gainDestination && gui.mixerStrips[2]->destinationFor(gui.mixerStrips[2]->volume) == gainDestination
                   && gui.mixerValue(*gainDestination).has_value(),
                   "R06 reorder updates visible strips"))
            return false;

        // The first ordinary track is now in slot 2. Drop it before slot 1.
        gui.mixerViewport.setViewPosition(0, 0);
        gui.trackDragAnchor = firstID;
        const auto drop = gui.mixerReorderAt({ MixerStrip::width + 4, 12 });
        if (!check(drop.has_value(), "Mixer header resolves a horizontal drop"))
            return false;
        gui.applyTrackReorder(*drop);
        gui.trackDragAnchor = {};
        gui.updateControls();
        const auto orderRestored = [&] {
            return matchesArrangement() && gui.mixerStrips[1]->id == firstID
                && gui.actionSelection.singleTrack() == firstID && gui.vmiTargets()[0].track == firstTrack
                && gui.mixerStrips[1]->destinationFor(gui.mixerStrips[1]->volume) == gainDestination
                && gui.audioInserts(firstTrack).size() == effects.size()
                && gui.audioInserts(firstTrack).front()->itemID == effectID;
        };
        if (!check(orderRestored(), "Mixer drop preserves track, effect, control identity and remote order"))
            return false;
        gui.useHistory(false);
        if (!check(matchesArrangement() && gui.mixerStrips[1]->id == secondID && gui.vmiTargets()[0].track == secondTrack,
                   "Undo restores Mixer and remote order"))
            return false;
        gui.useHistory(true);
        if (!check(orderRestored(), "Redo restores Mixer and remote order"))
            return false;

        gui.addTrack(false);
        const auto added = gui.actionSelection.singleTrack();
        if (!check(added.isValid() && added != firstID && gui.mixerStrips.size() == maxTracks + 1 && matchesArrangement(),
                   "R06 create updates visible strips"))
            return false;
        gui.edit->deleteTrack(gui.trackForID(added));
        gui.updateControls();
        if (!check(gui.mixerStrips.size() == maxTracks && matchesArrangement()
                   && !gui.mixerValue({ added, MixerStrip::gain })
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
        gui.setTimelineSnap(snapOff);
        if (!check(gui.snappedMarkerPosition(1.234) == seconds(1.234) && !gui.songMarkers().isValid(),
                   "markers are optional and Snap Off preserves exact time"))
            return false;
        gui.setTimelineSnap(snapBar);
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
                   && mixingFlags.front().anchor == editingFlags.front().anchor - headerWidth && mixingFlags.front().anchor == gui.timeX(at)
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
