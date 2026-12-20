// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

    static bool testMarkers(te::Engine& engine)
    {
        const auto check = [](bool passed, const char* step) {
            if (!passed)
                std::fprintf(stderr, "Markers: %s\n", step);
            return passed;
        };
        if (!check(WorkMonitor::utilisation(0.5, 0.5, 4) == 25.0
                   && WorkMonitor::utilisation(2.0, 0.5, 4) == 100.0
                   && WorkMonitor::utilisation(0.0, 0.5, 4) == 0.0,
                   "process time is normalized to total logical CPU capacity"))
            return false;
        const ju::TemporaryFile file(".tracktionedit"), preferences(".settings");
        MainGui gui(engine, preferences.getFile());
        auto project = te::createEmptyEdit(engine, file.getFile());
        ensureTypedAudioTracks(*project, 1);
        gui.setProject(std::move(project), file.getFile());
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
        gui.useHistory(false);
        if (!check(!gui.songMarkers().isValid() && !undo.canUndo(), "one undo removes the first marker and its container"))
            return false;
        gui.useHistory(true);
        if (!check(gui.songMarkers().getChild(0) == marker, "redo restores the marker"))
            return false;

        // Simulate callbacks completing after the transport has become protected.
        const auto cursor = gui.editCursor;
        const auto blocked = [&] {
            gui.seek(5.0, false);
            gui.setTimeSelection({ seconds(4), seconds(6) });
            gui.moveSongMarker(marker, seconds(30));
            gui.editSongMarker(marker, "BAD", ju::Colours::red);
            gui.deleteSongMarker(marker);
            return !gui.canEditClips() && !gui.canSelectTake() && !gui.addSongMarker(at, "BAD", ju::Colours::red, 1).isValid()
                && gui.songMarkers().getChild(0) == marker && markerPosition(marker) == at
                && marker["designation"].toString() == "C1" && gui.editCursor == cursor
                && gui.timeSelection == oldTimeWindow;
        };
        for (auto pending : { PendingTransport::playback, PendingTransport::recording })
        {
            const ju::ScopedValueSetter<PendingTransport> count(gui.pendingTransport, pending);
            if (!check(blocked(), "B1 count-in protects markers, cursor and range"))
                return false;
        }
        {
            const ju::ScopedValueSetter<bool> transition(gui.recordingTransition, true);
            if (!check(blocked(), "B1 recording preparation and finalization protect metadata"))
                return false;
        }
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
