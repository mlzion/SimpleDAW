// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

    struct MixerStrip final : ju::Component
    {
        static constexpr int width = 106;
        enum Kind { track, master, unavailable };

        explicit MixerStrip(Kind kindIn, te::EditItemID trackID = {})
            : kind(kindIn), id(trackID)
        {
            for (auto* slider : { &volume, &pan })
            {
                slider->setScrollWheelEnabled(false);
                slider->setTextBoxStyle(ju::Slider::NoTextBox, true, 0, 0);
                addAndMakeVisible(*slider);
            }
            volume.setName("Mixer volume");
            volume.setSliderStyle(ju::Slider::LinearVertical);
            volume.setRange(-60.0, 6.0, 0.1);
            volume.setSkewFactorFromMidPoint(-12.0);
            volume.setValue(0.0, ju::dontSendNotification);
            pan.setName("Mixer pan");
            pan.setSliderStyle(ju::Slider::RotaryHorizontalVerticalDrag);
            pan.setRange(-1.0, 1.0);

            if (kind == track)
            {
                constexpr const char* names[] { "Mute", "Solo", "Arm", "Monitor" };
                for (size_t i = 0; i < controls.size(); ++i)
                {
                    controls[i].setButtonText(names[i]);
                    addAndMakeVisible(controls[i]);
                }
            }
            volume.setVisible(kind != unavailable);
            pan.setVisible(kind != unavailable);
            setEnabled(false);
            setInterceptsMouseClicks(false, false);
        }

        void resized() override
        {
            auto bounds = getLocalBounds().reduced(5);
            bounds.removeFromTop(34);
            if (kind == track)
            {
                for (size_t i = 0; i < controls.size(); i += 2)
                {
                    auto row = bounds.removeFromBottom(19);
                    controls[i].setBounds(row.removeFromLeft(row.getWidth() / 2).reduced(1));
                    controls[i + 1].setBounds(row.reduced(1));
                }
            }
            pan.setBounds(bounds.removeFromBottom(23));
            volume.setBounds(bounds);
        }

        void paint(ju::Graphics& g) override
        {
            g.fillAll(ju::Colour(0xff25282c));
            g.setColour(ju::Colour(0xff101113));
            g.fillRect(getWidth() - 1, 0, 1, getHeight());
            g.setColour(colour);
            g.fillRect(0, 0, getWidth(), 4);
            g.setColour(ju::Colours::white);
            g.setFont(14.0f);
            g.drawFittedText(name, 5, 6, getWidth() - 10, 17, ju::Justification::centredLeft, 1);
            g.setFont(11.0f);
            g.setColour(ju::Colours::lightgrey);
            g.drawFittedText(detail, 5, 23, getWidth() - 10, 14, ju::Justification::centredLeft, 1);
        }

        void setIdentity(const ju::String& nextName, const ju::String& nextDetail, ju::Colour nextColour)
        {
            if (name == nextName && detail == nextDetail && colour == nextColour)
                return;
            name = nextName;
            detail = nextDetail;
            colour = nextColour;
            setTitle(name);
            setDescription(detail);
            repaint();
        }

        const Kind kind;
        const te::EditItemID id;
        ju::Slider volume, pan;
        std::array<ju::TextButton, 4> controls;
        ju::String name, detail;
        ju::Colour colour { 0xff666b73 };
    };

    void initializeMixer()
    {
        addChildComponent(mixerPanel);
        mixerPanel.setName("Mixer workspace");
        mixerPanel.addAndMakeVisible(mixerViewport);
        mixerViewport.setViewedComponent(&mixerTracks, false);
        mixerViewport.setScrollBarsShown(false, true);
        mixerPanel.addAndMakeVisible(mixerHeight);
        mixerHeight.setTooltip("Toggle mixer height");
        mixerHeight.setWantsKeyboardFocus(false);
        mixerHeight.onClick = [this] {
            panels.tallMixer = !panels.tallMixer;
            saveLayout();
        };
        mixerFX1.setIdentity("FX1", "Unavailable", ju::Colour(0xff666b73));
        mixerFX2.setIdentity("FX2", "Unavailable", ju::Colour(0xff666b73));
        mixerMaster.setIdentity("Master", "Output", ju::Colour(0xff666b73));
        for (auto* pinned : { &mixerFX1, &mixerFX2, &mixerMaster })
            mixerPanel.addAndMakeVisible(*pinned);
    }

    void setMixerOpen(bool open)
    {
        if (panels.mixerOpen == open)
            return;
        panels.mixerOpen = open;
        if (open)
        {
            auto* focused = ju::Component::getCurrentlyFocusedComponent();
            if (focused && (focused == &inspector || inspector.isParentOf(focused)
                            || editingPanelArea.isParentOf(focused)))
                mixerPreviousFocus = focused;
            for (auto* editor : { static_cast<ju::Component*>(&effectsEditor),
                                  static_cast<ju::Component*>(&pianoRoll),
                                  static_cast<ju::Component*>(&drumEditor) })
                editorAnimator.cancelAnimation(editor, true);
            slideEditorOut({});
        }
        saveLayout();
        if (!open)
        {
            if (mixerPreviousFocus && mixerPreviousFocus->isShowing()
                && ju::Component::getCurrentlyFocusedComponent() == nullptr)
                mixerPreviousFocus->grabKeyboardFocus();
            mixerPreviousFocus = nullptr;
        }
    }

    void layoutMixer()
    {
        auto bounds = mixerPanel.getLocalBounds();
        auto header = bounds.removeFromTop(25);
        mixerHeight.setBounds(header.removeFromRight(64).reduced(2));
        for (auto* pinned : { &mixerMaster, &mixerFX2, &mixerFX1 })
            pinned->setBounds(bounds.removeFromRight(MixerStrip::width).withTrimmedBottom(mixerViewport.getScrollBarThickness()));
        mixerViewport.setBounds(bounds);
        mixerTracks.setSize(static_cast<int>(mixerStrips.size()) * MixerStrip::width,
                            ju::jmax(0, bounds.getHeight() - mixerViewport.getScrollBarThickness()));
        int x = 0;
        for (auto& strip : mixerStrips)
        {
            strip->setBounds(x, 0, MixerStrip::width, mixerTracks.getHeight());
            x += MixerStrip::width;
        }
    }

    void refreshMixer()
    {
        if (!panels.mixerOpen)
            return;

        const auto tracks = visibleTracks();
        size_t index = 0;
        bool changed = false;
        for (auto* track : tracks)
        {
            if (drumMaster::isLane(*track))
                continue;

            const auto position = mixerStrips.begin() + static_cast<std::ptrdiff_t>(index);
            const auto found = std::find_if(position, mixerStrips.end(),
                [track](const auto& strip) { return strip->id == track->itemID; });
            if (found == mixerStrips.end())
            {
                auto strip = std::make_unique<MixerStrip>(MixerStrip::track, track->itemID);
                mixerTracks.addAndMakeVisible(*strip);
                mixerStrips.insert(position, std::move(strip));
                changed = true;
            }
            else if (found != position)
            {
                std::rotate(position, found, found + 1);
                changed = true;
            }

            const ju::String detail = drumMaster::isMaster(*track) ? "Drum Master" : trackTypeName(trackType(*track));
            mixerStrips[index++]->setIdentity(track->getName(), detail, trackColour(*track));
        }
        if (index != mixerStrips.size())
        {
            mixerStrips.resize(index);
            changed = true;
        }
        if (changed)
            layoutMixer();
    }

    struct MixerViewport final : ju::Viewport
    {
        void mouseWheelMove(const ju::MouseEvent&, const ju::MouseWheelDetails& wheel) override
        {
            const auto delta = wheel.deltaX == 0 ? wheel.deltaY : wheel.deltaX;
            setViewPosition(getViewPositionX() - ju::roundToInt(delta * 240), 0);
        }
    };

    ju::Component mixerPanel, mixerTracks;
    MixerViewport mixerViewport;
    ju::TextButton mixerHeight;
    MixerStrip mixerFX1 { MixerStrip::unavailable }, mixerFX2 { MixerStrip::unavailable },
               mixerMaster { MixerStrip::master };
    std::vector<std::unique_ptr<MixerStrip>> mixerStrips;
    ju::Component::SafePointer<ju::Component> mixerPreviousFocus;
