// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

    static bool testFourOscEditor(te::Engine& engine)
    {
        const ju::TemporaryFile project(".tracktionedit"), settings(".settings"), wav(".wav");
        MainGui gui(engine, settings.getFile());
        gui.setSize(1920, 1080);
        gui.addToDesktop(0);
        const ju::ScopeGuard removePeer { [&] { gui.removeFromDesktop(); } };
        gui.setVisible(true);
        gui.setProject(te::createEmptyEdit(engine, project.getFile()), project.getFile());
        const auto check = [](bool ok, const char* item) {
            std::fprintf(stderr, "4OSC editor %s — %s\n", ok ? "PASS" : "FAIL", item);
            return ok;
        };
        gui.addTrack(true);
        auto* first = gui.actionTrack();
        if (!first)
            return false;
        first->setName("Synth lead");
        gui.selectTrackInstrument(*first, InstrumentKind::fourOsc);
        gui.addTrack(true);
        auto* second = gui.actionTrack();
        if (!second || second == first)
            return false;
        second->setName("Synth pad");
        gui.selectTrackInstrument(*second, InstrumentKind::fourOsc);
        gui.addTrack(true);
        auto* legacy = gui.actionTrack();
        if (!legacy || legacy == second)
            return false;
        auto legacyPlugin = gui.edit->getPluginCache().createNewPlugin(te::FourOscPlugin::xmlTypeName,
            te::PluginManager::createBuiltInPluginDescription<te::FourOscPlugin>(true));
        if (!legacyPlugin)
            return false;
        legacy->pluginList.insertPlugin(legacyPlugin, 0, nullptr);
        gui.selectTrack(gui.visibleTracks().indexOf(first));
        const auto timeline = gui.arrangement.getBounds();
        const auto startingScale = gui.pixelsPerSecond;
        gui.openFourOscEditor(*first);
        auto* editor = gui.fourOscEditor();
        if (!check(editor && gui.instrumentEdit.isEnabled() && editor->getTitle() == nativeEditorTitle("Four Oscillator Editor", "Synth lead"),
                "versioned Inspector editing is available and track-associated"))
            return false;
        if (!check(gui.editingPanelArea.getBounds() == timeline.withTrimmedLeft(headerWidth)
                   && gui.arrangement.getBounds() == timeline, "editor overlays only the timeline"))
            return false;

        const auto find = [](auto&& self, ju::Component& root, const ju::String& title) -> ju::Component* {
            if (root.getTitle() == title)
                return &root;
            for (int i = 0; i < root.getNumChildComponents(); ++i)
                if (auto* found = self(self, *root.getChildComponent(i), title))
                    return found;
            return nullptr;
        };
        const auto findID = [](auto&& self, ju::Component& root, const ju::String& id) -> ju::Component* {
            if (root.getComponentID() == id)
                return &root;
            for (int i = 0; i < root.getNumChildComponents(); ++i)
                if (auto* found = self(self, *root.getChildComponent(i), id))
                    return found;
            return nullptr;
        };
        const auto activate = [&](const ju::String& id) {
            auto* button = dynamic_cast<ju::Button*>(findID(findID, *editor, id));
            if (button) button->triggerClick();
            return button != nullptr;
        };
        auto* cutoff = dynamic_cast<ju::Slider*>(find(find, *editor, "Cutoff"));
        auto* resonance = dynamic_cast<ju::Slider*>(find(find, *editor, "Resonance"));
        if (!check(cutoff && resonance && std::abs(cutoff->proportionOfLengthToValue(0.5) - std::sqrt(400000.0)) < 0.001
                   && resonance->getTextFromValue(resonance->getValue()).startsWith("0.5"),
                   "cutoff uses logarithmic travel and resonance shows the exact default"))
            return false;
        auto* wave = dynamic_cast<ju::ComboBox*>(find(find, *editor, "Waveform"));
        auto* tune = dynamic_cast<ju::Slider*>(find(find, *editor, "Tune"));
        auto* destination = dynamic_cast<ju::ComboBox*>(find(find, *editor, "LFO destination"));
        auto* enabled = dynamic_cast<ju::ComboBox*>(find(find, *editor, "LFO enable"));
        auto* depth = dynamic_cast<ju::Slider*>(find(find, *editor, "Depth"));
        auto* meter = dynamic_cast<LevelMeter*>(find(find, *editor, "Post-master L/R"));
        auto* keyboard = dynamic_cast<ju::MidiKeyboardComponent*>(find(find, *editor, "4OSC audition keyboard"));
        auto* masterLevel = dynamic_cast<ju::Slider*>(findID(findID, *editor, "four-osc-control-output-strip-master-level"));
        if (!check(wave && tune && destination && enabled && depth && meter && meter->channels == 2 && keyboard
                   && masterLevel && wave->getParentComponent()->isVisible() && meter->isShowing()
                   && masterLevel->getParentComponent()->isVisible()
                   && !keyboard->isShowing(),
                "selected oscillator controls, permanent master output and hidden audition overlay"))
            return false;

        auto* synth = editor->instrument();
        const auto firstID = first->itemID;
        const auto secondID = second->itemID;
        wave->setSelectedId(3, ju::sendNotificationSync);
        tune->setValue(7, ju::sendNotificationSync);
        if (!check(synth->oscParams[0]->waveShapeValue.get() == 2
                   && synth->oscParams[0]->tune->getCurrentValue() == 7
                   && gui.edit->getUndoManager().undo(), "waveform and pitch controls update the engine and create undo"))
            return false;
        if (!check(synth->oscParams[0]->tune->getCurrentValue() == 0
                   && gui.edit->getUndoManager().redo() && synth->oscParams[0]->tune->getCurrentValue() == 7,
                   "pitch undo and redo restore rendered parameter values"))
            return false;
        auto* oscTwoTune = dynamic_cast<ju::Slider*>(findID(findID, *editor, "four-osc-control-oscillator-2-tune"));
        const bool oscTwoSelected = activate("four-osc-selector-2");
        if (!check(oscTwoSelected && oscTwoTune && oscTwoTune->getParentComponent()
                   && oscTwoTune->getParentComponent()->isVisible(),
                   "four oscillator selectors share the same editing area"))
            return false;
        oscTwoTune->setValue(-5, ju::sendNotificationSync);
        if (!check(synth->oscParams[1]->tune->getCurrentValue() == -5
                   && synth->oscParams[0]->tune->getCurrentValue() == 7,
                   "oscillator parameter binding is independent and survives focus changes"))
            return false;
        activate("four-osc-node-filter");
        auto* filterCutoff = dynamic_cast<ju::Slider*>(findID(findID, *editor, "four-osc-control-per-voice-filter-cutoff"));
        for (auto* component = static_cast<ju::Component*>(filterCutoff); component; component = component->getParentComponent())
            std::fprintf(stderr, "B2R1 filter ancestor: id=%s name=%s visible=%d bounds=%d,%d,%d,%d\n",
                component->getComponentID().toRawUTF8(), component->getName().toRawUTF8(), component->isVisible(),
                component->getBounds().getX(), component->getBounds().getY(), component->getWidth(), component->getHeight());
        for (auto* component = static_cast<ju::Component*>(wave); component; component = component->getParentComponent())
            std::fprintf(stderr, "B2R1 osc1 ancestor: id=%s name=%s visible=%d bounds=%d,%d,%d,%d\n",
                component->getComponentID().toRawUTF8(), component->getName().toRawUTF8(), component->isVisible(),
                component->getBounds().getX(), component->getBounds().getY(), component->getWidth(), component->getHeight());
        if (!check(filterCutoff && filterCutoff->getParentComponent()->isVisible() && meter->isShowing()
                   && masterLevel->getParentComponent()->isVisible()
                   && !wave->getParentComponent()->isVisible(),
                   "block selection shows only its parameter panel while output metering stays visible"))
            return false;
        activate("four-osc-node-global-lfo-1");
        auto* lfoOneRate = dynamic_cast<ju::Slider*>(findID(findID, *editor, "four-osc-control-global-lfo-1-rate"));
        activate("four-osc-lfo-selector-2");
        auto* lfoTwoRate = dynamic_cast<ju::Slider*>(findID(findID, *editor, "four-osc-control-global-lfo-2-rate"));
        if (!check(lfoOneRate && lfoTwoRate && lfoOneRate->getParentComponent() && lfoTwoRate->getParentComponent()
                   && !lfoOneRate->getParentComponent()->isVisible()
                   && lfoTwoRate->getParentComponent()->isVisible(),
                   "global LFO selector shares a common editing panel"))
            return false;
        lfoTwoRate->setValue(3.0, ju::sendNotificationSync);
        if (!check(synth->lfoParams[1]->rate->getCurrentValue() == 3.0f
                   && synth->lfoParams[0]->rate->getCurrentValue() != 3.0f,
                   "global LFO parameter bindings remain independent"))
            return false;
        activate("four-osc-node-global-lfo-1");
        auto* lfoOneDestination = dynamic_cast<ju::ComboBox*>(findID(findID, *editor,
            "four-osc-choice-global-lfo-1-lfo-destination"));
        auto* lfoOneEnable = dynamic_cast<ju::ComboBox*>(findID(findID, *editor,
            "four-osc-choice-global-lfo-1-lfo-enable"));
        if (!check(lfoOneDestination && lfoOneEnable && lfoOneDestination->getParentComponent()->isVisible(),
                   "LFO 1 route controls are focused"))
            return false;
        lfoOneEnable->setSelectedId(2, ju::sendNotificationSync);
        lfoOneDestination->setSelectedId(5, ju::sendNotificationSync);
        auto* lfoOneNode = dynamic_cast<ju::TextButton*>(findID(findID, *editor, "four-osc-node-global-lfo-1"));
        if (!check(synth->getRoutes()[0].destination == simpledaw::fourOsc::Destination::cutoff
                   && lfoOneNode && lfoOneNode->getButtonText().contains("Cutoff"),
                   "schematic routing responds to the selected LFO destination"))
            return false;
        activate("four-osc-node-global-lfo-2");
        auto* lfoTwoDestination = dynamic_cast<ju::ComboBox*>(findID(findID, *editor,
            "four-osc-choice-global-lfo-2-lfo-destination"));
        auto* lfoTwoTarget = dynamic_cast<ju::ToggleButton*>(findID(findID, *editor,
            "four-osc-target-lfo-2-osc-2"));
        if (!check(lfoTwoDestination && lfoTwoTarget, "LFO 2 exposes its independent oscillator routing"))
            return false;
        lfoTwoDestination->setSelectedId(4, ju::sendNotificationSync);
        lfoTwoTarget->triggerClick();
        auto* lfoTwoNode = dynamic_cast<ju::TextButton*>(findID(findID, *editor, "four-osc-node-global-lfo-2"));
        if (!check(synth->getRoutes()[0].destination == simpledaw::fourOsc::Destination::cutoff
                   && synth->getRoutes()[1].destination == simpledaw::fourOsc::Destination::pan
                   && synth->getRoutes()[1].oscillatorMask == 2
                   && lfoTwoNode && lfoTwoNode->getButtonText().contains("Pan"),
                   "LFO 2 assignment does not change the LFO 1 cutoff route"))
            return false;
        activate("four-osc-node-master-output");
        auto* masterPanelLevel = dynamic_cast<ju::Slider*>(findID(findID, *editor,
            "four-osc-control-master-output-master-level"));
        if (!check(masterPanelLevel && masterPanelLevel->getParentComponent()->isVisible()
                   && masterLevel->getParentComponent()->isVisible(),
                   "master output block opens its level control while the permanent output strip remains visible"))
            return false;
        activate("four-osc-node-oscillators");
        enabled->setSelectedId(2, ju::sendNotificationSync);
        destination->setSelectedId(5, ju::sendNotificationSync);
        depth->setValue(50, ju::sendNotificationSync);
        if (!check(synth->getRoutes()[0].enabled && synth->getRoutes()[0].destination == simpledaw::fourOsc::Destination::cutoff
                  && depth->getTextFromValue(50).contains("2.00 oct"),
                  "atomic route edit and destination-specific depth readout"))
            return false;
        auto* filterMode = dynamic_cast<ju::ComboBox*>(find(find, *editor, "Filter mode"));
        if (!filterMode)
            return false;
        filterMode->setSelectedId(2, ju::sendNotificationSync);
        first->setName("Renamed lead");
        gui.refreshNativeEditors();
        if (!check(editor->getTitle() == nativeEditorTitle("Four Oscillator Editor", "Renamed lead"),
                   "title follows rename"))
            return false;
        first->setName("Inspector rename");
        ju::MessageManager::getInstance()->runDispatchLoopUntil(160);
        if (!check(editor->getTitle() == nativeEditorTitle("Four Oscillator Editor", "Inspector rename"),
                   "open editor track heading follows live Inspector renames"))
            return false;

        const auto directoryName = ju::SystemStats::getEnvironmentVariable("SIMPLEDAW_4OSC_SCREENSHOT_DIR", {});
        const auto screenshot = [&](const char* name) {
            if (directoryName.isEmpty())
                return true;
            const ju::File directory(directoryName);
            if (directory.createDirectory().failed())
                return false;
            const auto target = directory.getChildFile(name);
            target.deleteFile();
            auto stream = target.createOutputStream();
            ju::PNGImageFormat png;
            return stream && png.writeImageToStream(gui.createComponentSnapshot(gui.getLocalBounds()), *stream);
        };
        gui.setSize(1920, 1080);
        const std::array<std::pair<const char*, const char*>, 10> panels {{
            {"Oscillators", "oscillators"}, {"Stereo Mixer", "stereo-mixer"}, {"Filter", "filter"},
            {"Amplifier", "amplifier"}, {"Master Output", "master-output"}, {"Filter ADSR", "filter-adsr"},
            {"Amplitude ADSR", "amplitude-adsr"}, {"Global LFO 1", "global-lfo-1"},
            {"Global LFO 2", "global-lfo-2"}, {"MIDI Performance", "midi-performance"}
        }};
        for (const bool inspectorVisible : {true, false})
        {
            gui.panels.inspectorOpen = inspectorVisible;
            gui.resized();
            const auto suffix = inspectorVisible ? "Inspector-visible" : "Inspector-hidden";
            const auto panelWidth = gui.fourOscPanel->getWidth();
            for (const auto& [name, id] : panels)
            {
                if (!activate("four-osc-node-" + ju::String(id)))
                    return check(false, "all editing panels have a schematic selector");
                const int variants = ju::String(id) == "oscillators" ? 4 : 1;
                for (int variant = 0; variant < variants; ++variant)
                {
                    if (variants > 1 && !activate("four-osc-selector-" + ju::String(variant + 1)))
                        return check(false, "all oscillator editing panels can be selected");
                    const auto fileName = "B2R1-1920x1080-" + ju::String(suffix) + "-"
                        + ju::String(name).toLowerCase().replace(" ", "-")
                        + (variants > 1 ? "-osc-" + ju::String(variant + 1) : "") + ".png";
                    if (!screenshot(fileName.toRawUTF8()))
                        return check(false, "panel screenshot capture");
                }
            }
            if (inspectorVisible && panelWidth != gui.fourOscPanel->getWidth())
                return check(false, "Inspector remains stable across block navigation");
        }
        auto* keyboardToggle = dynamic_cast<ju::Button*>(findID(findID, *editor, "four-osc-keyboard-toggle"));
        if (!keyboardToggle)
            return false;
        gui.panels.inspectorOpen = true;
        gui.resized();
        keyboardToggle->triggerClick();
        if (!screenshot("B2R1-1920x1080-Inspector-visible-Audition-overlay.png"))
            return false;
        gui.panels.inspectorOpen = false;
        gui.resized();
        if (!screenshot("B2R1-1920x1080-Inspector-hidden-Audition-overlay.png"))
            return false;
        keyboardToggle->triggerClick();
        gui.panels.inspectorOpen = true;
        gui.resized();
        const auto openWidth = gui.fourOscPanel->getWidth();
        gui.panels.inspectorOpen = false;
        gui.resized();
        if (!check(gui.fourOscPanel->getWidth() > openWidth,
                   "Inspector toggling expands the editor"))
            return false;
        gui.panels.inspectorOpen = true;
        gui.resized();
        gui.setSize(1060, 650);
        if (!check(gui.fourOscPanel->getWidth() < FourOscEditor::minimumWidth
                  && editor->getWidth() >= FourOscEditor::minimumWidth
                  && editor->getHeight() >= FourOscEditor::minimumHeight
                  && gui.fourOscPanel->getVerticalScrollBar().isVisible()
                  && gui.fourOscPanel->getHorizontalScrollBar().isVisible()
                  && screenshot("B2-compact-scroll.png"), "compact layout retains controls and scrolls"))
            return false;
        gui.setSize(1920, 1080);
        gui.selectTrack(gui.visibleTracks().indexOf(second));
        if (!check(gui.fourOscEditor() && gui.fourOscEditor()->instrument() == editableFourOsc(second)
                   && gui.fourOscEditor()->getTitle().contains("Synth pad"), "selection rebinds versioned editor"))
            return false;
        gui.selectTrack(gui.visibleTracks().indexOf(legacy));
        if (!check(!gui.fourOscEditor() && !gui.instrumentEdit.isEnabled()
                   && gui.pixelsPerSecond == startingScale && !static_cast<te::FourOscPlugin*>(legacyPlugin.get())->usesVersionedState,
                   "legacy selection restores timeline and keeps the original engine"))
            return false;
        gui.selectTrack(gui.visibleTracks().indexOf(first));
        gui.openFourOscEditor(*first);
        gui.pasteTrack(*first, gui.snapshotTrack(*first));
        auto* copy = gui.actionTrack();
        auto* copiedSynth = editableFourOsc(copy);
        if (!check(copy && copy != first && copiedSynth && gui.fourOscEditor()
                   && gui.fourOscEditor()->instrument() == copiedSynth
                   && copiedSynth->getRoutes()[0].enabled
                   && copiedSynth->oscParams[0]->tune->getCurrentValue() == 7,
                   "track duplication preserves state and rebinds the editor"))
            return false;
        auto clip = te::insertMIDIClip(*first, "B2 export",
            {te::TimePosition{}, te::TimePosition::fromSeconds(1)});
        if (!clip)
            return false;
        clip->getSequence().addNote(60, te::BeatPosition{}, te::BeatDuration::fromBeats(1), 100, 0, nullptr);
        gui.hidePianoRoll();
        gui.pianoRoll.setVisible(true);
        gui.pianoRollClip = clip->itemID;
        first->setName("Piano Roll source");
        gui.refreshNativeEditors();
        if (!check(gui.pianoRoll.getTitle() == nativeEditorTitle("Piano Roll", first->getName()),
                   "R18 Piano Roll heading follows track rename"))
            return false;
        gui.hidePianoRoll();
        if (!check(exportWave(*gui.edit, wav.getFile()) && wav.getFile().getSize() > 1024 && gui.save(),
                  "edited patch saves and exports"))
            return false;
        clip = nullptr;
        legacyPlugin = nullptr;
        gui.setProject(te::loadEditFromFile(engine, project.getFile()), project.getFile());
        auto* reopened = editableFourOsc(gui.trackForID(firstID));
        if (!check(reopened && editableFourOsc(gui.trackForID(secondID)) && reopened->getRoutes()[0].enabled
                   && reopened->getRoutes()[0].destination == simpledaw::fourOsc::Destination::cutoff
                   && reopened->getRoutes()[1].destination == simpledaw::fourOsc::Destination::pan
                   && reopened->getRoutes()[1].oscillatorMask == 2
                   && reopened->oscParams[0]->tune->getCurrentValue() == 7
                   && reopened->oscParams[1]->tune->getCurrentValue() == -5
                   && reopened->lfoParams[1]->rate->getCurrentValue() == 3.0f,
                   "reopen preserves 4OSC parameters and routing"))
            return false;

        auto& devices = engine.getDeviceManager();
        auto& host = devices.getHostedAudioDeviceInterface();
        te::HostedAudioDeviceInterface::Parameters params;
        params.sampleRate = 48000;
        params.blockSize = 128;
        host.initialise(params);
        host.prepareToPlay(params.sampleRate, params.blockSize);
        devices.dispatchPendingUpdates();
        devices.deviceManager.dispatchPendingMessages();
        ju::MessageManager::getInstance()->runDispatchLoopUntil(100);

        const ju::TemporaryFile liveProject(".tracktionedit");
        gui.setProject(te::createEmptyEdit(engine, liveProject.getFile()), liveProject.getFile());
        gui.addTrack(true);
        auto* liveTrack = gui.actionTrack();
        if (!liveTrack)
            return false;
        gui.selectTrackInstrument(*liveTrack, InstrumentKind::fourOsc);
        gui.openFourOscEditor(*liveTrack);
        auto* live = gui.fourOscEditor();
        auto* liveKeyboard = live ? dynamic_cast<ju::MidiKeyboardComponent*>(find(find, *live, "4OSC audition keyboard")) : nullptr;
        auto* liveKeyboardToggle = live ? dynamic_cast<ju::Button*>(findID(findID, *live, "four-osc-keyboard-toggle")) : nullptr;
        auto* liveMeter = live ? dynamic_cast<LevelMeter*>(find(find, *live, "Post-master L/R")) : nullptr;
        auto* expression = live ? dynamic_cast<ju::Slider*>(find(find, *live, "Expression")) : nullptr;
        auto* resetClip = live ? dynamic_cast<ju::Button*>(find(find, *live, "Reset clip")) : nullptr;
        if (!liveKeyboard || !liveKeyboardToggle || !liveMeter || !expression || !resetClip)
            return false;
        auto& transport = gui.edit->getTransport();
        transport.ensureContextAllocated();
        const auto trackID = liveTrack->itemID;
        te::InputDeviceInstance* input = nullptr;
        for (auto* route : gui.edit->getAllInputDevices())
            if (auto* device = dynamic_cast<const te::MidiInputDevice*>(&route->getInputDevice());
                device && te::HostedAudioDeviceInterface::isHostedMidiInputDevice(*device))
                input = route;
        if (!check(input && input->setTarget(trackID, false, nullptr, 0), "hosted MIDI input can arm the edited track"))
            return false;
        input->getInputDevice().setMonitorMode(te::InputDevice::MonitorMode::automatic);
        input->setRecordingEnabled(trackID, true);
        gui.settings.setValue("countInEnabled", false);
        gui.edit->restartPlayback();
        gui.edit->dispatchPendingUpdatesSynchronously();
        gui.updateControls();

        ju::AudioBuffer<float> audio(2, params.blockSize);
        ju::MidiBuffer events;
        const auto render = [&](int blocks, const ju::MidiMessage* firstEvent = nullptr) {
            for (int block = 0; block < blocks; ++block)
            {
                audio.clear();
                events.clear();
                if (firstEvent && block == 0)
                    events.addEvent(*firstEvent, 0);
                host.processBlock(audio, events);
            }
            return audio.getMagnitude(0, audio.getNumSamples());
        };
        const auto pressKey = [&] {
            const ju::Point<float> point(float(liveKeyboard->getWidth()) / 2, float(liveKeyboard->getHeight() - 8));
            const auto now = ju::Time::getCurrentTime();
            const ju::MouseEvent event(ju::Desktop::getInstance().getMainMouseSource(), point,
                ju::ModifierKeys(ju::ModifierKeys::leftButtonModifier), 0, 0, 0, 0, 0,
                liveKeyboard, liveKeyboard, now, point, now, 1, false);
            liveKeyboard->mouseDown(event);
        };
        liveKeyboardToggle->triggerClick();
        if (!check(liveKeyboard->isVisible(), "audition keyboard overlay toggles open"))
            return false;
        gui.record();
        render(16);
        if (!check(transport.isRecording() && gui.fourOscEditor() == live, "record starts with the editor open"))
            return false;
        pressKey();
        const auto auditionPeak = render(45);
        ju::MessageManager::getInstance()->runDispatchLoopUntil(60);
        if (!check(auditionPeak > 0.001f && liveMeter->reading[0].peak > -60 && liveMeter->reading[1].peak > -60,
                   "audition key renders in the track and updates both displayed peaks"))
            return false;
        auto* liveFilterButton = dynamic_cast<ju::Button*>(findID(findID, *live, "four-osc-node-filter"));
        if (!liveFilterButton)
            return false;
        liveFilterButton->triggerClick();
        render(4);
        const auto* liveFilterBlock = findID(findID, *live, "four-osc-node-filter");
        if (!check(liveFilterBlock && transport.isRecording() && render(4) > 0.001f,
                   "block navigation keeps the sounding note and recording transport running"))
            return false;
        const auto overdrive = [&] {
            auto& instrument = *live->instrument();
            instrument.masterLevel->setParameter(0, ju::sendNotificationSync);
            for (auto* osc : instrument.oscParams)
            {
                osc->waveShapeValue = 2;
                osc->pan->setParameter(-1, ju::sendNotificationSync);
            }
            render(60);
            ju::MessageManager::getInstance()->runDispatchLoopUntil(60);
            return liveMeter->reading[0].overload && !liveMeter->reading[1].overload;
        };
        if (!check(overdrive(), "left-only overload is shown independently"))
            return false;
        expression->setValue(0, ju::sendNotificationSync);
        const auto muted = render(20);
        const bool heldClip = liveMeter->reading[0].overload;
        resetClip->triggerClick();
        ju::MessageManager::getInstance()->runDispatchLoopUntil(90);
        if (!check(heldClip && !liveMeter->reading[0].overload && !liveMeter->reading[1].overload
                   && live->instrument()->getStereoMeter().clippedChannels == 0,
                   "Reset clip clears the displayed and engine latches after a quiet block"))
            return false;
        expression->setValue(127, ju::sendNotificationSync);
        if (!check(muted < 0.00001f && render(20) > 0.001f, "audition expression sends CC11 into the hosted graph"))
            return false;
        liveKeyboardToggle->triggerClick();
        if (!check(!liveKeyboard->isVisible() && render(90) < 0.00001f && transport.isRecording(),
                   "closing the audition overlay releases notes without stopping recording"))
            return false;
        gui.closeFourOscEditor();
        if (!check(render(90) < 0.00001f && transport.isRecording(), "closing releases the held note during recording"))
            return false;

        const auto externalOn = ju::MidiMessage::noteOn(1, 65, ju::uint8(97));
        const auto externalOff = ju::MidiMessage::noteOff(1, 65);
        const auto monitored = render(45, &externalOn);
        render(16, &externalOff);
        gui.stop();
        render(3);
        auto clips = liveTrack->getClips();
        auto* recorded = clips.size() == 1 ? dynamic_cast<te::MidiClip*>(clips[0]) : nullptr;
        if (!recorded)
            return check(false, "recorded exactly one hosted-input clip");
        const auto notes = recorded->getSequence().getNotes();
        return check(monitored > 0.001f && notes.size() == 1 && notes[0]->getNoteNumber() == 65,
                     "hardware-path MIDI monitors and records while audition events stay out of the clip");
    }
