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
            addAndMakeVisible(parameters);
            parameters.setRowHeight(32);
            parameters.setMultipleSelectionEnabled(false);
            parameters.setWantsKeyboardFocus(false);
            parameters.setModel(this);
        }

        void resized() override
        {
            parameters.setBounds(getLocalBounds().removeFromLeft(ju::jmin(260, getWidth() / 3)));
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
            repaint();
        }

        void refresh()
        {
            const auto& selection = owner.automationSelection;
            const auto current = std::find(selection.begin(), selection.end(), *owner.displayedAutomation);
            const int index = static_cast<int>(current - selection.begin());
            parameters.updateContent();
            if (parameters.getSelectedRow() != index)
                parameters.selectRow(index);
            parameters.repaint();
            repaint();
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

            auto plot = getLocalBounds().withTrimmedLeft(parameters.getWidth()).reduced(10, 14);
            auto times = plot.removeFromBottom(22);
            auto labels = plot.removeFromLeft(64);
            times.removeFromLeft(64);
            if (plot.getWidth() < 2 || plot.getHeight() < 2)
                return;
            const auto window = *owner.timeSelection;
            const double start = window.getStart().inSeconds(), duration = window.getLength().inSeconds();
            g.setColour(ju::Colours::lightgrey);
            g.drawText(ju::String(start, 3) + " s", times, ju::Justification::centredLeft);
            g.drawText(ju::String(start + duration, 3) + " s", times, ju::Justification::centredRight);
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
                const auto value = ju::jlimit(scale.getMinimum(), scale.getMaximum(),
                                               mixerDisplayValue(parameter, native));
                return static_cast<float>(plot.getBottom() - plot.getHeight() * scale.valueToProportionOfLength(value));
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
            const auto xFor = [&](te::TimePosition time) {
                return static_cast<float>(plot.getX() + plot.getWidth() * (time.inSeconds() - start) / duration);
            };
            for (int i = 0; i < curve.getNumPoints(); ++i)
            {
                const auto time = curve.getPointTime(i);
                if (time >= window.getStart() && time <= window.getEnd())
                    g.fillEllipse(xFor(time) - 4, yFor(curve.getPointValue(i)) - 4, 8, 8);
            }
            const auto head = owner.edit->getTransport().getPosition();
            if (head >= window.getStart() && head <= window.getEnd())
            {
                g.setColour(ju::Colours::white);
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
    }
