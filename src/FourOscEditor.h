// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include <complex>

class FourOscEditor final : public ju::Component, private ju::Timer, private ju::MidiKeyboardState::Listener
{
    using Synth = te::FourOscPlugin;
    using Route = simpledaw::fourOsc::Route;
    using Destination = simpledaw::fourOsc::Destination;
    using Waveform = simpledaw::fourOsc::Waveform;

    struct SliderControl : ju::Component
    {
        ju::Label label;
        ParameterSlider slider;

        SliderControl(const ju::String& name, EffectParameterStyle& style)
        {
            label.setText(name, ju::dontSendNotification);
            label.setFont(ju::FontOptions(12.0f));
            label.setJustificationType(ju::Justification::centred);
            label.setTooltip(name);
            slider.setSliderStyle(ju::Slider::LinearVertical);
            slider.setTitle(name);
            slider.setTooltip(name);
            slider.setTextBoxStyle(ju::Slider::TextBoxBelow, false, 94, 26);
            slider.setLookAndFeel(&style);
            slider.setColour(ju::Slider::trackColourId, ju::Colour(0xff457a91));
            addAndMakeVisible(label);
            addAndMakeVisible(slider);
        }

        ~SliderControl() override { slider.setLookAndFeel(nullptr); }

        void resized() override
        {
            auto area = getLocalBounds();
            label.setBounds(area.removeFromTop(18));
            slider.setBounds(area.reduced(1, 0));
        }
    };

    struct Card : ju::Component
    {
        ju::String title;
        std::vector<ju::Component*> selectors, sliders;
        std::function<double(double)> curve;
        ju::String annotation;
        bool active = true;
        ju::Rectangle<int> graph;

        void paint(ju::Graphics& graphics) override
        {
            graphics.setColour(ju::Colour(active ? 0xff25313a : 0xff24292d));
            graphics.fillRoundedRectangle(getLocalBounds().toFloat(), 5);
            graphics.setColour(ju::Colour(0xff52616b));
            graphics.drawRoundedRectangle(getLocalBounds().toFloat().reduced(0.5f), 5, 1);
            graphics.setColour(ju::Colours::white);
            graphics.setFont(ju::FontOptions(14.0f, ju::Font::bold));
            graphics.drawText(title, getLocalBounds().reduced(12, 0).removeFromTop(32), ju::Justification::centredLeft);
            if (annotation.isNotEmpty())
            {
                graphics.setFont(ju::FontOptions(12.0f));
                graphics.setColour(ju::Colour(0xffa2c1d1));
                graphics.drawFittedText(annotation, getLocalBounds().withTrimmedTop(38).reduced(12, 8),
                                        ju::Justification::centred, 3);
            }
            if (!curve || graph.isEmpty())
                return;
            graphics.setColour(ju::Colour(0xff172026));
            graphics.fillRect(graph);
            graphics.setColour(ju::Colour(0xff46555e));
            graphics.drawHorizontalLine(graph.getCentreY(), float(graph.getX()), float(graph.getRight()));
            ju::Path path;
            for (int point = 0; point < graph.getWidth(); ++point)
            {
                const double t = double(point) / std::max(1, graph.getWidth() - 1);
                const auto y = graph.getCentreY() - ju::jlimit(-1.0, 1.0, curve(t)) * (graph.getHeight() * 0.45);
                if (point == 0)
                    path.startNewSubPath(float(graph.getX()), float(y));
                else
                    path.lineTo(float(graph.getX() + point), float(y));
            }
            graphics.setColour(ju::Colour(active ? 0xff7bd3ed : 0xff74818a));
            graphics.strokePath(path, ju::PathStrokeType(1.4f));
        }

        void resized() override
        {
            auto area = getLocalBounds().reduced(16, 10).withTrimmedTop(32);
            if (!selectors.empty())
            {
                auto row = area.removeFromTop(34);
                for (size_t i = 0; i < selectors.size(); ++i)
                    selectors[i]->setBounds(row.removeFromLeft(row.getWidth() / int(selectors.size() - i)).reduced(2, 0));
                area.removeFromTop(3);
            }
            graph = curve ? area.removeFromTop(std::min(142, area.getHeight() / 2)).reduced(4, 5) : ju::Rectangle<int>{};
            for (size_t i = 0; i < sliders.size(); ++i)
                sliders[i]->setBounds(area.removeFromLeft(area.getWidth() / int(sliders.size() - i)).reduced(1, 1));
        }
    };

public:
    static constexpr int minimumWidth = 1120;
    static constexpr int minimumHeight = 760;
    using Send = std::function<void(const ju::MidiMessage&)>;

    FourOscEditor(Synth& instrument, Send send, std::function<void()> closeEditor)
        : lifetime(&instrument), synth(instrument), sendMidi(std::move(send)), keyboard(keys, ju::MidiKeyboardComponent::horizontalKeyboard)
    {
        jassert(synth.usesVersionedState);
        title.setFont(ju::FontOptions(20.0f, ju::Font::bold));
        addAndMakeVisible(title);
        trackName.setFont(ju::FontOptions(15.0f));
        trackName.setColour(ju::Label::textColourId, ju::Colour(0xff9eacb6));
        addAndMakeVisible(trackName);
        presetPlaceholder.setButtonText("‹  PRESET  ›     SAVE  ·  B3 RESERVED");
        presetPlaceholder.setTooltip("Preset management will be added in B3");
        presetPlaceholder.setEnabled(false);
        addAndMakeVisible(presetPlaceholder);
        addAndMakeVisible(keyboardToggle);
        keyboardToggle.setButtonText("AUDITION KEYBOARD");
        keyboardToggle.setClickingTogglesState(true);
        keyboardToggle.setTooltip("Show audition keyboard");
        keyboardToggle.onClick = [this] {
            showKeyboard = keyboardToggle.getToggleState();
            if (!showKeyboard) releaseKeyboardNotes();
            resized();
        };
        addAndMakeVisible(close);
        close.onClick = std::move(closeEditor);
        for (auto& card : oscillators)
            addAndMakeVisible(card);
        for (size_t i = 0; i < oscSelect.size(); ++i)
        {
            oscSelect[i].setButtonText("OSC " + ju::String(int(i + 1)));
            oscSelect[i].setComponentID("four-osc-selector-" + ju::String(int(i + 1)));
            oscSelect[i].setClickingTogglesState(true);
            oscSelect[i].setRadioGroupId(47021);
            oscSelect[i].onClick = [this, i] { selectOscillator(int(i)); };
            addAndMakeVisible(oscSelect[i]);
        }
        for (int i = 0; i < 2; ++i)
        {
            lfoSelect[size_t(i)].setButtonText("LFO " + ju::String(i + 1));
            lfoSelect[size_t(i)].setComponentID("four-osc-lfo-selector-" + ju::String(i + 1));
            lfoSelect[size_t(i)].setClickingTogglesState(true);
            lfoSelect[size_t(i)].setRadioGroupId(47022);
            lfoSelect[size_t(i)].onClick = [this, i] { selectLfo(i); };
            addAndMakeVisible(lfoSelect[size_t(i)]);
        }
        for (auto* card : {&mix, &filter, &filterEnv, &ampEnv, &output, &midi, &masterCard, &lfo[0], &lfo[1]})
            addAndMakeVisible(*card);
        mix.title = "Stereo sum";
        mix.annotation = "Osc 1-4\nL + R";
        filter.title = "Per-voice filter";
        filterEnv.title = "Filter ADSR";
        ampEnv.title = "Amplitude ADSR";
        output.title = "Amplifier";
        masterCard.title = "Master output";
        masterCard.annotation = "The final stereo output level is always available below.";
        masterHint.setText("Master level and stereo output metering stay visible in the output strip.", ju::dontSendNotification);
        masterHint.setFont(ju::FontOptions(22.0f, ju::Font::bold));
        masterHint.setJustificationType(ju::Justification::centred);
        masterHint.setColour(ju::Label::textColourId, ju::Colour(0xffd5e1e8));
        addChildComponent(masterHint);
        midi.title = "MIDI performance";
        for (int i = 0; i < 4; ++i)
        {
            auto& card = oscillators[size_t(i)];
            auto& osc = *synth.oscParams[i];
            card.title = "Oscillator " + ju::String(i + 1);
            choice(card, "Waveform", {"Off", "Sine", "Pulse", "Saw", "Triangle", "Noise"},
                [&osc] { return osc.waveShapeValue.get(); },
                [&osc](int value) { osc.waveShapeValue = value; });
            choice(card, "Oscillator phase", {"Retrigger", "Free run"},
                [this, i] { return (int(synth.state.getProperty("simpleDawFourOscPhaseMask", 0)) >> i) & 1; },
                [this, i](int value) { synth.setFreeRunningPhase(i, value != 0); });
            addParameter(card, "Octave", osc.octave, " oct", 1);
            addParameter(card, "Tune", osc.tune, " st", 1);
            addParameter(card, "Fine", osc.fineTune, " ct", 1);
            addParameter(card, "Width", osc.pulseWidth, "%", 1, 100);
            addParameter(card, "Level", osc.level, "%", 1, 1, Transform::gain);
            addParameter(card, "Pan", osc.pan, "%", 1, 100);
            card.curve = [&osc](double phase) {
                switch (osc.waveShapeValue.get())
                {
                    case 1: return std::sin(phase * ju::MathConstants<double>::twoPi);
                    case 2: return phase < osc.pulseWidth->getCurrentValue() ? 0.8 : -0.8;
                    case 3: return 2 * phase - 1;
                    case 4: return 1 - 4 * std::abs(phase - 0.5);
                    case 5: return std::sin(phase * 270) * std::cos(phase * 748);
                    default: return 0.0;
                }
            };
            card.setVisible(i == selectedOscillator);
        }

        choice(filter, "Filter mode", {"Bypass", "Low-pass", "High-pass", "Band-pass", "Notch"},
            [&] { return synth.filterTypeValue.get(); }, [&](int value) { synth.filterTypeValue = value; });
        choice(filter, "Filter slope", {"12 dB/oct", "24 dB/oct"},
            [&] { return synth.filterSlopeValue.get() == 24; }, [&](int value) { synth.filterSlopeValue = value ? 24 : 12; });
        addParameter(filter, "Cutoff", synth.filterFreq, " Hz", 1, 1, Transform::frequency);
        addParameter(filter, "Resonance", synth.filterResonance, "%", 1, 1, Transform::resonance);
        addParameter(filter, "Env amount", synth.filterAmount, "%", 1, 100);
        addParameter(filter, "Key track", synth.filterKey, "%", 1);
        addParameter(filter, "Velocity", synth.filterVelocity, "%", 1);
        filter.curve = [this](double x) { return filterResponse(x); };

        bindEnvelope(filterEnv, synth.filterAttack, synth.filterDecay, synth.filterSustain, synth.filterRelease);
        bindEnvelope(ampEnv, synth.ampAttack, synth.ampDecay, synth.ampSustain, synth.ampRelease);
        addParameter(output, "Amp velocity", synth.ampVelocity, "%", 1);
        addParameter(masterCard, "Master level", synth.masterLevel, " dB", 0.1);
        choice(midi, "Voice mode", {"Poly (16)", "Mono"},
            [&] { return synth.voiceModeValue.get() == 2 ? 0 : 1; },
            [&](int mode) { synth.voiceModeValue = mode == 0 ? 2 : 1; });
        choice(midi, "CC1 assignment", {"CC1: neither", "CC1: LFO 1", "CC1: LFO 2", "CC1: both"},
            [&] { return int(synth.state.getProperty("simpleDawFourOscWheel", 0)); },
            [&](int value) { synth.setWheelAssignment(simpledaw::fourOsc::WheelAssignment(value)); });
        addParameter(midi, "Glide", synth.legato, " ms", 1, 1, Transform::linear, 60);
        addSlider(midi, "Bend", 1, 12, 1, " st",
            [&] { return double(synth.state.getProperty("simpleDawFourOscBendRange", 2)); },
            [&](double value) { synth.setPitchBendRange(int(value)); });
        for (int i = 0; i < 2; ++i)
            bindLfo(i);

        addAndMakeVisible(keyboard);
        keyboard.setAvailableRange(36, 83);
        keyboard.setVelocity(1.0f, true);
        keyboard.clearKeyMappings();
        keyboard.setScrollButtonsVisible(false);
        keyboard.setTitle("4OSC audition keyboard");
        keyboardToggle.setComponentID("four-osc-keyboard-toggle");
        keyboard.setVisible(false);
        keys.addListener(this);
        for (auto* item : std::array<ju::Component*, 3>{&sustain, &meter, &reset})
            addAndMakeVisible(*item);
        sustain.setClickingTogglesState(true);
        sustain.onClick = [this] { controller(64, sustain.getToggleState() ? 127 : 0); };
        meter.channels = 2;
        meter.onReset = [this] { synth.resetClipping(); };
        reset.setTitle("Reset clip");
        reset.onClick = [this] {
            synth.resetClipping();
            for (auto& channel : meter.reading)
                channel.resetPeak();
            meter.repaint();
        };
        buildDiagram();
        auditionControl("Pitch wheel", 0, 16383, 8192, [this](int value) { sendMidi(ju::MidiMessage::pitchWheel(1, value)); });
        performance.front()->slider.onDragEnd = [this] { performance.front()->slider.setValue(8192, ju::sendNotificationSync); };
        auditionControl("Mod wheel", 0, 127, 0, [this](int value) { controller(1, value); });
        auditionControl("Expression", 0, 127, 127, [this](int value) { controller(11, value); });
        refresh();
        startTimerHz(24);
    }

    ~FourOscEditor() override
    {
        stopTimer();
        if (sustain.getToggleState())
            controller(64, 0);
        for (int note = 0; note < 128; ++note)
            if (keys.isNoteOn(1, note))
                keys.noteOff(1, note, 0.0f);
        keys.removeListener(this);
        if (wheelChanged)
            sendMidi(ju::MidiMessage::pitchWheel(1, 8192));
        if (modChanged)
            sendMidi(ju::MidiMessage::controllerEvent(1, 1, 0));
        if (expressionChanged)
            sendMidi(ju::MidiMessage::controllerEvent(1, 11, 127));
    }

    Synth* instrument() const { return &synth; }

    void setTrackTitle(const ju::String& track)
    {
        const auto name = nativeEditorTitle("Four Oscillator Editor", track);
        title.setText("Four Oscillator Editor", ju::dontSendNotification);
        trackName.setText(track, ju::dontSendNotification);
        setTitle(name);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced(16);
        auto header = area.removeFromTop(42);
        close.setBounds(header.removeFromRight(84).reduced(2));
        keyboardToggle.setBounds(header.removeFromRight(144).reduced(2));
        presetPlaceholder.setBounds(header.removeFromRight(310).reduced(2));
        trackName.setBounds(header.removeFromRight(220).reduced(2));
        title.setBounds(header.removeFromLeft(std::min(270, header.getWidth())));
        area.removeFromTop(12);
        auto footer = area.removeFromBottom(150);
        footer.removeFromTop(6);
        masterCard.setBounds(footer.removeFromLeft(std::min(430, footer.getWidth() / 3)).reduced(2));
        auto meters = footer.removeFromRight(360).reduced(2);
        reset.setBounds(meters.removeFromRight(112).removeFromBottom(30));
        meter.setBounds(meters.reduced(2));
        sustain.setVisible(showKeyboard);
        keyboard.setVisible(showKeyboard);
        for (auto& control : performance) control->setVisible(showKeyboard);
        auto workspace = area;
        auto diagramArea = workspace.removeFromLeft(std::min(292, workspace.getWidth() / 3)).reduced(2);
        diagram.setBounds(diagramArea);
        editingPanel.setBounds(workspace.reduced(12, 2));
        layoutDiagram();
        layoutEditingPanel();
        masterHint.setBounds(editingPanel.getBounds().reduced(24, 24));
        if (showKeyboard)
        {
            auto overlay = editingPanel.getBounds().reduced(20, 50);
            sustain.setBounds(overlay.removeFromTop(34).removeFromRight(110));
            auto auditionControls = overlay.removeFromRight(int(performance.size()) * 68);
            for (auto& control : performance)
                control->setBounds(auditionControls.removeFromLeft(68).reduced(2, 0));
            keyboard.setBounds(overlay.reduced(4));
            keyboard.setKeyWidth(float(keyboard.getWidth()) / 48.0f);
            sustain.toFront(false);
            keyboard.toFront(false);
        }
    }

    void paint(ju::Graphics& graphics) override
    {
        graphics.fillAll(ju::Colour(0xff161f27));
        graphics.setColour(ju::Colour(0xff1d2830));
        graphics.fillRoundedRectangle(diagram.getBounds().toFloat(), 7.0f);
        graphics.fillRoundedRectangle(editingPanel.getBounds().toFloat(), 7.0f);
        graphics.setColour(ju::Colour(0xff46555e));
        graphics.drawRoundedRectangle(diagram.getBounds().toFloat().reduced(0.5f), 7.0f, 1.0f);
        graphics.drawRoundedRectangle(editingPanel.getBounds().toFloat().reduced(0.5f), 7.0f, 1.0f);
        graphics.setColour(ju::Colour(0xff9eacb6));
        graphics.setFont(ju::FontOptions(13.0f, ju::Font::bold));
        graphics.drawText("SIGNAL FLOW", diagram.getBounds().withHeight(24).reduced(10, 0), ju::Justification::centredLeft);
        const auto audio = ju::Colour(audioColour);
        for (size_t i = 0; i + 1 < audioNodes.size(); ++i)
        {
            const auto from = audioNodes[i]->getBounds();
            const auto to = audioNodes[i + 1]->getBounds();
            ju::Path path;
            path.startNewSubPath(float(from.getCentreX()), float(from.getBottom()));
            path.lineTo(float(to.getCentreX()), float(to.getY()));
            strokeWire(graphics, path, audio, false);
            graphics.drawArrow(ju::Line<float>(float(to.getCentreX()), float(to.getY() - 11),
                float(to.getCentreX()), float(to.getY() - 3)), 1.6f, 5, 5);
        }
        const auto modulationPath = [&](ju::Component& source, ju::Component& target, ju::Colour colour, int bend) {
            const auto a = source.getBounds().getRightCentre();
            const auto b = target.getBounds().getRightCentre();
            ju::Path path;
            path.startNewSubPath(float(a.x), float(a.y));
            path.lineTo(float(b.x + bend), float(a.y));
            path.lineTo(float(b.x + bend), float(b.y));
            path.lineTo(float(b.x + 8), float(b.y));
            strokeWire(graphics, path, colour, true);
            graphics.drawArrow(ju::Line<float>(float(b.x + 16), float(b.y), float(b.x + 8), float(b.y)), 1.5f, 5, 5);
        };
        modulationPath(modulationNodes[0], diagramNodes[size_t(Node::filter)], ju::Colour(0xffaab98b), 10);
        modulationPath(modulationNodes[1], diagramNodes[size_t(Node::amplifier)], ju::Colour(0xff98c789), 18);
        const auto routes = synth.getRoutes();
        for (int i = 0; i < 2; ++i)
        {
            const auto& route = routes[size_t(i)];
            if (!route.enabled)
                continue;
            const auto colour = ju::Colour(i == 0 ? 0xfff4b975 : 0xffcfabff);
            auto& source = modulationNodes[size_t(i + 2)];
            if (route.destination == Destination::cutoff)
            {
                if (filter.active) modulationPath(source, diagramNodes[size_t(Node::filter)], colour, 28 + i * 8);
                continue;
            }
            for (int osc = 0; osc < 4; ++osc)
                if (route.oscillatorMask & (1u << osc))
                    modulationPath(source, diagramNodes[size_t(Node::oscillators)], colour, 42 + i * 10 + osc * 3);
        }
        const auto modTitle = diagram.getBounds().withY(modulationNodes[0]->getY() - 22).withHeight(20).reduced(10, 0);
        graphics.setColour(ju::Colour(0xff9eacb6));
        graphics.drawText("MODULATION SOURCES", modTitle, ju::Justification::centredLeft);
        const auto performanceTitle = diagram.getBounds().withY(diagramNodes[size_t(Node::midi)]->getY() - 21)
                                                    .withHeight(18).reduced(10, 0);
        graphics.drawText("PERFORMANCE", performanceTitle, ju::Justification::centredLeft);
    }

private:
    enum class Node : size_t { oscillators, mixer, filter, amplifier, masterOutput, filterAdsr,
                                amplitudeAdsr, lfo1, lfo2, midi, count };
    static constexpr size_t nodeCount = size_t(Node::count);

    void buildDiagram()
    {
        diagram.setInterceptsMouseClicks(false, true);
        editingPanel.setInterceptsMouseClicks(false, true);
        addAndMakeVisible(diagram);
        addAndMakeVisible(editingPanel);
        constexpr std::array<const char*, nodeCount> names {
            "Oscillators", "Stereo Mixer", "Filter", "Amplifier", "Master Output",
            "Filter ADSR", "Amplitude ADSR", "Global LFO 1", "Global LFO 2", "MIDI Performance"
        };
        for (size_t i = 0; i < nodeCount; ++i)
        {
            auto button = std::make_unique<ju::TextButton>(names[i]);
            button->setComponentID("four-osc-node-" + ju::String(names[i]).toLowerCase().replace(" ", "-"));
            button->setWantsKeyboardFocus(false);
            button->setClickingTogglesState(false);
            button->setTooltip("Edit " + ju::String(names[i]));
            button->onClick = [this, i] { selectNode(Node(i)); };
            addAndMakeVisible(*button);
            diagramNodes[i] = button.get();
            diagramButtons.push_back(std::move(button));
        }
        audioNodes = {diagramNodes[size_t(Node::oscillators)], diagramNodes[size_t(Node::mixer)],
                      diagramNodes[size_t(Node::filter)], diagramNodes[size_t(Node::amplifier)],
                      diagramNodes[size_t(Node::masterOutput)]};
        modulationNodes = {diagramNodes[size_t(Node::filterAdsr)], diagramNodes[size_t(Node::amplitudeAdsr)],
                           diagramNodes[size_t(Node::lfo1)], diagramNodes[size_t(Node::lfo2)]};
        selectNode(Node::oscillators);
    }

    void selectNode(Node node)
    {
        selectedNode = node;
        switch (node)
        {
            case Node::oscillators: break;
            case Node::mixer: break;
            case Node::filter: break;
            case Node::amplifier: break;
            case Node::masterOutput: break;
            case Node::filterAdsr: break;
            case Node::amplitudeAdsr: break;
            case Node::lfo1: selectedLfo = 0; break;
            case Node::lfo2: selectedLfo = 1; break;
            case Node::midi: break;
            case Node::count: return;
        }
        for (size_t i = 0; i < diagramButtons.size(); ++i)
        {
            const auto selected = i == size_t(node);
            diagramButtons[i]->setColour(ju::TextButton::buttonColourId,
                ju::Colour(selected ? 0xff31566c : 0xff242f38));
            diagramButtons[i]->setColour(ju::TextButton::textColourOffId,
                ju::Colour(selected ? 0xfff2fbff : 0xffcbd5dc));
        }
        for (int i = 0; i < 4; ++i)
            oscillators[size_t(i)].setVisible(node == Node::oscillators && i == selectedOscillator);
        mix.setVisible(node == Node::mixer);
        filter.setVisible(node == Node::filter);
        filterEnv.setVisible(node == Node::filterAdsr);
        ampEnv.setVisible(node == Node::amplitudeAdsr);
        lfo[0].setVisible(node == Node::lfo1);
        lfo[1].setVisible(node == Node::lfo2);
        midi.setVisible(node == Node::midi);
        output.setVisible(node == Node::amplifier);
        masterHint.setVisible(node == Node::masterOutput);
        layoutEditingPanel();
        repaint();
    }

    void layoutDiagram()
    {
        auto bounds = diagram.getBounds().reduced(6, 26);
        const int x1 = bounds.getX();
        const int x2 = bounds.getX() + bounds.getWidth() / 2 + 2;
        const int col = bounds.getWidth() / 2 - 5;
        const int cell = 38;
        const int gap = 9;
        for (size_t i = 0; i < audioNodes.size(); ++i)
            audioNodes[i]->setBounds(x1, bounds.getY() + int(i) * (cell + gap), col, cell);
        const int modY = bounds.getY() + 5 * (cell + gap) + 1;
        for (size_t i = 0; i < modulationNodes.size(); ++i)
            modulationNodes[i]->setBounds(x2, modY + int(i) * (cell + 5), col, cell);
        diagramNodes[size_t(Node::midi)]->setBounds(x2, modY + 4 * (cell + 5) + 2, col, cell);
    }

    void layoutEditingPanel()
    {
        const auto bounds = editingPanel.getBounds().reduced(8);
        switch (selectedNode)
        {
            case Node::oscillators:
                for (int i = 0; i < 4; ++i)
                    oscSelect[size_t(i)].setBounds(bounds.getX() + i * bounds.getWidth() / 4, bounds.getY(), bounds.getWidth() / 4, 38);
                oscillators[size_t(selectedOscillator)].setBounds(bounds.withTrimmedTop(44));
                break;
            case Node::mixer: mix.setBounds(bounds); break;
            case Node::filter: filter.setBounds(bounds); break;
            case Node::amplifier: output.setBounds(bounds); break;
            case Node::masterOutput: break;
            case Node::filterAdsr: filterEnv.setBounds(bounds); break;
            case Node::amplitudeAdsr: ampEnv.setBounds(bounds); break;
            case Node::lfo1:
            case Node::lfo2:
                for (int i = 0; i < 2; ++i)
                    lfoSelect[size_t(i)].setBounds(bounds.getX() + i * bounds.getWidth() / 2, bounds.getY(), bounds.getWidth() / 2, 38);
                lfo[size_t(selectedLfo)].setBounds(bounds.withTrimmedTop(44));
                break;
            case Node::midi: midi.setBounds(bounds); break;
            case Node::count: break;
        }
        for (auto* card : {&mix, &filter, &filterEnv, &ampEnv, &output, &midi})
            if (card->isVisible()) card->setBounds(bounds);
        for (auto* card : {&lfo[0], &lfo[1]})
            if (card->isVisible()) card->setBounds(bounds.withTrimmedTop(44));
        if (selectedNode == Node::oscillators)
            oscillators[size_t(selectedOscillator)].setBounds(bounds.withTrimmedTop(44));
        masterHint.setVisible(selectedNode == Node::masterOutput);
        for (size_t i = 0; i < oscSelect.size(); ++i)
            oscSelect[i].setVisible(selectedNode == Node::oscillators);
        for (size_t i = 0; i < lfoSelect.size(); ++i)
        {
            lfoSelect[i].setVisible(selectedNode == Node::lfo1 || selectedNode == Node::lfo2);
            lfoSelect[i].setToggleState(int(i) == selectedLfo, ju::dontSendNotification);
        }
        for (size_t i = 0; i < oscSelect.size(); ++i)
            oscSelect[i].setToggleState(int(i) == selectedOscillator, ju::dontSendNotification);
    }

    void selectOscillator(int index)
    {
        selectedOscillator = ju::jlimit(0, 3, index);
        for (int i = 0; i < 4; ++i)
        {
            oscillators[size_t(i)].setVisible(selectedNode == Node::oscillators && i == selectedOscillator);
            oscSelect[size_t(i)].setToggleState(i == selectedOscillator, ju::dontSendNotification);
        }
        layoutEditingPanel();
    }

    void selectLfo(int index)
    {
        selectNode(index == 0 ? Node::lfo1 : Node::lfo2);
    }

    // Tracktion writes automated values to the state without adding undo actions.
    // Resolve by identity so undo also works after a track has been restored.
    class ParameterEdit final : public ju::UndoableAction
    {
    public:
        ParameterEdit(te::Edit& project, te::EditItemID plugin, ju::String parameter, float before, float after)
            : edit(project), instrumentID(plugin), parameterID(std::move(parameter)), previous(before), next(after) {}

        bool perform() override { return apply(next); }
        bool undo() override { return apply(previous); }

        ju::UndoableAction* createCoalescedAction(ju::UndoableAction* action) override
        {
            if (const auto* subsequent = dynamic_cast<ParameterEdit*>(action);
                subsequent && instrumentID == subsequent->instrumentID && parameterID == subsequent->parameterID)
                return new ParameterEdit(edit, instrumentID, parameterID, previous, subsequent->next);
            return nullptr;
        }

    private:
        bool apply(float value)
        {
            if (auto plugin = te::findPluginForID(edit, instrumentID))
                if (auto parameter = plugin->getAutomatableParameterByID(parameterID))
                {
                    parameter->setParameter(value, ju::sendNotificationSync);
                    return true;
                }
            return false;
        }

        te::Edit& edit;
        const te::EditItemID instrumentID;
        const ju::String parameterID;
        const float previous, next;
    };

    enum class Transform { linear, gain, frequency, resonance };
    static constexpr ju::uint32 audioColour = 0xff69c7de;

    static void layoutRow(ju::Rectangle<int> area, std::initializer_list<Card*> cards)
    {
        int remaining = int(cards.size());
        for (auto* card : cards)
        {
            card->setBounds(area.removeFromLeft(area.getWidth() / remaining).reduced(4, 0));
            --remaining;
        }
    }

    static void wire(ju::Graphics& g, ju::Point<int> a, int x, int y, ju::Colour colour, bool modulation)
    {
        const float middle = float(a.y + (modulation && y < a.y ? -7 : 7));
        ju::Path path;
        path.startNewSubPath(a.toFloat());
        path.lineTo(float(a.x), middle);
        path.lineTo(float(x), middle);
        path.lineTo(float(x), float(y));
        strokeWire(g, path, colour, modulation);
    }

    static void strokeWire(ju::Graphics& g, const ju::Path& path, ju::Colour colour, bool modulation)
    {
        g.setColour(colour);
        const float dashes[] {4, 3};
        ju::PathStrokeType stroke(1.6f);
        if (modulation)
        {
            ju::Path dashed;
            stroke.createDashedStroke(dashed, path, dashes, 2);
            g.fillPath(dashed);
        }
        else
            g.strokePath(path, stroke);
    }

    static void arrow(ju::Graphics& g, int from, int to, int y)
    {
        if (from < to)
        {
            g.setColour(ju::Colour(audioColour));
            g.drawArrow(ju::Line<float>(float(from), float(y), float(to), float(y)), 1.6f, 5, 5);
        }
    }

    void beginEdit(const ju::String& name)
    {
        if (auto* undo = synth.getUndoManager())
            undo->beginNewTransaction(name);
    }

    ju::ComboBox& choice(Card& group, const ju::String& name, const ju::StringArray& values,
                         std::function<int()> read, std::function<void(int)> write)
    {
        auto box = std::make_unique<ju::ComboBox>();
        auto& control = *box;
        control.setTitle(name);
        control.setComponentID("four-osc-choice-" + group.title.toLowerCase().replace(" ", "-") + "-"
                               + name.toLowerCase().replace(" ", "-"));
        control.setTooltip(name);
        for (int i = 0; i < values.size(); ++i)
            control.addItem(values[i], i + 1);
        control.onChange = [this, &control, name, write] {
            if (control.getSelectedId() == 0)
                return;
            beginEdit(name);
            write(control.getSelectedId() - 1);
            refresh();
        };
        refreshers.push_back([&control, read] { control.setSelectedId(read() + 1, ju::dontSendNotification); });
        group.selectors.push_back(&control);
        group.addAndMakeVisible(control);
        boxes.push_back(std::move(box));
        return control;
    }

    ParameterSlider& addSlider(Card& group, const ju::String& name, double low, double high, double step, const ju::String& unit,
                          std::function<double()> read, std::function<void(double)> write, double centre = 0)
    {
        auto item = std::make_unique<SliderControl>(name, style);
        auto& slider = item->slider;
        slider.setRange(low, high, step);
        slider.setTextValueSuffix(unit);
        if (centre > low && centre < high)
            slider.setSkewFactorFromMidPoint(centre);
        slider.onDragStart = [this, name] { beginEdit(name); };
        slider.onValueChange = [this, &slider, name, write] {
            if (!slider.isMouseButtonDown())
                beginEdit(name);
            write(slider.getValue());
            repaint();
        };
        refreshers.push_back([&slider, read] {
            if (!slider.isMouseButtonDown())
                slider.setValue(read(), ju::dontSendNotification);
        });
        group.sliders.push_back(item.get());
        group.addAndMakeVisible(*item);
        controls.push_back(std::move(item));
        return slider;
    }

    static double toHz(double note) { return 440 * std::exp2((note - 69) / 12); }

    ju::Slider& addParameter(Card& group, const ju::String& name, te::AutomatableParameter::Ptr parameter,
                             const ju::String& unit, double step, double scale = 1, Transform transform = Transform::linear,
                             double centre = 0)
    {
        auto range = parameter->getValueRange();
        const auto present = [=](double value) {
            if (transform == Transform::frequency) return toHz(value);
            if (transform == Transform::gain) return value <= -100 ? 0.0 : 100 * ju::Decibels::decibelsToGain(value);
            return value * scale;
        };
        const auto store = [=](double value) {
            if (transform == Transform::frequency) return 69 + 12 * std::log2(value / 440);
            if (transform == Transform::gain) return ju::Decibels::gainToDecibels(value / 100);
            return value / scale;
        };
        const double low = transform == Transform::frequency ? 20.0 : present(range.getStart());
        const double high = unit == " s" ? 10.0 : transform == Transform::frequency ? 20000.0 : present(range.getEnd());
        auto& slider = addSlider(group, name, low, high, transform == Transform::resonance ? 0 : step, unit,
            [=] { return present(parameter->getCurrentValue()); },
            [this, parameter, transform, unit, store, range](double value) {
                if (transform == Transform::frequency || transform == Transform::resonance)
                {
                    const double increment = transform == Transform::frequency && value >= 1000 ? 10.0 : 1.0;
                    value = increment * std::round(value / increment);
                }
                if (unit == " s" && value >= 1)
                    value = std::round(value * 100) / 100;
                const auto next = range.clipValue(float(store(value)));
                const auto previous = parameter->getCurrentExplicitValue();
                if (next == previous)
                    return;
                if (auto* undo = synth.getUndoManager())
                    undo->perform(new ParameterEdit(synth.edit, synth.itemID, parameter->paramID, previous, next));
                else
                    parameter->setParameter(next, ju::sendNotificationSync);
            }, centre);
        slider.setComponentID("four-osc-control-" + group.title.toLowerCase().replace(" ", "-") + "-"
                              + name.toLowerCase().replace(" ", "-"));
        if (transform == Transform::frequency)
        {
            slider.setParameterScale(low, high, ParameterSlider::Scale::logarithmic);
            slider.setNumDecimalPlacesToDisplay(0);
        }
        else if (transform == Transform::resonance)
            slider.setNumDecimalPlacesToDisplay(1);
        return slider;
    }

    void bindEnvelope(Card& card, te::AutomatableParameter::Ptr a, te::AutomatableParameter::Ptr d,
                      te::AutomatableParameter::Ptr s, te::AutomatableParameter::Ptr r)
    {
        addParameter(card, "Attack", a, " s", 0.001, 1, Transform::linear, 0.25);
        addParameter(card, "Decay", d, " s", 0.001, 1, Transform::linear, 0.25);
        addParameter(card, "Sustain", s, "%", 1);
        addParameter(card, "Release", r, " s", 0.001, 1, Transform::linear, 0.25);
        card.curve = [=](double x) {
            const double attack = std::sqrt(a->getCurrentValue()) + 0.01;
            const double decay = std::sqrt(d->getCurrentValue()) + 0.01;
            const double release = std::sqrt(r->getCurrentValue()) + 0.01;
            const double sustainLevel = s->getCurrentValue() / 100;
            const double hold = 0.6;
            const double t = x * (attack + decay + hold + release);
            const double value = t < attack ? t / attack : t < attack + decay ? 1 - (1 - sustainLevel) * (t - attack) / decay
                : t < attack + decay + hold ? sustainLevel : sustainLevel * (1 - (t - attack - decay - hold) / release);
            return 2 * value - 1;
        };
    }

    void bindLfo(int index)
    {
        auto& card = lfo[index];
        card.title = "Global LFO " + ju::String(index + 1);
        const auto update = [this, index](const std::function<void(Route&)>& change) {
            auto routes = synth.getRoutes();
            change(routes[size_t(index)]);
            synth.setRoutes(routes);
        };
        const auto route = [this, index] { return synth.getRoutes()[size_t(index)]; };
        choice(card, "LFO enable", {"Off", "On"}, [=] { return route().enabled; },
            [=](int value) { update([=](Route& target) { target.enabled = value != 0; }); });
        choice(card, "LFO waveform", {"Sine", "Triangle", "Saw", "Square"},
            [=] { return int(route().waveform); },
            [=](int value) { update([=](Route& target) { target.waveform = Waveform(value); }); });
        choice(card, "LFO destination", {"Pitch", "Pulse width", "Amplitude", "Pan", "Cutoff"},
            [=] { return int(route().destination); },
            [=](int value) { update([=](Route& target) { target.destination = Destination(value); }); });
        auto& rate = *synth.lfoParams[index];
        addParameter(card, "Rate", rate.rate, " Hz", 0.01, 1, Transform::linear, 1);
        auto& depth = addParameter(card, "Depth", rate.depth, {}, 1, 100);
        depth.textFromValueFunction = [=](double value) {
            constexpr double scale[] {12, 0.5, 1, 1, 0.04};
            constexpr const char* units[] {" ct", " pp", "%", " pp", " oct"};
            const int destination = int(route().destination);
            return ju::String(value * scale[destination], destination == 4 ? 2 : 1) + units[destination];
        };
        depth.valueFromTextFunction = [=](const ju::String& text) {
            constexpr double scale[] {12, 0.5, 1, 1, 0.04};
            return text.getDoubleValue() / scale[int(route().destination)];
        };
        for (int i = 0; i < 4; ++i)
        {
            auto button = std::make_unique<ju::ToggleButton>("Osc " + ju::String(i + 1));
            auto& target = *button;
            target.setComponentID("four-osc-target-lfo-" + ju::String(index + 1) + "-osc-" + ju::String(i + 1));
            const auto bit = 1u << i;
            target.onClick = [this, update, &target, bit] {
                beginEdit("LFO oscillator target");
                update([&](Route& changed) {
                    changed.oscillatorMask = target.getToggleState() ? changed.oscillatorMask | bit : changed.oscillatorMask & ~bit;
                });
                refresh();
            };
            refreshers.push_back([route, &target, bit] {
                const bool global = route().destination == Destination::cutoff;
                target.setEnabled(!global);
                target.setTooltip(global ? "Cutoff uses the shared filter base" : "Modulate this oscillator");
                target.setToggleState(!global && (route().oscillatorMask & bit), ju::dontSendNotification);
            });
            card.sliders.push_back(&target);
            card.addAndMakeVisible(target);
            targets.push_back(std::move(button));
        }
        refreshers.push_back([route, &depth, previous = -1]() mutable {
            const int destination = int(route().destination);
            if (destination != previous)
            {
                previous = destination;
                depth.updateText();
            }
        });
        card.curve = [=](double phase) { return simpledaw::fourOsc::waveformAt(route().waveform, phase); };
    }

    double filterResponse(double x) const
    {
        const int mode = synth.filterTypeValue.get();
        if (mode == 0)
            return 0;
        constexpr double rate = 48000;
        const auto cutoff = toHz(synth.filterFreq->getCurrentValue());
        const auto resonance = std::min(8.0, 0.70710678 / (1 - synth.filterResonance->getCurrentValue() * 0.0099));
        const auto coefficients = [=](double q) {
            if (mode == 1) return ju::IIRCoefficients::makeLowPass(rate, cutoff, q);
            if (mode == 2) return ju::IIRCoefficients::makeHighPass(rate, cutoff, q);
            if (mode == 3) return ju::IIRCoefficients::makeBandPass(rate, cutoff, q);
            return ju::IIRCoefficients::makeNotchFilter(rate, cutoff, q);
        };
        const auto at = std::polar(1.0, -ju::MathConstants<double>::twoPi * 20 * std::pow(1000.0, x) / rate);
        const auto magnitude = [at](const ju::IIRCoefficients& c) {
            const auto& v = c.coefficients;
            return std::abs((double(v[0]) + double(v[1]) * at + double(v[2]) * at * at)
                / (1.0 + double(v[3]) * at + double(v[4]) * at * at));
        };
        double gain = magnitude(coefficients(resonance));
        if (synth.filterSlopeValue.get() == 24)
            gain *= magnitude(coefficients(0.70710678));
        return ju::Decibels::gainToDecibels(gain, -48.0) / 36;
    }

    void auditionControl(const ju::String& label, int low, int high, int initial, std::function<void(int)> callback)
    {
        auto item = std::make_unique<SliderControl>(label, style);
        auto& slider = item->slider;
        slider.setRange(low, high, 1);
        slider.setValue(initial, ju::dontSendNotification);
        slider.onValueChange = [this, &slider, initial, callback] {
            if (initial == 8192) wheelChanged = true;
            else if (initial == 127) expressionChanged = true;
            else modChanged = true;
            callback(int(slider.getValue()));
        };
        addAndMakeVisible(*item);
        performance.push_back(std::move(item));
    }

    void controller(int cc, int value) { sendMidi(ju::MidiMessage::controllerEvent(1, cc, value)); }
    void handleNoteOn(ju::MidiKeyboardState*, int channel, int note, float velocity) override
    {
        sendMidi(ju::MidiMessage::noteOn(channel, note, velocity));
    }
    void handleNoteOff(ju::MidiKeyboardState*, int channel, int note, float) override
    {
        sendMidi(ju::MidiMessage::noteOff(channel, note));
    }

    void refresh()
    {
        for (auto& refreshControl : refreshers)
            refreshControl();
        for (int i = 0; i < 4; ++i)
        {
            oscillators[size_t(i)].active = synth.oscParams[i]->waveShapeValue.get() != 0;
            oscillators[size_t(i)].repaint();
        }
        mix.active = std::any_of(oscillators.begin(), oscillators.end(), [](const auto& oscillator) { return oscillator.active; });
        filter.active = filterEnv.active = synth.filterTypeValue.get() != 0;
        filter.title = filter.active ? "Per-voice filter" : "Filter bypass";
        const auto activeOscillators = std::count_if(oscillators.begin(), oscillators.end(), [](const auto& osc) { return osc.active; });
        diagramNodes[size_t(Node::oscillators)]->setButtonText("Oscillators · " + ju::String(int(activeOscillators)) + "/4 active");
        diagramNodes[size_t(Node::filter)]->setButtonText(filter.active ? "Filter · " + ju::String(synth.filterSlopeValue.get()) + " dB/oct"
                                                                       : "Filter · Bypass");
        const auto routes = synth.getRoutes();
        for (int i = 0; i < 2; ++i)
            lfo[i].active = routes[size_t(i)].enabled;
        for (int i = 0; i < 2; ++i)
        {
            const auto& route = routes[size_t(i)];
            const auto name = "Global LFO " + ju::String(i + 1);
            auto* node = diagramNodes[size_t(i == 0 ? Node::lfo1 : Node::lfo2)];
            if (!route.enabled)
            {
                node->setButtonText(name);
                node->setTooltip(name + " is disabled.");
            }
            else if (route.destination == Destination::cutoff)
            {
                node->setButtonText(name + " → Cutoff");
                node->setTooltip(name + " modulates the shared filter cutoff.");
            }
            else
            {
                ju::String targetList;
                for (int osc = 0; osc < 4; ++osc)
                    if (route.oscillatorMask & (1u << osc))
                        targetList += (targetList.isEmpty() ? ju::String{} : ",") + ju::String(osc + 1);
                constexpr const char* destinations[] {"Pitch", "Pulse width", "Amplitude", "Pan"};
                constexpr const char* shortDestinations[] {"Pitch", "PW", "Amp", "Pan"};
                ju::String targets;
                for (int osc = 0; osc < 4; ++osc)
                    if (route.oscillatorMask & (1u << osc))
                        targets += (targets.isEmpty() ? ju::String{} : ", ") + "Oscillator " + ju::String(osc + 1);
                node->setButtonText("LFO " + ju::String(i + 1) + " → " + shortDestinations[int(route.destination)]
                    + (targetList.isEmpty() ? ju::String{} : " / " + targetList));
                node->setTooltip(name + " modulates " + destinations[int(route.destination)]
                    + (targets.isEmpty() ? ju::String{} : " on " + targets) + ".");
            }
        }
        for (auto* card : {&mix, &filter, &filterEnv, &ampEnv, &lfo[0], &lfo[1]})
            card->repaint();
        repaint();
    }

    void timerCallback() override
    {
        refresh();
        const auto peaks = synth.getStereoMeter();
        for (unsigned i = 0; i < 2; ++i)
        {
            const float raw = i == 0 ? peaks.left : peaks.right;
            meter.reading[i].update(ju::Decibels::gainToDecibels(raw, -60.0f), 1.0f / 24);
            meter.reading[i].overload = (peaks.clippedChannels & (1u << i)) != 0;
        }
        meter.repaint();
    }

    void releaseKeyboardNotes()
    {
        if (sustain.getToggleState())
        {
            sustain.setToggleState(false, ju::dontSendNotification);
            controller(64, 0);
        }
        for (int note = 0; note < 128; ++note)
            if (keys.isNoteOn(1, note)) keys.noteOff(1, note, 0.0f);
        if (wheelChanged) sendMidi(ju::MidiMessage::pitchWheel(1, 8192));
        if (modChanged) controller(1, 0);
        if (expressionChanged) controller(11, 127);
        wheelChanged = modChanged = expressionChanged = false;
        for (size_t i = 0; i < performance.size(); ++i)
            performance[i]->slider.setValue(i == 0 ? 8192 : i == 1 ? 0 : 127, ju::dontSendNotification);
    }

    te::Plugin::Ptr lifetime;
    Synth& synth;
    Send sendMidi;
    EffectParameterStyle style;
    ju::Label title;
    ju::Label trackName, masterHint {"Master level and stereo output metering stay visible in the output strip."};
    ju::TextButton close {"Close"}, reset {"Reset clip"}, presetPlaceholder, keyboardToggle;
    ju::Component diagram, editingPanel;
    std::array<Card, 4> oscillators;
    Card mix, filter, filterEnv, ampEnv, output, midi, masterCard;
    Card lfo[2];
    std::array<ju::TextButton, 4> oscSelect;
    std::array<ju::TextButton, 2> lfoSelect;
    std::array<ju::TextButton*, nodeCount> diagramNodes {};
    std::array<ju::TextButton*, 5> audioNodes {};
    std::array<ju::TextButton*, 4> modulationNodes {};
    std::vector<std::unique_ptr<ju::TextButton>> diagramButtons;
    Node selectedNode = Node::oscillators;
    int selectedOscillator = 0, selectedLfo = 0;
    bool showKeyboard = false;
    ju::MidiKeyboardState keys;
    ju::MidiKeyboardComponent keyboard;
    ju::ToggleButton sustain {"Sustain"};
    LevelMeter meter {"Post-master L/R", true};
    bool wheelChanged = false, modChanged = false, expressionChanged = false;
    std::vector<std::unique_ptr<ju::ComboBox>> boxes;
    std::vector<std::unique_ptr<ju::ToggleButton>> targets;
    std::vector<std::unique_ptr<SliderControl>> controls, performance;
    std::vector<std::function<void()>> refreshers;
};
