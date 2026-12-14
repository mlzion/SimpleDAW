// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

    static bool testDirectEditing(te::Engine& engine)
    {
        using Action = UniversalAction;
        const auto check = [](bool ok, const char* step) {
            if (!ok)
                std::fprintf(stderr, "Direct editing: %s\n", step);
            return ok;
        };
        const ju::TemporaryFile path(".tracktionedit"), settingsFile(".settings");
        MainGui gui(engine, settingsFile.getFile());
        gui.setVisible(true);
        gui.setSize(1440, 850); // Keep the 12 compact rows scrollable before docking.
        gui.setProject(te::createEmptyEdit(engine, path.getFile()), path.getFile());
        if (!gui.ensureTestArrangementTracks(12))
            return false;
        auto* track = gui.trackAt(0);
        auto* next = gui.trackAt(1);
        track->setName("Guitar 1");
        next->setName("Keyboard");
        next->state.setProperty(trackTypeProperty, "MIDI", nullptr);
        const auto seconds = te::TimePosition::fromSeconds<double>;
        track->state.setProperty(trackTypeProperty, "MIDI", nullptr);
        const auto clip = te::insertMIDIClip(*track, "Clip", { seconds(2), seconds(4) });
        if (!clip)
            return false;
        track->state.setProperty(trackTypeProperty, "Audio", nullptr);
        if (!check(gui.trackListTitle(*track) == "1A Guitar 1" && gui.trackListTitle(*next) == "2M Keyboard",
            "compact Track List identifiers preserve names"))
            return false;
        track->state.setProperty(trackTypeProperty, "MIDI", nullptr);

        const auto mouse = [](ju::Component& component, ju::Point<int> point, int modifier) {
            const auto now = ju::Time::getCurrentTime();
            return ju::MouseEvent(ju::Desktop::getInstance().getMainMouseSource(), point.toFloat(),
                ju::ModifierKeys(modifier), 0, 0, 0, 0, 0, &component, &component, now, point.toFloat(), now, 1, false);
        };
        const auto click = [&](ju::Point<int> point) {
            const auto event = mouse(gui.arrangement, point, ju::ModifierKeys::leftButtonModifier);
            gui.arrangement.mouseDown(event);
            gui.arrangement.mouseUp(event);
        };
        gui.selection = 0;
        gui.actionSelection.requestedArea = EditingArea::timeline;
        gui.actionSelection.setClips({ clip->itemID });
        gui.editCursor = seconds(0);
        gui.updateControls();
        if (!check(gui.timelineSnap() == snapBar, "startup defaults to bar snap"))
            return false;
        const auto original = clip->getPosition();
        if (!check(gui.inspectorButton->isVisible()
                && gui.inspectorButton->getWidth() == gui.inspector.getWidth()
                && gui.inspectorButton->getX() == gui.inspector.getX(),
                "Inspector toggle aligns with the open Inspector"))
            return false;
        gui.inspectorButton->onClick();
        if (!check(gui.inspectorButton->isVisible() && !gui.inspector.isVisible(),
                   "Inspector toggle stays visible with the Inspector closed"))
            return false;
        gui.inspectorButton->onClick();
        gui.dispatchAction(Action::right);
        ju::MessageManager::getInstance()->runDispatchLoopUntil(150);
        if (!check(clip->getPosition().getStart() == gui.barTime(2)
                && gui.historySummary.getButtonText() == "Move clip", "Right action moves by one bar and labels history"))
            return false;
        gui.useHistory(false);
        if (!check(clip->getPosition() == original, "one Undo reverses Move"))
            return false;
        gui.selectTrack(1);
        gui.dispatchAction(Action::up);
        if (!check(gui.trackAt(0) == next && gui.trackListTitle(*next) == "1M Keyboard",
            "Track List Up reorders and updates compact numbering"))
            return false;
        const auto thirdID = gui.trackAt(2)->itemID;
        const auto fourthID = gui.trackAt(3)->itemID;
        gui.actionSelection.selectTrack(next->itemID);
        gui.actionSelection.selectTrack(thirdID, true);
        gui.trackDragAnchor = next->itemID;
        const auto insertion = gui.trackReorderAt({ 40, gui.rowTop(3) + gui.rowHeight(3) - 3 });
        if (!check(insertion.has_value(), "selected tracks have a group drop target"))
            return false;
        gui.applyTrackReorder(*insertion);
        gui.trackDragAnchor = {};
        if (!check(gui.trackAt(0) == track && gui.trackAt(1)->itemID == fourthID
                && gui.trackAt(2) == next && gui.trackAt(3)->itemID == thirdID
                && gui.actionSelection.tracks.size() == 2,
                "group reordering preserves relative order and selection"))
            return false;
        gui.useHistory(false);
        if (!check(gui.trackAt(0) == next && gui.trackAt(2)->itemID == thirdID,
                "one Undo restores the group order"))
            return false;
        gui.actionSelection.setClips({ clip->itemID });
        gui.actionSelection.requestedArea = EditingArea::timeline;

        auto& meter = gui.edit->tempoSequence.getTimeSigAt(seconds(0));
        meter.setStringTimeSig("7/8");
        const auto firstBar = gui.barTime(1);
        const auto wholeBar = gui.timelineMoveDelta(seconds(0), false);
        if (!check(firstBar > seconds(0) && wholeBar && seconds(0) + *wholeBar == firstBar
            && gui.snapSeconds(firstBar.inSeconds() * 0.8) == firstBar.inSeconds(),
            "bar snap follows the 7/8 meter"))
            return false;
        meter.setStringTimeSig("4/4");

        const auto selected = gui.actionSelection.clips;
        const auto checkThresholds = [&](int grid, double increment, double anchor) {
            gui.setTimelineSnap(grid);
            gui.draggingRange = true;
            gui.dragAnchor = anchor;
            const auto fixed = seconds(8.0);
            // Increase and then decrease the same drag without resetting its anchor.
            for (const auto direction : { 1, -1 })
                for (const auto& [steps, length] : std::array<std::pair<double, int>, 13> {{
                    { 0.49, 0 }, { 0.50, 1 }, { 0.51, 1 }, { 1.49, 1 }, { 1.50, 2 }, { 1.51, 2 },
                    { 2.49, 2 }, { 2.50, 3 }, { 2.51, 3 }, { 2.49, 2 }, { 1.49, 1 }, { 0.49, 0 }, { 0.0, 0 }
                }})
                {
                    gui.updateDragPreview(anchor + direction * steps * increment);
                    const auto& range = gui.rangePreview;
                    if (length == 0)
                    {
                        if (!check(!range, "below halfway creates no range, including when shrinking"))
                            return false;
                    }
                    else
                    {
                        const auto endpoint = seconds(8.0 + direction * length * increment);
                        if (!check(range
                            && std::abs((range->getStart() - std::min(fixed, endpoint)).inSeconds()) < 1.0e-9
                            && std::abs((range->getEnd() - std::max(fixed, endpoint)).inSeconds()) < 1.0e-9,
                            "halfway snaps to the next division in either direction"))
                            return false;
                    }
                }
            gui.draggingRange = false;
            return true;
        };
        if (!checkThresholds(snapBar, gui.barTime(1).inSeconds(), 8.2)
            || !checkThresholds(4, 0.125, 8.02)
            || !checkThresholds(snapOff, 0.010, 8.002))
            return false;

        gui.setTimelineSnap(snapOff);
        gui.seek(1.234);
        if (!check(gui.editCursor == seconds(1.234), "Snap Off leaves cursor positioning unquantized"))
            return false;
        gui.actionSelection.requestedArea = EditingArea::timeline;
        using Handle = RulerHandle;
        const auto drag = [&](ju::Point<int> start, std::initializer_list<int> offsets, auto inspect) {
            const auto now = ju::Time::getCurrentTime();
            const auto event = [&](int dx, bool moved) {
                return ju::MouseEvent(ju::Desktop::getInstance().getMainMouseSource(),
                    (start + ju::Point<int>(dx, 0)).toFloat(), ju::ModifierKeys(ju::ModifierKeys::leftButtonModifier),
                    0, 0, 0, 0, 0, &gui.arrangement, &gui.arrangement, now, start.toFloat(), now, 1, moved);
            };
            gui.arrangement.mouseDown(event(0, false));
            for (const auto offset : offsets)
            {
                gui.arrangement.mouseDrag(event(offset, true));
                inspect(offset);
            }
            gui.arrangement.mouseUp(event(*(offsets.end() - 1), true));
        };
        const auto ignorePreview = [](int) {};
        const auto rulerPoint = [&](double time) { return ju::Point<int>(gui.timeX(seconds(time)), 22); };
        const auto paintPixel = [&](ju::Point<int> point) {
            ju::Image image(ju::Image::RGB, gui.arrangement.getWidth(), gui.arrangement.getHeight(), true);
            {
                ju::Graphics graphics(image);
                gui.paintArrangement(graphics);
            }
            return image.getPixelAt(point.x, point.y);
        };
        const auto savedScale = gui.pixelsPerSecond;
        gui.pixelsPerSecond = 1000.0;
        drag(rulerPoint(0.202), {4}, ignorePreview);
        if (!check(!gui.timeSelection, "a real 4 ms ruler drag creates no Snap Off window"))
            return false;
        drag(rulerPoint(0.202), {5}, ignorePreview);
        if (!check(gui.timeSelection && std::abs(gui.timeSelection->getLength().inSeconds() - 0.01) < 1.0e-9,
            "a real 5 ms ruler drag commits a 10 ms Snap Off window"))
            return false;
        gui.pixelsPerSecond = 100.0;
        gui.setTimelineSnap(snapBar);
        auto previewFollowed = true;
        const auto first = rulerPoint(0.2);
        drag(first, {50, 110, 50}, [&](int offset) {
            const auto feedback = gui.displayedWindow();
            previewFollowed &= feedback
                && gui.timeX(feedback->getStart()) == first.x
                && gui.timeX(feedback->getEnd()) == first.x + offset
                && paintPixel({first.x + offset, rulerHeight + 3}) == ju::Colour(0xff6b9ce0);
        });
        if (!check(previewFollowed && !gui.timeSelection,
            "rendered feedback follows the raw pointer across halfway and reversal; short release clears the old range"))
            return false;
        drag(rulerPoint(4.0), {-90, -110}, ignorePreview);
        if (!check(gui.timeSelection == te::TimeRange(seconds(2), seconds(4)),
            "leftward ruler drag past halfway commits one snapped bar"))
            return false;
        drag(rulerPoint(0.2), {110, 0}, ignorePreview);
        if (!check(!gui.timeSelection, "returning to the origin clears the previous window"))
            return false;

        gui.setTimelineSnap(snapOff);
        gui.setTimeSelection({seconds(2), seconds(4)});
        gui.editCursor = seconds(1);
        auto& transport = gui.edit->getTransport();
        transport.looping = true;
        const auto centre = gui.rulerHandle(Handle::centre);
        const auto cursor = gui.rulerHandle(Handle::cursor);
        const auto left = gui.rulerHandle(Handle::start);
        const auto right = gui.rulerHandle(Handle::end);
        if (!check(centre.getWidth() >= 85 && cursor.getWidth() >= 70 && centre.getHeight() >= 25
            && left.getWidth() >= 25 && right.getWidth() >= 25
            && centre.getY() == left.getY() && centre.getY() == right.getY()
            && centre.getY() >= cursor.getBottom() && centre.getBottom() <= rulerHeight
            && gui.rulerHandleAt(left.getCentre()) == Handle::start
            && gui.rulerHandleAt(right.getCentre()) == Handle::end,
            "cursor, centre and aligned resize handles have generous distinct hit areas"))
            return false;
        const auto viewBeforeEdge = gui.viewStart;
        gui.setViewStart(10);
        if (!check(gui.rulerHandleAt(gui.rulerHandle(Handle::centre).getCentre()) == Handle::centre,
            "off-screen range keeps a reachable centre handle"))
            return false;
        gui.setViewStart(viewBeforeEdge);

        drag(centre.getCentre(), {50, 100}, ignorePreview);
        if (!check(gui.timeSelection == te::TimeRange(seconds(3), seconds(5))
            && transport.getLoopRange() == *gui.timeSelection && transport.looping,
            "centre drag retains duration and updates the active loop"))
            return false;
        drag(gui.rulerHandle(Handle::start).getCentre(), {50, 70, 50}, ignorePreview);
        drag(gui.rulerHandle(Handle::end).getCentre(), {50, 70, 50}, ignorePreview);
        if (!check(gui.timeSelection == te::TimeRange(seconds(3.5), seconds(5.5)),
            "either boundary can resize with direction reversal"))
            return false;
        drag(gui.rulerHandle(Handle::end).getCentre(), {-200}, ignorePreview);
        if (!check(!gui.timeSelection && !transport.looping, "coincident boundaries clear the window and disable looping"))
            return false;

        gui.setTimeSelection({seconds(2), seconds(4)});
        drag(gui.rulerHandle(Handle::start).getCentre(), {200}, ignorePreview);
        if (!check(!gui.timeSelection, "the left boundary can also collapse the window"))
            return false;

        const auto doubleClick = [&](Handle handle) {
            const auto position = gui.rulerHandle(handle).getCentre();
            click(position);
            click(position);
            gui.arrangement.mouseDoubleClick(mouse(gui.arrangement, position, ju::ModifierKeys::leftButtonModifier));
        };
        gui.setTimeSelection({seconds(2), seconds(4)});
        doubleClick(Handle::centre);
        const auto playback = transport.getPosition();
        drag(gui.rulerHandle(Handle::cursor).getCentre(), {40, 100}, ignorePreview);
        if (!check(!gui.timeSelection && gui.editCursor == seconds(2) && transport.getPosition() == playback,
            "centre double-click clears the range and cursor drag moves independently of playback"))
            return false;
        doubleClick(Handle::cursor);
        if (!check(gui.editCursor == seconds(0) && transport.getPosition() == playback
            && gui.actionSelection.clips == selected && gui.canDispatch(Action::remove)
            && gui.canDispatch(Action::copy) && gui.canDispatch(Action::right),
            "cursor double-click resets to zero and ruler gestures preserve existing clip command routing"))
            return false;
        click({headerWidth + 40, 20});
        if (!check(gui.editCursor > seconds(0) && gui.editCursor < seconds(1), "ordinary ruler click still positions the cursor"))
            return false;
        gui.setTimeSelection({seconds(2), seconds(4)});
        const auto stoppedCursor = gui.editCursor;
        transport.play(false);
        const auto playing = transport.isPlaying();
        drag(gui.rulerHandle(Handle::cursor).getCentre(), {100}, ignorePreview);
        drag(gui.rulerHandle(Handle::centre).getCentre(), {100}, ignorePreview);
        drag(gui.rulerHandle(Handle::start).getCentre(), {200}, ignorePreview);
        doubleClick(Handle::centre);
        if (!check(playing && gui.timeSelection == te::TimeRange(seconds(2), seconds(4))
            && gui.editCursor == stoppedCursor, "active transport blocks direct handle editing"))
            return false;
        transport.stop(false, false);
        gui.selectTrack(gui.visibleTracks().indexOf(track));
        click({headerWidth + 60, 22});
        if (!check(gui.activeEditingArea() == EditingArea::tracks && gui.actionSelection.clips.empty()
            && gui.actionSelection.singleTrack() == track->itemID,
            "ruler click preserves the exclusive track selection"))
            return false;
        const auto cursorBefore = gui.editCursor;
        const auto rangeBefore = gui.timeSelection;
        const auto point = ju::Point<int>(headerWidth + 15, rulerHeight + 15);
        const auto shiftClick = mouse(gui.arrangement, point,
            ju::ModifierKeys::leftButtonModifier | ju::ModifierKeys::shiftModifier);
        gui.arrangement.mouseDown(shiftClick);
        gui.arrangement.mouseUp(shiftClick);
        click(point);
        if (!check(gui.editCursor == cursorBefore && gui.timeSelection == rangeBefore,
            "ordinary and Shift clicks in the clip area leave the ruler alone"))
            return false;

        gui.clearTimeSelection();
        const auto second = te::insertMIDIClip(*track, "Off-grid clip", {seconds(5.03), seconds(6.03)});
        if (!second)
            return false;
        const auto rowForClip = gui.visibleTracks().indexOf(track);
        const auto rowY = gui.rowTop(rowForClip) + 12;
        const auto firstBefore = clip->getPosition().time;
        const auto secondBefore = second->getPosition().time;
        gui.actionSelection.setClips({clip->itemID, second->itemID});
        gui.actionSelection.requestedArea = EditingArea::timeline;
        gui.setTimeSelection({seconds(1.1), seconds(1.9)});
        const auto badge = gui.rulerHandle(Handle::centre);
        const auto rightBadge = mouse(gui.arrangement, badge.getCentre(), ju::ModifierKeys::rightButtonModifier);
        const auto retainedCursor = gui.editCursor;
        const auto retainedArea = gui.activeEditingArea();
        gui.arrangement.mouseDown(rightBadge);
        if (!check(gui.pressedRulerHandle == Handle::centre
                && paintPixel({badge.getX() + 7, badge.getY() + 5}) == ju::Colour(0xffffc65b),
                "active time window badge uses amber"))
            return false;
        gui.arrangement.mouseUp(rightBadge);
        if (!check(gui.timeSelection == te::TimeRange(firstBefore.getStart(), secondBefore.getEnd())
                && gui.editCursor == retainedCursor && gui.activeEditingArea() == retainedArea
                && gui.actionSelection.clips.size() == 2 && gui.pressedRulerHandle == Handle::none,
                "right-click fits exact off-grid extents without changing cursor, selection or focus"))
            return false;
        const auto boundary = mouse(gui.arrangement, gui.rulerHandle(Handle::end).getCentre(),
                                    ju::ModifierKeys::leftButtonModifier);
        gui.arrangement.mouseDown(boundary);
        if (!check(gui.pressedRulerHandle == Handle::end && gui.invokeShortcut(cancelRulerGesture, ju::KeyPress::escapeKey)
                && gui.pressedRulerHandle == Handle::none, "Escape clears the active boundary"))
            return false;
        gui.arrangement.mouseUp(boundary);
        drag({gui.timeX(firstBefore.getEnd()) - 3, rowY}, {12, 32, 25}, ignorePreview);
        if (!check(clip->getPosition().time == firstBefore.withEnd(firstBefore.getEnd() + te::TimeDuration::fromSeconds(0.25))
            && second->getPosition().time == secondBefore.withEnd(secondBefore.getEnd() + te::TimeDuration::fromSeconds(0.25)),
            "direct group resize preserves opposite edges and off-grid spacing"))
            return false;
        gui.useHistory(false);
        if (!check(clip->getPosition().time == firstBefore && second->getPosition().time == secondBefore,
            "one Undo restores both resized clips"))
            return false;

        gui.actionSelection.setClips({clip->itemID, second->itemID});
        const auto empty = ju::Point<int>(gui.timeX(seconds(7)), rowY);
        const auto emptyPress = mouse(gui.arrangement, empty, ju::ModifierKeys::rightButtonModifier);
        const auto onClip = mouse(gui.arrangement, {gui.timeX(firstBefore.getStart()) + 15, rowY},
            ju::ModifierKeys::rightButtonModifier);
        const auto beforePan = gui.viewStart;
        gui.arrangement.mouseDown(emptyPress);
        gui.arrangement.mouseWheelMove(onClip, {0, -0.1f, false, false, false});
        gui.arrangement.mouseUp(onClip);
        if (!check(gui.viewStart > beforePan && gui.actionSelection.clips.size() == 2,
            "right-wheel stays horizontal when a clip crosses the pointer and release preserves selection"))
            return false;
        gui.setViewStart(beforePan);
        second->removeFromParent();
        gui.actionSelection.setClips(selected);
        gui.pixelsPerSecond = savedScale;

        gui.resized();
        int row = 1;
        while (row + 1 < gui.trackCount() && gui.rowTop(row + 1) + 10 < gui.arrangement.getHeight())
            ++row;
        gui.panels.inspectorOpen = true;
        gui.resized();
        gui.inspectorViewport.setSize(gui.inspectorViewport.getWidth(), 70);
        gui.inspectorViewport.setViewPosition(0, 0);
        const auto inspectorWheel = mouse(gui.inspectorViewport, {30, 25}, 0);
        static_cast<ju::Component&>(gui.inspectorViewport).mouseWheelMove(inspectorWheel, {0, -1, false, false, false});
        if (!check(gui.inspectorViewport.getViewPositionY() > 0, "wheel scrolls the Inspector viewport"))
            return false;
        gui.resized();
        auto* lowerTrack = gui.trackAt(row);
        lowerTrack->state.setProperty(trackTypeProperty, "MIDI", nullptr);
        const auto lowerClip = te::insertMIDIClip(*lowerTrack, "Low MIDI clip", { seconds(1), seconds(3) });
        if (!lowerClip)
            return false;
        const auto column = gui.timeX(seconds(1.2));
        const auto view = gui.viewStart;
        const auto scale = gui.pixelsPerSecond;
        const auto scrollBeforeDock = gui.firstRow;
        const auto event = mouse(gui.arrangement, { column, gui.rowTop(row) + 10 }, ju::ModifierKeys::leftButtonModifier);
        gui.openClipEditor(event);
        if (!check(gui.pianoRollHasFocus() && gui.pianoRollClip == lowerClip->itemID
            && gui.rowTop(row) >= rulerHeight && gui.rowTop(row) + gui.rowHeight(row) <= gui.arrangement.getHeight()
            && gui.arrangement.getBottom() == gui.editingPanelArea.getY() && gui.firstRow > scrollBeforeDock
            && gui.viewStart == view && gui.pixelsPerSecond == scale,
            "opening Piano Roll scrolls the edited row into the actual unobscured viewport"))
            return false;

        const auto midiNote = MidiNoteEditor(*lowerClip).insert({ { {}, 0.5, 0.25, 60, 90 } }, "Direct editing fixture");
        gui.pianoRoll.selected = midiNote;
        gui.dispatchAction(Action::up);
        const auto notes = MidiNoteEditor(*lowerClip).notes();
        if (!check(notes.size() == 1 && notes.front().pitch == 61,
            "permanent UAT Up transposes a note in the focused Piano Roll"))
            return false;

        gui.closePianoRoll();
        gui.scrollRows(-100);
        const auto clipPoint = [&](int index, double time) {
            return mouse(gui.arrangement, { gui.timeX(seconds(time)), gui.rowTop(index) + 10 },
                         ju::ModifierKeys::leftButtonModifier);
        };
        gui.scrollRows(rowForClip);
        const auto firstRow = gui.firstRow;
        if (!check(firstRow == rowForClip && firstRow > 0, "fixture places the target at the top after scrolling"))
            return false;
        gui.openClipEditor(clipPoint(rowForClip, 2.2));
        if (!check(gui.pianoRollClip == clip->itemID && gui.firstRow == firstRow,
            "opening an already-visible Piano Roll target leaves vertical scroll alone"))
            return false;
        gui.closePianoRoll();
        gui.panels.tallTracks = true;
        gui.scrollRows(-100);
        const int tallRow = 6;
        auto* tallTrack = gui.trackAt(tallRow);
        tallTrack->state.setProperty(trackTypeProperty, "MIDI", nullptr);
        const auto tallClip = te::insertMIDIClip(*tallTrack, "Tall MIDI clip", { seconds(1), seconds(3) });
        if (!tallClip)
            return false;
        gui.openClipEditor(clipPoint(tallRow, 1.2));
        gui.setSize(1060, 580);
        const auto rowBottom = gui.arrangement.getY() + gui.rowTop(tallRow) + gui.rowHeight(tallRow);
        if (!check(gui.pianoRollClip == tallClip->itemID && rowBottom <= gui.editingPanelArea.getY()
            && gui.rowTop(tallRow) >= rulerHeight, "post-layout Piano Roll reserves room for a full tall row"))
            return false;
        gui.closePianoRoll();
        return check(gui.arrangement.getBottom() > rowBottom, "closing Piano Roll restores the full arrangement");
    }
