// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

    struct MixerStrip final : ju::Component
    {
        static constexpr int width = 156;
        enum Kind { track, master, unavailable };

        enum Control { mute, solo };
        static constexpr float floorDb = -60.0f, ceilingDb = 6.0f;

        struct StripSlider final : ju::Slider
        {
            explicit StripSlider(MixerStrip& stripIn) : strip(stripIn) {}

            void mouseDown(const ju::MouseEvent& event) override
            {
                if (event.mods.isPopupMenu() || this == &strip.pan)
                    strip.mouseDown(event);
                if (!event.mods.isPopupMenu())
                    ju::Slider::mouseDown(event);
            }

            void mouseDoubleClick(const ju::MouseEvent& event) override
            {
                if (!event.mods.isPopupMenu())
                    ju::Slider::mouseDoubleClick(event);
            }

            void mouseWheelMove(const ju::MouseEvent& event, const ju::MouseWheelDetails& wheel) override
            {
                strip.mouseWheelMove(event, wheel);
            }

            MixerStrip& strip;
        };

        struct StripButton final : ju::TextButton
        {
            explicit StripButton(MixerStrip& stripIn) : strip(stripIn) {}

            void mouseDown(const ju::MouseEvent& event) override
            {
                strip.mouseDown(event);
                if (!event.mods.isPopupMenu())
                    ju::TextButton::mouseDown(event);
            }

            void mouseUp(const ju::MouseEvent& event) override
            {
                if (!event.mods.isPopupMenu())
                    ju::TextButton::mouseUp(event);
            }

            MixerStrip& strip;
        };

        struct StripMeter final : ju::Component
        {
            explicit StripMeter(MixerStrip& stripIn) : strip(stripIn)
            {
                setTitle("Left and right output level");
                setDescription("Stereo peak level in dBFS. Click to reset peak and overload.");
            }

            void setReading(const std::array<MeterReading, 2>& next)
            {
                if (next != reading)
                {
                    reading = next;
                    repaint();
                }
            }

            void paint(ju::Graphics& g) override
            {
                auto area = getLocalBounds().reduced(2, 0);
                g.setFont(ju::FontOptions(11.0f));
                for (size_t ch = 0; ch < reading.size(); ++ch)
                {
                    auto lane = area.removeFromLeft(ch == 0 ? area.getWidth() / 2 : area.getWidth()).reduced(1, 0);
                    const auto label = lane.removeFromBottom(12);
                    const auto& channel = reading[ch];
                    channel.paint(g, lane, true);
                    g.setColour(channel.overload ? ju::Colours::salmon : ju::Colours::white);
                    g.drawText(ch == 0 ? "L" : "R", label, ju::Justification::centred);
                    if (!lane.isEmpty() && channel.peak > -60.0f)
                    {
                        const int peakY = ju::jlimit(lane.getY(), lane.getBottom() - 1, lane.getBottom()
                            - ju::roundToInt(MeterReading::position(channel.peak) * lane.getHeight()));
                        g.fillRect(lane.getX(), peakY, lane.getWidth(), 1);
                    }
                }
            }

            void mouseDown(const ju::MouseEvent& event) override
            {
                if (event.mods.isPopupMenu())
                    strip.mouseDown(event);
                else if (event.mods.isLeftButtonDown())
                    strip.owner.resetMixerPeak(strip);
            }

            MixerStrip& strip;
            std::array<MeterReading, 2> reading;
        };

        MixerStrip(MainGui& gui, Kind kindIn, te::EditItemID trackID = {})
            : owner(gui), kind(kindIn), id(trackID)
        {
            if (kind == unavailable)
            {
                setEnabled(false);
                setInterceptsMouseClicks(false, false);
                return;
            }

            addAndMakeVisible(level);
            volume.setName(kind == master ? "Master volume" : "Track volume");
            volume.setSliderStyle(ju::Slider::LinearVertical);
            volume.setRange(floorDb, ceilingDb, 0.1);
            volume.setSkewFactorFromMidPoint(-12);
            volume.setSliderSnapsToMousePosition(false);
            volume.setTextValueSuffix(" dB");
            pan.setName(kind == master ? "Master pan" : "Track pan");
            pan.setSliderStyle(ju::Slider::LinearHorizontal);
            pan.setRange(-100.0, 100.0, 1.0);
            for (auto* slider : { &volume, &pan })
            {
                slider->setScrollWheelEnabled(false);
                slider->setPopupMenuEnabled(false);
                slider->setDoubleClickReturnValue(true, 0);
                slider->setPopupDisplayEnabled(true, false, &owner);
                slider->setWantsKeyboardFocus(false);
                addAndMakeVisible(*slider);
                owner.configureLiveSlider(*slider);
            }

            pan.setTextBoxStyle(ju::Slider::TextBoxRight, true, 38, 20);
            volume.setTextBoxStyle(ju::Slider::TextBoxBelow, true, 64, 20);

            const auto begin = volume.onDragStart;
            const auto end = volume.onDragEnd;
            volume.onDragStart = [this, begin] {
                begin();
                owner.beginMixerFader(*this);
            };
            volume.onDragEnd = [this, end] {
                end();
                owner.mixerFaderStart.clear();
            };
            volume.onValueChange = [this] { owner.changeMixerVolume(*this); };
            pan.onValueChange = [this] {
                if (auto plugin = owner.mixerVolume(*this); plugin && owner.mixerLive())
                {
                    owner.beginParameterChange(pan, kind == master ? "Master pan" : "Track pan");
                    plugin->setPan(static_cast<float>(pan.getValue() / 100));
                    owner.updateControls();
                }
            };

            if (kind == track)
            {
                constexpr const char* names[] { "Mute", "Solo" };
                for (size_t i = 0; i < controls.size(); ++i)
                {
                    controls[i].setButtonText(names[i]);
                    controls[i].setWantsKeyboardFocus(false);
                    controls[i].setColour(ju::TextButton::buttonOnColourId, ju::Colour(0xff327498));
                    addAndMakeVisible(controls[i]);
                }
                controls[mute].onClick = [this] {
                    if (auto* target = owner.trackForID(id); target && owner.mixerLive())
                        owner.toggleTrackMute(*target);
                };
                controls[solo].onClick = [this] {
                    if (auto* target = owner.trackForID(id); target && owner.mixerLive())
                        owner.toggleTrackSolo(*target);
                };
            }
        }

        ~MixerStrip() override
        {
            volume.onDragEnd = nullptr;
            pan.onDragEnd = nullptr;
        }

        void mouseDown(const ju::MouseEvent& event) override
        {
            if (kind == track && (event.mods.isLeftButtonDown() || event.mods.isRightButtonDown()))
                owner.selectMixerTrack(id, event.mods.isPopupMenu());
        }

        void mouseWheelMove(const ju::MouseEvent& event, const ju::MouseWheelDetails& wheel) override
        {
            owner.mixerViewport.mouseWheelMove(event, wheel);
        }

        void resized() override
        {
            if (kind == unavailable)
                return;

            const bool compact = getHeight() < 225;
            auto bounds = getLocalBounds().reduced(7);
            bounds.removeFromTop(34);
            if (kind == track)
            {
                const int placeholderHeight = compact ? 20 : 27;
                eqArea = bounds.removeFromTop(placeholderHeight);
                sendArea = bounds.removeFromTop(placeholderHeight);
                auto buttons = bounds.removeFromBottom(compact ? 30 : 36);
                controls[mute].setBounds(buttons.removeFromLeft(buttons.getWidth() / 2).reduced(2));
                controls[solo].setBounds(buttons.reduced(2));
            }
            pan.setBounds(bounds.removeFromTop(compact ? 25 : 29).reduced(2, 1));
            bounds.reduce(4, 3);
            level.setBounds(bounds.removeFromRight(52));
            volume.setBounds(bounds);
        }

        void paint(ju::Graphics& g) override
        {
            g.fillAll(selected ? ju::Colour(0xff273e50) : ju::Colour(0xff25282c));
            g.setColour(ju::Colour(0xff101113));
            g.fillRect(getWidth() - 1, 0, 1, getHeight());
            g.setColour(colour);
            g.fillRect(0, 0, getWidth(), 4);
            g.setColour(ju::Colours::white);
            g.setFont(14.0f);
            g.drawFittedText(name, 5, 6, getWidth() - 10, 17, ju::Justification::centredLeft, 1);
            g.setFont(11.0f);
            g.setColour(ju::Colours::lightgrey);
            g.drawFittedText(detail, 5, 23, getWidth() - 10, 12, ju::Justification::centredLeft, 1);
            if (kind == track)
            {
                const auto placeholders = [&g](ju::Rectangle<int> row, std::initializer_list<const char*> labels) {
                    int remaining = static_cast<int>(labels.size());
                    for (const auto* label : labels)
                    {
                        const auto cell = row.removeFromLeft(row.getWidth() / remaining--).reduced(2);
                        g.setColour(ju::Colour(0xff1a1d20));
                        g.fillRoundedRectangle(cell.toFloat(), 3.0f);
                        g.setColour(ju::Colour(0xff9aa3aa));
                        g.drawFittedText(label, cell, ju::Justification::centred, 1);
                    }
                };
                placeholders(eqArea, { "Low EQ", "Mid EQ", "High EQ" });
                placeholders(sendArea, { "FX1 Send", "FX2 Send" });
            }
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

        MainGui& owner;
        const Kind kind;
        const te::EditItemID id;
        StripSlider volume { *this }, pan { *this };
        StripMeter level { *this };
        std::array<StripButton, 2> controls { StripButton(*this), StripButton(*this) };
        ju::Rectangle<int> eqArea, sendArea;
        bool selected = false;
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
        for (auto* region : { &mixerTimeline, &mixerAutomation })
        {
            region->setColour(ju::Label::backgroundColourId, ju::Colour(0xff17191c));
            region->setColour(ju::Label::textColourId, ju::Colours::lightgrey);
            region->setInterceptsMouseClicks(false, false);
            mixerPanel.addAndMakeVisible(*region);
        }
        mixerTimeline.setJustificationType(ju::Justification::topLeft);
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
        if (!open)
        {
            finishMixerGesture();
            masterMixerMeter.reset();
            mixerMaster.level.setReading({});
        }
        if (open)
        {
            auto* focused = ju::Component::getCurrentlyFocusedComponent();
            if (focused && (focused == &arrangement || arrangement.isParentOf(focused)
                            || focused == &inspector || inspector.isParentOf(focused)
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
        const int timelineHeight = ju::jlimit(32, 180, bounds.getHeight() - 240);
        mixerTimeline.setBounds(bounds.removeFromTop(timelineHeight).reduced(1));
        mixerAutomation.setBounds(bounds.removeFromTop(24).reduced(1));
        bounds.removeFromTop(5);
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

    bool mixerLive() const { return edit && !edit->getTransport().isRecording(); }

    te::VolumeAndPanPlugin::Ptr mixerVolume(const MixerStrip& strip) const
    {
        if (!edit)
            return {};
        if (strip.kind == MixerStrip::master)
            return edit->getMasterVolumePlugin();
        if (auto* track = trackForID(strip.id))
            return track->getVolumePlugin();
        return {};
    }

    void selectMixerTrack(te::EditItemID id, bool toggle)
    {
        ActionSelection::click(mixerSelection, id, toggle);
        refreshMixer();
    }

    void beginMixerFader(MixerStrip& strip)
    {
        mixerFaderStart.clear();
        if (strip.kind != MixerStrip::track || !mixerLive())
            return;
        if (!mixerSelection.contains(strip.id))
            selectMixerTrack(strip.id, false);
        for (auto id : mixerSelection)
            if (auto* track = trackForID(id))
                if (auto* plugin = track->getVolumePlugin())
                {
                    const auto db = plugin->getVolumeDb();
                    if (db >= MixerStrip::floorDb - 0.001f && db <= MixerStrip::ceilingDb + 0.001f)
                        mixerFaderStart.emplace(id, ju::jlimit(MixerStrip::floorDb, MixerStrip::ceilingDb, db));
                }
    }

    void changeMixerVolume(MixerStrip& strip)
    {
        auto plugin = mixerVolume(strip);
        if (!plugin || !mixerLive())
            return;
        beginParameterChange(strip.volume, strip.kind == MixerStrip::master ? "Master volume" : "Track volume");
        const auto requested = static_cast<float>(strip.volume.getValue());
        const auto leader = mixerFaderStart.find(strip.id);
        if (parameterGesture == &strip.volume && leader != mixerFaderStart.end())
        {
            const auto [low, high] = std::minmax_element(mixerFaderStart.begin(), mixerFaderStart.end(),
                [](const auto& a, const auto& b) { return a.second < b.second; });
            const auto delta = ju::jlimit(MixerStrip::floorDb - low->second, MixerStrip::ceilingDb - high->second,
                                          requested - leader->second);
            strip.volume.setValue(leader->second + delta, ju::dontSendNotification);
            for (const auto& [id, start] : mixerFaderStart)
                if (auto* track = trackForID(id))
                    if (auto* volume = track->getVolumePlugin())
                        volume->setVolumeDb(ju::jlimit(MixerStrip::floorDb, MixerStrip::ceilingDb, start + delta));
        }
        else
            plugin->setVolumeDb(requested);
        updateControls();
    }

    void finishMixerGesture()
    {
        mixerFaderStart.clear();
        if (!parameterGesture)
            return;
        const auto ownsGesture = [this](const MixerStrip& strip) {
            return parameterGesture == &strip.volume || parameterGesture == &strip.pan;
        };
        if (ownsGesture(mixerMaster) || std::any_of(mixerStrips.begin(), mixerStrips.end(),
                                                  [&](const auto& strip) { return ownsGesture(*strip); }))
            finishParameterGesture(*parameterGesture);
    }

    void refreshMixerStrip(MixerStrip& strip, te::VolumeAndPanPlugin* plugin)
    {
        strip.volume.setEnabled(plugin && mixerLive());
        strip.pan.setEnabled(plugin && mixerLive());
        if (!plugin)
            return;
        if (parameterGesture != &strip.volume && !strip.volume.isMouseButtonDown())
            strip.volume.setValue(plugin->getVolumeDb(), ju::dontSendNotification);
        if (parameterGesture != &strip.pan && !strip.pan.isMouseButtonDown())
            strip.pan.setValue(plugin->getPan() * 100, ju::dontSendNotification);
        strip.volume.setTooltip(ju::String(plugin->getVolumeDb(), 1) + " dB");
        const auto pan = ju::roundToInt(plugin->getPan() * 100);
        strip.pan.setTooltip(pan == 0 ? ju::String("Pan: Center")
                                     : ju::String(pan < 0 ? "Pan: L" : "Pan: R") + ju::String(std::abs(pan)));
    }

    void resetMixerPeak(MixerStrip& strip)
    {
        if (strip.kind == MixerStrip::master)
        {
            if (masterMixerMeter)
                masterMixerMeter->resetPeak();
        }
        else if (auto found = meters.find(strip.id); found != meters.end())
        {
            found->second->resetPeak();
        }
        updateControls();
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
                auto strip = std::make_unique<MixerStrip>(*this, MixerStrip::track, track->itemID);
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
            auto& strip = *mixerStrips[index++];
            strip.setIdentity(track->getName(), detail, trackColour(*track));
            const bool selected = mixerSelection.contains(track->itemID);
            if (strip.selected != selected)
            {
                strip.selected = selected;
                strip.repaint();
            }
            strip.controls[MixerStrip::mute].setToggleState(track->isMuted(false), ju::dontSendNotification);
            strip.controls[MixerStrip::solo].setToggleState(track->isSolo(false), ju::dontSendNotification);
            strip.controls[MixerStrip::mute].setEnabled(mixerLive());
            strip.controls[MixerStrip::solo].setEnabled(mixerLive());
            refreshMixerStrip(strip, track->getVolumePlugin());
            const auto meter = meters.find(strip.id);
            strip.level.setReading(meter != meters.end() && meter->second->source != nullptr
                                       ? meter->second->stereo : std::array<MeterReading, 2>{});
        }
        if (index != mixerStrips.size())
        {
            for (auto it = mixerStrips.begin() + static_cast<std::ptrdiff_t>(index); it != mixerStrips.end(); ++it)
            {
                auto& strip = **it;
                mixerSelection.erase(strip.id);
                if (parameterGesture == &strip.volume || parameterGesture == &strip.pan
                    || mixerFaderStart.contains(strip.id))
                    finishMixerGesture();
            }
            mixerStrips.resize(index);
            changed = true;
        }
        if (changed)
            layoutMixer();
        const auto master = mixerVolume(mixerMaster);
        refreshMixerStrip(mixerMaster, master.get());
        mixerMaster.level.setReading(masterMixerMeter && masterMixerMeter->source != nullptr
                                         ? masterMixerMeter->stereo : std::array<MeterReading, 2>{});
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
    ju::Label mixerTimeline { "Master timeline area", "Master stereo timeline" };
    ju::Label mixerAutomation { "Automation lane area", "Automation" };
    MixerStrip mixerFX1 { *this, MixerStrip::unavailable }, mixerFX2 { *this, MixerStrip::unavailable },
               mixerMaster { *this, MixerStrip::master };
    std::vector<std::unique_ptr<MixerStrip>> mixerStrips;
    ItemSelection mixerSelection;
    std::map<te::EditItemID, float> mixerFaderStart;
    ju::Component::SafePointer<ju::Component> mixerPreviousFocus;
    std::unique_ptr<Meter> masterMixerMeter;
