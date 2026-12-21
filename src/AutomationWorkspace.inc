// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

    using AutomationDestination = MixerStrip::Destination;
    std::vector<AutomationDestination> automationSelection;
    std::optional<AutomationDestination> displayedAutomation;
    bool autoSelecting = false, autoEditing = false;
    ju::TextButton autoSelectButton { "Auto Select" }, autoEditButton { "Auto Edit" };

    bool validAutomationWindow() const
    {
        return edit && timeSelection && !timeSelection->isEmpty();
    }

    bool automationContains(const AutomationDestination& destination) const
    {
        return std::find(automationSelection.begin(), automationSelection.end(), destination)
            != automationSelection.end();
    }

    void setAutoSelect(bool active)
    {
        autoSelecting = active && panels.mixerOpen && validAutomationWindow();
        if (!autoSelecting)
        {
            automationSelection.clear();
            displayedAutomation.reset();
            autoEditing = false;
        }
    }

    void reconcileAutomation()
    {
        if (!panels.mixerOpen || !validAutomationWindow())
            return setAutoSelect(false);
        std::erase_if(automationSelection, [this](const auto& destination) {
            return !mixerAutomationParameter(destination);
        });
        if (automationSelection.empty())
        {
            displayedAutomation.reset();
            autoEditing = false;
        }
        else if (!displayedAutomation || !automationContains(*displayedAutomation))
            displayedAutomation = automationSelection.front();
    }

    void toggleAutomation(AutomationDestination destination)
    {
        if (!autoSelecting || autoEditing || !validAutomationWindow() || !mixerAutomationParameter(destination))
            return;
        if (!std::erase(automationSelection, destination))
            automationSelection.push_back(destination);
        reconcileAutomation();
        updateControls();
    }

    struct AutomationEditor final : ju::Component, ju::ListBoxModel
    {
        explicit AutomationEditor(MainGui& gui) : owner(gui)
        {
            for (auto* field : { &nodeTime, &nodeValue })
            {
                addAndMakeVisible(field);
                field->setEditable(true, true, false);
                field->setColour(ju::Label::backgroundColourId, ju::Colour(0xff161d23));
                field->setColour(ju::Label::outlineColourId, ju::Colour(0xff516674));
                field->onTextChange = [this, field] {
                    editNumber(field == &nodeTime, field->getText());
                    refreshFields();
                    owner.updateControls();
                };
            }
            addAndMakeVisible(parameters);
            parameters.setRowHeight(32);
            parameters.setMultipleSelectionEnabled(false);
            parameters.setWantsKeyboardFocus(false);
            parameters.setModel(this);
            addAndMakeVisible(mode);
            addAndMakeVisible(clearButton);
            mode.setWantsKeyboardFocus(false);
            clearButton.setWantsKeyboardFocus(false);
            mode.setClickingTogglesState(true);
            mode.setTooltip("DRAW clicks add or delete. SELECT drags a box or sets the paste cursor.");
            mode.onClick = [this] { mode.setButtonText(mode.getToggleState() ? "SELECT" : "DRAW"); };
            clearButton.onClick = [this] { confirmClear(); };
        }

        void resized() override
        {
            auto list = getLocalBounds().removeFromLeft(ju::jmin(260, getWidth() / 3));
            auto tools = list.removeFromTop(26);
            mode.setBounds(tools.removeFromLeft(76));
            clearButton.setBounds(tools);
            parameters.setBounds(list);
            const auto plot = graph();
            const auto footer = plot.withY(plot.getBottom() + 5).withHeight(24);
            const int width = ju::jmin(106, ju::jmax(0, (footer.getWidth() - 104) / 2));
            nodeTime.setBounds(footer.withX(footer.getCentreX() - width).withWidth(width));
            nodeValue.setBounds(footer.withX(footer.getCentreX() + 50).withWidth(width));
        }

        int getNumRows() override { return static_cast<int>(owner.automationSelection.size()); }

        void paintListBoxItem(int row, ju::Graphics& g, int width, int height, bool selected) override
        {
            if (!ju::isPositiveAndBelow(row, getNumRows()))
                return;
            const auto& destination = owner.automationSelection[static_cast<size_t>(row)];
            const auto target = owner.resolveMixerChannel(destination.channel);
            ju::String name;
            if (const auto* bus = std::get_if<InspectorBus>(&destination.channel))
                name = *bus == InspectorBus::master ? "Master" : *bus == InspectorBus::fx1 ? "FX1" : "FX2";
            else if (target.track)
                name = target.track->getName();
            const auto parameter = std::get<MixerStrip::Parameter>(destination.parameter);
            const auto label = parameter == MixerStrip::gain ? "Volume" : parameter == MixerStrip::balance ? "Pan"
                             : parameter == MixerStrip::fx1Send ? "FX1 send" : "FX2 send";
            g.fillAll(ju::Colour(selected ? 0xff355260 : 0xff22272c));
            g.setColour(selected ? ju::Colour(0xffffb329) : ju::Colours::white);
            g.drawFittedText(name + " / " + label, 6, 0, width - 12, height, ju::Justification::centredLeft, 2);
        }

        void selectedRowsChanged(int row) override
        {
            if (!ju::isPositiveAndBelow(row, getNumRows()))
                return;
            owner.displayedAutomation = owner.automationSelection[static_cast<size_t>(row)];
            syncTarget();
            repaint();
        }

        void refresh()
        {
            syncTarget();
            refreshFields();
            clearButton.setEnabled(editable() && owner.mixerAutomationParameter(*target)->hasAutomationPoints());
            const auto& selection = owner.automationSelection;
            const auto current = std::find(selection.begin(), selection.end(), *owner.displayedAutomation);
            const int index = static_cast<int>(current - selection.begin());
            parameters.updateContent();
            if (parameters.getSelectedRow() != index)
                parameters.selectRow(index);
            parameters.repaint();
            repaint();
        }

        #include "AutomationNodes.inc"

        void configureScale(MixerStrip::Parameter parameter)
        {
            if (scaleParameter != parameter)
            {
                scaleParameter = parameter;
                if (parameter == MixerStrip::balance)
                {
                    mixerAutomation::configurePan(scale);
                    scale.setSkewFactor(1.0);
                }
                else if (parameter == MixerStrip::gain)
                    mixerAutomation::configureVolume(scale);
                else
                    configureSendSlider(scale, audioRouting::buses[parameter - MixerStrip::fx1Send], 40, 20);
            }
        }

        void paint(ju::Graphics& g) override
        {
            g.fillAll(ju::Colour(0xff17191c));
            if (!owner.displayedAutomation || !owner.validAutomationWindow())
                return;
            const auto& destination = *owner.displayedAutomation;
            auto* control = owner.mixerAutomationParameter(destination);
            if (!control)
                return;
            const auto parameter = std::get<MixerStrip::Parameter>(destination.parameter);
            syncTarget();
            auto margins = getLocalBounds().withTrimmedLeft(parameters.getWidth()).reduced(10, 14);
            margins.removeFromBottom(22);
            auto labels = margins.removeFromLeft(64);

            const auto plot = graph();
            if (plot.getWidth() < 2 || plot.getHeight() < 2)
                return;
            const auto window = *owner.timeSelection;
            const double start = window.getStart().inSeconds(), duration = window.getLength().inSeconds();
            const auto xFor = [&](te::TimePosition time) {
                return static_cast<float>(plot.getX() + plot.getWidth() * (time.inSeconds() - start) / duration);
            };
            const auto& tempo = owner.edit->tempoSequence;
            const int lastBar = tempo.toBarsAndBeats(window.getEnd()).bars;
            int labelEnd = plot.getX(), previousLine = plot.getX() - 3;
            g.setFont(ju::FontOptions(12.0f));
            for (int bar = tempo.toBarsAndBeats(window.getStart()).bars; bar <= lastBar; ++bar)
            {
                const int x = ju::roundToInt(xFor(owner.barTime(bar)));
                if (x < plot.getX() || x - previousLine < 3)
                    continue;
                previousLine = x;
                g.setColour(ju::Colour(0xff303942));
                g.drawVerticalLine(x, 0, static_cast<float>(plot.getBottom()));
                const auto number = ju::String(bar + 1);
                const int width = number.length() * 9 + 5;
                if (x >= labelEnd && x + width <= plot.getRight())
                {
                    g.setColour(ju::Colours::lightgrey);
                    g.drawText(number, x + 3, 0, width, 14, ju::Justification::centredLeft);
                    labelEnd = x + width + 4;
                }
            }
            g.setColour(ju::Colours::lightgrey);
            g.drawText("Time", nodeTime.getBounds().translated(-46, 0).withWidth(42), ju::Justification::centredRight);
            g.drawText("Value", nodeValue.getBounds().translated(-46, 0).withWidth(42), ju::Justification::centredRight);
            if (plot.getWidth() > 530)
            {
                const auto times = plot.withY(nodeTime.getY()).withHeight(24);
                g.drawText(ju::String(start, 3) + " s", times, ju::Justification::centredLeft);
                g.drawText(ju::String(start + duration, 3) + " s", times, ju::Justification::centredRight);
            }
            for (int i = 0; i <= 4; ++i)
            {
                const int y = plot.getBottom() - plot.getHeight() * i / 4;
                g.setColour(ju::Colour(0xff384450));
                g.drawHorizontalLine(y, static_cast<float>(plot.getX()), static_cast<float>(plot.getRight()));
                const auto value = scale.proportionOfLengthToValue(i / 4.0);
                g.setColour(ju::Colours::lightgrey);
                g.drawText(ju::String(value, 1) + (parameter == MixerStrip::balance ? "" : " dB"),
                           labels.getX(), y - 9, labels.getWidth() - 5, 18, ju::Justification::centredRight);
            }

            // Read the native curve even when bypassed. An empty curve shows
            // only the explicit level and never acquires boundary points.
            auto& curve = control->getCurve();
            const bool populated = control->hasAutomationPoints();
            const auto yFor = [&](float native) {
                return static_cast<float>(plot.getBottom() - plot.getHeight() * position(native));
            };
            ju::Path path;
            for (int x = 0; x <= plot.getWidth(); ++x)
            {
                const auto time = te::TimePosition::fromSeconds(start + duration * x / plot.getWidth());
                const float y = yFor(populated ? curve.getValueAt(time) : control->getCurrentExplicitValue());
                if (x == 0)
                    path.startNewSubPath(static_cast<float>(plot.getX()), y);
                else
                    path.lineTo(static_cast<float>(plot.getX() + x), y);
            }
            g.setColour(populated ? ju::Colour(0xffffb329) : ju::Colours::grey);
            g.strokePath(path, ju::PathStrokeType(2.0f));
            for (int i = 0; i < curve.getNumPoints(); ++i)
            {
                const auto time = curve.getPointTime(i);
                if (time >= window.getStart() && time <= window.getEnd())
                {
                    g.setColour(contains(read(curve, i)) ? ju::Colours::white : ju::Colour(0xffffb329));
                    g.fillEllipse(xFor(time) - 4, yFor(curve.getPointValue(i)) - 4, 8, 8);
                }
            }
            g.setColour(ju::Colours::skyblue);
            if (cursor && inside(snap(*cursor)))
                g.drawVerticalLine(ju::roundToInt(xFor(te::TimePosition::fromSeconds(snap(*cursor)))),
                                   static_cast<float>(plot.getY()), static_cast<float>(plot.getBottom()));
            if (gesture == Gesture::box)
                g.drawRect(ju::Rectangle<int>(anchor, pointer));
            for (auto node : preview)
            {
                const auto p = point(node);
                g.fillEllipse(p.x - 5, p.y - 5, 10, 10);
            }
            const auto head = owner.edit->getTransport().getPosition();
            if (head >= window.getStart() && head <= window.getEnd())
            {
                g.setColour(ju::Colours::limegreen);
                g.drawVerticalLine(ju::roundToInt(xFor(head)), static_cast<float>(plot.getY()),
                                   static_cast<float>(plot.getBottom()));
            }
        }

        MainGui& owner;
        ju::ListBox parameters;
        ju::Slider scale;
        std::optional<MixerStrip::Parameter> scaleParameter;
    } automationEditor { *this };

    void refreshAutomationWorkspace()
    {
        reconcileAutomation();
        if (autoSelecting)
            autoSelectButton.setColour(ju::TextButton::buttonOnColourId, EffectParameterStyle::automationPulse());
        autoSelectButton.setEnabled(validAutomationWindow() && !autoEditing);
        autoSelectButton.setToggleState(autoSelecting, ju::dontSendNotification);
        autoEditButton.setEnabled(!automationSelection.empty());
        autoEditButton.setButtonText(autoEditing ? "Back to Mixer" : "Auto Edit");
        mixerAutomation.setText(autoSelecting ? ju::String(static_cast<int>(automationSelection.size())) + " selected"
                                : validAutomationWindow() ? "" : "Select a time window", ju::dontSendNotification);
        mixerViewport.setVisible(!autoEditing);
        automationEditor.setVisible(autoEditing);
        if (autoEditing)
            automationEditor.refresh();
        else if (automationEditor.target)
        {
            automationEditor.target.reset();
            automationEditor.resetSelection();
        }
    }
