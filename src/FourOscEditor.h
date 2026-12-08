// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include <complex>
#include <set>

class FourOscEditor final : public ju::Component, private ju::Timer, private ju::MidiKeyboardState::Listener
{
    friend class MainGui;

    using Synth = te::FourOscPlugin;
    using Route = simpledaw::fourOsc::Route;
    using Destination = simpledaw::fourOsc::Destination;
    using Waveform = simpledaw::fourOsc::Waveform;

    class AuditionKeyboard final : public ju::MidiKeyboardComponent
    {
    public:
        explicit AuditionKeyboard(ju::MidiKeyboardState& state)
            : ju::MidiKeyboardComponent(state, horizontalKeyboard), auditionState(state) {}

        void mouseDown(const ju::MouseEvent& event) override { mouseDrag(event); }
        void mouseDrag(const ju::MouseEvent& event) override
        {
            const auto note = getNoteAndVelocityAtPosition(event.position).note;
            if (!ju::isPositiveAndBelow(event.source.getIndex(), int(heldNotes.size()))) return;
            auto& held = heldNotes[size_t(event.source.getIndex())];
            if (note == held) return;
            release(held);
            if (note >= 0 && std::find(heldNotes.begin(), heldNotes.end(), note) == heldNotes.end())
            {
                held = note;
                const auto key = getRectangleForKey(note);
                const float travel = std::max(1.0f, key.getHeight() - 1.0f);
                const auto fraction = ju::jlimit(0.0f, 1.0f, (event.position.y - key.getY()) / travel);
                auditionState.noteOn(1, note, float(1 + ju::roundToInt(126 * fraction)) / 127.0f);
            }
        }

        void mouseUp(const ju::MouseEvent& event) override
        {
            if (!ju::isPositiveAndBelow(event.source.getIndex(), int(heldNotes.size()))) return;
            release(heldNotes[size_t(event.source.getIndex())]);
        }

        void clearHeldNotes() { heldNotes.fill(-1); }

    private:
        void release(int& held)
        {
            if (held >= 0) auditionState.noteOff(1, held, 0);
            held = -1;
        }

        ju::MidiKeyboardState& auditionState;
        std::array<int, 128> heldNotes = [] { std::array<int, 128> notes; notes.fill(-1); return notes; }();
    };

    void setKeyboardOctave(int octave)
    {
        keyboardOctave = ju::jlimit(-1, 5, octave);
        for (int note = 0; note < 128; ++note)
            if (keys.isNoteOn(1, note)) keys.noteOff(1, note, 0);
        keyboard.clearHeldNotes();
        const int start = (keyboardOctave + 1) * 12;
        keyboard.setAvailableRange(start, start + 47);
        keyboard.setLowestVisibleKey(start);
        octaveDown.setEnabled(keyboardOctave > -1);
        octaveUp.setEnabled(keyboardOctave < 5);
        repaint();
    }

    struct SliderControl : ju::Component
    {
        ju::Label label;
        ParameterSlider slider;

        SliderControl(const ju::String& name, EffectParameterStyle& style)
        {
            label.setText(name, ju::dontSendNotification);
            label.setFont(ju::FontOptions(13.0f));
            label.setJustificationType(ju::Justification::centred);
            label.setTooltip(name);
            slider.setSliderStyle(ju::Slider::LinearVertical);
            slider.setTitle(name);
            slider.setTooltip(name);
            slider.setTextBoxStyle(ju::Slider::TextBoxBelow, false, 94, 26);
            slider.setLookAndFeel(&style);
            slider.setColour(ju::Slider::trackColourId, ju::Colour(0xff4c99bd));
            slider.setColour(ju::Slider::textBoxBackgroundColourId, ju::Colour(0xff171f27));
            slider.setColour(ju::Slider::textBoxOutlineColourId, ju::Colour(0xff46555e));
            addAndMakeVisible(label);
            addAndMakeVisible(slider);
        }

        ~SliderControl() override { slider.setLookAndFeel(nullptr); }

        void resized() override
        {
            auto area = getLocalBounds();
            if (label.isVisible())
                label.setBounds(area.removeFromTop(22));
            slider.setTextBoxStyle(slider.isHorizontal() ? ju::Slider::TextBoxRight : ju::Slider::TextBoxBelow,
                                   false, slider.isHorizontal() ? 74 : std::min(92, area.getWidth() - 4), 26);
            slider.setBounds(area.reduced(2, 0));
        }
    };

    struct Card : ju::Component
    {
        ju::String title;
        std::vector<ju::Component*> selectors, sliders, switches;
        std::function<double(double)> curve;
        bool active = true;
        bool compact = false;
        ju::Rectangle<int> graph;

        void paint(ju::Graphics& graphics) override
        {
            graphics.setColour(ju::Colour(active ? 0xff25313a : 0xff24292d));
            graphics.fillRoundedRectangle(getLocalBounds().toFloat(), 5);
            graphics.setColour(ju::Colour(0xff52616b));
            graphics.drawRoundedRectangle(getLocalBounds().toFloat().reduced(0.5f), 5, 1);
            graphics.setColour(ju::Colours::white);
            graphics.setFont(ju::FontOptions(14.0f, ju::Font::bold));
            graphics.drawText(compact ? "MASTER OUTPUT" : title,
                              getLocalBounds().reduced(12, 0).removeFromTop(32), ju::Justification::centredLeft);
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
            if (compact)
            {
                sliders.front()->setBounds(getLocalBounds().reduced(10, 0).withTrimmedTop(22));
                return;
            }
            auto area = getLocalBounds().reduced(12, 10).withTrimmedTop(25);
            if (!selectors.empty())
            {
                auto row = area.removeFromTop(30);
                for (size_t i = 0; i < selectors.size(); ++i)
                    selectors[i]->setBounds(row.removeFromLeft(row.getWidth() / int(selectors.size() - i)).reduced(2, 0));
                area.removeFromTop(8);
            }
            if (!switches.empty())
            {
                auto row = area.removeFromBottom(26);
                for (size_t i = 0; i < switches.size(); ++i)
                    switches[i]->setBounds(row.removeFromLeft(row.getWidth() / int(switches.size() - i)));
                area.removeFromBottom(6);
            }
            graph = curve ? area.removeFromTop(std::clamp(area.getHeight() / 3, 28, 130)).reduced(2, 3)
                          : ju::Rectangle<int>{};
            if (curve) area.removeFromTop(5);
            area.setHeight(std::min(area.getHeight(), 250));
            for (size_t i = 0; i < sliders.size(); ++i)
                sliders[i]->setBounds(area.removeFromLeft(area.getWidth() / int(sliders.size() - i)).reduced(4, 0));
        }
    };

public:
    static constexpr int minimumWidth = 990;
    static constexpr int minimumHeight = 690;
    using Send = std::function<void(const ju::MidiMessage&)>;

    FourOscEditor(Synth& instrument, Send send, std::function<void()> closeEditor, ju::File presetFileIn)
        : lifetime(&instrument), synth(instrument), sendMidi(std::move(send)), keyboard(keys)
    {
        presetFile = std::move(presetFileIn);
        jassert(synth.usesVersionedState);
        title.setFont(ju::FontOptions(20.0f, ju::Font::bold));
        addAndMakeVisible(title);
        addAndMakeVisible(keyboardToggle);
        keyboardToggle.setButtonText("Keys");
        keyboardToggle.setClickingTogglesState(true);
        keyboardToggle.setTooltip("Show audition keyboard");
        keyboardToggle.onClick = [this] {
            showKeyboard = keyboardToggle.getToggleState();
            if (!showKeyboard) releaseKeyboardNotes();
            keyboardToggle.setTooltip(showKeyboard ? "Hide audition keyboard" : "Show audition keyboard");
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
        mix.title = "Stereo Mixer";
        filter.title = "Per-voice filter";
        filterEnv.title = "Filter ADSR";
        ampEnv.title = "Amplitude ADSR";
        output.title = "Amplifier";
        masterCard.title = "Output strip";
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
        addParameter(masterCard, "Master level", synth.masterLevel, " dB", 0.1)
            .setSliderStyle(ju::Slider::LinearHorizontal);
        masterCard.compact = true;
        static_cast<SliderControl*>(masterCard.sliders.front())->label.setVisible(false);
        for (int i = 0; i < 4; ++i)
        {
            auto& osc = *synth.oscParams[i];
            const auto name = "Osc " + ju::String(i + 1);
            addParameter(mix, name + " level", osc.level, "%", 1, 1, Transform::gain);
            addParameter(mix, name + " pan", osc.pan, "%", 1, 100);
        }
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
        keyboard.setBlackNoteLengthProportion(0.63f);
        keyboard.setBlackNoteWidthProportion(0.62f);
        keyboard.setOctaveForMiddleC(4);
        keyboard.setColour(ju::MidiKeyboardComponent::whiteNoteColourId, ju::Colour(0xfff3f1eb));
        keyboard.setColour(ju::MidiKeyboardComponent::blackNoteColourId, ju::Colour(0xff14171a));
        keyboard.setColour(ju::MidiKeyboardComponent::keyDownOverlayColourId, ju::Colour(0xff4d9dc5));
        for (auto* button : {&octaveDown, &octaveUp})
            addChildComponent(button);
        octaveDown.onClick = [this] { setKeyboardOctave(keyboardOctave - 1); };
        octaveUp.onClick = [this] { setKeyboardOctave(keyboardOctave + 1); };
        setKeyboardOctave(2);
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
        initialisePresets();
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
        title.setText(name, ju::dontSendNotification);
        title.setTooltip(name);
        setTitle(name);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced(12);
        headerBounds = area.removeFromTop(42);
        auto header = headerBounds;
        close.setBounds(header.removeFromRight(60).reduced(3, 5));
        keyboardToggle.setBounds(header.removeFromRight(58).reduced(3, 5));
        presetActions.setBounds(header.removeFromRight(88).reduced(3, 5));
        presetChoice.setBounds(header.removeFromRight(235).reduced(3, 5));
        presetCategory.setBounds(header.removeFromRight(144).reduced(3, 5));
        title.setBounds(header.reduced(4, 0));
        area.removeFromTop(8);
        outputBounds = area.removeFromBottom(82);
        auto footer = outputBounds.reduced(12, 8);
        reset.setBounds(footer.removeFromRight(90).withSizeKeepingCentre(86, 32));
        clipBounds = footer.removeFromRight(64);
        masterCard.setBounds(footer.removeFromLeft(footer.getWidth() / 2).reduced(4, 0));
        meter.setBounds(footer.reduced(10, 5));
        area.removeFromBottom(8);
        for (auto* button : {&octaveDown, &octaveUp}) button->setVisible(showKeyboard);
        sustain.setVisible(showKeyboard);
        keyboard.setVisible(showKeyboard);
        for (auto& control : performance) control->setVisible(showKeyboard);
        if (showKeyboard)
        {
            keyboardBounds = area.removeFromBottom(220);
            auto audition = keyboardBounds.reduced(12, 8);
            auto row = audition.removeFromTop(34);
            sustain.setBounds(row.removeFromRight(88));
            octaveUp.setBounds(row.removeFromRight(34).reduced(2));
            octaveLabel = row.removeFromRight(86);
            octaveDown.setBounds(row.removeFromRight(34).reduced(2));
            auto wheels = audition.removeFromBottom(47);
            for (size_t i = 0; i < performance.size(); ++i)
                performance[i]->setBounds(wheels.removeFromLeft(wheels.getWidth() / int(performance.size() - i)).reduced(5, 0));
            keyboard.setBounds(audition.withTrimmedLeft(70).reduced(0, 4));
            keyboard.setKeyWidth(float(keyboard.getWidth()) / 28.0f);
            area.removeFromBottom(8);
        }
        diagram.setBounds(area.removeFromLeft(area.getWidth() * 27 / 100));
        area.removeFromLeft(8);
        editingPanel.setBounds(area);
        layoutDiagram();
        layoutEditingPanel();
    }

    void paint(ju::Graphics& graphics) override
    {
        graphics.fillAll(ju::Colour(0xff161f27));
        graphics.setColour(ju::Colour(0xff25313a));
        graphics.fillRoundedRectangle(headerBounds.toFloat(), 6);
        graphics.fillRoundedRectangle(outputBounds.toFloat(), 6);
        if (showKeyboard)
        {
            graphics.fillRoundedRectangle(keyboardBounds.toFloat(), 6);
            graphics.setFont(ju::FontOptions(14.0f, ju::Font::bold));
            graphics.setColour(ju::Colours::white);
            graphics.drawText("Audition Keyboard", keyboardBounds.reduced(12, 8).removeFromTop(34),
                              ju::Justification::centredLeft);
            graphics.setFont(ju::FontOptions(12.0f));
            graphics.drawText("C" + ju::String(keyboardOctave) + " – B" + ju::String(keyboardOctave + 3),
                              octaveLabel, ju::Justification::centred);
            auto velocity = keyboard.getBounds().translated(-70, 0).withWidth(66);
            graphics.setColour(ju::Colour(0xffa2c1d1));
            graphics.drawText("Soft  1", velocity.removeFromTop(22), ju::Justification::centredLeft);
            graphics.drawText("↓", velocity, ju::Justification::centredLeft);
            graphics.drawText("Hard  127", velocity.removeFromBottom(22), ju::Justification::centredLeft);
        }
        graphics.setColour((meter.reading[0].overload || meter.reading[1].overload)
                          ? ju::Colours::salmon : ju::Colour(0xff9eacb6));
        graphics.setFont(ju::FontOptions(13.0f, ju::Font::bold));
        graphics.drawText("● CLIP", clipBounds, ju::Justification::centred);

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
        const auto modulationPath = [&](ju::Component* source, ju::Component* target, ju::Colour colour, int bend, int targetOffset = 0) {
            const auto sourceBounds = source->getBounds();
            const auto targetBounds = target->getBounds();
            const ju::Point<int> a {sourceBounds.getX(), sourceBounds.getCentreY()};
            const ju::Point<int> b {targetBounds.getRight(), targetBounds.getCentreY() + targetOffset};
            ju::Path path;
            path.startNewSubPath(float(a.x), float(a.y));
            path.lineTo(float(b.x + bend), float(a.y));
            path.lineTo(float(b.x + bend), float(b.y));
            path.lineTo(float(b.x + 2), float(b.y));
            strokeWire(graphics, path, colour, true);
            graphics.drawArrow(ju::Line<float>(float(b.x + 7), float(b.y), float(b.x + 2), float(b.y)), 1.5f, 5, 5);
        };
        if (filter.active) modulationPath(modulationNodes[0], diagramNodes[size_t(Node::filter)], ju::Colour(0xffaab98b), 10);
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
                if (filter.active) modulationPath(source, diagramNodes[size_t(Node::filter)], colour, 26 + i * 6, 6 + i * 7);
                continue;
            }
            if (route.oscillatorMask != 0)
                modulationPath(source, diagramNodes[size_t(Node::oscillators)], colour, 36 + i * 6, i == 0 ? -5 : 5);
        }
        const auto legend = diagram.getBounds().reduced(10, 0).removeFromBottom(30);
        graphics.setColour(ju::Colour(0xff9eacb6));
        graphics.setFont(ju::FontOptions(12.0f));
        graphics.drawText("Solid  Audio     Dashed  Modulation", legend, ju::Justification::centred);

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
            button->setTooltip(i == size_t(Node::masterOutput) ? "Master output controls are in the bottom strip"
                                                               : "Edit " + ju::String(names[i]));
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
        if (node == Node::masterOutput)
        {
            static_cast<SliderControl*>(masterCard.sliders.front())->slider.grabKeyboardFocus();
            return;
        }
        selectedNode = node;
        if (node == Node::lfo1 || node == Node::lfo2)
            selectedLfo = node == Node::lfo1 ? 0 : 1;
        layoutEditingPanel();
        repaint();
    }

    static Node panelFor(Node node)
    {
        if (node == Node::filterAdsr) return Node::filter;
        if (node == Node::amplitudeAdsr) return Node::amplifier;
        if (node == Node::lfo2) return Node::lfo1;
        return node;
    }

    void layoutDiagram()
    {
        auto bounds = diagram.getBounds().reduced(10, 0).withTrimmedTop(34).withTrimmedBottom(34);
        const int gutter = 52;
        const int width = (bounds.getWidth() - gutter) / 2;
        const int height = 34;
        const int pitch = std::clamp((bounds.getHeight() - height) / 4, 42, 76);
        const int top = bounds.getCentreY() - (4 * pitch + height) / 2;
        for (size_t i = 0; i < audioNodes.size(); ++i)
            audioNodes[i]->setBounds(bounds.getX(), top + int(i) * pitch, width, height);
        for (size_t i = 0; i < modulationNodes.size(); ++i)
            modulationNodes[i]->setBounds(bounds.getX() + width + gutter, top + int(i) * pitch, width, height);
        diagramNodes[size_t(Node::midi)]->setBounds(bounds.getX() + width + gutter, top + 4 * pitch, width, height);
    }

    void layoutEditingPanel()
    {
        const auto panel = panelFor(selectedNode);
        auto bounds = editingPanel.getBounds().reduced(8);
        for (size_t i = 0; i < diagramButtons.size(); ++i)
        {
            const bool selected = i == size_t(selectedNode);
            const bool related = panelFor(Node(i)) == panel;
            const bool modulation = i >= size_t(Node::filterAdsr) && i <= size_t(Node::lfo2);
            diagramButtons[i]->setColour(ju::TextButton::buttonColourId,
                ju::Colour(selected ? 0xff315f79 : related ? 0xff31485b : modulation ? 0xff393046 : 0xff26323b));
            diagramButtons[i]->setColour(ju::TextButton::textColourOffId,
                ju::Colour(related ? 0xfff2fbff : 0xffcbd5dc));
        }
        for (size_t i = 0; i < oscillators.size(); ++i)
            oscillators[i].setVisible(panel == Node::oscillators && int(i) == selectedOscillator);
        mix.setVisible(panel == Node::mixer);
        filter.setVisible(panel == Node::filter);
        filterEnv.setVisible(panel == Node::filter);
        output.setVisible(panel == Node::amplifier);
        ampEnv.setVisible(panel == Node::amplifier);
        midi.setVisible(panel == Node::midi);
        for (size_t i = 0; i < lfoSelect.size(); ++i)
            lfo[i].setVisible(panel == Node::lfo1 && int(i) == selectedLfo);
        const auto selectors = [&](auto& buttons, bool visible, int selection) {
            auto row = visible ? bounds.removeFromTop(38) : ju::Rectangle<int>{};
            for (size_t i = 0; i < buttons.size(); ++i)
            {
                buttons[i].setVisible(visible);
                buttons[i].setToggleState(int(i) == selection, ju::dontSendNotification);
                if (visible)
                    buttons[i].setBounds(row.removeFromLeft(row.getWidth() / int(buttons.size() - i)).reduced(3, 3));
            }
        };
        selectors(oscSelect, panel == Node::oscillators, selectedOscillator);
        selectors(lfoSelect, panel == Node::lfo1, selectedLfo);
        if (panel == Node::oscillators) oscillators[size_t(selectedOscillator)].setBounds(bounds);
        if (panel == Node::lfo1) lfo[selectedLfo].setBounds(bounds);
        if (panel == Node::mixer) mix.setBounds(bounds);
        if (panel == Node::filter) layoutRow(bounds, {&filter, &filterEnv});
        if (panel == Node::amplifier)
        {
            output.setBounds(bounds.removeFromLeft(bounds.getWidth() / 4).withTrimmedRight(8));
            ampEnv.setBounds(bounds);
        }
        if (panel == Node::midi) midi.setBounds(bounds);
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
        presetParameters.insert(parameter->paramID);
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
            card.switches.push_back(&target);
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
        slider.setSliderStyle(ju::Slider::LinearHorizontal);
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
        diagramNodes[size_t(Node::oscillators)]->setTooltip(ju::String(int(activeOscillators)) + " of 4 oscillators active");
        diagramNodes[size_t(Node::filter)]->setButtonText(filter.active ? "Filter"
                                                                       : "Filter · Bypass");
        const auto routes = synth.getRoutes();
        for (int i = 0; i < 2; ++i)
            lfo[i].active = routes[size_t(i)].enabled;
        for (int i = 0; i < 2; ++i)
        {
            const auto& route = routes[size_t(i)];
            const auto name = "LFO " + ju::String(i + 1);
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
                constexpr const char* destinations[] {"Pitch", "Pulse width", "Amplitude", "Pan"};
                constexpr const char* shortDestinations[] {"Pitch", "PW", "Amp", "Pan"};
                ju::String targets;
                for (int osc = 0; osc < 4; ++osc)
                    if (route.oscillatorMask & (1u << osc))
                        targets += (targets.isEmpty() ? ju::String{} : ", ") + "Oscillator " + ju::String(osc + 1);
                node->setButtonText(name + " → " + shortDestinations[int(route.destination)]);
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
        if (currentPresetId() != displayedPresetId) refreshPresetChoices();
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
        keyboard.clearHeldNotes();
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

    #include "FourOscPresets.inc"

    te::Plugin::Ptr lifetime;
    Synth& synth;
    Send sendMidi;
    EffectParameterStyle style;
    ju::Label title;
    ju::TextButton close {"Close"}, reset {"Reset clip"}, keyboardToggle;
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
    AuditionKeyboard keyboard;
    ju::TextButton octaveDown {"−"}, octaveUp {"+"};
    int keyboardOctave = 2;
    ju::Rectangle<int> headerBounds, keyboardBounds, octaveLabel, outputBounds, clipBounds;
    ju::ToggleButton sustain {"Sustain"};
    LevelMeter meter {"Post-master L/R", false};
    bool wheelChanged = false, modChanged = false, expressionChanged = false;
    std::vector<std::unique_ptr<ju::ComboBox>> boxes;
    std::vector<std::unique_ptr<ju::ToggleButton>> targets;
    std::vector<std::unique_ptr<SliderControl>> controls, performance;
    std::vector<std::function<void()>> refreshers;
};
