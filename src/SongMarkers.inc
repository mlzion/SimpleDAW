// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

    inline static const ju::Identifier songMarkersType { "SIMPLEDAW_SONG_MARKERS" };
    inline static const ju::Identifier songMarkerType { "SIMPLEDAW_SONG_MARKER" };

    ju::ValueTree songMarkers() const
    {
        return edit ? edit->state.getChildWithName(songMarkersType) : ju::ValueTree{};
    }

    static te::TimePosition markerPosition(const ju::ValueTree& marker)
    {
        return te::TimePosition::fromSeconds(static_cast<double>(marker.getProperty("position", 0.0)));
    }

    te::TimePosition snappedMarkerPosition(double seconds) const
    {
        const auto limit = te::Edit::getMaximumEditEnd().inSeconds();
        seconds = ju::jlimit(0.0, limit, seconds);
        return timelineSnap() > snapOff ? snapRulerPosition(seconds, false)
                                       : te::TimePosition::fromSeconds(seconds);
    }

    ju::ValueTree addSongMarker(te::TimePosition position, const ju::String& designation, ju::Colour colour, int section)
    {
        if (!canEditMetadata())
            return {};
        auto& undo = edit->getUndoManager();
        auto marker = ju::ValueTree(songMarkerType);
        marker.setProperty("position", position.inSeconds(), nullptr);
        marker.setProperty("designation", designation, nullptr);
        marker.setProperty("colour", colour.toString(), nullptr);
        marker.setProperty("section", section, nullptr);

        undo.beginNewTransaction("Create song marker");
        auto markers = edit->state.getOrCreateChildWithName(songMarkersType, &undo);
        markers.appendChild(marker, &undo);
        undo.beginNewTransaction();
        edit->markAsChanged();
        updateControls();
        return marker;
    }

    void moveSongMarker(ju::ValueTree marker, te::TimePosition position)
    {
        if (!canEditMetadata() || !marker.isValid() || marker.getParent() != songMarkers() || markerPosition(marker) == position)
            return;
        auto& undo = edit->getUndoManager();
        undo.beginNewTransaction("Move song marker");
        marker.setProperty("position", position.inSeconds(), &undo);
        undo.beginNewTransaction();
        edit->markAsChanged();
        updateControls();
    }

    void editSongMarker(ju::ValueTree marker, const ju::String& designation, ju::Colour colour)
    {
        if (!canEditMetadata() || !marker.isValid() || marker.getParent() != songMarkers())
            return;
        auto& undo = edit->getUndoManager();
        undo.beginNewTransaction("Edit song marker");
        marker.setProperty("designation", designation, &undo);
        marker.setProperty("colour", colour.toString(), &undo);
        undo.beginNewTransaction();
        edit->markAsChanged();
        updateControls();
    }

    void deleteSongMarker(ju::ValueTree marker)
    {
        auto markers = songMarkers();
        if (!canEditMetadata() || !marker.isValid() || marker.getParent() != markers)
            return;
        auto& undo = edit->getUndoManager();
        undo.beginNewTransaction("Delete song marker");
        markers.removeChild(marker, &undo);
        undo.beginNewTransaction();
        edit->markAsChanged();
        updateControls();
    }

    static ju::String markerPrefix(int section)
    {
        constexpr const char* prefixes[] { "I", "V", "C", "B", "S", "O", "M" };
        return prefixes[static_cast<size_t>(ju::jlimit(0, 6, section - 1))];
    }

    int nextMarkerNumber(int section) const
    {
        const auto prefix = markerPrefix(section);
        std::set<int> used;
        for (const auto& marker : songMarkers())
        {
            const auto designation = marker["designation"].toString();
            const auto suffix = designation.substring(prefix.length());
            if (designation.startsWithIgnoreCase(prefix) && suffix.isNotEmpty() && suffix.containsOnly("0123456789"))
                used.insert(suffix.getIntValue());
        }
        int next = 1;
        while (used.contains(next))
            ++next;
        return next;
    }

    void showSongMarkerDialog(te::TimePosition position, ju::ValueTree marker = {})
    {
        if (!canEditMetadata())
            return;
        const auto originalProject = edit->state;
        const bool creating = !marker.isValid();
        const auto safe = ju::Component::SafePointer<MainGui>(this);
        const std::array<ju::Colour, 7> colours {
            ju::Colour(0xff53a8d9), ju::Colour(0xff57b980), ju::Colour(0xffe0aa49), ju::Colour(0xffab8cd7),
            ju::Colour(0xffde827e), ju::Colour(0xff6dc6c2), ju::Colour(0xffc7ccd0)
        };

        ju::AlertWindow dialog(creating ? "Create song marker" : "Edit song marker", {},
                               ju::MessageBoxIconType::NoIcon, this);
        if (creating)
        {
            dialog.addComboBox("section", { "Intro", "Verse", "Chorus", "Bridge", "Solo", "Outro", "Custom" }, "Section");
            dialog.addTextEditor("number", {}, "Section number");
        }
        dialog.addTextEditor("designation", creating ? ju::String{} : marker["designation"].toString(), "Designation");
        dialog.addComboBox("colour", { "Blue", "Green", "Gold", "Purple", "Coral", "Teal", "Silver" }, "Colour");
        dialog.addButton(creating ? "Create" : "Apply", 1, ju::KeyPress(ju::KeyPress::returnKey));
        dialog.addButton("Cancel", 0, ju::KeyPress(ju::KeyPress::escapeKey));

        auto& colour = *dialog.getComboBoxComponent("colour");
        if (creating)
        {
            auto& section = *dialog.getComboBoxComponent("section");
            auto& number = *dialog.getTextEditor("number");
            auto& designation = *dialog.getTextEditor("designation");
            number.setInputRestrictions(6, "0123456789");
            section.onChange = [&] {
                const int type = section.getSelectedId();
                number.setText(ju::String(nextMarkerNumber(type)), false);
                designation.setTextToShowWhenEmpty(markerPrefix(type) + number.getText(), ju::Colours::grey);
                colour.setSelectedId(type, ju::dontSendNotification);
            };
            number.onTextChange = [&section, &number, &designation] {
                designation.setTextToShowWhenEmpty(markerPrefix(section.getSelectedId()) + number.getText(), ju::Colours::grey);
            };
            section.setSelectedId(7, ju::dontSendNotification);
            section.onChange();
        }
        else
        {
            const auto existing = ju::Colour::fromString(marker["colour"].toString());
            const auto found = std::find(colours.begin(), colours.end(), existing);
            colour.setSelectedId(found == colours.end() ? 0 : static_cast<int>(found - colours.begin()) + 1,
                                 ju::dontSendNotification);
        }

        dialog.getTextEditor("designation")->setInputRestrictions(8,
            "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789");
        if (dialog.runModalLoop() != 1 || !safe || !safe->canEditMetadata() || safe->edit->state != originalProject)
            return;

        auto designation = dialog.getTextEditorContents("designation").trim();
        const int index = colour.getSelectedId() - 1;
        const auto selectedColour = index >= 0 ? colours[static_cast<size_t>(index)]
                                               : ju::Colour::fromString(marker["colour"].toString());
        if (creating)
        {
            const int section = dialog.getComboBoxComponent("section")->getSelectedId();
            const int number = dialog.getTextEditorContents("number").getIntValue();
            if (designation.isEmpty())
                designation = markerPrefix(section) + ju::String(number > 0 ? number : nextMarkerNumber(section));
            addSongMarker(position, designation, selectedColour, section);
        }
        else if (designation.isNotEmpty())
        {
            editSongMarker(marker, designation, selectedColour);
        }
    }

    struct SongMarkerRow final : ju::Component, private ju::Timer
    {
        explicit SongMarkerRow(MainGui& gui) : owner(gui) { setTitle("Song markers"); }

        struct Flag
        {
            ju::ValueTree marker;
            int anchor;
            ju::Rectangle<int> badge;
        };

        std::vector<Flag> flags() const
        {
            std::vector<Flag> visible;
            for (const auto& marker : owner.songMarkers())
            {
                const auto time = marker == pressed && preview ? *preview : markerPosition(marker);
                const int anchor = owner.timeX(time);
                if (anchor >= owner.timelineLeft() && anchor < getWidth())
                    visible.push_back({ marker, anchor, {} });
            }
            if (visible.empty())
                return visible;
            std::stable_sort(visible.begin(), visible.end(), [](const Flag& a, const Flag& b) { return a.anchor < b.anchor; });

            const int width = ju::jlimit(1, 38, (getWidth() - owner.timelineLeft()) / static_cast<int>(visible.size()));
            int next = owner.timelineLeft();
            for (auto& flag : visible)
            {
                flag.badge = { std::max(next, flag.anchor + 2), 1, width - (width > 3 ? 1 : 0), 14 };
                next = flag.badge.getX() + width;
            }
            // Pack the labels back from the right edge. Their stems keep the true time coordinates.
            next = getWidth();
            for (auto it = visible.rbegin(); it != visible.rend(); ++it)
            {
                it->badge.setX(ju::jmax(owner.timelineLeft(), ju::jmin(it->badge.getX(), next - width)));
                next = it->badge.getX();
            }
            return visible;
        }

        ju::ValueTree markerAt(ju::Point<int> point) const
        {
            const auto visible = flags();
            for (auto it = visible.rbegin(); it != visible.rend(); ++it)
                if (it->badge.contains(point) || (point.y >= 15 && std::abs(point.x - it->anchor) <= 2))
                    return it->marker;
            return {};
        }

        void paint(ju::Graphics& g) override
        {
            g.fillAll(ju::Colour(0xff333333));
            g.setColour(ju::Colours::lightgrey);
            g.setFont(ju::FontOptions(12.0f, ju::Font::bold));
            if (!owner.panels.mixerOpen)
                g.drawText("MARKERS", 10, 0, headerWidth - 10, getHeight(), ju::Justification::centredLeft);
            if (!g.reduceClipRegion(getLocalBounds().withTrimmedLeft(owner.timelineLeft())))
                return;
            for (const auto& flag : flags())
            {
                const auto colour = ju::Colour::fromString(flag.marker["colour"].toString());
                g.setColour(colour);
                g.drawVerticalLine(flag.anchor, 15.0f, static_cast<float>(getHeight()));
                g.drawLine(static_cast<float>(flag.anchor), 16.0f,
                           static_cast<float>(flag.badge.getX()), 14.0f);
                g.fillRoundedRectangle(flag.badge.toFloat(), 2.0f);
                g.setColour(colour.contrasting());
                g.drawFittedText(flag.marker["designation"].toString(), flag.badge.reduced(1, 0),
                                 ju::Justification::centred, 1, 0.6f);
            }
        }

        void mouseDown(const ju::MouseEvent& event) override
        {
            pressed = {};
            preview.reset();
            if (!owner.edit || event.x < owner.timelineLeft())
                return;
            pressed = markerAt(event.getPosition());
            if (event.mods.isRightButtonDown())
            {
                if (pressed.isValid())
                    owner.deleteSongMarker(pressed);
                cancel();
            }
            else if (event.getNumberOfClicks() > 1 && pressed.isValid() && pressed == pendingNavigation)
            {
                stopTimer();
                pendingNavigation = {};
            }
        }

        void mouseDrag(const ju::MouseEvent& event) override
        {
            if (owner.canEditMetadata() && pressed.isValid() && (preview || event.getDistanceFromDragStart() >= 4))
            {
                preview = owner.snappedMarkerPosition(markerPosition(pressed).inSeconds()
                           + event.getDistanceFromDragStartX() / owner.pixelsPerSecond);
                repaint();
            }
        }

        void mouseUp(const ju::MouseEvent& event) override
        {
            const auto marker = std::exchange(pressed, ju::ValueTree{});
            const auto destination = std::exchange(preview, std::nullopt);
            if (!owner.edit || !event.mods.isLeftButtonDown())
                return;
            if (destination && marker.isValid())
            {
                owner.moveSongMarker(marker, *destination);
                repaint();
            }
            else if (event.getNumberOfClicks() == 1 && event.getDistanceFromDragStart() < 4 && event.x >= owner.timelineLeft())
            {
                if (marker.isValid())
                {
                    pendingNavigation = marker;
                    startTimer(ju::MouseEvent::getDoubleClickTimeout());
                }
                else if (event.getMouseDownPosition().x >= owner.timelineLeft())
                    owner.showSongMarkerDialog(owner.snappedMarkerPosition(owner.timeAt(event.x)));
            }
        }

        void mouseDoubleClick(const ju::MouseEvent& event) override
        {
            if (event.mods.isLeftButtonDown())
                if (auto marker = markerAt(event.getPosition()); marker.isValid())
                {
                    cancel();
                    owner.showSongMarkerDialog(markerPosition(marker), marker);
                }
        }

        void mouseWheelMove(const ju::MouseEvent& event, const ju::MouseWheelDetails& wheel) override
        {
            if (auto* parent = getParentComponent())
                parent->mouseWheelMove(event.getEventRelativeTo(parent), wheel);
        }

        void cancel()
        {
            stopTimer();
            pressed = {};
            preview.reset();
            pendingNavigation = {};
        }

    private:
        void timerCallback() override
        {
            stopTimer();
            const auto marker = std::exchange(pendingNavigation, ju::ValueTree{});
            if (marker.isValid() && marker.getParent() == owner.songMarkers())
                owner.seek(markerPosition(marker).inSeconds(), false);
        }

        MainGui& owner;
        ju::ValueTree pressed, pendingNavigation;
        std::optional<te::TimePosition> preview;
    };
