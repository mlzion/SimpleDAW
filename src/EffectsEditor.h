// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

inline void toggleEffectBypass(te::Plugin& plugin)
{
    plugin.edit.getUndoManager().beginNewTransaction("Effect bypass");
    plugin.setEnabled(!plugin.isEnabled());
    plugin.edit.getUndoManager().beginNewTransaction();
}

inline constexpr std::array<const char*, 3> eqGainIDs {
    "Low-pass gain", "Mid gain 1", "High-pass gain"
};

class EffectsEditor final : public ju::Component, private ju::Timer
{
public:
    EffectsEditor(ju::PropertiesFile& settings, std::function<te::Edit*()> getEdit, std::function<void()> onClose,
                  std::function<void()> onBypassChanged)
        : edit(std::move(getEdit)), presetStore(settings),
          presetDirectory(settings.getFile().getSiblingFile("Preset Cabinet Media"))
    {
        for (auto* label : { &title, &mixGuide })
        {
            label->setColour(ju::Label::textColourId, ju::Colours::white);
            addAndMakeVisible(*label);
        }
        title.setFont(ju::FontOptions(20.0f, ju::Font::bold));
        title.setMinimumHorizontalScale(0.65f);
        addAndMakeVisible(bypass);
        bypass.onClick = [this, onBypassChanged] {
            if (target && !edit()->getTransport().isRecording())
                if (auto* plugin = resolve(*target).second)
                {
                    toggleEffectBypass(*plugin);
                    refresh();
                    onBypassChanged();
                }
        };
        mixGuide.setFont(ju::FontOptions(14.0f));
        addAndMakeVisible(closeButton);
        closeButton.onClick = std::move(onClose);
        addAndMakeVisible(presetBox);
        presetBox.setTitle("Effect preset");
        presetBox.setTextWhenNothingSelected("Presets");
        presetBox.onChange = [this] {
            if (ju::isPositiveAndBelow(presetBox.getSelectedId() - 1, static_cast<int>(presets.size())))
            {
                const auto& preset = presets[static_cast<size_t>(presetBox.getSelectedId() - 1)];
                if (!applyPreset(preset) && retiredComparison::usesB(preset))
                    ju::AlertWindow::showMessageBoxAsync(ju::MessageBoxIconType::WarningIcon, "WF5C2 preset unavailable",
                        "This preset requires the archived WF5C2 comparison build. Current settings were kept.", "OK", this);
            }
        };
        addAndMakeVisible(savePresetButton);
        savePresetButton.onClick = [this] { promptForPresetName(); };
        addAndMakeVisible(inputMeter);
        addAndMakeVisible(outputMeter);
        addAndMakeVisible(gainReduction);
        gainReduction.setJustificationType(ju::Justification::centredRight);
        gainReduction.setMinimumHorizontalScale(0.65f);
        for (auto* component : std::array<ju::Component*, 5>{ &cabinetCaption, &cabinetChoice, &cabinetLoad, &cabinetBypass, &cabinetStatus })
            addChildComponent(component);
        cabinetChoice.setTitle("Cabinet impulse response");
        cabinetChoice.onChange = [this] {
            auto* amp = selectedAmp();
            const auto index = cabinetChoice.getSelectedId() - 1;
            if (amp && ju::isPositiveAndBelow(index, static_cast<int>(cabinetIR::factories.size())))
                changeCabinet(*amp, cabinetIR::factories[static_cast<size_t>(index)].id, {});
        };
        cabinetBypass.onClick = [this] {
            if (auto* amp = selectedAmp(); amp && !amp->edit.getTransport().isRecording())
            {
                auto& undo = amp->edit.getUndoManager();
                undo.beginNewTransaction("Toggle cabinet bypass");
                const auto disabled = static_cast<bool>(amp->state.getProperty(cabinetIR::bypass, false));
                amp->state.setProperty(cabinetIR::bypass, !disabled, &undo);
                undo.beginNewTransaction();
                refresh();
            }
        };
        cabinetLoad.onClick = [this] { chooseCabinetFile(); };
        addChildComponent(retiredNotice);
        retiredNotice.setText("WF5C2 B unavailable · Dry signal", ju::dontSendNotification);
        retiredNotice.setMinimumHorizontalScale(.65f);
        addChildComponent(convertNative);
        convertNative.onClick = [this, onBypassChanged = std::move(onBypassChanged)] {
            if (auto* plugin = target ? resolve(*target).second : nullptr; plugin && retiredComparison::usesB(plugin->state)
                && !plugin->edit.getTransport().isPlaying() && !plugin->edit.getTransport().isRecording())
            {
                auto& undo = plugin->edit.getUndoManager();
                undo.beginNewTransaction("Convert unavailable DSP to native");
                plugin->state.removeProperty(retiredComparison::variant, &undo);
                const auto selected = ju::ValueTree::fromXml(plugin->state.getProperty("simpleDawSelectedPreset").toString());
                if (selected.isValid() && retiredComparison::usesB(selected))
                    plugin->state.removeProperty("simpleDawSelectedPreset", &undo);
                undo.beginNewTransaction();
                refresh();
                onBypassChanged();
            }
        };
        cabinetStatus.setMinimumHorizontalScale(.65f);
        setTitle("Effects Editor");
    }

    ~EffectsEditor() override { close(); }

    bool open(te::EditItemID trackID, te::EditItemID pluginID)
    {
        const Target requested { trackID, pluginID };
        auto* plugin = resolve(requested).second;
        if (!plugin)
            return false;

        const auto* definitions = parameterDefinitions(*plugin);
        if (!definitions)
            return false;

        close();
        target = requested;
        for (auto* component : std::array<ju::Component*, 5>{ &cabinetCaption, &cabinetChoice, &cabinetLoad, &cabinetBypass, &cabinetStatus })
            component->setVisible(selectedAmp() != nullptr);
        for (const auto& definition : *definitions)
        {
            auto parameter = plugin->getAutomatableParameterByID(definition.id);
            if (!parameter)
                continue;
            auto& control = *controls.emplace_back(std::make_unique<Control>(definition, *parameter, parameterStyle));
            addAndMakeVisible(control);
            auto& slider = control.slider;
            control.value.onTextChange = [this, &control] {
                if (auto parameter = parameterFor(control))
                {
                    if (const auto entered = control.parse(control.value.getText()))
                        control.slider.setValue(control.mapRatio(parameter->getValueRange().clipValue(*entered)),
                                                ju::sendNotificationSync);
                    control.update(*parameter);
                }
            };
            slider.onDragStart = [this, &control] {
                if (parameterFor(control))
                    edit()->getUndoManager().beginNewTransaction(control.name.getText());
            };
            slider.onDragEnd = [this] {
                if (auto* project = edit())
                    project->getUndoManager().beginNewTransaction();
            };
            slider.onValueChange = [this, &control] {
                auto parameter = parameterFor(control);
                if (!parameter)
                    return;
                const auto value = control.mapRatio(static_cast<float>(control.slider.getValue()));
                const bool dragging = control.slider.getThumbBeingDragged() >= 0;
                auto& history = edit()->getUndoManager();
                if (!dragging)
                    history.beginNewTransaction(control.name.getText());
                parameter->setParameter(parameter->getValueRange().clipValue(value), ju::sendNotification);
                if (!dragging)
                    history.beginNewTransaction();
                control.update(*parameter);
                if (target)
                    if (auto* selected = resolve(*target).second)
                        refreshPreset(*selected);
            };
        }
        meterTarget = plugin;
        if (isVisible())
            beginMetering(*plugin);
        gainReduction.setVisible(dynamic_cast<te::CompressorPlugin*>(plugin)
            || dynamic_cast<batch2::Limiter*>(plugin) || dynamic_cast<batch2::NoiseGate*>(plugin));
        loadPresets(*plugin);
        mixGuide.setVisible(dynamic_cast<te::ReverbPlugin*>(plugin) != nullptr);
        refresh();
        resized();
        return true;
    }

    static bool applyHistory(te::Edit& project, bool redo, bool* pluginListChanged = nullptr)
    {
        struct ChangedProperties final : ju::ValueTree::Listener
        {
            void valueTreePropertyChanged(ju::ValueTree& tree, const ju::Identifier& property) override
            {
                if (tree.hasType(te::IDs::PLUGIN))
                    changes.emplace_back(tree, property);
            }

            void valueTreeChildAdded(ju::ValueTree&, ju::ValueTree& child) override
            {
                changedList |= child.hasType(te::IDs::PLUGIN);
            }
            void valueTreeChildRemoved(ju::ValueTree&, ju::ValueTree& child, int) override
            {
                changedList |= child.hasType(te::IDs::PLUGIN);
            }

            bool changedList = false;
            std::vector<std::pair<ju::ValueTree, ju::Identifier>> changes;
        } observed;

        bool applied = false;
        {
            project.state.addListener(&observed);
            const ju::ScopeGuard detach { [&] { project.state.removeListener(&observed); } };
            auto& history = project.getUndoManager();
            applied = redo ? history.redo() : history.undo();
        }

        // Tracktion restores the attached ValueTree property on undo. Its parameter listener
        // deliberately leaves the explicit value alone because normal changes may be from automation.
        if (pluginListChanged)
            *pluginListChanged = observed.changedList;
        te::Plugin::Ptr plugin;
        for (auto& [state, property] : observed.changes)
        {
            if (!plugin || plugin->state != state)
                plugin = te::findPluginForState(project, state);
            const auto* definitions = plugin ? parameterDefinitions(*plugin) : nullptr;
            ju::String parameterID;
            if (definitions)
                for (const auto& definition : *definitions)
                    if (definition.property == property)
                        parameterID = definition.id;
            if (dynamic_cast<te::EqualiserPlugin*>(plugin.get()))
            {
                const std::array properties { te::IDs::loGain, te::IDs::midGain1, te::IDs::hiGain };
                for (size_t index = 0; index < properties.size(); ++index)
                    if (properties[index] == property)
                        parameterID = eqGainIDs[index];
            }
            if (dynamic_cast<te::VolumeAndPanPlugin*>(plugin.get()))
            {
                // The Master plugin uses distinct parameter IDs for the same state properties.
                const bool isMaster = plugin.get() == project.getMasterVolumePlugin().get();
                if (property == te::IDs::volume)
                    parameterID = isMaster ? "master volume" : "volume";
                else if (property == te::IDs::pan)
                    parameterID = isMaster ? "master pan" : "pan";
            }
            if (property == te::IDs::auxSendSliderPos && dynamic_cast<te::AuxSendPlugin*>(plugin.get()))
                parameterID = "send level";
            if (parameterID.isEmpty())
                continue;
            if (auto parameter = plugin->getAutomatableParameterByID(parameterID))
            {
                // Undo of a first edit removes the property. Temporarily materialize the native
                // default so refreshing the parameter cannot create an undo step and discard Redo.
                const auto defaultValue = state.hasProperty(property) ? std::nullopt : parameter->getDefaultValue();
                if (defaultValue)
                    state.setProperty(property, *defaultValue, nullptr);
                // With a playback context Tracktion's explicit setter also
                // writes a sole point through Undo. Make that write a no-op
                // during history replay so the restored point and Redo survive.
                auto& curve = parameter->getCurve();
                const bool mixer = dynamic_cast<te::VolumeAndPanPlugin*>(plugin.get())
                                || dynamic_cast<te::AuxSendPlugin*>(plugin.get());
                if (mixer && curve.getNumPoints() == 1)
                {
                    auto point = curve.state.getChild(0);
                    const auto restored = point.getProperty(te::IDs::v);
                    point.setProperty(te::IDs::v, static_cast<float>(state[property]), nullptr);
                    parameter->updateFromAttachedValue();
                    point.setProperty(te::IDs::v, restored, nullptr);
                }
                else
                    parameter->updateFromAttachedValue();
                if (defaultValue)
                    state.removeProperty(property, nullptr);
            }
        }
        return applied;
    }

    bool isOpen() const { return target.has_value(); }

    void close()
    {
        stopTimer();
        if (meterTarget)
            meterTarget->simpleDawMeter.active.store(false, std::memory_order_relaxed);
        meterTarget = nullptr;
        target.reset();
        ++targetGeneration;
        currentPresetXml.clear();
        currentPreset = {};
        currentPresetValues.clear();
        for (const auto& control : controls)
        {
            if (control->slider.getThumbBeingDragged() >= 0)
                if (auto* project = edit())
                    project->getUndoManager().beginNewTransaction();
            control->slider.onDragEnd = nullptr;
        }
        controls.clear();
    }

    bool refresh()
    {
        if (!target)
            return false;
        const auto [track, plugin] = resolve(*target);
        if (!plugin)
            return false;

        const auto type = plugin->getPluginType();
        int occurrence = 0;
        const auto& list = track ? track->pluginList : edit()->getMasterPluginList();
        for (auto* insert : list)
        {
            if (insert->getPluginType() == type)
                ++occurrence;
            if (insert == plugin)
                break;
        }
        title.setText(plugin->getName() + " " + ju::String(occurrence) + "  |  " + (track ? track->getName() : ju::String("Master")),
                      ju::dontSendNotification);
        const bool enabled = plugin->isEnabled();
        bypass.setButtonText(enabled ? "ACTIVE" : "BYPASSED");
        updateBypassIndicator(bypass, !enabled);
        bypass.setEnabled(!edit()->getTransport().isRecording());
        for (const auto& control : controls)
            if (auto parameter = plugin->getAutomatableParameterByID(control->definition.id))
            {
                control->slider.setColour(ju::Slider::trackColourId,
                                          enabled ? ju::Colour(0xff44bddb) : ju::Colour(0xff65808a));
                control->update(*parameter);
            }
        refreshPreset(*plugin);
        const auto retired = retiredComparison::usesB(plugin->state);
        savePresetButton.setEnabled(!retired);
        convertNative.setEnabled(!plugin->edit.getTransport().isPlaying() && !plugin->edit.getTransport().isRecording());
        if (retired != retiredNotice.isVisible())
        {
            retiredNotice.setVisible(retired);
            convertNative.setVisible(retired);
            resized();
        }
        if (auto* amp = selectedAmp())
            refreshCabinet(*amp);
        return true;
    }

    void visibilityChanged() override
    {
        if (meterTarget && isVisible())
            beginMetering(*meterTarget);
        else
        {
            stopTimer();
            if (meterTarget)
                meterTarget->simpleDawMeter.active.store(false, std::memory_order_relaxed);
        }
    }

    void setActive(bool active)
    {
        if (active != highlighted)
        {
            highlighted = active;
            repaint();
        }
    }

    void paint(ju::Graphics& graphics) override
    {
        graphics.fillAll(ju::Colours::black);
        graphics.setColour(highlighted ? ju::Colours::white : ju::Colours::dimgrey);
        graphics.drawRect(getLocalBounds(), 2);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced(9, 6);
        const auto header = area.removeFromTop(30);
        auto actions = header.withTrimmedLeft(std::max(0, header.getWidth() - 154));
        closeButton.setBounds(actions.removeFromRight(62));
        actions.removeFromRight(4);
        bypass.setBounds(actions);
        auto presets = header.withSizeKeepingCentre(ju::jlimit(0, 286, header.getWidth() - 324), header.getHeight());
        title.setBounds(header.withRight(presets.getX() - 8));
        savePresetButton.setBounds(presets.removeFromRight(ju::jmin(94, presets.getWidth() / 2)));
        presetBox.setBounds(presets.withTrimmedRight(4));
        if (retiredNotice.isVisible())
        {
            auto row = area.removeFromBottom(28);
            convertNative.setBounds(row.removeFromRight(210).reduced(2, 1));
            retiredNotice.setBounds(row);
        }
        if (cabinetChoice.isVisible())
        {
            auto row = area.removeFromBottom(29);
            cabinetCaption.setBounds(row.removeFromLeft(65));
            cabinetBypass.setBounds(row.removeFromRight(122).reduced(2, 1));
            cabinetLoad.setBounds(row.removeFromRight(83).reduced(2, 1));
            cabinetChoice.setBounds(row.removeFromLeft(ju::jmax(0, ju::jmin(250, row.getWidth() - 85))).reduced(2, 1));
            cabinetStatus.setBounds(row.reduced(2, 1));
        }
        gainReduction.setBounds(gainReduction.isVisible() ? area.removeFromTop(19) : ju::Rectangle<int>{});
        if (mixGuide.isVisible())
            mixGuide.setBounds(area.removeFromBottom(18));
        const int meterWidth = ju::jlimit(68, 82, area.getWidth() / 8);
        outputMeter.setBounds(area.removeFromRight(meterWidth));
        inputMeter.setBounds(area.removeFromRight(meterWidth));
        for (size_t i = 0; i < controls.size(); ++i)
            controls[i]->setBounds(area.removeFromLeft(area.getWidth() / static_cast<int>(controls.size() - i)).reduced(2, 0));
    }

private:
    friend class MainGui;

    static ju::Colour bypassFlashColour(double elapsedMs)
    {
        return std::fmod(elapsedMs, 1600.0) < 800.0 ? ju::Colour(0xffffdf53) : ju::Colour(0xffb69f57);
    }

    static void updateBypassIndicator(ju::TextButton& button, bool bypassed)
    {
        button.setToggleState(bypassed, ju::dontSendNotification);
        if (bypassed)
        {
            button.setColour(ju::TextButton::buttonOnColourId, bypassFlashColour(ju::Time::getMillisecondCounterHiRes()));
            button.setColour(ju::TextButton::textColourOnId, ju::Colours::black);
        }
        else
        {
            button.removeColour(ju::TextButton::buttonOnColourId);
            button.removeColour(ju::TextButton::textColourOnId);
        }
    }

    struct Target { te::EditItemID track, plugin; };

    enum class Display { native, percent, ratio, toggle, frequency, decibels, milliseconds, directRatio, q, naturalPercent, rateHz, dial, choice, cents };

    static std::span<const char* const> choices(const ju::String& id)
    {
        static constexpr std::array clock { "Free", "Sync" }, sweep { "Up", "Down" };
        static constexpr std::array stageNames { "4", "6", "8", "12" };
        static constexpr std::array waveform { "Sine", "Triangle", "Square" };
        if (id == "sync") return clock;
        if (id == "division") return libraryFx::subdivisionNames;
        if (id == "stages") return stageNames;
        if (id == "shape") return waveform;
        if (id == "direction") return sweep;
        return {};
    }

    struct Definition
    {
        const char* id;
        ju::Identifier property;
        Display display = Display::native;
        const char* title = nullptr;
    };

    static const std::vector<Definition>* parameterDefinitions(te::Plugin& plugin)
    {
        static const std::vector<Definition> reverb {
            { "room size", te::IDs::roomSize, Display::percent }, { "damping", te::IDs::damp, Display::percent },
            { "width", te::IDs::width, Display::percent }, { "wet level", te::IDs::wet },
            { "dry level", te::IDs::dry }, { "mode", te::IDs::mode, Display::toggle }
        };
        static const std::vector<Definition> compressor {
            { "threshold", te::IDs::threshold }, { "ratio", te::IDs::ratio, Display::ratio },
            { "attack", te::IDs::attack }, { "release", te::IDs::release }, { "output gain", te::IDs::outputDb }
        };
        static const std::vector<Definition> equaliser {
            { "Low-pass freq", te::IDs::loFreq, Display::frequency, "Low Hz" },
            { "Low-pass gain", te::IDs::loGain, Display::decibels, "Low Gain" },
            { "Low-pass Q", te::IDs::loQ, Display::q, "Low Q" },
            { "Mid freq 1", te::IDs::midFreq1, Display::frequency, "Low Mid Hz" },
            { "Mid gain 1", te::IDs::midGain1, Display::decibels, "Low Mid Gain" },
            { "Mid Q 1", te::IDs::midQ1, Display::q, "Low Mid Q" },
            { "Mid freq 2", te::IDs::midFreq2, Display::frequency, "High Mid Hz" },
            { "Mid gain 2", te::IDs::midGain2, Display::decibels, "High Mid Gain" },
            { "Mid Q 2", te::IDs::midQ2, Display::q, "High Mid Q" },
            { "High-pass freq", te::IDs::hiFreq, Display::frequency, "High Hz" },
            { "High-pass gain", te::IDs::hiGain, Display::decibels, "High Gain" },
            { "High-pass Q", te::IDs::hiQ, Display::q, "High Q" }
        };
        static const std::vector<Definition> limiter {
            { "threshold", batch2::threshold, Display::decibels, "Threshold" },
            { "release", batch2::release, Display::milliseconds }
        };
        static const std::vector<Definition> gate {
            { "threshold", batch2::threshold, Display::decibels },
            { "ratio", batch2::ratio, Display::directRatio },
            { "attack", batch2::attack, Display::milliseconds },
            { "release", batch2::release, Display::milliseconds }
        };
        static const auto libraryDefinitions = [] {
            std::array<std::vector<Definition>, libraryFx::count> result;
            for (size_t i = 0; i < result.size(); ++i)
                for (const auto& spec : libraryFx::definitions[i].parameters)
                {
                    Display display = Display::native;
                    switch (spec.units)
                    {
                        case libraryFx::Units::hz:
                            display = spec.high <= 10 ? Display::rateHz : Display::frequency;
                            break;
                        case libraryFx::Units::db: display = Display::decibels; break;
                        case libraryFx::Units::ms: display = Display::milliseconds; break;
                        case libraryFx::Units::percent: display = Display::naturalPercent; break;
                        case libraryFx::Units::cents: display = Display::cents; break;
                        case libraryFx::Units::q: display = Display::q; break;
                        case libraryFx::Units::dial: display = Display::dial; break;
                        case libraryFx::Units::choice: display = Display::choice; break;
                    }
                    const auto* title = libraryFx::hasSync(static_cast<libraryFx::Kind>(i)) && &spec == &libraryFx::definitions[i].parameters.front()
                        ? (i == libraryFx::delay ? "Free Time" : "Free Rate") : nullptr;
                    result[i].push_back({ spec.id, ju::Identifier(spec.id), display, title });
                }
            return result;
        }();
        static const auto ampDefinitions = [] {
            std::array<std::vector<Definition>, 5> result;
            for (size_t i = 0; i < result.size(); ++i)
                for (const auto& parameter : americanClean::Insert::definitionsFor(static_cast<americanClean::Model>(i)))
                    result[i].push_back({ parameter.id, ju::Identifier(parameter.id),
                        parameter.units == libraryFx::Units::db ? Display::decibels :
                        parameter.high == 1 ? Display::toggle : Display::dial });
            return result;
        }();
        if (auto* amp = dynamic_cast<americanClean::Insert*>(&plugin))
            return &ampDefinitions[static_cast<size_t>(amp->amplifierModel())];
        if (const auto* definition = libraryFx::find(plugin.getPluginType()))
            return &libraryDefinitions[static_cast<size_t>(definition - libraryFx::definitions.data())];
        if (dynamic_cast<batch2::Equaliser*>(&plugin))
            return &equaliser;
        if (dynamic_cast<batch2::Limiter*>(&plugin))
            return &limiter;
        if (dynamic_cast<batch2::NoiseGate*>(&plugin))
            return &gate;
        if (dynamic_cast<te::ReverbPlugin*>(&plugin))
            return &reverb;
        if (dynamic_cast<te::CompressorPlugin*>(&plugin))
            return &compressor;
        return nullptr;
    }

    struct Control final : ju::Component
    {
        Control(Definition descriptor, te::AutomatableParameter& parameter, EffectParameterStyle& style)
            : definition(descriptor), range(parameter.getValueRange())
        {
            name.setText(definition.title ? ju::String(definition.title) : parameter.getParameterName(), ju::dontSendNotification);
            name.setFont(ju::FontOptions(14.0f, ju::Font::bold));
            name.setJustificationType(ju::Justification::centred);
            name.setMinimumHorizontalScale(0.6f);
            value.setEditable(true, true, false);
            value.setTitle(parameter.getParameterName() + " value");
            value.setJustificationType(ju::Justification::centred);
            value.setFont(ju::FontOptions(14.0f));
            value.setColour(ju::Label::backgroundColourId, ju::Colour(0xff161d23));
            value.setColour(ju::Label::outlineColourId, ju::Colour(0xff516674));
            for (auto* label : { &name, &value })
            {
                label->setColour(ju::Label::textColourId, ju::Colours::white);
                addAndMakeVisible(*label);
            }
            addAndMakeVisible(slider);
            slider.setLookAndFeel(&style);
            slider.setWantsKeyboardFocus(true);
            slider.setTitle(name.getText());
            slider.setSliderStyle(ju::Slider::LinearVertical);
            slider.setTextBoxStyle(ju::Slider::NoTextBox, false, 0, 0);
            if (definition.display == Display::toggle || definition.display == Display::choice)
                slider.setRange(range.getStart(), range.getEnd(), 1.0);
            else
                slider.setParameterScale(range.getStart(), range.getEnd(), (definition.display == Display::frequency || definition.display == Display::rateHz)
                    ? ParameterSlider::Scale::logarithmic : range.getStart() < 0 && range.getEnd() > 0
                    ? ParameterSlider::Scale::bipolar : ParameterSlider::Scale::linear);
            if (definition.display == Display::native && ju::String(definition.id) == "threshold")
                slider.setSkewFactorFromMidPoint(0.1);
            if (const auto defaultValue = parameter.getDefaultValue())
                slider.setDoubleClickReturnValue(true, mapRatio(*defaultValue));
            slider.setScrollWheelEnabled(false);
            slider.onKeyStep = [this](int direction) {
                const auto current = slider.getValue();
                const auto increment = definition.display == Display::toggle || definition.display == Display::choice ? 1.0 : 0.0;
                const auto next = increment > 0 ? current + direction * increment
                    : slider.proportionOfLengthToValue(ju::jlimit(0.0, 1.0,
                        slider.valueToProportionOfLength(current) + direction * 0.01));
                slider.setValue(next, ju::sendNotificationSync);
            };
            slider.setColour(ju::Slider::backgroundColourId, ju::Colours::darkgrey);
            slider.setColour(ju::Slider::trackColourId, ju::Colours::cyan);
            slider.setColour(ju::Slider::thumbColourId, ju::Colours::lightgrey);
        }

        ~Control() override { slider.setLookAndFeel(nullptr); }

        std::optional<float> parse(ju::String text) const
        {
            const ju::String id(definition.id);
            text = text.trim().toLowerCase();
            if (definition.display == Display::choice)
            {
                const auto names = choices(id);
                for (size_t i = 0; i < names.size(); ++i)
                    if (text == ju::String(names[i]).toLowerCase())
                        return static_cast<float>(i);
                return {};
            }
            if (definition.display == Display::toggle)
            {
                if (text == "on") return 1.0f;
                if (text == "off") return 0.0f;
            }
            if (definition.display == Display::ratio && (text == "inf" || text == "inf:1"
                || text == "infinity" || text == ju::String(ju::CharPointer_UTF8("∞:1"))
                || text == ju::String(ju::CharPointer_UTF8("∞"))))
                return 0.0f;
            const bool wet = id == "wet level";
            const bool dry = id == "dry level";
            if ((wet || dry) && (text == "mute" || text == "-inf" || text == "-inf db"
                || text == ju::String(ju::CharPointer_UTF8("−∞"))))
                return 0.0f;
            const auto* unit = definition.display == Display::ratio || definition.display == Display::directRatio ? ":1"
                : definition.display == Display::percent || definition.display == Display::naturalPercent ? "%"
                : definition.display == Display::frequency || definition.display == Display::rateHz ? "hz"
                : definition.display == Display::milliseconds || id == "attack" || id == "release" ? "ms"
                : definition.display == Display::cents ? "ct"
                : definition.display == Display::decibels || id == "threshold" || wet || dry || id == "output gain" ? "db" : "";
            if (*unit && text.endsWith(unit))
                text = text.dropLastCharacters(ju::String(unit).length()).trimEnd();
            if (text.startsWithChar('+'))
            {
                text = text.substring(1);
                if (text.startsWithChar('-'))
                    return {};
            }
            const auto* begin = text.toRawUTF8();
            const auto* end = begin + std::strlen(begin);
            float number = 0;
            const auto parsed = std::from_chars(begin, end, number);
            if (parsed.ec != std::errc() || parsed.ptr != end || !std::isfinite(number))
                return {};
            if (definition.display == Display::percent)
                return number / 100.0f;
            if (definition.display == Display::ratio)
                return 1.0f / std::max(1.0f, number);
            if ((id == "threshold" && definition.display == Display::native) || wet || dry)
            {
                const auto scale = wet ? 3.0f : dry ? 2.0f : 1.0f;
                return ju::Decibels::decibelsToGain(ju::jlimit(-120.0f, 30.0f, number), -120.0f) / scale;
            }
            return number;
        }

        float mapRatio(float native) const
        {
            // The Compressor stores inverse ratio. Increasing the slider increases compression.
            return definition.display == Display::ratio ? range.getEnd() - native + range.getStart() : native;
        }

        ju::String format(te::AutomatableParameter& parameter, float native) const
        {
            if (definition.display == Display::percent)
                return ju::String(native * 100.0f, 1) + "%";
            const ju::String id(definition.id);
            if (id == "wet level" || id == "dry level")
                return native <= 0.0f ? ju::String("Mute")
                    : ju::String(ju::Decibels::gainToDecibels(native * (id == "wet level" ? 3.0f : 2.0f)), 1) + " dB";
            switch (definition.display)
            {
                case Display::frequency: return ju::String(native, 0) + " Hz";
                case Display::rateHz: return ju::String(native, 2) + " Hz";
                case Display::naturalPercent: return ju::String(native, 1) + "%";
                case Display::decibels: return ju::String(native, 1) + " dB";
                case Display::milliseconds: return ju::String(native, 1) + " ms";
                case Display::directRatio: return ju::String(native, 1) + ":1";
                case Display::q: return ju::String(native, 2);
                case Display::cents: return ju::String(native, 1) + " ct";
                case Display::choice:
                {
                    const auto names = choices(id);
                    return names[static_cast<size_t>(ju::jlimit(0, static_cast<int>(names.size()) - 1, ju::roundToInt(native)))];
                }
                case Display::dial: return ju::String(native, 1);
                case Display::toggle: if (ju::String(definition.id) == "bright") return native >= .5f ? "On" : "Off"; break;
                default: break;
            }
            return parameter.valueToString(native);
        }

        void update(te::AutomatableParameter& parameter)
        {
            const auto base = parameter.getCurrentExplicitValue();
            if (!value.isBeingEdited())
                value.setText(format(parameter, base), ju::dontSendNotification);
            if (slider.getThumbBeingDragged() < 0)
                slider.setValue(mapRatio(base), ju::dontSendNotification);
        }

        void paint(ju::Graphics& graphics) override
        {
            graphics.fillAll(slider.isMouseButtonDown() || slider.hasKeyboardFocus(false)
                ? ju::Colour(0xff484848) : ju::Colour(0xff252525));
        }

        void resized() override
        {
            auto area = getLocalBounds().reduced(3, 1);
            name.setBounds(area.removeFromTop(22));
            value.setBounds(area.removeFromBottom(24).reduced(1, 1));
            slider.setBounds(area.withSizeKeepingCentre(ju::jmin(36, area.getWidth()), area.getHeight()));
        }

        Definition definition;
        ju::Range<float> range;
        ju::Label name, value;
        ParameterSlider slider;
    };

    static ju::ValueTree makePreset(const ju::String& type, const ju::String& id, const ju::String& name,
                                    const std::vector<Definition>& definitions, std::span<const float> values)
    {
        auto preset = ParameterPresetStore::create(type, id, name);
        size_t i = 0;
        for (auto value : values)
            preset.appendChild(ParameterPresetStore::value(definitions[i++].id, value), nullptr);
        return preset;
    }

    void loadPresets(te::Plugin& plugin)
    {
        const auto type = plugin.getPluginType();
        const auto& definitions = *parameterDefinitions(plugin);
        presets.clear();
        const auto factory = [&](const char* id, const char* name, std::initializer_list<float> values) {
            auto preset = makePreset(type, id, name, definitions, { values.begin(), values.size() });
            if (auto* amp = dynamic_cast<americanClean::Insert*>(&plugin))
                preset.setProperty(cabinetIR::selection, amp->defaultCabinetId(), nullptr);
            presets.push_back(std::move(preset));
        };
        if (dynamic_cast<americanClean::BritishPlexi*>(&plugin))
        {
            factory("factory.plexi.v1", "Classic Crunch", { 0, 12, 5, 6, 5, 5, -6 });
            factory("factory.plexi-soft.v1", "Edge of Breakup", { 0, 6, 5, 5, 6, 4, -4 });
        }
        else if (dynamic_cast<americanClean::BritishClassA*>(&plugin))
        {
            factory("factory.chime.v1", "Top Boost Chime", { 0, 7, 4, 6, 3, -6 });
            factory("factory.class-a-crunch.v1", "Pressed Chords", { 0, 15, 4, 5, 5, -9 });
        }
        else if (dynamic_cast<americanClean::ModernHighGain*>(&plugin))
        {
            factory("factory.modern-tight.v1", "Tight Rhythm", { 0, 20, 4, 5, 5, 5, 4, -6 });
            factory("factory.modern-lead.v1", "Singing Lead", { -1, 25, 4, 7, 4, 3, 3, -8 });
        }
        else if (dynamic_cast<americanClean::VintageBass*>(&plugin))
        {
            factory("factory.bass-round.v1", "Round Foundation", { 0, 6, 5, 5, 4, 3, -6 });
            factory("factory.bass-growl.v1", "Warm Growl", { 1, 15, 4, 7, 5, 2, -8 });
        }
        else if (dynamic_cast<americanClean::Insert*>(&plugin))
        {
            factory("factory.clean.v1", "American Clean", { 0, 4, 5, 4, 6, 0, -6 });
            factory("factory.sparkle.v1", "Sparkle", { -2, 2, 4, 3, 6, 1, -5 });
            factory("factory.edge.v1", "Edge of Breakup", { 1, 9, 4, 5, 5, 0, -9 });
        }
        else if (const auto* definition = libraryFx::find(type))
        {
            for (const auto& preset : definition->presets)
                if (preset.id != nullptr)
                    presets.push_back(makePreset(type, preset.id, preset.name, definitions,
                    std::span(preset.values).first(definition->parameters.size())));
        }
        else if (dynamic_cast<te::CompressorPlugin*>(&plugin))
        {
            factory("factory.gentle.v1", "Gentle", { 0.2511886f, 0.667f, 35, 160, 0 });
            factory("factory.vocal.v1", "Vocal", { 0.12589254f, 0.3333333f, 12, 110, 2 });
            factory("factory.firm.v1", "Firm", { 0.1f, 0.167f, 5, 70, 3 });
        }
        else if (dynamic_cast<batch2::Equaliser*>(&plugin))
        {
            factory("factory.flat.v1", "Flat", { 100, 0, .7f, 400, 0, .7f, 2500, 0, .7f, 8000, 0, .7f });
            factory("factory.clear.v1", "Clear", { 100, -2, .7f, 350, -3, 1, 2600, 1.5f, .7f, 8000, 2, .7f });
            factory("factory.warm.v1", "Warm", { 120, 2.5f, .7f, 430, 0, .7f, 3200, -1, .9f, 8500, -2, .7f });
        }
        else if (dynamic_cast<batch2::Limiter*>(&plugin))
        {
            factory("factory.peak-control.v1", "Peak Control", { -1, 100 });
            factory("factory.fast-peaks.v1", "Fast Peaks", { -3, 45 });
            factory("factory.sustained.v1", "Sustained", { -5, 220 });
        }
        else if (dynamic_cast<batch2::NoiseGate*>(&plugin))
        {
            factory("factory.gentle-cleanup.v1", "Gentle Cleanup", { -55, 3, 4, 200 });
            factory("factory.tight-drums.v1", "Tight Drums", { -35, 12, 1, 85 });
            factory("factory.guitar-pauses.v1", "Guitar Pauses", { -46, 10, 2, 175 });
        }
        else if (dynamic_cast<te::ReverbPlugin*>(&plugin))
        {
            factory("factory.small-room.v1", "Small Room", { 0.25f, 0.6f, 0.7f, 0.11f, 0.5f, 0 });
            factory("factory.large-room.v1", "Large Room", { 0.65f, 0.45f, 0.9f, 0.16f, 0.5f, 0 });
            factory("factory.hall.v1", "Hall", { 0.9f, 0.3f, 1, 0.2f, 0.5f, 0 });
        }
        presetBox.clear(ju::dontSendNotification);
        presetBox.addSectionHeading("Factory");
        const int factoryCount = static_cast<int>(presets.size());
        for (auto preset : presetStore.read())
            if (preset.hasType("Preset") && preset["type"].toString() == type)
                presets.push_back(preset);
        for (int i = 0; i < static_cast<int>(presets.size()); ++i)
        {
            if (i == factoryCount)
                presetBox.addSectionHeading("User");
            const auto& preset = presets[static_cast<size_t>(i)];
            presetBox.addItem(preset["name"].toString() + (retiredComparison::usesB(preset) ? " (WF5C2 B unavailable)" : ""), i + 1);
        }
    }

    using ParameterValues = std::vector<std::pair<te::AutomatableParameter::Ptr, float>>;

    static std::optional<ParameterValues> presetValues(te::Plugin& plugin, const ju::ValueTree& preset)
    {
        const auto* definitions = parameterDefinitions(plugin);
        const auto type = plugin.getPluginType();
        if (!definitions || !preset.hasType("Preset") || preset["type"].toString() != type)
            return {};
        const auto length = static_cast<int>(definitions->size());
        const bool legacy = (type == libraryFx::definitions[libraryFx::delay].id || type == libraryFx::definitions[libraryFx::chorus].id)
            && preset.getNumChildren() == length - 2 && !preset.getChildWithProperty("parameter", "sync").isValid()
            && !preset.getChildWithProperty("parameter", "division").isValid();
        if (preset.getNumChildren() != length && !legacy)
            return {};
        ParameterValues result;
        for (const auto& definition : *definitions)
        {
            auto child = preset.getChildWithProperty("parameter", definition.id);
            auto parameter = plugin.getAutomatableParameterByID(definition.id);
            if (!parameter)
                return {};
            const ju::String id(definition.id);
            const auto oldSync = legacy && (id == "sync" || id == "division");
            if (!oldSync && (!child.hasType("Value") || !child.hasProperty("number")))
                return {};
            const auto value = oldSync ? (id == "sync" ? 0.f : 6.f) : static_cast<float>(child["number"]);
            const auto range = parameter->getValueRange();
            if (!std::isfinite(value) || value < range.getStart() || value > range.getEnd())
                return {};
            result.emplace_back(std::move(parameter), value);
        }
        return result;
    }

    bool applyPreset(const ju::ValueTree& preset)
    {
        auto* plugin = target ? resolve(*target).second : nullptr;
        if (!plugin)
            return false;
        if (retiredComparison::usesB(preset))
        {
            presetBox.setText({}, ju::dontSendNotification);
            refreshPreset(*plugin);
            return false;
        }
        auto parameters = presetValues(*plugin, preset);
        if (!parameters)
            return false;
        auto& undo = plugin->edit.getUndoManager();
        undo.beginNewTransaction("Apply effect preset");
        for (const auto& [parameter, value] : *parameters)
            if (parameter->getCurrentExplicitValue() != value)
                parameter->setParameter(value, ju::sendNotification);
        if (auto* amp = dynamic_cast<americanClean::Insert*>(plugin))
        {
            const auto id = amp->cabinetIdFrom(preset);
            if (cabinetIR::isUser(id) && !cabinetIR::fileFor(amp->edit, id).existsAsFile())
            {
                bool truncated = false;
                cabinetIR::importFile(presetDirectory.getChildFile(id),
                    amp->edit.editFileRetriever().getParentDirectory(), truncated);
            }
            setCabinetState(*amp, id, preset.getProperty(cabinetIR::name).toString(), &undo);
            amp->state.setProperty(cabinetIR::bypass, preset.getProperty(cabinetIR::bypass, false), &undo);
        }
        plugin->state.setProperty("simpleDawSelectedPreset", preset.toXmlString(), &undo);
        undo.beginNewTransaction();
        refresh();
        return true;
    }

    void refreshPreset(te::Plugin& plugin)
    {
        const auto xml = plugin.state.getProperty("simpleDawSelectedPreset").toString();
        if (xml != currentPresetXml)
        {
            currentPresetXml = xml;
            currentPreset = ju::ValueTree::fromXml(xml);
            currentPresetValues = presetValues(plugin, currentPreset).value_or(ParameterValues{});
        }
        if (currentPresetValues.empty())
        {
            if (presetBox.getText().isNotEmpty())
                presetBox.setText({}, ju::dontSendNotification);
            return;
        }
        const auto* amp = dynamic_cast<americanClean::Insert*>(&plugin);
        const auto cabinetModified = amp
            && (amp->cabinetId() != amp->cabinetIdFrom(currentPreset)
                || plugin.state.getProperty(cabinetIR::bypass, false) != currentPreset.getProperty(cabinetIR::bypass, false));
        const auto modified = cabinetModified || std::any_of(currentPresetValues.begin(), currentPresetValues.end(),
            [](const auto& entry) { return std::abs(entry.first->getCurrentExplicitValue() - entry.second) > 0.000001f; });
        const auto name = currentPreset["name"].toString() + (retiredComparison::usesB(currentPreset) ? " (WF5C2 B unavailable)" : "") + (modified ? " *" : "");
        if (presetBox.getText() != name)
            presetBox.setText(name, ju::dontSendNotification);
    }

    bool saveCurrentPreset(ju::String name)
    {
        auto* plugin = target ? resolve(*target).second : nullptr;
        name = name.trim();
        if (!plugin || retiredComparison::usesB(plugin->state) || name.isEmpty() || name.length() > 48
            || std::any_of(presets.begin(), presets.end(), [&](const auto& preset) {
                   return preset["name"].toString().equalsIgnoreCase(name);
               }))
            return false;
        auto preset = ParameterPresetStore::create(plugin->getPluginType(), ju::Uuid().toString(), name);
        for (const auto& control : controls)
            if (auto parameter = parameterFor(*control))
                preset.appendChild(ParameterPresetStore::value(control->definition.id, parameter->getCurrentExplicitValue()), nullptr);
        if (auto* amp = dynamic_cast<americanClean::Insert*>(plugin))
        {
            const auto id = amp->cabinetId();
            if (cabinetIR::isUser(id))
            {
                const auto source = cabinetIR::fileFor(amp->edit, id);
                bool truncated = false;
                if (source.existsAsFile() && cabinetIR::importFile(source, presetDirectory, truncated) != id)
                    return false;
            }
            preset.setProperty(cabinetIR::selection, id, nullptr);
            preset.setProperty(cabinetIR::name, amp->state.getProperty(cabinetIR::name), nullptr);
            preset.setProperty(cabinetIR::bypass, amp->state.getProperty(cabinetIR::bypass, false), nullptr);
        }
        if (!presetValues(*plugin, preset) || !presetStore.saveNew(preset))
            return false;
        loadPresets(*plugin);
        return applyPreset(preset);
    }

    void promptForPresetName()
    {
        if (!target)
            return;
        auto dialog = std::make_unique<ju::AlertWindow>("Save effect preset", "Enter a new preset name.",
            ju::MessageBoxIconType::NoIcon, this);
        dialog->addTextEditor("name", {}, "Name");
        dialog->addButton("Save", 1, ju::KeyPress(ju::KeyPress::returnKey));
        dialog->addButton("Cancel", 0, ju::KeyPress(ju::KeyPress::escapeKey));
        auto* window = dialog.release();
        ju::Component::SafePointer<EffectsEditor> safe(this);
        const auto requested = *target;
        const auto generation = targetGeneration;
        window->enterModalState(true, ju::ModalCallbackFunction::create(
            [safe, requested, generation, window](int result) {
                if (result != 1 || safe == nullptr || !safe->target || safe->targetGeneration != generation
                    || safe->target->plugin != requested.plugin)
                    return;
                if (!safe->saveCurrentPreset(window->getTextEditorContents("name")))
                    ju::AlertWindow::showMessageBoxAsync(ju::MessageBoxIconType::WarningIcon, "Preset unavailable",
                        "Use a new name of 1–48 characters and check that SimpleDAW settings can be written.", "OK", safe.getComponent());
            }), true);
    }

    void beginMetering(te::Plugin& plugin)
    {
        auto& meter = plugin.simpleDawMeter;
        for (auto* peaks : { &meter.input, &meter.output })
            for (auto& peak : *peaks)
                peak.store(0, std::memory_order_relaxed);
        meter.reduction.store(0, std::memory_order_relaxed);
        meter.inputChannels.store(0, std::memory_order_relaxed);
        meter.outputChannels.store(0, std::memory_order_relaxed);
        inputMeter.reading = {};
        outputMeter.reading = {};
        inputMeter.channels = outputMeter.channels = 1;
        inputMeter.repaint();
        outputMeter.repaint();
        gainReduction.setText("Gain reduction  0.0 dB", ju::dontSendNotification);
        reductionDisplay = 0;
        meter.active.store(true, std::memory_order_relaxed);
        startTimerHz(25);
    }

    void timerCallback() override
    {
        if (isShowing())
        {
            pollMeterReadings();
            if (auto* amp = selectedAmp())
                refreshCabinet(*amp);
        }
    }

    void pollMeterReadings()
    {
        if (!meterTarget)
            return;
        auto& meter = meterTarget->simpleDawMeter;
        const auto poll = [](LevelMeter& widget, std::atomic<int>& channels, std::atomic<float> (&peaks)[2]) {
            const auto count = ju::jlimit(1, 2, channels.load(std::memory_order_relaxed));
            bool changed = count != widget.channels;
            widget.channels = count;
            for (int ch = 0; ch < count; ++ch)
                changed |= widget.reading[static_cast<size_t>(ch)].update(
                    ju::Decibels::gainToDecibels(peaks[ch].exchange(0, std::memory_order_relaxed)), 0.04f);
            if (changed)
                widget.repaint();
        };
        poll(inputMeter, meter.inputChannels, meter.input);
        poll(outputMeter, meter.outputChannels, meter.output);
        const auto reduction = meter.reduction.exchange(0, std::memory_order_relaxed);
        reductionDisplay = meterTarget->isEnabled()
            ? std::max(reduction, reductionDisplay - 2.4f) : 0.0f;
        if (gainReduction.isVisible())
            gainReduction.setText((dynamic_cast<batch2::NoiseGate*>(meterTarget.get()) ? "Gate attenuation  " : "Gain reduction  ")
                + ju::String(reductionDisplay, 1) + " dB", ju::dontSendNotification);
    }

    americanClean::Insert* selectedAmp() const
    {
        return target ? dynamic_cast<americanClean::Insert*>(resolve(*target).second) : nullptr;
    }

    static void setCabinetState(americanClean::Insert& amp, const ju::String& id,
                                const ju::String& fileName, ju::UndoManager* undo)
    {
        if (fileName.isEmpty())
            amp.state.removeProperty(cabinetIR::name, undo);
        else
            amp.state.setProperty(cabinetIR::name, fileName, undo);
        if (amp.cabinetId() == id)
        {
            if (amp.missingCabinet() && cabinetIR::isUser(id))
                amp.reloadCabinet();
        }
        else
            amp.state.setProperty(cabinetIR::selection, id, undo);
    }

    void changeCabinet(americanClean::Insert& amp, const ju::String& id, const ju::String& name)
    {
        if (amp.edit.getTransport().isRecording())
            return;
        auto& undo = amp.edit.getUndoManager();
        undo.beginNewTransaction("Select cabinet IR");
        setCabinetState(amp, id, name, &undo);
        undo.beginNewTransaction();
        refresh();
    }

    bool importCabinet(americanClean::Insert& amp, const ju::File& source)
    {
        if (amp.edit.getTransport().isRecording() || !amp.edit.editFileRetriever)
            return false;
        bool truncated = false;
        const auto project = amp.edit.editFileRetriever();
        if (project == ju::File{})
            return false;
        const auto id = cabinetIR::importFile(source, project.getParentDirectory(), truncated);
        if (id.isEmpty())
            return false;
        changeCabinet(amp, id, source.getFileName());
        if (truncated)
            ju::AlertWindow::showMessageBoxAsync(ju::MessageBoxIconType::InfoIcon, "Cabinet IR",
                "The original WAV was saved with the project. Playback uses its first 170.7 ms with a short end fade.");
        return true;
    }

    void chooseCabinetFile()
    {
        auto* amp = selectedAmp();
        if (!amp || amp->edit.getTransport().isRecording())
            return;
        cabinetChooser = std::make_unique<ju::FileChooser>("Load or relink cabinet IR", ju::File{}, "*.wav");
        const auto generation = targetGeneration;
        ju::Component::SafePointer<EffectsEditor> safe(this);
        cabinetChooser->launchAsync(ju::FileBrowserComponent::openMode | ju::FileBrowserComponent::canSelectFiles,
            [safe, generation](const ju::FileChooser& chooser) {
                const auto source = chooser.getResult();
                if (safe == nullptr || generation != safe->targetGeneration || source == ju::File{})
                    return;
                if (auto* selection = safe->selectedAmp(); selection && !safe->importCabinet(*selection, source))
                    ju::AlertWindow::showMessageBoxAsync(ju::MessageBoxIconType::WarningIcon, "Cabinet IR",
                        "Use a valid mono or stereo WAV under 32 MiB and a writable project folder.");
            });
    }

    void refreshCabinet(americanClean::Insert& amp)
    {
        const auto id = amp.cabinetId();
        const auto label = amp.state.getProperty(cabinetIR::name, "User IR").toString();
        if (id != cabinetShownId || label != cabinetShownName || cabinetChoice.getNumItems() == 0)
        {
            cabinetShownId = id;
            cabinetShownName = label;
            cabinetChoice.clear(ju::dontSendNotification);
            int index = 1, selectedIndex = 0;
            for (const auto& item : cabinetIR::factories)
            {
                cabinetChoice.addItem(item.label, index);
                if (id == item.id)
                    selectedIndex = index;
                ++index;
            }
            if (cabinetIR::isUser(id))
            {
                cabinetChoice.addItem(label, index);
                selectedIndex = index;
            }
            cabinetChoice.setSelectedId(selectedIndex, ju::dontSendNotification);
        }
        const auto missing = amp.missingCabinet() || (cabinetIR::isUser(id) && !cabinetIR::fileFor(amp.edit, id).existsAsFile());
        cabinetStatus.setText(amp.loadingCabinet() ? "Loading…" : missing ? "Missing IR · dry" : "", ju::dontSendNotification);
        cabinetLoad.setButtonText(missing ? "RELINK IR" : "LOAD IR");
        const bool bypassed = static_cast<bool>(amp.state.getProperty(cabinetIR::bypass, false));
        cabinetBypass.setButtonText(bypassed ? "CAB BYPASSED" : "CAB BYPASS");
        updateBypassIndicator(cabinetBypass, bypassed);
        const auto canChange = !amp.edit.getTransport().isRecording();
        for (auto* component : std::array<ju::Component*, 3>{ &cabinetChoice, &cabinetLoad, &cabinetBypass })
            component->setEnabled(canChange);
    }

    std::pair<te::AudioTrack*, te::Plugin*> resolve(Target ids) const
    {
        auto* project = edit();
        auto* track = project && ids.track.isValid() && ids.plugin.isValid()
            ? te::findAudioTrackForID(*project, ids.track) : nullptr;
        if (project && ids.plugin.isValid() && (track || !ids.track.isValid()))
        {
            const auto& list = track ? track->pluginList : project->getMasterPluginList();
            for (auto* plugin : list)
                if (plugin->itemID == ids.plugin && !audioRouting::isInternal(*plugin))
                    return { track, plugin };
        }
        return {};
    }

    te::AutomatableParameter::Ptr parameterFor(const Control& control) const
    {
        if (target)
            if (auto* plugin = resolve(*target).second)
                return plugin->getAutomatableParameterByID(control.definition.id);
        return {};
    }

    std::function<te::Edit*()> edit;
    ParameterPresetStore presetStore;
    ju::File presetDirectory;
    ju::ComboBox cabinetChoice;
    ju::Label cabinetCaption { {}, "Cabinet" }, cabinetStatus;
    ju::TextButton cabinetLoad { "LOAD IR" }, cabinetBypass { "CAB BYPASS" };
    ju::Label retiredNotice;
    ju::TextButton convertNative { "CONVERT TO NATIVE" };
    ju::String cabinetShownId, cabinetShownName;
    std::unique_ptr<ju::FileChooser> cabinetChooser;
    EffectParameterStyle parameterStyle;
    std::vector<ju::ValueTree> presets;
    ju::String currentPresetXml;
    ju::ValueTree currentPreset;
    ParameterValues currentPresetValues;
    unsigned targetGeneration = 0;
    float reductionDisplay = 0;
    ju::ComboBox presetBox;
    ju::TextButton savePresetButton { "SAVE PRESET" };
    te::Plugin::Ptr meterTarget;
    LevelMeter inputMeter { "IN dBFS", true }, outputMeter { "OUT dBFS", true };
    ju::Label gainReduction;
    std::optional<Target> target;
    std::vector<std::unique_ptr<Control>> controls;
    ju::TextButton bypass;
    ju::Label title, mixGuide { {}, "Mute Wet for full dry   |   Mute Dry for full wet" };
    ju::TextButton closeButton { "CLOSE" };
    bool highlighted = false;
};
