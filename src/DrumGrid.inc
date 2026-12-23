// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

    struct DrumCell
    {
        DrumStep step;
        ju::Rectangle<int> bounds;
    };

    struct DrumEditorSurface final : ju::Component, private ju::Timer
    {
        explicit DrumEditorSurface(MainGui& gui) : owner(gui)
        {
            setWantsKeyboardFocus(true);
            setMouseClickGrabsKeyboardFocus(false);
            addAndMakeVisible(close);
            addAndMakeVisible(mode);
            mode.setClickingTogglesState(true);
            mode.onClick = [this] {
                owner.resetDrumGesture();
                cancelClick();
                mode.setButtonText(mode.getToggleState() ? "Select" : "Draw");
            };

            addChildComponent(horizontal);
            addChildComponent(vertical);
            horizontal.onMove = [this](double quarter) {
                if (owner.selectedDrumPattern())
                    owner.fitDrumViewport(DrumPattern::timeAtQuarter(owner.edit->tempoSequence, quarter).inSeconds());
            };
            vertical.onMove = [this](double row) {
                owner.scrollDrumRows(ju::roundToInt(row) - owner.drumFirstLane);
            };
            horizontal.setSingleStepSize(DrumPattern::step);
            vertical.setSingleStepSize(1.0);
            close.setTooltip("Close Drum Pattern Editor");
            close.onClick = [this] { owner.closeDrumEditor(); };
        }

        void resized() override
        {
            close.setBounds(getWidth() - 36, 3, 32, 26);
            mode.setBounds(getWidth() - 106, 3, 64, 26);
            horizontal.setBounds(drumNameWidth, getHeight() - NoteGrid::scroll, gridRight() - drumNameWidth, NoteGrid::scroll);
            vertical.setBounds(gridRight(), drumHeaderHeight, NoteGrid::scroll, rowBottom() - drumHeaderHeight);
        }

        int gridRight() const { return ju::jmax(drumNameWidth + 1, getWidth() - NoteGrid::scroll); }
        int velocityBottom() const { return ju::jmax(drumHeaderHeight + NoteGrid::lane, getHeight() - NoteGrid::scroll); }
        int rowBottom() const { return velocityBottom() - NoteGrid::lane; }
        int visibleRows() const { return ju::jmax(1, (rowBottom() - drumHeaderHeight) / drumRowHeight); }

        void paint(ju::Graphics& g) override { owner.paintDrumEditor(g); }
        void mouseDown(const ju::MouseEvent& event) override
        {
            if (event.mods.isLeftButtonDown() || event.mods.isRightButtonDown())
                owner.drumMouseDown(event);
        }
        void mouseDrag(const ju::MouseEvent& event) override
        {
            if (dragged || event.getDistanceFromDragStart() >= 4)
            {
                dragged = true;
                owner.drumDrag(event.getPosition());
            }
        }
        void mouseUp(const ju::MouseEvent& event) override
        {
            owner.drumMouseUp(event);
        }
        void mouseWheelMove(const ju::MouseEvent&, const ju::MouseWheelDetails& wheel) override
        {
            cancelClick();
            owner.resetDrumGesture();
            if (wheel.deltaY != 0.0f)
                owner.scrollDrumRows(wheel.deltaY > 0 ? -1 : 1);
            else if (wheel.deltaX != 0.0f)
                owner.scrollDrumTime(-wheel.deltaX);
        }
        bool keyPressed(const ju::KeyPress& key) override
        {
            if (key != ju::KeyPress::escapeKey)
                return false;
            if (pendingClick || owner.drumAnchor)
            {
                cancelClick();
                owner.resetDrumGesture();
                repaint();
            }
            else if (owner.drumPopupStep)
                owner.closeDrumPopup();
            else
                owner.closeDrumEditor();
            return true;
        }

        struct PendingClick
        {
            te::EditItemID pattern;
            DrumStep step;
            std::vector<GridNote> hits;
        };
        void queueClick(DrumStep step, const std::vector<GridNote>& hits)
        {
            pendingClick = PendingClick { owner.drumPatternID, step, hits };
            startTimer(ju::MouseEvent::getDoubleClickTimeout() + 25);
        }
        void cancelClick()
        {
            stopTimer();
            pendingClick.reset();
        }
        void timerCallback() override
        {
            stopTimer();
            if (auto click = std::exchange(pendingClick, std::nullopt))
                owner.commitDrumClick(*click);
        }
        void focusLost(FocusChangeType) override
        {
            cancelClick();
            owner.resetDrumGesture();
            repaint();
        }

        MainGui& owner;
        ju::TextButton close { "X" }, mode { "Draw" };
        EditorScrollBar horizontal { false }, vertical { true };
        std::optional<DrumStep> velocityStep;
        ju::Point<int> velocityAnchor;
        ju::ValueTree velocityTarget;
        bool velocityBox = false;
        bool rightPress = false, dragged = false, selecting = false, selectionOnly = false;
        std::optional<DrumStep> pressedStep;
        std::optional<DrumCell> subdivisionCell;
        std::optional<PendingClick> pendingClick;
        bool velocityFromLane = false;
        std::vector<GridNote> velocityOriginals, velocityPreview;
        std::vector<GridNote> movePreview;
        std::vector<ju::ValueTree> displaced;
        std::set<DrumStep> moveSources, moveDestinations, drawPreview;
    };

    te::EditItemID drumLaneID;
    std::vector<GridNote> drumClipboard;
    std::optional<int> drumPasteStep;

    static constexpr int drumNameWidth = 136, drumHeaderHeight = 52, drumRowHeight = 44;

    te::MidiClip* selectedDrumPattern() const
    {
        return edit && drumPatternID.isValid()
            ? dynamic_cast<te::MidiClip*>(te::findClipForID(*edit, drumPatternID)) : nullptr;
    }

    void focusDrumEditor()
    {
        if (auto* clip = selectedDrumPattern())
        {
            actionSelection.setClips({ clip->itemID });
            if (inspectorContext != EditingArea::timeline)
            {
                inspectorContext = EditingArea::timeline;
                resized();
            }
            selection = visibleTracks().indexOf(dynamic_cast<te::AudioTrack*>(clip->getTrack()));
        }
        actionSelection.requestedArea = EditingArea::window;
        if (drumEditor.isShowing())
            drumEditor.grabKeyboardFocus();
        updateControls();
    }

    void openDrumEditor(te::MidiClip& clip)
    {
        if (effectsEditor.isVisible() || browser.isVisible())
            suspendEffectsEditor();
        hidePianoRoll();
        slideEditorOut({});
        const bool entering = !drumEditor.isVisible();
        if (entering)
        {
            drumPreviousViewStart = viewStart;
            drumPreviousTimelineScale = pixelsPerSecond;
            drumPreviousFirstRow = firstRow;
        }
        hideDrumEditor(false);
        drumPatternID = clip.itemID;
        actionSelection.setClips({ clip.itemID });
        inspectorContext = EditingArea::timeline;
        drumFirstLane = 0;
        drumZoom = 1.0;
        const auto lanes = drumEditorLanes();
        drumLaneID = lanes.isEmpty() ? te::EditItemID{} : lanes.getFirst()->itemID;
        hideExport();
        drumEditor.setVisible(true);
        drumEditor.toFront(false);
        resized();
        const auto range = clip.getPosition().time;
        const auto start = range.getStart().inSeconds();
        const auto end = range.getEnd().inSeconds();
        if (range.getLength().inSeconds() > visibleSeconds() || start < viewStart)
            reveal(range.getStart());
        else if (end > viewStart + visibleSeconds())
            setViewStart(end - visibleSeconds());
        selectDrumVelocityLane(actionTrack());
        fitDrumViewport(clip.getPosition().getStart().inSeconds());
        focusDrumEditor();
        if (entering)
            slideEditorIn(drumEditor);
    }

    void hideDrumEditor(bool restoreView = true)
    {
        if (!drumPatternID.isValid())
            return;
        editorAnimator.cancelAnimation(&drumEditor, false);
        drumEditor.setVisible(false);
        drumPatternID = {};
        drumSteps.clear();
        drumPasteStep.reset();
        drumEditor.cancelClick();
        resetDrumGesture();
        closeDrumPopup();
        if (actionSelection.requestedArea == EditingArea::window)
            actionSelection.requestedArea = EditingArea::timeline;
        if (restoreView)
        {
            viewStart = drumPreviousViewStart;
            pixelsPerSecond = drumPreviousTimelineScale;
            firstRow = drumPreviousFirstRow;
            resized();
        }
    }

    void closeDrumEditor()
    {
        const auto outgoing = drumEditor.createComponentSnapshot(drumEditor.getLocalBounds());
        hideDrumEditor();
        if (arrangement.isShowing())
            arrangement.grabKeyboardFocus();
        slideEditorOut(outgoing);
        updateControls();
    }

    MidiNoteEditor makeDrumEditor(te::MidiClip& clip) const
    {
        std::vector<te::MidiClip*> linked;
        for (auto* member : cloneMembers(clip))
            if (member != &clip)
                if (auto* midi = dynamic_cast<te::MidiClip*>(member))
                    linked.push_back(midi);
        return MidiNoteEditor(clip, std::move(linked));
    }

    bool drumGridHasFocus() const
    {
        return drumEditor.isVisible() && activeEditingArea() == EditingArea::window && selectedDrumPattern();
    }

    void closeDrumPopup()
    {
        drumPopup.setVisible(false);
        drumPopupStep.reset();
    }

    void refreshDrumGrid()
    {
        if (!drumPatternID.isValid())
            return;
        auto* clip = selectedDrumPattern();
        if (!clip || !clip->getTrack() || !drumMaster::isMaster(*clip->getTrack()) || !clip->getTrack()->isProcessing(false))
        {
            hideDrumEditor();
            return;
        }
        if (clip->getPosition().time != drumViewportClipRange)
            fitDrumViewport(drumViewStart);
        if (!canEditFamily(*clip))
        {
            closeDrumPopup();
            drumEditor.cancelClick();
            if (drumAnchor && !drumEditor.selectionOnly)
                resetDrumGesture();
        }
        else if (drumPopupStep)
            refreshDrumPopup();

        const auto lanes = drumEditorLanes();
        if (std::none_of(lanes.begin(), lanes.end(), [this](auto* lane) { return lane->itemID == drumLaneID; }))
            drumLaneID = lanes.isEmpty() ? te::EditItemID{} : lanes.getFirst()->itemID;
        const auto firstLane = ju::jlimit(0, drumLastFirstLane(), drumFirstLane);
        if (firstLane != drumFirstLane)
            scrollDrumRows(0);
        syncDrumScrollbars();

        drumEditor.repaint();
    }

    void fitDrumViewport(double seconds)
    {
        auto* clip = selectedDrumPattern();
        if (!clip)
            return;
        const auto& tempo = edit->tempoSequence;
        drumViewportClipRange = clip->getPosition().time;
        const auto start = DrumPattern::quarterAtTime(tempo, drumViewportClipRange.getStart());
        const auto end = DrumPattern::quarterAtTime(tempo, drumViewportClipRange.getEnd());
        drumVisibleQuarters = std::min(end - start, DrumPattern::step * ju::roundToInt(DrumPattern::maxVisibleSteps / drumZoom));
        if (drumVisibleQuarters <= 0.0)
            return;
        const auto requested = DrumPattern::quarterAtTime(tempo, te::TimePosition::fromSeconds(seconds));
        const auto maxSteps = std::ceil((end - start - drumVisibleQuarters) / DrumPattern::step - 1.0e-8);
        const auto steps = std::clamp(std::round((requested - start) / DrumPattern::step), 0.0, std::max(0.0, maxSteps));
        drumLeftQuarter = start + steps * DrumPattern::step;
        drumViewStart = DrumPattern::timeAtQuarter(tempo, drumLeftQuarter).inSeconds();
        drumPixelsPerSecond = (drumEditor.gridRight() - drumNameWidth)
            / std::max(0.000001, DrumPattern::timeAtQuarter(tempo, drumLeftQuarter + drumVisibleQuarters).inSeconds() - drumViewStart);
        closeDrumPopup();
        syncDrumScrollbars();
        drumEditor.repaint();
    }

    void zoomDrumPattern(double factor)
    {
        if (!selectedDrumPattern())
            return;
        const auto& tempo = edit->tempoSequence;
        double center = DrumPattern::quarterAtTime(tempo, editCursor);
        auto lanes = drumEditorLanes();
        int firstLane = lanes.size(), lastLane = -1;
        if (!drumSteps.empty())
        {
            auto firstStep = drumSteps.begin()->index, lastStep = firstStep;
            for (const auto& step : drumSteps)
            {
                firstStep = std::min(firstStep, step.index);
                lastStep = std::max(lastStep, step.index);
                for (int row = 0; row < lanes.size(); ++row)
                    if (auto* sampler = drumMaster::sampler(*lanes[row]); sampler
                        && int(sampler->state.getChildWithName(drumMaster::laneType)
                            .getProperty(drumMaster::noteProperty, -1)) == step.pitch)
                    {
                        firstLane = std::min(firstLane, row);
                        lastLane = std::max(lastLane, row);
                    }
            }
            const auto origin = DrumPattern::quarterAtTime(tempo, drumViewportClipRange.getStart());
            center = origin + (firstStep + lastStep + 1) * DrumPattern::step / 2.0;
        }
        drumZoom = ju::jlimit(1.0, 8.0, drumZoom * factor);
        const auto clipEnd = DrumPattern::quarterAtTime(tempo, drumViewportClipRange.getEnd());
        const auto clipStart = DrumPattern::quarterAtTime(tempo, drumViewportClipRange.getStart());
        const auto width = std::min(clipEnd - clipStart,
                                    DrumPattern::step * ju::roundToInt(DrumPattern::maxVisibleSteps / drumZoom));
        fitDrumViewport(DrumPattern::timeAtQuarter(tempo, std::max(0.0, center - width / 2.0)).inSeconds());
        if (lastLane >= firstLane)
            scrollDrumRows((firstLane + lastLane - drumEditor.visibleRows() + 1) / 2 - drumFirstLane);
    }

    void scrollDrumTime(double pages)
    {
        if (selectedDrumPattern())
        {
            const auto delta = pages * drumVisibleQuarters;
            const auto step = std::copysign(std::max(DrumPattern::step, std::abs(delta)), delta);
            fitDrumViewport(DrumPattern::timeAtQuarter(edit->tempoSequence, std::max(0.0, drumLeftQuarter + step)).inSeconds());
        }
    }

    ju::Array<te::AudioTrack*> drumEditorLanes() const
    {
        auto* clip = selectedDrumPattern();
        auto* track = clip ? dynamic_cast<te::AudioTrack*>(clip->getTrack()) : nullptr;
        return track ? drumMaster::lanes(*track) : ju::Array<te::AudioTrack*>{};
    }

    void selectDrumVelocityLane(te::AudioTrack* track)
    {
        if (!track || !drumEditor.isVisible())
            return;
        const auto row = drumEditorLanes().indexOf(track);
        if (row < 0)
            return;
        drumLaneID = track->itemID;
        const auto visible = drumEditor.visibleRows();
        if (row < drumFirstLane)
            scrollDrumRows(row - drumFirstLane);
        else if (row >= drumFirstLane + visible)
            scrollDrumRows(row - (drumFirstLane + visible) + 1);
    }

    int drumLastFirstLane() const
    {
        return ju::jmax(0, drumEditorLanes().size() - drumEditor.visibleRows());
    }

    void syncDrumScrollbars()
    {
        auto* clip = selectedDrumPattern();
        if (!clip)
            return;
        const auto& tempo = edit->tempoSequence;
        const auto start = DrumPattern::quarterAtTime(tempo, clip->getPosition().getStart());
        const auto length = DrumPattern::quarterAtTime(tempo, clip->getPosition().getEnd()) - start;
        const auto scroll = std::max(0.0, std::ceil((length - drumVisibleQuarters) / DrumPattern::step - 1.0e-8))
            * DrumPattern::step;
        auto& horizontal = drumEditor.horizontal;
        horizontal.setRangeLimits(start, start + drumVisibleQuarters + scroll, ju::dontSendNotification);
        horizontal.setCurrentRange(drumLeftQuarter, drumVisibleQuarters, ju::dontSendNotification);
        horizontal.setVisible(scroll > 0.0);
        auto& vertical = drumEditor.vertical;
        const auto rows = drumEditor.visibleRows();
        vertical.setRangeLimits(0.0, rows + drumLastFirstLane(), ju::dontSendNotification);
        vertical.setCurrentRange(drumFirstLane, rows, ju::dontSendNotification);
        vertical.setVisible(drumLastFirstLane() > 0);
    }

    void scrollDrumRows(int delta)
    {
        drumFirstLane = ju::jlimit(0, drumLastFirstLane(), drumFirstLane + delta);
        closeDrumPopup();
        syncDrumScrollbars();
        drumEditor.repaint();
    }

    int drumX(te::TimePosition time) const
    {
        return drumNameWidth + ju::roundToInt((time.inSeconds() - drumViewStart) * drumPixelsPerSecond);
    }

    double drumTimeAt(int x) const { return drumViewStart + (x - drumNameWidth) / drumPixelsPerSecond; }

    template<class Visit>
    void forDrumCells(te::MidiClip& clip, const DrumPattern& pattern, te::AudioTrack& lane,
                      int y, int height, Visit visit) const
    {
        auto* sampler = drumMaster::sampler(lane);
        if (!sampler || pattern.count() == 0)
            return;
        const auto settings = sampler->state.getChildWithName(drumMaster::laneType);
        const auto note = static_cast<int>(settings.getProperty(drumMaster::noteProperty, -1));
        if (note < 0)
            return;
        const auto& tempo = edit->tempoSequence;
        const auto leftX = drumX(clip.getPosition().getStart());
        const auto rightX = drumX(clip.getPosition().getEnd());
        const auto bounds = ju::Rectangle<int>(leftX, y, rightX - leftX, height)
            .getIntersection({ drumNameWidth, y, drumEditor.gridRight() - drumNameWidth, height });
        if (bounds.isEmpty())
            return;
        const auto origin = clip.getContentStartBeat().inBeats();
        const auto sourceStart = pattern.range.getStart();
        const auto period = pattern.range.getLength();
        const auto isLoop = clip.isLooping() && period > 0.0;
        const auto left = tempo.toBeats(te::TimePosition::fromSeconds(drumTimeAt(bounds.getX()))).inBeats();
        const auto right = tempo.toBeats(te::TimePosition::fromSeconds(drumTimeAt(bounds.getRight()))).inBeats();
        const auto firstLoop = isLoop ? std::max(0.0, std::floor((left - origin) / period)) : 0.0;
        const auto lastLoop = isLoop ? std::max(firstLoop, std::floor((right - origin) / period)) : 0.0;
        for (auto repeat = firstLoop; repeat <= lastLoop; ++repeat)
        {
            const auto absoluteStart = origin + (isLoop ? repeat * period : sourceStart);
            const int first = ju::jmax(0, pattern.indexAt(sourceStart + left - absoluteStart));
            const int last = ju::jmin(pattern.count() - 1, pattern.indexAt(sourceStart + right - absoluteStart));
            const auto x = [&](double beat) { return drumX(tempo.toTime(te::BeatPosition::fromBeats(beat))); };
            for (int i = first; i <= last; ++i)
            {
                const DrumStep step { note, i };
                const auto a = x(absoluteStart + pattern.start(step) - sourceStart);
                const auto b = x(absoluteStart + std::min(pattern.range.getEnd(), pattern.start(step, 4)) - sourceStart);
                const auto cell = ju::Rectangle<int>(a, y, b - a, height).getIntersection(bounds);
                if (!cell.isEmpty())
                    visit(DrumCell { step, cell });
            }
        }
    }

    void paintDrumGrid(ju::Graphics& g, te::MidiClip& clip, const DrumPattern& pattern,
                       te::AudioTrack& track, int y, int height, ju::Colour colour)
    {
        forDrumCells(clip, pattern, track, y, height, [&](const DrumCell& cell) {
            const auto& hits = pattern.hits(cell.step);
            const auto selected = drumSteps.contains(cell.step);
            const bool preview = drumEditor.moveDestinations.contains(cell.step) || drumEditor.drawPreview.contains(cell.step);
            g.setColour(ju::Colour(0xff202329).interpolatedWith(colour,
                preview ? 0.85f : hits.empty() ? 0.10f : 0.30f + hits.front().velocity / 255.0f));
            g.fillRect(cell.bounds.reduced(1));
            if (selected)
            {
                g.setColour(ju::Colours::white);
                g.drawRect(cell.bounds.reduced(1), 2);
            }
            if (!hits.empty() && cell.bounds.getWidth() >= 12)
            {
                std::array<bool, 4> slots {};
                for (const auto& hit : hits)
                    slots[pattern.slot(cell.step, hit.start)] = true;
                for (int i = 0; i < 4; ++i)
                {
                    g.setColour(ju::Colours::white.withAlpha(slots[static_cast<size_t>(i)] ? 0.95f : 0.23f));
                    const auto dot = cell.bounds.getX() + (i + 1) * cell.bounds.getWidth() / 5;
                    g.fillEllipse(static_cast<float>(dot - 1), static_cast<float>(cell.bounds.getBottom() - 8), 3.0f, 3.0f);
                }
            }
        });
    }

    void paintDrumRuler(ju::Graphics& g, const te::MidiClip& clip) const
    {
        const ju::Graphics::ScopedSaveState state(g);
        g.reduceClipRegion({ drumNameWidth, 32, drumEditor.gridRight() - drumNameWidth,
                             drumEditor.velocityBottom() - 32 });
        const auto& tempo = edit->tempoSequence;
        const auto end = DrumPattern::timeAtQuarter(tempo, drumLeftQuarter + drumVisibleQuarters);
        const auto firstBar = tempo.toBarsAndBeats(te::TimePosition::fromSeconds(drumViewStart)).bars;
        const auto lastBar = tempo.toBarsAndBeats(end).bars;
        const auto clipBar = tempo.toBarsAndBeats(clip.getPosition().getStart()).bars;
        const auto bottom = static_cast<float>(drumEditor.velocityBottom());
        g.setColour(ju::Colour(0xff3d4a58));
        for (int step = 0; step <= DrumPattern::maxVisibleSteps
             && step * DrumPattern::step <= drumVisibleQuarters; ++step)
            g.drawVerticalLine(drumX(DrumPattern::timeAtQuarter(tempo, drumLeftQuarter + step * DrumPattern::step)),
                               drumHeaderHeight - 4, bottom);
        g.setFont(ju::FontOptions(12.0f));
        for (int bar = firstBar; bar <= lastBar; ++bar)
        {
            const auto start = barTime(bar);
            const auto beat = tempo.toBeats(start);
            const auto beats = tempo.getTimeSigAt(start).numerator.get();
            for (int i = 1; i < beats; ++i)
            {
                g.setColour(ju::Colour(0xff536475));
                g.drawVerticalLine(drumX(tempo.toTime(beat + te::BeatDuration::fromBeats(i))), 44, bottom);
            }
            const int x = drumX(start);
            g.setColour(ju::Colour(0xff8296ac));
            g.drawVerticalLine(x, 32, bottom);
            if (bar == clipBar || x >= drumNameWidth)
            {
                g.setColour(ju::Colours::white);
                g.drawText(ju::String(bar - clipBar + 1), std::max(x, drumNameWidth) + 4, 32, 35, 20,
                           ju::Justification::centredLeft);
            }
        }
    }

    int drumVelocityY(int velocity) const
    {
        return drumEditor.velocityBottom() - 4 - ju::roundToInt((velocity - 1) * (NoteGrid::lane - 8) / 126.0);
    }

    void paintDrumVelocity(ju::Graphics& g, te::MidiClip& clip, const DrumPattern& pattern)
    {
        const int top = drumEditor.rowBottom();
        const int bottom = drumEditor.velocityBottom();
        g.setColour(ju::Colour(0xff192028));
        g.fillRect(0, top, drumEditor.gridRight(), bottom - top);
        g.setColour(ju::Colours::lightgrey);
        g.drawText("Velocity", 8, top, drumNameWidth - 12, bottom - top, ju::Justification::centredLeft);
        for (const bool selectedPass : { false, true })
            for (auto* lane : drumEditorLanes())
                forDrumCells(clip, pattern, *lane, top, bottom - top, [&](const DrumCell& cell) {
                    const auto& hits = pattern.hits(cell.step);
                    if (hits.empty() || drumSteps.contains(cell.step) != selectedPass)
                        return;
                    const auto preview = std::find_if(drumEditor.velocityPreview.begin(), drumEditor.velocityPreview.end(),
                        [&](const auto& note) { return note.id == hits.front().id; });
                    const auto velocity = preview == drumEditor.velocityPreview.end() ? hits.front().velocity : preview->velocity;
                    const auto x = cell.bounds.getCentreX();
                    const auto y = drumVelocityY(velocity);
                    g.setColour(selectedPass ? ju::Colours::white : ju::Colour(0xff68b9ee));
                    g.drawVerticalLine(x, static_cast<float>(y), static_cast<float>(bottom - 3));
                    g.fillRect(x - 3, y - 2, 7, 4);
                });
    }

    std::optional<DrumStep> drumVelocityAt(ju::Point<int> point, te::MidiClip& clip, const DrumPattern& pattern)
    {
        std::optional<DrumStep> result;
        int closest = std::numeric_limits<int>::max();
        for (const bool selectedPass : { true, false })
        {
            for (auto* lane : drumEditorLanes())
                forDrumCells(clip, pattern, *lane, drumEditor.rowBottom(), NoteGrid::lane, [&](const DrumCell& cell) {
                    const auto& hits = pattern.hits(cell.step);
                    if (hits.empty() || drumSteps.contains(cell.step) != selectedPass)
                        return;
                    const auto distance = std::abs(drumVelocityY(hits.front().velocity) - point.y);
                    if (std::abs(cell.bounds.getCentreX() - point.x) <= 6
                        && point.y >= drumVelocityY(hits.front().velocity) - 6 && distance < closest)
                    {
                        result = cell.step;
                        closest = distance;
                    }
                });
            if (result)
                break;
        }
        return result;
    }

    void beginDrumVelocity(DrumStep step, const DrumPattern& pattern)
    {
        drumEditor.velocityStep = step;
        drumEditor.velocityTarget = pattern.hits(step).front().id;
        if (!drumSteps.contains(step))
        {
            drumEditor.velocityOriginals = pattern.hits(step);
            return;
        }
        for (auto cell : drumSteps)
        {
            const auto& hits = pattern.hits(cell);
            drumEditor.velocityOriginals.insert(drumEditor.velocityOriginals.end(), hits.begin(), hits.end());
        }
    }

    void previewDrumVelocity(ju::Point<int> point)
    {
        const auto dy = drumAnchor->y - point.y;
        auto delta = drumEditor.velocityFromLane ? ju::roundToInt(dy * 126.0 / (NoteGrid::lane - 8)) : dy;
        drumEditor.velocityPreview = drumEditor.velocityOriginals;
        for (const auto& note : drumEditor.velocityOriginals)
            delta = std::clamp(delta, 1 - note.velocity, 127 - note.velocity);
        for (auto& note : drumEditor.velocityPreview)
            note.velocity += delta;
        drumEditor.velocityAnchor = point;
        drumEditor.repaint();
    }

    std::vector<GridNote> drumPasteNotes(const DrumPattern& pattern, const MidiNoteEditor& model) const
    {
        if (drumClipboard.empty() || pattern.count() == 0)
            return {};
        std::set<int> pitches;
        for (auto* lane : drumEditorLanes())
            if (auto* sampler = drumMaster::sampler(*lane))
                pitches.insert(static_cast<int>(sampler->state.getChildWithName(drumMaster::laneType)
                                                       .getProperty(drumMaster::noteProperty, -1)));
        const DrumStep target { 0, drumPasteStep.value_or(0) };
        const auto base = pattern.quarterForSource(pattern.start(target));
        auto result = drumClipboard;
        for (auto& note : result)
        {
            const auto end = pattern.sourceAtQuarter(base + note.end());
            note.start = pattern.sourceAtQuarter(base + note.start);
            note.length = end - note.start;
            if (!pitches.contains(note.pitch) || !model.valid(note))
                return {};
        }
        return result;
    }

    std::vector<ju::ValueTree> selectedDrumNoteIDs() const
    {
        std::vector<ju::ValueTree> ids;
        if (auto* clip = selectedDrumPattern(); clip && !drumSteps.empty())
        {
            auto model = makeDrumEditor(*clip);
            const DrumPattern pattern(*clip, model);
            for (auto step : drumSteps)
                for (const auto& note : pattern.hits(step))
                    ids.push_back(note.id);
        }
        return ids;
    }

    void restoreDrumNoteSelection(const std::vector<ju::ValueTree>& ids)
    {
        if (auto* clip = selectedDrumPattern(); clip && !ids.empty())
        {
            auto model = makeDrumEditor(*clip);
            const DrumPattern pattern(*clip, model);
            drumSteps.clear();
            for (const auto& note : model.notes())
                if (std::find(ids.begin(), ids.end(), note.id) != ids.end())
                    drumSteps.insert({ note.pitch, pattern.indexAt(note.start) });
        }
    }

    static bool isDrumMove(UniversalAction action)
    {
        return action == UniversalAction::left || action == UniversalAction::right
            || action == UniversalAction::up || action == UniversalAction::down;
    }

    std::vector<GridNote> drumMoveNotes(UniversalAction action, const DrumPattern& pattern,
                                        const MidiNoteEditor& model) const
    {
        const bool vertical = action == UniversalAction::up || action == UniversalAction::down;
        const int direction = action == UniversalAction::up || action == UniversalAction::left ? -1 : 1;
        std::vector<int> pitches;
        if (vertical)
            for (auto* lane : drumEditorLanes())
            {
                auto* sampler = drumMaster::sampler(*lane);
                pitches.push_back(sampler ? static_cast<int>(sampler->state.getChildWithName(drumMaster::laneType)
                    .getProperty(drumMaster::noteProperty, -1)) : -1);
            }

        std::set<DrumStep> destinations;
        std::vector<GridNote> changes;
        for (auto source : drumSteps)
        {
            const auto& hits = pattern.hits(source);
            if (hits.empty())
                continue;
            auto destination = source;
            if (vertical)
            {
                const auto row = std::find(pitches.begin(), pitches.end(), source.pitch);
                if (row == pitches.end() || std::find(std::next(row), pitches.end(), source.pitch) != pitches.end())
                    return {};
                const auto target = static_cast<int>(std::distance(pitches.begin(), row)) + direction;
                if (!ju::isPositiveAndBelow(target, static_cast<int>(pitches.size())) || pitches[target] < 0)
                    return {};
                destination.pitch = pitches[target];
            }
            else
                destination.index += direction;

            if (!ju::isPositiveAndBelow(destination.index, pattern.count()) || !destinations.insert(destination).second
                || (!drumSteps.contains(destination) && !pattern.hits(destination).empty()))
                return {};

            for (auto note : hits)
            {
                note.pitch = destination.pitch;
                if (!vertical)
                {
                    const auto shift = direction * DrumPattern::step;
                    const auto end = pattern.sourceAtQuarter(pattern.quarterForSource(note.end()) + shift);
                    note.start = pattern.sourceAtQuarter(pattern.quarterForSource(note.start) + shift);
                    note.length = end - note.start;
                }
                if (!model.valid(note))
                    return {};
                changes.push_back(note);
            }
        }
        return changes;
    }

    bool canDispatchDrumEdit(UniversalAction action) const
    {
        const bool paste = action == UniversalAction::paste;
        const bool selectionCommand = action == UniversalAction::cut || action == UniversalAction::copy
            || action == UniversalAction::remove || isDrumMove(action);
        if (paste ? drumClipboard.empty() : !selectionCommand || drumSteps.empty())
            return false;
        auto* clip = selectedDrumPattern();
        if (!clip || !canEditClips() || (action != UniversalAction::copy && !canEditFamily(*clip)))
            return false;
        auto model = makeDrumEditor(*clip);
        const DrumPattern pattern(*clip, model);
        if (paste)
            return !drumPasteNotes(pattern, model).empty();
        if (isDrumMove(action))
            return !drumMoveNotes(action, pattern, model).empty();
        return std::any_of(drumSteps.begin(), drumSteps.end(), [&](auto step) { return !pattern.hits(step).empty(); });
    }

    void dispatchDrumEdit(UniversalAction action)
    {
        auto* clip = selectedDrumPattern();
        auto model = makeDrumEditor(*clip);
        DrumPattern pattern(*clip, model);
        if (isDrumMove(action))
        {
            const auto changes = drumMoveNotes(action, pattern, model);
            if (model.change(changes, "Move drum hits"))
            {
                drumSteps.clear();
                for (const auto& note : changes)
                    drumSteps.insert({ note.pitch, pattern.indexAt(note.start) });
            }
            updateControls();
            return;
        }
        if (action == UniversalAction::copy || action == UniversalAction::cut)
        {
            drumClipboard.clear();
            double first = std::numeric_limits<double>::infinity();
            for (auto step : drumSteps)
                if (!pattern.hits(step).empty())
                    first = std::min(first, pattern.quarterForSource(pattern.start(step)));
            for (auto step : drumSteps)
                for (auto note : pattern.hits(step))
                {
                    const auto start = pattern.quarterForSource(note.start);
                    note.length = pattern.quarterForSource(note.end()) - start;
                    note.start = start - first;
                    note.id = note.id.createCopy();
                    drumClipboard.push_back(std::move(note));
                }
        }
        if (action == UniversalAction::cut || action == UniversalAction::remove)
        {
            if (pattern.remove(drumSteps))
                drumSteps.clear();
        }
        else if (action == UniversalAction::paste)
        {
            const auto notes = drumPasteNotes(pattern, model);
            if (!model.insert(notes, "Paste drum hits").empty())
            {
                drumSteps.clear();
                for (const auto& note : notes)
                    drumSteps.insert({ note.pitch, pattern.indexAt(note.start) });
            }
        }
        updateControls();
    }

    void paintDrumEditor(ju::Graphics& g)
    {
        g.fillAll(ju::Colour(0xff23262a));
        auto* clip = selectedDrumPattern();
        if (!clip)
            return;
        g.setColour(ju::Colours::white);
        g.setFont(ju::FontOptions(16.0f, ju::Font::bold));
        g.drawFittedText("Drum Pattern Editor / " + clipDisplayName(clip->getName()),
            { 8, 0, drumEditor.getWidth() / 2 - 10, 32 }, ju::Justification::centredLeft, 1);
        auto editor = makeDrumEditor(*clip);
        const DrumPattern pattern(*clip, editor);
        const auto lanes = drumEditorLanes();
        const ju::Graphics::ScopedSaveState state(g);
        g.reduceClipRegion(drumEditor.getLocalBounds().withTrimmedTop(32));
        const auto activeRows = ju::Rectangle<int>(0, drumHeaderHeight, drumEditor.gridRight(),
                                                    drumEditor.rowBottom() - drumHeaderHeight);
        {
            const ju::Graphics::ScopedSaveState rows(g);
            g.reduceClipRegion(activeRows);
            for (int i = drumFirstLane, y = drumHeaderHeight;
                 i < lanes.size() && y < drumEditor.rowBottom(); ++i, y += drumRowHeight)
            {
                if (lanes[i]->itemID == drumLaneID)
                {
                    g.setColour(ju::Colour(0xff35485a));
                    g.fillRect(0, y, drumNameWidth, drumRowHeight);
                }
                g.setColour(ju::Colours::white);
                g.setFont(ju::FontOptions(14.0f));
                g.drawFittedText(lanes[i]->getName(), { 8, y, drumNameWidth - 12, drumRowHeight },
                                 ju::Justification::centredLeft, 1);
                paintDrumGrid(g, *clip, pattern, *lanes[i], y, drumRowHeight, trackColour(*lanes[i]));
            }
        }
        paintDrumVelocity(g, *clip, pattern);
        paintDrumRuler(g, *clip);
        if (drumPasteStep && !lanes.isEmpty())
            forDrumCells(*clip, pattern, *lanes.getFirst(), 32, 5, [&](const DrumCell& cell) {
                if (cell.step.index == *drumPasteStep)
                {
                    g.setColour(ju::Colour(0xffacc3d8));
                    g.fillRect(cell.bounds.getX(), cell.bounds.getY(), ju::jmin(7, cell.bounds.getWidth()), 4);
                }
            });
        if (!drumEditor.velocityPreview.empty())
        {
            const auto [low, high] = std::minmax_element(drumEditor.velocityPreview.begin(), drumEditor.velocityPreview.end(),
                [](const auto& a, const auto& b) { return a.velocity < b.velocity; });
            const auto text = low->velocity == high->velocity ? ju::String(low->velocity)
                : ju::String(low->velocity) + ju::String::fromUTF8("–") + ju::String(high->velocity);
            const auto point = drumEditor.velocityAnchor;
            const auto feedbackY = point.y >= 59 ? point.y - 27 : point.y + 6;
            const auto bounds = ju::Rectangle<int>(point.x + 6, feedbackY, 74, 21)
                .constrainedWithin(drumEditor.getLocalBounds().withTrimmedTop(32));
            g.setColour(ju::Colour(0xff141b24));
            g.fillRoundedRectangle(bounds.toFloat(), 4.0f);
            g.setColour(ju::Colours::white);
            g.drawText(text, bounds, ju::Justification::centred);
        }
        if (!drumSelectionBox.isEmpty())
        {
            g.setColour(ju::Colours::white.withAlpha(0.2f));
            g.fillRect(drumSelectionBox);
            g.setColour(ju::Colours::white);
            g.drawRect(drumSelectionBox);
        }
        g.setColour(drumGridHasFocus() ? ju::Colours::white : ju::Colours::grey);
        g.drawRect(drumEditor.getLocalBounds().withTrimmedTop(32), 1);
    }

    std::optional<DrumCell> drumCellAt(ju::Point<int> point)
    {
        auto* clip = selectedDrumPattern();
        if (!clip || point.x < drumNameWidth || point.x >= drumEditor.gridRight()
            || point.y < drumHeaderHeight || point.y >= drumEditor.rowBottom())
            return {};
        const auto row = (point.y - drumHeaderHeight) / drumRowHeight;
        auto* lane = drumEditorLanes()[drumFirstLane + row];
        if (!lane)
            return {};
        auto editor = makeDrumEditor(*clip);
        const DrumPattern pattern(*clip, editor);
        std::optional<DrumCell> result;
        forDrumCells(*clip, pattern, *lane, drumHeaderHeight + row * drumRowHeight, drumRowHeight,
                     [&](const DrumCell& cell) {
            if (cell.bounds.contains(point))
                result = cell;
        });
        return result;
    }

    void refreshDrumPopup()
    {
        auto* clip = selectedDrumPattern();
        if (!clip || !drumPopupStep)
            return closeDrumPopup();
        auto editor = makeDrumEditor(*clip);
        const DrumPattern pattern(*clip, editor);
        const auto& hits = pattern.hits(*drumPopupStep);
        if (!hits.empty())
            drumPopupVelocity = hits.front().velocity;
        for (size_t i = 0; i < drumSubdivisionButtons.size(); ++i)
        {
            const auto on = std::any_of(hits.begin(), hits.end(), [&](const auto& hit) {
                return pattern.slot(*drumPopupStep, hit.start) == static_cast<int>(i);
            });
            drumSubdivisionButtons[i].setToggleState(on, ju::dontSendNotification);
            drumSubdivisionButtons[i].setEnabled(pattern.start(*drumPopupStep, static_cast<int>(i))
                + MidiNoteEditor::minimumLength <= pattern.range.getEnd() + 1.0e-8);
        }
    }

    void openDrumPopup(const DrumCell& cell)
    {
        auto* clip = selectedDrumPattern();
        if (!clip)
            return;
        auto editor = makeDrumEditor(*clip);
        const DrumPattern pattern(*clip, editor);
        if (pattern.hits(cell.step).empty())
            return;
        drumPopupStep = cell.step;
        drumPopup.setBounds(ju::jlimit(drumNameWidth, ju::jmax(drumNameWidth, drumEditor.getWidth() - 112), cell.bounds.getX()),
                            ju::jmax(0, cell.bounds.getY() - 30), 112, 30);
        drumPopup.setVisible(true);
        drumPopup.toFront(false);
        refreshDrumPopup();
    }

    void setDrumPastePosition(int x)
    {
        auto* clip = selectedDrumPattern();
        if (!clip || x < drumNameWidth || x >= drumEditor.gridRight())
            return;
        auto model = makeDrumEditor(*clip);
        const DrumPattern pattern(*clip, model);
        const auto absolute = edit->tempoSequence.toBeats(te::TimePosition::fromSeconds(drumTimeAt(x)));
        auto source = (absolute - clip->getContentStartBeat()).inBeats();
        if (clip->isLooping() && pattern.range.getLength() > 0.0)
            source = pattern.range.getStart() + std::fmod(std::max(0.0, source), pattern.range.getLength());
        const auto index = pattern.indexAt(source);
        if (ju::isPositiveAndBelow(index, pattern.count()))
            drumPasteStep = index;
    }

    void resetDrumGesture()
    {
        drumAnchor.reset();
        drumSelectionBox = {};
        drumEditor.pressedStep.reset();
        drumEditor.subdivisionCell.reset();
        drumEditor.velocityFromLane = false;
        drumEditor.velocityStep.reset();
        drumEditor.velocityTarget = {};
        drumEditor.velocityBox = false;
        drumEditor.velocityOriginals.clear();
        drumEditor.velocityPreview.clear();
        drumEditor.movePreview.clear();
        drumEditor.moveSources.clear();
        drumEditor.moveDestinations.clear();
        drumEditor.displaced.clear();
        drumEditor.drawPreview.clear();
        drumEditor.selectionOnly = false;
        drumEditor.rightPress = drumEditor.dragged = false;
    }

    void drumMouseDown(const ju::MouseEvent& event)
    {
        resetDrumGesture();
        auto* clip = selectedDrumPattern();
        if (!clip)
            return;
        const auto point = event.getPosition();
        const auto right = event.mods.isRightButtonDown();
        drumEditor.rightPress = right;
        drumEditor.selecting = drumEditor.mode.getToggleState();
        const auto cell = drumCellAt(point);
        const bool multiple = !right && event.getNumberOfClicks() > 1;
        const bool matchingClick = multiple && cell && drumEditor.pendingClick
            && drumEditor.pendingClick->step == cell->step;
        const bool originallyOccupied = matchingClick && !drumEditor.pendingClick->hits.empty();
        if (matchingClick)
            drumEditor.cancelClick();
        else
            drumEditor.timerCallback();
        auto model = makeDrumEditor(*clip);
        const DrumPattern pattern(*clip, model);
        drumEditor.velocityFromLane = point.y >= drumEditor.rowBottom() && point.y < drumEditor.velocityBottom();
        const auto laneHit = drumEditor.velocityFromLane ? drumVelocityAt(point, *clip, pattern) : std::nullopt;
        const auto hit = laneHit ? laneHit
            : cell && !pattern.hits(cell->step).empty() ? std::optional{cell->step} : std::nullopt;
        const bool grid = point.x >= drumNameWidth && point.x < drumEditor.gridRight()
            && point.y >= drumHeaderHeight && point.y < drumEditor.velocityBottom();
        if (right && !hit)
            return;

        closeDrumPopup();
        focusDrumEditor();
        drumEditor.selectionOnly = !canEditFamily(*clip);
        drumEditor.selecting |= drumEditor.selectionOnly;
        if (right)
        {
            drumEditor.pressedStep = hit;
            drumAnchor = point;
            if (!drumEditor.selectionOnly)
                beginDrumVelocity(*hit, pattern);
            return;
        }
        if (point.y >= 32 && point.y < drumHeaderHeight)
        {
            setDrumPastePosition(point.x);
            updateControls();
            return;
        }
        if (point.y >= drumHeaderHeight && point.y < drumEditor.rowBottom())
            if (auto* lane = drumEditorLanes()[drumFirstLane + (point.y - drumHeaderHeight) / drumRowHeight])
                drumLaneID = lane->itemID;
        if (!drumEditor.selectionOnly && cell && multiple && (matchingClick || drumEditor.selecting))
        {
            if (hit && (!matchingClick || originallyOccupied))
            {
                drumAnchor = point;
                drumEditor.subdivisionCell = cell;
            }
            return;
        }
        drumEditor.velocityBox = grid && point.y >= drumEditor.rowBottom() && !laneHit;
        if (!cell && !laneHit && !drumEditor.velocityBox)
            return;
        drumAnchor = point;
        drumEditor.pressedStep = hit;
        if (cell)
            drumPasteStep = cell->step.index;
        if (hit && !laneHit && !drumSteps.contains(*hit))
            drumSteps = { *hit };
        if (!hit)
            drumSteps.clear();
        if (drumEditor.selectionOnly)
        {
            if (laneHit)
                drumSteps = { *laneHit };
        }
        else if (laneHit)
            beginDrumVelocity(*laneHit, pattern);
        else if (hit)
            drumEditor.moveSources = drumSteps;
        updateControls();
    }

    void previewDrumMove(ju::Point<int> point, te::MidiClip& clip, const DrumPattern& pattern, const MidiNoteEditor& model)
    {
        drumEditor.movePreview.clear();
        drumEditor.moveDestinations.clear();
        drumEditor.displaced.clear();
        if (drumEditor.moveSources != drumSteps)
            return;
        const auto tracks = drumEditorLanes();
        std::vector<int> pitches;
        for (auto* lane : tracks)
        {
            auto* sampler = drumMaster::sampler(*lane);
            pitches.push_back(sampler ? static_cast<int>(sampler->state.getChildWithName(drumMaster::laneType)
                .getProperty(drumMaster::noteProperty, -1)) : -1);
        }
        const auto rowFor = [&](int pitch) {
            const auto it = std::find(pitches.begin(), pitches.end(), pitch);
            return it == pitches.end() || std::find(std::next(it), pitches.end(), pitch) != pitches.end()
                ? -1 : static_cast<int>(it - pitches.begin());
        };
        auto dRow = (std::max(drumHeaderHeight, point.y) - drumHeaderHeight) / drumRowHeight
            - (drumAnchor->y - drumHeaderHeight) / drumRowHeight;
        const auto quarter = [&](int x) {
            return DrumPattern::quarterAtTime(clip.edit.tempoSequence, te::TimePosition::fromSeconds(drumTimeAt(x)));
        };
        auto dStep = ju::roundToInt((quarter(point.x) - quarter(drumAnchor->x)) / DrumPattern::step);
        const auto endQuarter = pattern.quarterForSource(pattern.range.getEnd());
        for (auto source : drumSteps)
        {
            const auto& hits = pattern.hits(source);
            if (hits.empty())
                return;
            const auto row = rowFor(source.pitch);
            if (row < 0)
                dRow = 0;
            else
                dRow = std::clamp(dRow, -row, static_cast<int>(pitches.size()) - 1 - row);
            dStep = std::clamp(dStep, -source.index, pattern.count() - 1 - source.index);
            for (const auto& hit : hits)
            {
                const auto available = (endQuarter - pattern.quarterForSource(hit.end())) / DrumPattern::step;
                dStep = std::min(dStep, std::max(0, static_cast<int>(std::floor(available + 1.0e-8))));
            }
        }
        if (dRow == 0 && dStep == 0)
            return;

        std::vector<GridNote> changes;
        std::vector<ju::ValueTree> displaced;
        std::set<DrumStep> destinations;
        for (auto source : drumSteps)
        {
            const auto row = rowFor(source.pitch);
            const auto pitch = dRow == 0 || row < 0 ? source.pitch : pitches[row + dRow];
            const DrumStep target { pitch, source.index + dStep };
            if (pitch < 0 || (dRow != 0 && (row < 0 || rowFor(pitch) < 0))
                || !destinations.insert(target).second)
                return;
            if (!drumSteps.contains(target))
                for (const auto& hit : pattern.hits(target))
                    displaced.push_back(hit.id);
            for (auto note : pattern.hits(source))
            {
                if (dStep != 0)
                {
                    const auto shift = dStep * DrumPattern::step;
                    const auto end = pattern.sourceAtQuarter(pattern.quarterForSource(note.end()) + shift);
                    note.start = pattern.sourceAtQuarter(pattern.quarterForSource(note.start) + shift);
                    note.length = end - note.start;
                }
                note.pitch = pitch;
                if (!model.valid(note))
                    return;
                changes.push_back(note);
            }
        }
        drumEditor.movePreview = std::move(changes);
        drumEditor.moveDestinations = std::move(destinations);
        drumEditor.displaced = std::move(displaced);
    }

    void drumDrag(ju::Point<int> point)
    {
        auto* clip = selectedDrumPattern();
        if (!clip || !drumAnchor || (!drumEditor.selectionOnly && !canEditFamily(*clip)) || drumEditor.subdivisionCell)
            return;
        if (drumEditor.velocityStep)
        {
            previewDrumVelocity(point);
            return;
        }
        if (drumEditor.rightPress)
            return;
        auto model = makeDrumEditor(*clip);
        const DrumPattern pattern(*clip, model);
        if (drumEditor.velocityBox)
        {
            const auto bottom = drumEditor.velocityBottom();
            drumSelectionBox = ju::Rectangle<int>(*drumAnchor, point).expanded(1).getIntersection(
                { drumNameWidth, drumEditor.rowBottom(), drumEditor.gridRight() - drumNameWidth, NoteGrid::lane });
            drumSteps.clear();
            for (auto* lane : drumEditorLanes())
                forDrumCells(*clip, pattern, *lane, drumEditor.rowBottom(), NoteGrid::lane, [&](const DrumCell& cell) {
                    const auto& hits = pattern.hits(cell.step);
                    if (!hits.empty())
                    {
                        const auto x = cell.bounds.getCentreX();
                        const auto y = drumVelocityY(hits.front().velocity);
                        if (drumSelectionBox.intersects(ju::Rectangle<int>{ x - 3, y - 2, 7, 4 })
                            || drumSelectionBox.intersects(ju::Rectangle<int>{ x, y, 1, bottom - 3 - y }))
                            drumSteps.insert(cell.step);
                    }
                });
        }
        else if (drumEditor.pressedStep && !drumEditor.selectionOnly)
            previewDrumMove(point, *clip, pattern, model);
        else if (!drumEditor.selecting)
        {
            drumEditor.drawPreview.clear();
            const auto start = drumCellAt(*drumAnchor);
            const auto end = drumCellAt({ point.x, drumAnchor->y });
            if (start && end)
                for (int i = std::min(start->step.index, end->step.index); i <= std::max(start->step.index, end->step.index); ++i)
                {
                    const DrumStep step { start->step.pitch, i };
                    if (pattern.hits(step).empty())
                        drumEditor.drawPreview.insert(step);
                }
        }
        else
        {
            drumSelectionBox = ju::Rectangle<int>(*drumAnchor, point).expanded(1)
                .getIntersection({drumNameWidth, drumHeaderHeight, drumEditor.gridRight() - drumNameWidth,
                    drumEditor.rowBottom() - drumHeaderHeight});
            drumSteps.clear();
            const auto tracks = drumEditorLanes();
            for (int row = drumFirstLane, y = drumHeaderHeight; row < tracks.size() && y < drumEditor.rowBottom(); y += drumRowHeight, ++row)
                forDrumCells(*clip, pattern, *tracks[row], y, drumRowHeight, [&](const DrumCell& cell) {
                    if (cell.bounds.intersects(drumSelectionBox) && !pattern.hits(cell.step).empty())
                        drumSteps.insert(cell.step);
                });
        }
        drumEditor.repaint();
    }

    void commitDrumClick(const DrumEditorSurface::PendingClick& click)
    {
        auto* clip = selectedDrumPattern();
        if (!clip || clip->itemID != click.pattern || !drumGridHasFocus() || !canEditFamily(*clip))
            return;
        auto model = makeDrumEditor(*clip);
        DrumPattern pattern(*clip, model);
        if (pattern.hits(click.step) != click.hits)
            return;
        if (click.hits.empty())
        {
            const auto start = pattern.start(click.step);
            const auto end = std::min(pattern.range.getEnd(), pattern.start(click.step, 4));
            if (!model.insert({ { {}, start, end - start, click.step.pitch, drumRememberedVelocity } },
                              "Draw drum hit").empty())
                drumSteps = { click.step };
        }
        else if (pattern.toggle(click.step))
            drumSteps.erase(click.step);
        updateControls();
    }

    void drumMouseUp(const ju::MouseEvent& event)
    {
        if (drumAnchor && drumEditor.selectionOnly)
        {
            if (drumEditor.dragged || event.getDistanceFromDragStart() >= 4)
                drumDrag(event.getPosition());
            else if (const auto hit = drumEditor.pressedStep)
            {
                if (!drumEditor.rightPress)
                    drumSteps = { *hit };
                else if (drumSteps.erase(*hit) == 0)
                    drumSteps.insert(*hit);
            }
        }
        else if (auto* clip = selectedDrumPattern(); clip && drumAnchor && canEditFamily(*clip))
        {
            auto model = makeDrumEditor(*clip);
            DrumPattern pattern(*clip, model);
            const auto dragged = drumEditor.dragged || event.getDistanceFromDragStart() >= 4;
            if (const auto cell = drumEditor.subdivisionCell)
            {
                if (!dragged)
                    openDrumPopup(*cell);
            }
            else if (dragged)
            {
                drumDrag(event.getPosition());
                if (!drumEditor.velocityPreview.empty())
                {
                    const auto target = std::find_if(drumEditor.velocityPreview.begin(), drumEditor.velocityPreview.end(),
                        [&](const auto& note) { return note.id == drumEditor.velocityTarget; });
                    if (model.change(drumEditor.velocityPreview, "Change drum velocity") && target != drumEditor.velocityPreview.end())
                        drumRememberedVelocity = target->velocity;
                }
                else if (!drumEditor.movePreview.empty()
                    && model.change(drumEditor.movePreview, "Move drum hits", {}, drumEditor.displaced))
                    drumSteps = drumEditor.moveDestinations;
            }
            else if (drumEditor.rightPress)
            {
                if (const auto step = drumEditor.pressedStep; step && drumSteps.erase(*step) == 0)
                    drumSteps.insert(*step);
            }
            else if (!drumEditor.selecting && !drumEditor.velocityFromLane)
            {
                if (const auto cell = drumCellAt(*drumAnchor))
                    drumEditor.queueClick(cell->step, pattern.hits(cell->step));
            }
            else if (drumEditor.pressedStep
                && (!drumEditor.velocityFromLane || event.getNumberOfClicks() == 1))
                drumSteps = { *drumEditor.pressedStep };

            if (!drumEditor.drawPreview.empty())
            {
                std::vector<GridNote> additions;
                for (const auto cell : drumEditor.drawPreview)
                {
                    const auto start = pattern.start(cell);
                    const auto end = std::min(pattern.range.getEnd(), pattern.start(cell, 4));
                    additions.push_back({ {}, start, end - start, cell.pitch, drumRememberedVelocity });
                }
                if (!model.insert(additions, "Draw drum hits").empty())
                    drumSteps = drumEditor.drawPreview;
            }
        }
        resetDrumGesture();
        updateControls();
    }
