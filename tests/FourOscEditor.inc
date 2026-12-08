// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

    static bool testFourOscEditor(te::Engine& engine)
    {
        const ju::TemporaryFile project(".tracktionedit"), settings(".settings"), wav(".wav"), resources(".resources");
        const ju::ScopeGuard removeResources { [&] { resources.getFile().deleteRecursively(); } };
        MainGui gui(engine, settings.getFile());
        gui.settings.setValue(resourceRootKey, resources.getFile().getFullPathName());
        gui.settings.saveIfNeeded();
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
        const auto cardVisible = [editor](ju::Component* control) {
            auto* card = control;
            while (card && card->getParentComponent() != editor)
                card = card->getParentComponent();
            return card && card->isVisible();
        };
        const auto waitFor = [](auto ready) {
            const auto deadline = ju::Time::getMillisecondCounterHiRes() + 1000;
            while (!ready() && ju::Time::getMillisecondCounterHiRes() < deadline)
                ju::MessageManager::getInstance()->runDispatchLoopUntil(5);
            return ready();
        };
        const auto click = [&](ju::Button* button) {
            if (!button || !button->isShowing() || !button->isEnabled())
                return false;
            // triggerClick queues the callback. Queue a barrier behind that callback.
            auto dispatched = std::make_shared<bool>(false);
            button->triggerClick();
            if (!ju::MessageManager::callAsync([dispatched] { *dispatched = true; }))
                return false;
            return waitFor([&] { return *dispatched; });
        };
        const auto activate = [&](const ju::String& id) {
            return click(dynamic_cast<ju::Button*>(findID(findID, *editor, id)));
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
                   && masterLevel && cardVisible(wave) && meter->isShowing() && cardVisible(masterLevel)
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
        if (!check(oscTwoSelected && oscTwoTune && cardVisible(oscTwoTune),
                   "four oscillator selectors share the same editing area"))
            return false;
        oscTwoTune->setValue(-5, ju::sendNotificationSync);
        if (!check(synth->oscParams[1]->tune->getCurrentValue() == -5
                   && synth->oscParams[0]->tune->getCurrentValue() == 7,
                   "oscillator parameter binding is independent and survives focus changes"))
            return false;
        const bool filterSelected = activate("four-osc-node-filter");
        auto* filterCutoff = dynamic_cast<ju::Slider*>(findID(findID, *editor, "four-osc-control-per-voice-filter-cutoff"));
        if (!check(filterSelected && filterCutoff && cardVisible(filterCutoff) && meter->isShowing() && cardVisible(masterLevel)
                   && !cardVisible(wave),
                   "block selection shows only its parameter panel while output metering stays visible"))
            return false;
        activate("four-osc-node-global-lfo-1");
        auto* lfoOneRate = dynamic_cast<ju::Slider*>(findID(findID, *editor, "four-osc-control-global-lfo-1-rate"));
        activate("four-osc-lfo-selector-2");
        auto* lfoTwoRate = dynamic_cast<ju::Slider*>(findID(findID, *editor, "four-osc-control-global-lfo-2-rate"));
        if (!check(lfoOneRate && lfoTwoRate && !cardVisible(lfoOneRate) && cardVisible(lfoTwoRate),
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
        if (!check(lfoOneDestination && lfoOneEnable && cardVisible(lfoOneDestination),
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
        const bool lfoTwoTargetClicked = activate("four-osc-target-lfo-2-osc-2");
        if (!check(lfoTwoTargetClicked && !lfoTwoTarget->getToggleState()
                   && synth->getRoutes()[0].destination == simpledaw::fourOsc::Destination::cutoff
                   && synth->getRoutes()[1].destination == simpledaw::fourOsc::Destination::pan
                   && synth->getRoutes()[1].oscillatorMask == 13,
                   "LFO 2 assignment does not change the LFO 1 cutoff route"))
            return false;
        if (!check(activate("four-osc-node-master-output") && cardVisible(lfoTwoRate) && cardVisible(masterLevel),
                   "master output keeps the context and focuses the permanent strip"))
            return false;
        if (!check(activate("four-osc-node-filter-adsr") && cardVisible(filterCutoff)
                    && editor->filterEnv.isVisible()
                    && activate("four-osc-node-amplitude-adsr") && editor->output.isVisible() && editor->ampEnv.isVisible(),
                   "envelopes open their shared main parameter panels"))
            return false;
        if (!check(activate("four-osc-node-stereo-mixer"), "mixer opens"))
            return false;
        auto* pan = dynamic_cast<ju::Slider*>(findID(findID, *editor, "four-osc-control-stereo-mixer-osc-1-pan"));
        auto* oscillatorPan = dynamic_cast<ju::Slider*>(findID(findID, *editor, "four-osc-control-oscillator-1-pan"));
        if (!check(pan && oscillatorPan && cardVisible(pan), "mixer and oscillator expose shared pan"))
            return false;
        pan->setValue(35, ju::sendNotificationSync);
        if (!check(waitFor([&] { return oscillatorPan->getValue() == 35; }), "mixer pan synchronizes to oscillator"))
            return false;
        oscillatorPan->setValue(0, ju::sendNotificationSync);
        if (!check(waitFor([&] { return pan->getValue() == 0; }), "oscillator pan synchronizes to mixer"))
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
        if (!check(waitFor([&] {
                       return editor->getTitle() == nativeEditorTitle("Four Oscillator Editor", "Inspector rename");
                   }),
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
        const std::array<std::pair<const char*, const char*>, 7> panels {{
            {"Oscillators", "oscillators"}, {"Stereo Mixer", "stereo-mixer"}, {"Filter", "filter"},
            {"Amplifier", "amplifier"}, {"Modulation LFO 1", "global-lfo-1"},
            {"Modulation LFO 2", "global-lfo-2"}, {"MIDI Performance", "midi-performance"}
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
                    const auto fileName = "B2R2-1920x1080-" + ju::String(suffix) + "-"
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
        if (!check(click(keyboardToggle) && keyboard->isShowing()
                   && screenshot("B2R2-1920x1080-Inspector-visible-Audition-keyboard.png"),
                   "capture open audition overlay with Inspector visible"))
            return false;
        struct VelocityProbe final : ju::MidiKeyboardState::Listener
        {
            void handleNoteOn(ju::MidiKeyboardState*, int, int note, float velocity) override
            {
                lastNote = note;
                lastVelocity = ju::roundToInt(velocity * 127);
            }
            void handleNoteOff(ju::MidiKeyboardState*, int, int, float) override {}
            int lastNote = -1, lastVelocity = 0;
        } velocity;
        editor->keys.addListener(&velocity);
        bool velocityPass = true;
        for (const int note : {36, 37})
        {
            const auto key = keyboard->getRectangleForKey(note);
            for (const int target : {1, 64, 127})
            {
                const ju::Point<float> point(key.getCentreX(), key.getY() + (key.getHeight() - 1) * (target - 1) / 126.0f);
                const auto time = ju::Time::getCurrentTime();
                const ju::MouseEvent event(ju::Desktop::getInstance().getMainMouseSource(), point,
                    ju::ModifierKeys(ju::ModifierKeys::leftButtonModifier), 0, 0, 0, 0, 0,
                    keyboard, keyboard, time, point, time, 1, false);
                keyboard->mouseDown(event);
                velocityPass &= velocity.lastNote == note && velocity.lastVelocity == target;
                keyboard->mouseUp(event);
            }
        }
        editor->keys.removeListener(&velocity);
        if (!check(velocityPass && click(&editor->octaveUp) && keyboard->getRangeStart() == 48
                   && click(&editor->octaveDown) && keyboard->getRangeStart() == 36,
                   "white and black key velocity 1, 64, 127 and four-octave navigation"))
            return false;
        gui.panels.inspectorOpen = false;
        gui.resized();
        if (!check(keyboard->isShowing() && screenshot("B2R2-1920x1080-Inspector-hidden-Audition-keyboard.png"),
                   "capture open audition overlay with Inspector hidden"))
            return false;
        if (!check(click(keyboardToggle) && !keyboard->isShowing(), "close audition overlay after capture"))
            return false;
        gui.panels.inspectorOpen = true;
        gui.resized();
        editor->savePreset({}, "B2R2 verification");
        const auto presetID = editor->currentPresetId();
        if (!check(presetID != "factory.initial" && editor->presetChoice.getText() == "B2R2 verification",
                   "Save As creates a user preset from edited factory settings"))
            return false;
        editor->togglePresetFavorite(presetID);
        editor->presetCategory.setSelectedId(9, ju::sendNotificationSync);
        if (!check(editor->presetChoice.getNumItems() == 1 && editor->isFavorite(presetID)
                    && screenshot("B2R2-1920x1080-Inspector-visible-preset-favorites.png"),
                   "favorites filter shows the saved preset"))
            return false;
        editor->presetCategory.setSelectedId(1, ju::sendNotificationSync);
        editor->presetChoice.setSelectedId(2, ju::sendNotificationSync);
        if (!check(editor->currentPresetId() == "factory.testBass" && synth->oscParams[0]->octave->getCurrentValue() == -1
                    && screenshot("B2R2-1920x1080-Inspector-visible-preset-factory.png"),
                   "factory preset choice loads the expected settings"))
            return false;
        editor->savePreset("factory.testBass", {});
        editor->deletePreset("factory.testBass");
        if (!check(editor->presetChoice.getNumItems() == 4 && editor->currentPresetId() == "factory.testBass",
                   "factory preset rejects save and delete"))
            return false;
        editor->presetChoice.setSelectedId(4, ju::sendNotificationSync);
        if (!check(editor->currentPresetId() == presetID && synth->oscParams[0]->tune->getCurrentExplicitValue() == 7,
                   "user preset recalls edited oscillator settings"))
            return false;
        editor->savePreset(presetID, {});
        if (!check(screenshot("B2R2-1920x1080-Inspector-visible-preset-user.png"), "capture the active user preset"))
            return false;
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
                   && reopened->getRoutes()[1].oscillatorMask == 13
                   && reopened->oscParams[0]->tune->getCurrentValue() == 7
                   && reopened->oscParams[1]->tune->getCurrentValue() == -5
                   && reopened->lfoParams[1]->rate->getCurrentValue() == 3.0f,
                   "reopen preserves 4OSC parameters and routing"))
            return false;

        {
            MainGui restarted(engine, settings.getFile());
            restarted.setProject(te::loadEditFromFile(engine, project.getFile()), project.getFile());
            auto* track = restarted.trackForID(firstID);
            if (!track) return false;
            restarted.openFourOscEditor(*track);
            auto* restored = restarted.fourOscEditor();
            if (!check(restored && restored->currentPresetId() == presetID && restored->isFavorite(presetID)
                       && restored->presetChoice.getText() == "B2R2 verification",
                       "fresh application settings and project restore the preset identity and favorite"))
                return false;
        }

        {
            gui.openFourOscEditor(*gui.trackForID(firstID));
            auto* restored = gui.fourOscEditor();
            if (!check(restored && restored->presetChoice.getNumItems() == 4 && restored->isFavorite(presetID)
                       && reopened->oscParams[0]->tune->getCurrentExplicitValue() == 7,
                       "visible reopened editor starts with the preset, favorite and saved value"))
                return false;
            restored->togglePresetFavorite(presetID);
            if (!check(!restored->isFavorite(presetID)
                       && FourOscEditor::namedPreset(restored->presetLibrary, presetID).isValid(),
                       "R19 removes a favorite without deleting the preset"))
                return false;
            const auto dismissDelete = [&](const char* button) {
                restored->confirmPresetDeletion(presetID);
                auto* confirmation = dynamic_cast<ju::AlertWindow*>(ju::Component::getCurrentlyModalComponent());
                return confirmation && confirmation->getName() == "Delete 4OSC preset" && confirmation->isShowing()
                    && click(confirmation->getButton(button))
                    && waitFor([] { return ju::Component::getCurrentlyModalComponent() == nullptr; });
            };
            if (!check(dismissDelete("Cancel") && restored->currentPresetId() == presetID
                       && FourOscEditor::namedPreset(restored->presetLibrary, presetID).isValid(),
                       "R19 Cancel preserves the user preset"))
                return false;
            const auto activeBeforeDeletion = restored->capturePreset(*reopened);
            if (!check(dismissDelete("Delete"), "R19 requires confirmation through the Delete button"))
                return false;
            const bool clearedIdentity = waitFor([&] { return restored->currentPresetId().isEmpty(); });
            restored->readPresetLibrary();
            const bool removedFromDisk = !FourOscEditor::namedPreset(restored->presetLibrary, presetID).isValid();
            const bool activePreserved = activeBeforeDeletion.isEquivalentTo(restored->capturePreset(*reopened));
            const auto itemCount = restored->presetChoice.getNumItems();
            std::fprintf(stderr, "4OSC deletion identity '%s', items %d, removed from disk %d, active values preserved %d\n",
                         restored->currentPresetId().toRawUTF8(), itemCount, int(removedFromDisk), int(activePreserved));
            if (!check(clearedIdentity, "R19 clears the deleted preset identity")
                || !check(removedFromDisk && itemCount == 3, "R19 deletes the user entry from disk and the selector")
                || !check(activePreserved, "R19 confirmed user deletion preserves active settings"))
                return false;
        }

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
        const auto keyEvent = [&](bool down) {
            const ju::Point<float> point(float(liveKeyboard->getWidth()) / 2, float(liveKeyboard->getHeight() - 8));
            const auto now = ju::Time::getCurrentTime();
            const ju::MouseEvent event(ju::Desktop::getInstance().getMainMouseSource(), point,
                ju::ModifierKeys(down ? ju::ModifierKeys::leftButtonModifier : 0), 0, 0, 0, 0, 0,
                liveKeyboard, liveKeyboard, now, point, now, 1, false);
            if (down)
                liveKeyboard->mouseDown(event);
            else
                liveKeyboard->mouseUp(event);
        };
        if (!check(click(liveKeyboardToggle) && liveKeyboard->isShowing(), "audition keyboard overlay toggles open"))
            return false;
        gui.record();
        render(16);
        if (!check(transport.isRecording() && gui.fourOscEditor() == live, "record starts with the editor open"))
            return false;
        keyEvent(true);
        const auto auditionPeak = render(45);
        if (!check(auditionPeak > 0.001f, "audition key renders in the track"))
            return false;

        // Check expression against the same held voice on the normal patch, before
        // changing oscillator state or dispatching GUI work for the clipping test.
        expression->setValue(0, ju::sendNotificationSync);
        const auto muted = render(20);
        const auto mutedMeter = live->instrument()->getStereoMeter();
        expression->setValue(127, ju::sendNotificationSync);
        const auto restored = render(20);
        std::fprintf(stderr, "4OSC hosted CC11 peaks: baseline=%.9g muted=%.9g restored=%.9g synthMutedL=%.9g synthMutedR=%.9g\n",
                     double(auditionPeak), double(muted), double(restored), double(mutedMeter.left), double(mutedMeter.right));
        const bool goesQuiet = check(muted < 0.00001f && mutedMeter.left < 0.00001f && mutedMeter.right < 0.00001f,
                                     "audition CC11 0 silences the held note");
        const bool comesBack = check(restored > 0.001f, "audition CC11 127 restores the held note");
        if (!goesQuiet || !comesBack)
            return false;

        if (!check(waitFor([&] { return liveMeter->reading[0].peak > -60 && liveMeter->reading[1].peak > -60; }),
                   "audition updates both displayed peaks"))
            return false;
        auto* liveFilterButton = dynamic_cast<ju::Button*>(findID(findID, *live, "four-osc-node-filter"));
        auto* liveCutoff = findID(findID, *live, "four-osc-control-per-voice-filter-cutoff");
        if (!check(click(liveFilterButton) && liveCutoff && liveCutoff->isShowing()
                   && transport.isRecording() && render(8) > 0.001f,
                   "block navigation keeps the sounding note and recording transport running"))
            return false;
        if (!check(click(liveKeyboardToggle) && !liveKeyboard->isShowing()
                   && render(90) < 0.00001f && transport.isRecording(),
                   "closing the audition overlay releases notes without stopping recording"))
            return false;
        // End the synthetic mouse gesture before pressing the same key again.
        keyEvent(false);

        auto& instrument = *live->instrument();
        const auto originalMasterLevel = instrument.masterLevel->getCurrentExplicitValue();
        std::array<int, 4> originalWaves {};
        std::array<float, 4> originalPans {};
        for (size_t i = 0; i < originalWaves.size(); ++i)
        {
            auto& osc = *instrument.oscParams[int(i)];
            originalWaves[i] = osc.waveShapeValue.get();
            originalPans[i] = osc.pan->getCurrentExplicitValue();
            osc.waveShapeValue = 2;
            osc.pan->setParameter(-1, ju::sendNotificationSync);
        }
        instrument.masterLevel->setParameter(0, ju::sendNotificationSync);
        if (!click(liveKeyboardToggle))
            return false;
        keyEvent(true);
        render(60);
        if (!check(waitFor([&] { return liveMeter->reading[0].overload && !liveMeter->reading[1].overload; }),
                   "left-only overload is shown independently"))
            return false;
        keyEvent(false);
        if (!check(render(90) < 0.00001f && liveMeter->reading[0].overload && click(resetClip)
                   && !liveMeter->reading[0].overload && !liveMeter->reading[1].overload
                   && instrument.getStereoMeter().clippedChannels == 0,
                   "Reset clip clears the displayed and engine latches after a quiet block"))
            return false;
        instrument.masterLevel->setParameter(originalMasterLevel, ju::sendNotificationSync);
        for (size_t i = 0; i < originalWaves.size(); ++i)
        {
            auto& osc = *instrument.oscParams[int(i)];
            osc.waveShapeValue = originalWaves[i];
            osc.pan->setParameter(originalPans[i], ju::sendNotificationSync);
        }
        keyEvent(true);
        if (!check(render(45) > 0.001f, "a fresh audition note is sounding before closing the editor"))
            return false;
        gui.closeFourOscEditor();
        if (!check(!gui.fourOscEditor() && render(90) < 0.00001f && transport.isRecording(),
                   "closing releases the held note during recording"))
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
