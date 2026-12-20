// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

    // Only channel and parameter identities survive a change of view or Edit.
    using MixerChannel = std::variant<te::EditItemID, InspectorBus>;

    struct MixerTarget
    {
        te::AudioTrack* track = nullptr;
        te::VolumeAndPanPlugin::Ptr fader;
        te::PluginList* plugins = nullptr;
        std::optional<audioRouting::Bus> fxBus;
    };

    static MixerTarget mixerTarget(te::AudioTrack& track, std::optional<audioRouting::Bus> bus = {})
    {
        return { &track, audioRouting::fader(track), &track.pluginList, bus };
    }

    MixerTarget resolveMixerChannel(const MixerChannel& channel) const
    {
        if (!edit)
            return {};
        if (const auto* id = std::get_if<te::EditItemID>(&channel))
        {
            if (auto* track = trackForID(*id))
                return mixerTarget(*track);
            return {};
        }
        const auto role = std::get<InspectorBus>(channel);
        if (role == InspectorBus::master)
            return { nullptr, edit->getMasterVolumePlugin(), &edit->getMasterPluginList(), {} };
        const auto bus = role == InspectorBus::fx1 ? audioRouting::Bus::fx1 : audioRouting::Bus::fx2;
        if (auto* track = audioRouting::returnTrack(*edit, bus))
            return mixerTarget(*track, bus);
        return {};
    }

    struct MixerStrip final : ju::Component
    {
        static constexpr int width = 156;

        enum Control { mute, solo, masterSend };
        enum Parameter { gain, balance, lowEQ, midEQ, highEQ, fx1Send, fx2Send };
        struct Destination
        {
            MixerChannel channel;
            std::variant<Parameter, Control> parameter;
            bool operator==(const Destination&) const = default;
        };

        struct StripSlider final : SelectableSlider
        {
            explicit StripSlider(MixerStrip& stripIn) : strip(stripIn) {}

            void mouseDown(const ju::MouseEvent& event) override
            {
                if (event.mods.isPopupMenu())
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
                if (event.mods.isPopupMenu())
                    strip.mouseDown(event);
                else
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

        MixerStrip(MainGui& gui, te::EditItemID trackID) : owner(gui), id(trackID)
        {
            addChildComponent(expandDrums);
            expandDrums.setWantsKeyboardFocus(false);
            expandDrums.onClick = [this] {
                owner.mixerDrumsExpanded = !owner.mixerDrumsExpanded;
                owner.updateControls();
            };
            addAndMakeVisible(level);
            volume.setName("Track volume");
            volume.setSliderStyle(ju::Slider::LinearVertical);
            mixerAutomation::configureVolume(volume);
            volume.setSliderSnapsToMousePosition(false);
            volume.setTextValueSuffix(" dB");
            pan.setName("Pan");
            pan.setSliderStyle(ju::Slider::LinearHorizontal);
            mixerAutomation::configurePan(pan);
            const auto setup = [this](StripSlider& slider, Parameter parameter) {
                slider.setScrollWheelEnabled(false);
                slider.setPopupMenuEnabled(false);
                slider.setDoubleClickReturnValue(true, parameter >= fx1Send ? audioRouting::silentSendDb : 0.0);
                slider.setPopupDisplayEnabled(true, false, &owner);
                slider.setWantsKeyboardFocus(false);
                slider.setLookAndFeel(&owner.mixerParameterStyle);
                slider.setColour(ju::Slider::trackColourId, ju::Colour(0xff44bddb));
                slider.setTitle(slider.getName());
                if (parameter < fx1Send)
                    slider.setTooltip(slider.getName());
                addAndMakeVisible(slider);
                slider.picker.toggle = [this, parameter] { owner.toggleAutomation({ id, parameter }); };
                owner.configureLiveSlider(slider);
                const auto begin = slider.onDragStart;
                const auto end = slider.onDragEnd;
                slider.onDragStart = [this, parameter, begin] {
                    begin();
                    owner.beginMixerParameter(*this, parameter);
                };
                slider.onDragEnd = [this, end] {
                    end();
                    owner.mixerGestureValues.clear();
                };
                slider.onValueChange = [this, parameter] { owner.changeMixerParameter(*this, parameter); };
            };
            pan.setTextBoxStyle(ju::Slider::TextBoxRight, true, 38, 20);
            pan.getProperties().set("drawParameterTitle", true);
            volume.setTextBoxStyle(ju::Slider::TextBoxBelow, true, 64, 20);
            setup(volume, gain);
            setup(pan, balance);

            constexpr const char* bands[] { "Low", "Mid", "High" };
            for (size_t band = 0; band < eq.size(); ++band)
            {
                auto& slider = eq[band];
                slider.setName(bands[band]);
                slider.setSliderStyle(ju::Slider::LinearHorizontal);
                slider.setRange(trackEQMin, trackEQMax, 0.1);
                slider.setTextBoxStyle(ju::Slider::TextBoxRight, true, 45, 20);
                slider.setTextValueSuffix(" dB");
                slider.getProperties().set("drawParameterTitle", true);
                setup(slider, static_cast<Parameter>(lowEQ + band));
            }
            for (size_t index = 0; index < sends.size(); ++index)
            {
                auto& slider = sends[index];
                owner.configureSendSlider(slider, audioRouting::buses[index], 40, 20);
                setup(slider, static_cast<Parameter>(fx1Send + index));
            }
            owner.configureMasterSendButton(masterSendButton);
            masterSendButton.setWantsKeyboardFocus(false);
            masterSendButton.onClick = [this] { owner.changeMixerSwitch(*this, masterSend); };
            addAndMakeVisible(masterSendButton);
            constexpr const char* names[] { "Mute", "Solo" };
            for (size_t i = 0; i < controls.size(); ++i)
            {
                controls[i].setButtonText(names[i]);
                controls[i].setWantsKeyboardFocus(false);
                owner.configureStatusButton(controls[i], i == mute ? muteColour : soloColour);
                addAndMakeVisible(controls[i]);
            }
            controls[mute].onClick = [this] { owner.changeMixerSwitch(*this, mute); };
            controls[solo].onClick = [this] { owner.changeMixerSwitch(*this, solo); };
        }

        ~MixerStrip() override
        {
            for (auto* slider : { &volume, &pan, &eq[0], &eq[1], &eq[2], &sends[0], &sends[1] })
            {
                slider->onDragEnd = nullptr;
                slider->setLookAndFeel(nullptr);
            }
        }

        StripSlider& slider(Parameter parameter)
        {
            if (parameter == gain)
                return volume;
            if (parameter == balance)
                return pan;
            if (parameter >= fx1Send)
                return sends[static_cast<size_t>(parameter - fx1Send)];
            return eq[static_cast<size_t>(parameter - lowEQ)];
        }

        std::optional<Destination> destinationFor(const ju::Component& component)
        {
            for (auto parameter : { gain, balance, lowEQ, midEQ, highEQ, fx1Send, fx2Send })
                if (&component == &slider(parameter))
                    return owner.supportedDestination({ id, parameter });
            for (auto control : { mute, solo })
                if (&component == &controls[control])
                    return owner.supportedDestination({ id, control });
            if (&component == &masterSendButton)
                return owner.supportedDestination({ id, masterSend });
            return std::nullopt;
        }

        void mouseDown(const ju::MouseEvent& event) override
        {
            if (event.eventComponent == this && event.y < 30 && event.mods.isLeftButtonDown()
                && !event.mods.isPopupMenu() && owner.editingStopped() && !owner.autoEditing)
            {
                owner.trackDragAnchor = id;
                owner.actionSelection.requestedArea = EditingArea::tracks;
                owner.arrangementInspectorArea = EditingArea::tracks;
                owner.commandManager.commandStatusChanged();
                if (owner.actionSelection.tracks.contains(id))
                    return; // Keep the group intact until the click or drag is resolved.
            }
            if (event.mods.isLeftButtonDown() || event.mods.isRightButtonDown())
                owner.selectMixerTrack(id, event.mods.isPopupMenu());
        }

        void mouseDrag(const ju::MouseEvent& event) override
        {
            if (owner.trackDragAnchor != id || event.getDistanceFromDragStart() < 5)
                return;
            const auto view = event.getEventRelativeTo(&owner.mixerViewport);
            if (owner.mixerViewport.autoScroll(view.x, view.y, 20, 16))
                beginDragAutoRepeat(60);
            const auto plan = owner.mixerReorderAt(event.getEventRelativeTo(&owner.mixerTracks).getPosition());
            owner.showMixerDrop(plan ? plan->insertionRow * width : -1);
        }

        void mouseUp(const ju::MouseEvent& event) override
        {
            if (owner.trackDragAnchor != id)
                return;
            owner.showMixerDrop(-1);
            if (event.getDistanceFromDragStart() < 5)
            {
                owner.trackDragAnchor = {};
                owner.commandManager.commandStatusChanged();
                return owner.selectMixerTrack(id, false);
            }
            if (const auto plan = owner.mixerReorderAt(event.getEventRelativeTo(&owner.mixerTracks).getPosition()))
                owner.applyTrackReorder(*plan);
            owner.trackDragAnchor = {};
            owner.commandManager.commandStatusChanged();
            owner.updateControls();
        }

        void mouseWheelMove(const ju::MouseEvent& event, const ju::MouseWheelDetails& wheel) override
        {
            owner.mixerViewport.mouseWheelMove(event, wheel);
        }

        void resized() override
        {
            expandDrums.setBounds(getWidth() - 35, 6, 30, 21);
            const bool compact = getHeight() + markerHeight < 225;
            const bool shortFader = getHeight() < 195;
            const int inset = compact ? 5 : 7;
            auto bounds = getLocalBounds().reduced(inset, shortFader ? 3 : inset);
            bounds.removeFromTop(compact ? 30 : 34);
            const int rowHeight = shortFader ? 14 : compact ? 16 : 29;
            for (auto& band : eq)
                band.setBounds(bounds.removeFromTop(rowHeight).reduced(2, 1));
            masterSendButton.setBounds(bounds.removeFromTop(rowHeight).reduced(2, 1));
            for (auto& send : sends)
            {
                send.setBounds(bounds.removeFromTop(rowHeight).reduced(2, 1));
                const auto height = std::min(20, send.getHeight());
                if (send.getTextBoxHeight() != height)
                    send.setTextBoxStyle(ju::Slider::TextBoxRight, true, 40, height);
            }
            auto buttons = bounds.removeFromBottom(shortFader ? 22 : compact ? 28 : 36);
            controls[mute].setBounds(buttons.removeFromLeft(buttons.getWidth() / 2).reduced(2));
            controls[solo].setBounds(buttons.reduced(2));
            const int panHeight = shortFader ? 19 : compact ? 22 : 29;
            pan.setBounds(bounds.removeFromTop(panHeight).reduced(2, 1));
            bounds.reduce(4, shortFader ? 0 : 2);
            level.setBounds(bounds.removeFromRight(52));
            volume.setBounds(bounds);
            const int valueHeight = shortFader ? 14 : 20;
            if (volume.getTextBoxHeight() != valueHeight)
                volume.setTextBoxStyle(ju::Slider::TextBoxBelow, true, 64, valueHeight);
        }

        void paint(ju::Graphics& g) override
        {
            const bool drum = detail == "Drum Master" || detail == "Drum Lane";
            g.fillAll(selected ? ju::Colour(0xff273e50) : drum ? ju::Colour(0xff493729) : ju::Colour(0xff25282c));
            g.setColour(ju::Colour(0xff101113));
            g.fillRect(getWidth() - 1, 0, 1, getHeight());
            g.setColour(colour);
            g.fillRect(0, 0, getWidth(), 4);
            g.setColour(ju::Colours::white);
            g.setFont(16.0f);
            auto title = ju::Rectangle<int>(5, 6, getWidth() - 10, 21);
            if (expandDrums.isVisible())
                title.removeFromRight(34);
            else if (detail == "Audio" || detail == "MIDI")
            {
                g.drawText(detail.substring(0, 1), title.removeFromRight(18), ju::Justification::centredRight);
                title.removeFromRight(4);
            }
            g.drawText(name, title, ju::Justification::centredLeft, true);
            if (selected)
            {
                g.setColour(ju::Colour(0xff44bddb));
                g.drawRect(getLocalBounds().reduced(1), 2);
            }
        }

        void paintOverChildren(ju::Graphics& g) override
        {
            if (owner.mixerDropX == getX() || owner.mixerDropX == getRight())
            {
                g.setColour(ju::Colours::yellow);
                g.fillRect(owner.mixerDropX == getX() ? 0 : getWidth() - 3, 0, 3, getHeight());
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
        const te::EditItemID id;
        ju::TextButton expandDrums;
        StripSlider volume { *this }, pan { *this };
        StripMeter level { *this };
        std::array<StripButton, 2> controls { StripButton(*this), StripButton(*this) };
        std::array<StripSlider, 3> eq { StripSlider(*this), StripSlider(*this), StripSlider(*this) };
        StripButton masterSendButton { *this };
        std::array<StripSlider, 2> sends { StripSlider(*this), StripSlider(*this) };
        bool selected = false;
        ju::String name, detail;
        ju::Colour colour { 0xff666b73 };
    };

    struct MixerOverview final : ju::Component, private ju::ValueTree::Listener
    {
        explicit MixerOverview(MainGui& gui) : owner(gui) { setName("Arrangement overview"); }
        ~MixerOverview() override { observe({}); }

        void observe(const ju::ValueTree& next)
        {
            if (model == next)
                return;
            if (model.isValid())
                model.removeListener(this);
            model = next;
            if (model.isValid())
                model.addListener(this);
            scrollY = 0;
            flashing = false;
            repaint();
        }

        static constexpr int rowHeight = 6, lineHeight = 3;

        ju::Rectangle<int> segmentBounds(te::TimeRange range, int row) const
        {
            if (range.isEmpty())
                return {};
            const int start = owner.timeX(range.getStart());
            const int end = owner.timeX(range.getEnd());
            const int y = row * rowHeight - scrollY + (rowHeight - lineHeight) / 2;
            return ju::Rectangle<int>(start, y, ju::jmax(1, end - start), lineHeight)
                .getIntersection(getLocalBounds());
        }

        void refresh(bool changed)
        {
            observe(owner.panels.mixerOpen && owner.edit ? owner.edit->state : ju::ValueTree{});
            const int nextScroll = ju::jlimit(0, maxScroll(), scrollY);
            const auto nextWindow = owner.displayedWindow();
            const int nextCursor = owner.timeX(owner.editCursor);
            std::optional<int> nextPlayhead;
            if (owner.edit && ((!owner.countInPending() && owner.edit->getTransport().isPlaying()) || owner.paused))
                nextPlayhead = owner.timeX(owner.edit->getTransport().getPosition());
            if (changed || flashing || nextScroll != scrollY || lastViewStart != owner.viewStart
                || lastScale != owner.pixelsPerSecond || nextWindow != window
                || nextCursor != cursor || nextPlayhead != playhead)
            {
                scrollY = nextScroll;
                lastViewStart = owner.viewStart;
                lastScale = owner.pixelsPerSecond;
                window = nextWindow;
                cursor = nextCursor;
                playhead = nextPlayhead;
                repaint();
            }
        }

        void resized() override { refresh(true); }

        void paint(ju::Graphics& g) override
        {
            g.fillAll(ju::Colour(0xff17191c));
            flashing = false;
            if (!owner.edit)
                return;

            if (window)
            {
                const int left = owner.timeX(window->getStart());
                const int right = owner.timeX(window->getEnd());
                g.setColour(ju::Colour(0x504273aa));
                g.fillRect(left, 0, right - left, getHeight());
            }

            const auto pulse = pulseBrightness(ju::Time::getMillisecondCounterHiRes());
            const int rows = static_cast<int>(owner.mixerStrips.size());
            const int endRow = std::min(rows, (scrollY + getHeight() + rowHeight - 1) / rowHeight);
            for (int row = scrollY / rowHeight; row < endRow; ++row)
            {
                const auto& strip = *owner.mixerStrips[static_cast<size_t>(row)];
                if (auto* track = owner.trackForID(strip.id))
                {
                    g.setColour(strip.selected ? strip.colour.withMultipliedBrightness(ju::jmap(pulse, 0.44f, 0.82f))
                                               : strip.colour);
                    for (auto* clip : track->getClips())
                    {
                        if (!visibleTake(*clip))
                            continue;
                        const auto segment = segmentBounds(clip->getPosition().time, row);
                        if (!segment.isEmpty())
                        {
                            g.fillRect(segment);
                            flashing |= strip.selected;
                        }
                    }
                }
            }

            g.setColour(ju::Colours::white);
            g.drawVerticalLine(cursor, 0.0f, static_cast<float>(getHeight()));
            if (playhead)
            {
                g.setColour(owner.edit->getTransport().isRecording() ? ju::Colours::red : ju::Colours::limegreen);
                g.drawVerticalLine(*playhead, 0.0f, static_cast<float>(getHeight()));
            }
        }

        void mouseWheelMove(const ju::MouseEvent&, const ju::MouseWheelDetails& wheel) override
        {
            owner.scrollTimelineWheel(wheel.deltaX);
            scrollPixels(-owner.timelineWheelPixels(wheel.deltaY));
        }

        void scrollPixels(int delta)
        {
            const int next = ju::jlimit(0, maxScroll(), scrollY + delta);
            if (next != scrollY)
            {
                scrollY = next;
                repaint();
            }
        }

    private:
        int maxScroll() const
        {
            return ju::jmax(0, static_cast<int>(owner.mixerStrips.size()) * rowHeight - getHeight());
        }

        void valueTreePropertyChanged(ju::ValueTree& tree, const ju::Identifier&) override
        {
            if (te::Clip::isClipState(tree))
                repaint();
        }

        void valueTreeChildAdded(ju::ValueTree&, ju::ValueTree& child) override
        {
            if (te::Clip::isClipState(child))
                repaint();
        }

        void valueTreeChildRemoved(ju::ValueTree&, ju::ValueTree& child, int) override
        {
            if (te::Clip::isClipState(child))
                repaint();
        }

        MainGui& owner;
        ju::ValueTree model;
        double lastViewStart = 0.0, lastScale = 0.0;
        int scrollY = 0, cursor = 0;
        std::optional<int> playhead;
        std::optional<te::TimeRange> window;
        bool flashing = false;
    };

    #include "AutomationWorkspace.inc"

    void initializeMixer()
    {
        addChildComponent(mixerPanel);
        mixerPanel.setName("Mixer workspace");
        addChildComponent(autoRecButton);
        autoRecButton.setEnabled(false);
        autoRecButton.setTooltip("Automation recording is unavailable");
        mixerPanel.addAndMakeVisible(mixerViewport);
        mixerViewport.setViewedComponent(&mixerTracks, false);
        mixerViewport.setScrollBarsShown(false, true);
        mixerPanel.addAndMakeVisible(mixerTimeline);
        mixerAutomation.setColour(ju::Label::backgroundColourId, ju::Colour(0xff17191c));
        mixerAutomation.setColour(ju::Label::textColourId, ju::Colours::lightgrey);
        mixerAutomation.setInterceptsMouseClicks(false, false);
        mixerPanel.addAndMakeVisible(mixerAutomation);
        mixerPanel.addAndMakeVisible(autoReadButton);
        mixerPanel.addAndMakeVisible(autoSelectButton);
        mixerPanel.addAndMakeVisible(autoEditButton);
        mixerPanel.addChildComponent(automationEditor);
        autoSelectButton.setWantsKeyboardFocus(false);
        autoEditButton.setWantsKeyboardFocus(false);
        autoSelectButton.setTooltip("Select a time window, then click volume, pan or send sliders");
        autoSelectButton.onClick = [this] {
            setAutoSelect(!autoSelecting);
            updateControls();
        };
        autoEditButton.onClick = [this] {
            autoEditing = !autoEditing && autoSelecting && !automationSelection.empty() && validAutomationWindow();
            updateControls();
        };
        for (auto* slider : { &inspectorVolume, &inspectorPan, &inspectorSends[0], &inspectorSends[1] })
            slider->picker.toggle = [this, slider] {
                if (auto destination = inspectorDestinationFor(*slider))
                    toggleAutomation(*destination);
            };
        autoReadButton.setColour(ju::TextButton::buttonOnColourId, ju::Colour(0xff075ba8));
        autoReadButton.setWantsKeyboardFocus(false);
        autoReadButton.setTooltip("Read mixer automation during playback, recording and export");
        autoReadButton.onClick = [this] {
            if (!ordinaryTransport() || edit->isRendering())
                return;
            edit->state.setProperty(mixerAutomation::enabledProperty, !mixerAutomation::enabled(*edit), nullptr);
            mixerAutomation::followTransport(*edit, mixerAutomation::reading(*edit, paused),
                                             edit->getTransport().getPosition());
            updateControls();
        };
    }

    void setMixerOpen(bool open)
    {
        if (panels.mixerOpen == open)
            return;
        trackDragAnchor = {};
        trackDropIndicator.reset();
        showMixerDrop(-1);
        if (parameterGesture)
            finishParameterGesture(*parameterGesture);
        if (open)
        {
            hideExport();
            arrangementInspectorScroll = inspectorViewport.getViewPositionY();
            arrangementInspectorArea = actionSelection.requestedArea;
        }
        else
        {
            busInspectorScroll = inspectorViewport.getViewPositionY();
            if (isBusEffectsEditor())
                hideEffectsEditor();
            finishMixerGesture();
            masterMixerMeter.reset();
            mixerTimeline.observe({});
            actionSelection.requestedArea = arrangementInspectorArea;
        }
        panels.mixerOpen = open;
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
        inspectorViewport.setViewPosition(0, open ? busInspectorScroll : arrangementInspectorScroll);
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
        const int timelineHeight = ju::jlimit(32, 76, bounds.getHeight() + markerHeight - 300);
        mixerTimeline.setBounds(bounds.removeFromTop(timelineHeight));
        auto commands = bounds.removeFromTop(24).reduced(1);
        autoReadButton.setBounds(commands.removeFromLeft(88));
        autoSelectButton.setBounds(commands.removeFromLeft(110));
        autoEditButton.setBounds(commands.removeFromLeft(100));
        mixerAutomation.setBounds(commands);
        bounds.removeFromTop(5);
        mixerViewport.setBounds(bounds);
        automationEditor.setBounds(bounds);
        mixerTracks.setSize(static_cast<int>(mixerStrips.size()) * MixerStrip::width,
                            ju::jmax(0, bounds.getHeight() - mixerViewport.getScrollBarThickness()));
        int x = 0;
        for (auto& strip : mixerStrips)
        {
            strip->setBounds(x, 0, MixerStrip::width, mixerTracks.getHeight());
            x += MixerStrip::width;
        }
    }

    bool normalCapture() const
    {
        if (transportPhase() != TransportPhase::recording || recordingTransition || countInPending()
            || recordingTrackOutput || edit->getAutomationRecordManager().isWritingAutomation())
            return false;
        const auto& transport = edit->getTransport();
        const auto* context = transport.getCurrentPlaybackContext();
        return transport.isRecording() && !transport.isRecordingStopping() && transport.isPlaying()
            && context && context->isPlaying() && context->getNumActivelyRecordingDevices() > 0;
    }

    bool mixerLive() const
    {
        return edit && !edit->isRendering() && (ordinaryTransport() || normalCapture());
    }

    // Recording must not create a missing EQ or shift an existing envelope.
    // The same preflight applies to the leader and every grouped destination.
    bool canMixParameter(const MixerTarget& target, MixerStrip::Parameter parameter) const
    {
        if (!mixerLive() || !target.plugins)
            return false;
        if (ordinaryTransport())
            return true;
        if (auto* control = mixerAutomationParameter(target, parameter))
            return !control->hasAutomationPoints();
        if (parameter >= MixerStrip::lowEQ && parameter <= MixerStrip::highEQ)
            if (auto* eq = channelEQ(target.plugins))
                if (auto control = eq->getAutomatableParameterByID(eqGainIDs[parameter - MixerStrip::lowEQ]))
                    return !control->hasAutomationPoints();
        return false;
    }

    bool canMixGroup(const MixerTarget& leader, MixerStrip::Parameter parameter) const
    {
        if (!canMixParameter(leader, parameter))
            return false;
        if (!ordinaryTransport() && leader.track && !leader.fxBus && actionSelection.tracks.contains(leader.track->itemID))
            for (auto* track : arrangementAndMixerTracks())
                if (track != leader.track && actionSelection.tracks.contains(track->itemID)
                    && mixerParameterValue(mixerTarget(*track), parameter)
                    && !canMixParameter(mixerTarget(*track), parameter))
                    return false;
        return true;
    }

    bool canBypass(te::Plugin& plugin) const
    {
        return mixerLive() && (ordinaryTransport()
            || ((EffectsEditor::parameterDefinitions(plugin) || dynamic_cast<te::EqualiserPlugin*>(&plugin))
                && !dynamic_cast<te::ExternalPlugin*>(&plugin) && plugin.getLatencySeconds() == 0.0
                && !engine.getEngineBehaviour().shouldBypassedPluginsBeRemovedFromPlaybackGraph()));
    }

    int mixerDropX = -1;

    void showMixerDrop(int x)
    {
        if (x != mixerDropX)
        {
            mixerDropX = x;
            mixerTracks.repaint();
        }
    }

    std::optional<TrackReorder> mixerReorderAt(ju::Point<int> point) const
    {
        if (!panels.mixerOpen || autoEditing || !mixerTracks.getLocalBounds().contains(point)
            || !mixerViewport.getViewArea().contains(point))
            return {};
        const int width = MixerStrip::width;
        return planTrackReorder(visibleTracks(mixerDrumsExpanded), point.x / width, point.x % width >= width / 2);
    }

    void selectMixerTrack(te::EditItemID id, bool toggle)
    {
        const DiagnosticRecorder::Scope timing(diagnostics, DiagnosticRecorder::selection, "Mixer selection synchronization completed");
        recordTrackSelection("Mixer track selection", trackForID(id));
        actionSelection.selectTrack(id, toggle);
        actionSelection.requestedArea = EditingArea::tracks;
        arrangementInspectorArea = EditingArea::tracks;
        selection = visibleTracks().indexOf(trackForID(actionSelection.singleTrack()));
        updateControls();
    }

    // Borrow only for the current message-thread operation. The Edit owns the curve.
    static te::AutomatableParameter* mixerAutomationParameter(const MixerTarget& target, MixerStrip::Parameter parameter)
    {
        if (parameter == MixerStrip::gain || parameter == MixerStrip::balance)
        {
            if (auto* fader = target.fader.get())
                return parameter == MixerStrip::gain ? fader->volParam.get() : fader->panParam.get();
        }
        else if ((parameter == MixerStrip::fx1Send || parameter == MixerStrip::fx2Send)
                 && target.track && !target.fxBus && !audioRouting::isReturn(*target.track)
                 && !drumMaster::isLane(*target.track))
        {
            const auto bus = audioRouting::buses[parameter - MixerStrip::fx1Send];
            if (auto* send = audioRouting::routingPlugin<te::AuxSendPlugin>(*target.track, audioRouting::busRole(bus)))
                return send->gain.get();
        }
        return nullptr;
    }

    te::AutomatableParameter* mixerAutomationParameter(const MixerStrip::Destination& destination) const
    {
        if (const auto* parameter = std::get_if<MixerStrip::Parameter>(&destination.parameter))
            return mixerAutomationParameter(resolveMixerChannel(destination.channel), *parameter);
        return nullptr;
    }

    // Mutate only the owned native curve, in the caller's Undo transaction. Never
    // retain a curve across calls or run a mutation from the audio callback.
    template<typename Mutation>
    bool editMixerCurve(const MixerStrip::Destination& destination, Mutation mutate)
    {
        if (!ju::MessageManager::getInstance()->isThisTheMessageThread() || !ordinaryTransport() || edit->isRendering())
            return false;
        auto* parameter = mixerAutomationParameter(destination);
        if (!parameter)
            return false;
        mutate(parameter->getCurve());
        mixerAutomation::publish(*parameter, mixerAutomation::reading(*edit, paused), edit->getTransport().getPosition());
        return true;
    }

    static double mixerDisplayValue(MixerStrip::Parameter parameter, float native)
    {
        return parameter == MixerStrip::balance ? native * 100.0 : te::volumeFaderPositionToDB(native);
    }

    std::optional<double> effectiveMixerValue(const MixerStrip::Destination& destination) const
    {
        if (auto* parameter = mixerAutomationParameter(destination))
            return mixerDisplayValue(std::get<MixerStrip::Parameter>(destination.parameter), parameter->getCurrentValue());
        return std::nullopt;
    }

    template<typename Slider>
    void refreshAutomationDot(Slider& slider, const MixerTarget& target, MixerStrip::Parameter parameter) const
    {
        std::optional<double> value;
        auto* control = mixerAutomationParameter(target, parameter);
        if (control && edit && mixerAutomation::enabled(*edit))
        {
            // Stopped audio bypasses the curve, but the cursor still previews it.
            auto& transport = edit->getTransport();
            const auto head = paused || transport.isPlaying() || transport.isRecording()
                ? transport.getPosition() : editCursor;
            value = control->hasAutomationPoints()
                ? mixerDisplayValue(parameter, control->getCurve().getValueAt(head))
                : slider.getValue();
        }
        EffectParameterStyle::setAutomationDot(slider, value);
        const bool picking = autoSelecting && !autoEditing && control;
        bool selected = false;
        if (picking)
        {
            const MixerChannel channel = target.fxBus || !target.track ? MixerChannel(inspectorBus)
                                                                        : MixerChannel(target.track->itemID);
            selected = automationContains({ channel, parameter });
        }
        slider.setPicker(picking, selected);
    }

    struct EnvelopeGesture
    {
        MixerStrip::Destination destination;
        double start;
        std::vector<float> nodes;
    };

    std::optional<EnvelopeGesture> envelopeGesture;

    void captureEnvelope(const MixerStrip::Destination& destination, const ju::Slider& slider)
    {
        envelopeGesture.reset();
        auto* control = mixerAutomationParameter(destination);
        if (!control || !control->hasAutomationPoints())
            return;
        const auto parameter = std::get<MixerStrip::Parameter>(destination.parameter);
        // MIDI can leave an explicit value between slider steps. Use the
        // displayed handle as the origin so returning to it restores the nodes.
        const auto start = slider.getNormalisableRange().snapToLegalValue(
            mixerDisplayValue(parameter, control->getCurrentExplicitValue()));
        auto& snapshot = envelopeGesture.emplace(EnvelopeGesture { destination, start, {} });
        auto& curve = control->getCurve();
        for (int i = 0; i < curve.getNumPoints(); ++i)
            snapshot.nodes.push_back(curve.getPointValue(i));
    }

    // Only the directly manipulated slider shifts its envelope. Ganged peers
    // share the bounded static delta, but keep their own absolute automation.
    void setSliderValue(const MixerStrip::Destination& destination, double requested, const ju::Slider& slider)
    {
        if (!canMixParameter(resolveMixerChannel(destination.channel), std::get<MixerStrip::Parameter>(destination.parameter)))
            return;
        const bool discrete = parameterGesture != &slider;
        if (discrete)
            captureEnvelope(destination, slider);
        const auto parameter = std::get<MixerStrip::Parameter>(destination.parameter);
        setMixerParameter(resolveMixerChannel(destination.channel), parameter, requested);
        if (envelopeGesture && envelopeGesture->destination == destination)
        {
            const auto& snapshot = *envelopeGesture;
            const auto delta = requested - snapshot.start;
            editMixerCurve(destination, [&](auto& curve) {
                if (curve.getNumPoints() != static_cast<int>(snapshot.nodes.size()))
                    return;
                for (int i = 0; i < curve.getNumPoints(); ++i)
                {
                    const float original = snapshot.nodes[static_cast<size_t>(i)];
                    const auto shifted = ju::jlimit(slider.getMinimum(), slider.getMaximum(),
                                                    mixerDisplayValue(parameter, original) + delta);
                    const float native = parameter == MixerStrip::balance
                        ? static_cast<float>(shifted / 100.0)
                        : te::decibelsToVolumeFaderPosition(static_cast<float>(shifted));
                    curve.setPointValue(i, std::abs(delta) < 0.00001 ? original : native);
                }
            });
        }
        if (discrete)
        {
            envelopeGesture.reset();
            edit->getUndoManager().beginNewTransaction();
        }
    }

    std::optional<double> mixerParameterValue(const MixerTarget& target, MixerStrip::Parameter parameter) const
    {
        if (auto* control = mixerAutomationParameter(target, parameter))
            return mixerDisplayValue(parameter, control->getCurrentExplicitValue());
        if (parameter < MixerStrip::lowEQ || parameter > MixerStrip::highEQ)
            return std::nullopt;
        auto* plugins = target.plugins;
        if (!plugins)
            return std::nullopt;
        const auto band = static_cast<size_t>(parameter - MixerStrip::lowEQ);
        if (auto* eq = channelEQ(plugins))
            if (auto control = eq->getAutomatableParameterByID(eqGainIDs[band]))
                return control->getCurrentValue();
        return 0.0;
    }

    void setMixerParameter(const MixerTarget& target, MixerStrip::Parameter parameter, double value)
    {
        if (!canMixParameter(target, parameter))
            return;
        auto* control = mixerAutomationParameter(target, parameter);
        if (!control || !control->hasAutomationPoints())
            return writeStaticMixerParameter(target, parameter, value);

        // The attached property may mirror playback. Start Undo from the
        // explicit value and keep the temporary bypass out of the audio block.
        // Curve shifting and iterator construction happen outside this lock.
        const ju::ScopedLock lock(edit->engine.getDeviceManager().deviceManager.getAudioCallbackLock());
        auto& curve = control->getCurve();
        const bool single = curve.getNumPoints() == 1;
        const float node = single ? curve.getPointValue(0) : 0.0f;
        mixerAutomation::follow(*control, false, {});
        writeStaticMixerParameter(target, parameter, value);
        // Tracktion moves a sole point on explicit writes with a playback
        // context. Keep static writes independent, including MIDI and peers.
        if (single && curve.getPointValue(0) != node)
            curve.setPointValue(0, node);
        mixerAutomation::follow(*control, mixerAutomation::reading(*edit, paused),
                                edit->getTransport().getPosition());
    }

    void writeStaticMixerParameter(const MixerTarget& target, MixerStrip::Parameter parameter, double value)
    {
        const auto& [track, fader, plugins, bus] = target;
        if (parameter == MixerStrip::gain || parameter == MixerStrip::balance)
        {
            if (fader)
            {
                if (parameter == MixerStrip::gain)
                    fader->setVolumeDb(static_cast<float>(value));
                else
                    fader->setPan(static_cast<float>(value / 100.0));
            }
        }
        else if (parameter >= MixerStrip::fx1Send)
        {
            if (track && !bus && !drumMaster::isLane(*track))
                audioRouting::setSendLevel(*track, audioRouting::buses[parameter - MixerStrip::fx1Send], static_cast<float>(value));
        }
        else if (plugins)
            setChannelEQ(*plugins, fader.get(), static_cast<size_t>(parameter - MixerStrip::lowEQ), static_cast<float>(value));
    }

    using MixerValues = std::map<te::EditItemID, double>;

    MixerValues selectedMixerValues(MixerStrip::Parameter parameter, double minimum, double maximum) const
    {
        MixerValues values;
        for (auto* track : arrangementAndMixerTracks())
            if (actionSelection.tracks.contains(track->itemID))
                if (const auto value = mixerParameterValue(mixerTarget(*track), parameter);
                    value && *value >= minimum - 0.001 && *value <= maximum + 0.001)
                    values.emplace(track->itemID, ju::jlimit(minimum, maximum, *value));
        return values;
    }

    double setGroupedMixerParameter(const MixerValues& values, MixerStrip::Parameter parameter,
                                    double leader, double requested, double minimum, double maximum,
                                    MixerStrip* source = nullptr)
    {
        if (values.empty() || !mixerLive())
            return leader;
        for (const auto& entry : values)
            if (!canMixParameter(resolveMixerChannel(entry.first), parameter))
                return leader;
        const auto [low, high] = std::minmax_element(values.begin(), values.end(),
            [](const auto& a, const auto& b) { return a.second < b.second; });
        const auto delta = ju::jlimit(minimum - low->second, maximum - high->second, requested - leader);
        for (const auto& [id, start] : values)
        {
            const auto value = ju::jlimit(minimum, maximum, start + delta);
            if (source && source->id == id)
                setSliderValue({ id, parameter }, value, source->slider(parameter));
            else
                setMixerParameter(resolveMixerChannel(id), parameter, value);
        }
        return leader + delta;
    }

    void beginMixerParameter(MixerStrip& strip, MixerStrip::Parameter parameter)
    {
        mixerGestureValues.clear();
        if (!canMixGroup(resolveMixerChannel(strip.id), parameter))
            return;
        if (!actionSelection.tracks.contains(strip.id))
            selectMixerTrack(strip.id, false);

        const auto& slider = strip.slider(parameter);
        captureEnvelope({ strip.id, parameter }, slider);
        mixerGestureValues = selectedMixerValues(parameter, slider.getMinimum(), slider.getMaximum());
    }

    void changeMixerParameter(MixerStrip& strip, MixerStrip::Parameter parameter)
    {
        const auto target = resolveMixerChannel(strip.id);
        if (!canMixGroup(target, parameter) || !mixerParameterValue(target, parameter))
            return;
        auto& slider = strip.slider(parameter);
        if (slider.getThumbBeingDragged() >= 0 && parameterGesture != &slider)
            return;
        const char* name = parameter == MixerStrip::gain ? "Track volume"
            : parameter == MixerStrip::balance ? "Track pan"
            : parameter == MixerStrip::fx1Send ? "FX1 send"
            : parameter == MixerStrip::fx2Send ? "FX2 send"
            : "Track EQ";
        beginParameterChange(slider, name);
        const auto requested = slider.getValue();
        const auto leader = mixerGestureValues.find(strip.id);
        if (parameterGesture == &slider && leader != mixerGestureValues.end())
        {
            const auto actual = setGroupedMixerParameter(mixerGestureValues, parameter, leader->second, requested,
                                                         slider.getMinimum(), slider.getMaximum(), &strip);
            slider.setValue(actual, ju::dontSendNotification);
        }
        else
            setSliderValue({ strip.id, parameter }, requested, slider);
        updateControls();
    }

    static std::optional<bool> mixerSwitchValue(te::AudioTrack& track, MixerStrip::Control control)
    {
        if (control == MixerStrip::masterSend)
            return drumMaster::isLane(track) ? std::nullopt : audioRouting::masterSend(track);
        return control == MixerStrip::mute ? track.isMuted(false) : track.isSolo(false);
    }

    std::optional<bool> mixerSwitchValue(const MixerTarget& target, MixerStrip::Control control) const
    {
        if (!target.plugins)
            return std::nullopt;
        if (target.track && !target.fxBus)
            return mixerSwitchValue(*target.track, control);
        if (control == MixerStrip::mute)
            return busMuteValue(target.track);
        if (control == MixerStrip::solo && target.fxBus)
            return audioRouting::busSoloValue(*edit, *target.fxBus);
        return std::nullopt;
    }

    std::optional<double> mixerValue(const MixerStrip::Destination& destination) const
    {
        const auto target = resolveMixerChannel(destination.channel);
        if (const auto* parameter = std::get_if<MixerStrip::Parameter>(&destination.parameter))
            return mixerParameterValue(target, *parameter);
        return mixerSwitchValue(target, std::get<MixerStrip::Control>(destination.parameter));
    }

    std::optional<MixerStrip::Destination> supportedDestination(MixerStrip::Destination destination) const
    {
        if (mixerValue(destination))
            return destination;
        return std::nullopt;
    }

    std::optional<MixerStrip::Destination> inspectorDestinationFor(const ju::Component& component) const
    {
        MixerChannel channel = inspectorBus;
        if (!panels.mixerOpen)
        {
            auto* track = inspectorChannelTrack();
            if (!track)
                return std::nullopt;
            channel = track->itemID;
        }
        if (&component == &inspectorVolume)
            return supportedDestination({ channel, MixerStrip::gain });
        if (&component == &inspectorPan)
            return supportedDestination({ channel, MixerStrip::balance });
        for (size_t i = 0; i < inspectorEQ.size(); ++i)
            if (&component == &inspectorEQ[i])
                return supportedDestination({ channel, static_cast<MixerStrip::Parameter>(MixerStrip::lowEQ + i) });
        for (size_t i = 0; i < inspectorSends.size(); ++i)
            if (&component == &inspectorSends[i])
                return supportedDestination({ channel, static_cast<MixerStrip::Parameter>(MixerStrip::fx1Send + i) });
        if (&component == &inspectorMasterSend)
            return supportedDestination({ channel, MixerStrip::masterSend });
        for (auto control : { MixerStrip::mute, MixerStrip::solo })
            if (&component == trackInspectorToggles[control])
                return supportedDestination({ channel, control });
        return std::nullopt;
    }

    void changeInspectorParameter(ju::Slider& slider, const char* name)
    {
        if (!mixerLive() || (slider.getThumbBeingDragged() >= 0 && parameterGesture != &slider))
            return;
        if (const auto destination = inspectorDestinationFor(slider))
        {
            if (!canMixParameter(resolveMixerChannel(destination->channel),
                                 std::get<MixerStrip::Parameter>(destination->parameter)))
                return;
            beginParameterChange(slider, name);
            setSliderValue(*destination, slider.getValue(), slider);
        }
    }

    bool canChangeMasterSend(te::AudioTrack& leader, bool grouped) const
    {
        if (!mixerLive())
            return false;
        if (ordinaryTransport())
            return true;
        const auto writable = [](te::AudioTrack& track) {
            auto* gate = audioRouting::routingPlugin<te::VolumeAndPanPlugin>(track, audioRouting::directRole);
            return gate && !gate->volParam->hasAutomationPoints();
        };
        if (grouped && actionSelection.tracks.contains(leader.itemID))
            for (auto* track : arrangementAndMixerTracks())
                if (actionSelection.tracks.contains(track->itemID)
                    && mixerSwitchValue(*track, MixerStrip::masterSend) && !writable(*track))
                    return false;
        return writable(leader);
    }

    void setMixerSwitch(te::AudioTrack& leader, MixerStrip::Control control, bool requested)
    {
        if (!mixerLive() || (control == MixerStrip::masterSend && !canChangeMasterSend(leader, true)))
            return;

        const bool mute = control == MixerStrip::mute;
        auto& undo = edit->getUndoManager();
        undo.beginNewTransaction(control == MixerStrip::masterSend ? "Master Send" : mute ? "Mute tracks" : "Solo tracks");
        const auto apply = [&](te::AudioTrack& track) {
            if (control == MixerStrip::solo && drumMaster::isDrum(track) && !track.isProcessing(false))
                return;
            if (const auto state = mixerSwitchValue(track, control); state && *state != requested)
            {
                if (control == MixerStrip::masterSend)
                    audioRouting::setMasterSend(track, requested);
                else
                    // Tracktion's mute and solo setters do not record undo.
                    track.state.setProperty(mute ? te::IDs::mute : te::IDs::solo, requested, &undo);
            }
        };
        apply(leader);
        if (actionSelection.tracks.contains(leader.itemID))
            for (auto* track : arrangementAndMixerTracks())
                if (track != &leader && actionSelection.tracks.contains(track->itemID))
                    apply(*track);
        undo.beginNewTransaction();
        updateControls();
    }

    void changeMixerSwitch(MixerStrip& strip, MixerStrip::Control control)
    {
        auto* leader = trackForID(strip.id);
        if (!leader || !mixerLive())
            return;
        if (!actionSelection.tracks.contains(strip.id))
            selectMixerTrack(strip.id, false);
        if (const auto state = mixerSwitchValue(*leader, control))
            setMixerSwitch(*leader, control, !*state);
    }

    bool ownsMixerGesture(MixerStrip& strip) const
    {
        return parameterGesture == &strip.volume || parameterGesture == &strip.pan
            || std::any_of(strip.eq.begin(), strip.eq.end(), [this](const auto& slider) { return parameterGesture == &slider; })
            || std::any_of(strip.sends.begin(), strip.sends.end(), [this](const auto& slider) { return parameterGesture == &slider; });
    }

    void finishMixerGesture()
    {
        mixerGestureValues.clear();
        if (parameterGesture
            && std::any_of(mixerStrips.begin(), mixerStrips.end(), [this](const auto& strip) { return ownsMixerGesture(*strip); }))
            finishParameterGesture(*parameterGesture);
    }

    void refreshMixerStrip(MixerStrip& strip)
    {
        const auto target = resolveMixerChannel(strip.id);
        const auto refresh = [&](MixerStrip::Parameter parameter) {
            auto& slider = strip.slider(parameter);
            const auto value = mixerParameterValue(target, parameter);
            slider.setEnabled(value.has_value() && canMixGroup(target, parameter));
            if (value && parameterGesture != &slider && !slider.isMouseButtonDown())
                slider.setValue(*value, ju::dontSendNotification);
            refreshAutomationDot(slider, target, parameter);
        };
        refresh(MixerStrip::gain);
        refresh(MixerStrip::balance);
        for (const auto band : { MixerStrip::lowEQ, MixerStrip::midEQ, MixerStrip::highEQ })
            refresh(band);
        refreshMixerSends(strip, target);
    }

    void refreshMixerSends(MixerStrip& strip, const MixerTarget& target)
    {
        const auto state = mixerSwitchValue(target, MixerStrip::masterSend);
        const bool live = mixerLive();
        strip.masterSendButton.setEnabled(state && target.track && canChangeMasterSend(*target.track, true));
        strip.masterSendButton.setToggleState(state.value_or(false), ju::dontSendNotification);
        for (size_t index = 0; index < strip.sends.size(); ++index)
        {
            auto& slider = strip.sends[index];
            const auto parameter = static_cast<MixerStrip::Parameter>(MixerStrip::fx1Send + index);
            const auto level = mixerParameterValue(target, parameter);
            slider.setEnabled(level.has_value() && live && canMixGroup(target, parameter));
            if (level && parameterGesture != &slider && !slider.isMouseButtonDown())
                slider.setValue(*level, ju::dontSendNotification);
            refreshAutomationDot(slider, target, parameter);
        }
    }

    void resetMixerPeak(MixerStrip& strip)
    {
        if (const auto found = meters.find(strip.id); found != meters.end())
        {
            found->second->resetPeak();
            strip.level.setReading(found->second->stereo);
        }
        updateControls();
    }

    void refreshMixer()
    {
        if (!panels.mixerOpen)
        {
            for (const auto& strip : mixerStrips)
                refreshMixerSends(*strip, resolveMixerChannel(strip->id));
            return;
        }

        const auto tracks = visibleTracks(mixerDrumsExpanded);
        size_t index = 0;
        bool changed = false;
        bool overviewChanged = false;
        for (auto* track : tracks)
        {
            const auto position = mixerStrips.begin() + static_cast<std::ptrdiff_t>(index);
            const auto found = std::find_if(position, mixerStrips.end(),
                [track](const auto& strip) { return strip->id == track->itemID; });
            if (found == mixerStrips.end())
            {
                auto strip = std::make_unique<MixerStrip>(*this, track->itemID);
                mixerTracks.addAndMakeVisible(*strip);
                mixerStrips.insert(position, std::move(strip));
                changed = true;
            }
            else if (found != position)
            {
                std::rotate(position, found, found + 1);
                changed = true;
            }

            const bool master = drumMaster::isMaster(*track);
            const ju::String detail = master ? "Drum Master"
                : drumMaster::isLane(*track) ? "Drum Lane" : trackTypeName(trackType(*track));
            auto& strip = *mixerStrips[index++];
            const auto colour = trackColour(*track);
            const bool selected = actionSelection.tracks.contains(track->itemID);
            overviewChanged |= strip.colour != colour || strip.selected != selected;
            strip.setIdentity(track->getName(), detail, colour);
            strip.expandDrums.setVisible(master);
            if (master)
            {
                strip.expandDrums.setButtonText(mixerDrumsExpanded ? "<<" : ">>");
                strip.expandDrums.setTooltip(mixerDrumsExpanded ? "Hide drum lanes" : "Show drum lanes");
            }
            if (strip.selected != selected)
            {
                strip.selected = selected;
                strip.repaint();
            }
            strip.controls[MixerStrip::mute].setToggleState(track->isMuted(false), ju::dontSendNotification);
            strip.controls[MixerStrip::solo].setToggleState(track->isSolo(false), ju::dontSendNotification);
            strip.controls[MixerStrip::mute].setEnabled(mixerLive());
            strip.controls[MixerStrip::solo].setEnabled(mixerLive());
            refreshMixerStrip(strip);
            const auto meter = meters.find(strip.id);
            strip.level.setReading(meter != meters.end() && meter->second->source != nullptr
                                       ? meter->second->stereo : std::array<MeterReading, 2>{});
        }
        if (index != mixerStrips.size())
        {
            for (auto it = mixerStrips.begin() + static_cast<std::ptrdiff_t>(index); it != mixerStrips.end(); ++it)
            {
                auto& strip = **it;
                if (parameterGesture && (ownsMixerGesture(strip) || mixerGestureValues.contains(strip.id)))
                    finishMixerGesture();
            }
            mixerStrips.resize(index);
            changed = true;
        }
        if (changed)
            layoutMixer();
        mixerTimeline.refresh(changed || overviewChanged);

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
    bool mixerDrumsExpanded = false;
    MixerViewport mixerViewport;
    MixerOverview mixerTimeline { *this };
    ju::Label mixerAutomation { "Automation selection", "" };
    ju::TextButton autoReadButton { "Auto ON" };
    ju::TextButton autoRecButton { "AUTO REC" };
    EffectParameterStyle mixerParameterStyle { true };
    std::vector<std::unique_ptr<MixerStrip>> mixerStrips;
    MixerValues mixerGestureValues;
    ju::Component::SafePointer<ju::Component> mixerPreviousFocus;
    std::unique_ptr<Meter> masterMixerMeter;
