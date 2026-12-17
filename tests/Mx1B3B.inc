// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

    static bool testMx1B3B(te::Engine& engine)
    {
        using audioRouting::Bus;
        const auto check = [](bool passed, const char* step) {
            if (!passed)
                std::fprintf(stderr, "MX1 B3B: %s\n", step);
            return passed;
        };
        const auto near = [](double actual, double expected) { return std::abs(actual - expected) < 0.06; };
        const ju::TemporaryFile file(".tracktionedit"), settingsFile(".settings");
        te::LevelMeasurer masterTap;
        MainGui gui(engine, settingsFile.getFile());
        auto project = te::createEmptyEdit(engine, file.getFile());
        project->ensureNumberOfAudioTracks(8);
        auto* source = te::getAudioTracks(*project).getFirst();
        if (!source)
            return false;
        gui.setProject(std::move(project), file.getFile());
        gui.setSize(1060, 580);
        gui.panels.inspectorOpen = false;
        gui.selectTrack(gui.visibleTracks().indexOf(source));
        auto& edit = *gui.edit;
        auto* fx1 = audioRouting::returnTrack(edit, Bus::fx1);
        auto* fx2 = audioRouting::returnTrack(edit, Bus::fx2);
        auto master = edit.getMasterVolumePlugin();
        auto* masterGate = audioRouting::masterMuteGate(edit);
        if (!check(fx1 && fx2 && master && masterGate, "native Master and both FX returns"))
            return false;
        auto* fx1Input = audioRouting::routingPlugin<te::AuxReturnPlugin>(*fx1, audioRouting::returnRole);
        auto* fx2Input = audioRouting::routingPlugin<te::AuxReturnPlugin>(*fx2, audioRouting::returnRole);
        audioRouting::setSendLevel(*source, Bus::fx1, -12.0f);
        const auto sourceState = source->state.createCopy();
        gui.mixerButton->onClick();
        const auto select = [&](size_t index) { gui.busSelectors[index].onClick(); };
        auto& mute = *static_cast<ju::Button*>(gui.trackInspectorToggles[0]);
        auto& solo = *static_cast<ju::Button*>(gui.trackInspectorToggles[1]);
        const auto masterSelector = gui.busSelectors[0].getBounds();
        const auto fx1Selector = gui.busSelectors[1].getBounds();
        const auto fx2Selector = gui.busSelectors[2].getBounds();
        if (!check(gui.inspector.isVisible() && gui.busSelectors[0].getToggleState()
                   && gui.inspectorChannelVolume() == master && mute.isVisible() && !solo.isVisible()
                   && masterSelector.getWidth() == fx1Selector.getWidth()
                   && fx1Selector.getWidth() == fx2Selector.getWidth()
                   && masterSelector.getBottom() <= gui.inspectorViewport.getY()
                   && gui.inspectorDivider.getRight() == gui.inspector.getX()
                   && gui.inspectorViewport.getScrollBarThickness() == 22
                   && gui.mixerViewport.getWidth() == gui.mixerPanel.getWidth()
                   && gui.mixerStrips.size() == 8 && gui.visibleTracks().size() == 8,
                   "permanent Inspector starts at Master and the Mixer contains only source strips"))
            return false;
        gui.mixerViewport.setViewPosition(300, 0);
        gui.inspectorViewport.setViewPosition(0, 220);
        if (!check(gui.mixerViewport.getViewPositionX() > 0 && gui.inspectorViewport.getViewPositionY() > 0
                   && gui.busSelectors[0].getBounds() == masterSelector
                   && gui.busSelectors[1].getBounds() == fx1Selector && gui.busSelectors[2].getBounds() == fx2Selector
                   && gui.inspectorButtons[0]->getY() == gui.inspectorButtons[1]->getY()
                   && !gui.inspectorName.isVisible() && !gui.instrumentChoice.isVisible()
                   && !gui.trackInputButtons[0]->isVisible() && !gui.trackInputButtons[1]->isVisible()
                   && !gui.inspectorMasterSend.isVisible() && !gui.inspectorSends[0].isVisible(),
                   "selectors stay fixed while the controls and ordinary strips scroll independently"))
            return false;

        const auto beforeSelection = edit.state.createCopy();
        const auto masterGain = gui.inspectorDestinationFor(gui.inspectorVolume);
        select(1);
        const auto fx1Gain = gui.inspectorDestinationFor(gui.inspectorVolume);
        select(2);
        const auto fx2Gain = gui.inspectorDestinationFor(gui.inspectorVolume);
        select(0);
        if (!check(masterGain == MixerStrip::Destination { InspectorBus::master, MixerStrip::gain }
                   && fx1Gain == MixerStrip::Destination { InspectorBus::fx1, MixerStrip::gain }
                   && fx2Gain == MixerStrip::Destination { InspectorBus::fx2, MixerStrip::gain }
                   && gui.mixerValue(*fx1Gain) && gui.mixerValue(*fx2Gain)
                   && !gui.inspectorDestinationFor(gui.inspectorSends[0]), "bus identities survive selector changes"))
            return false;
        if (!check(edit.state.isEquivalentTo(beforeSelection) && gui.actionSelection.singleTrack() == source->itemID,
                   "bus selection changes display only"))
            return false;

        gui.inspectorVolume.setValue(-8, ju::sendNotificationSync);
        gui.inspectorPan.setValue(25, ju::sendNotificationSync);
        mute.onClick();
        if (!check(near(master->getVolumeDb(), -8) && near(master->getPan(), 0.25)
                   && masterGate->getSliderPos() == 0.0f && mute.getToggleState(),
                   "Master mute gates the output while retaining native volume and pan"))
            return false;
        mute.onClick();
        gui.inspectorEQ[0].setValue(4, ju::sendNotificationSync);
        gui.editInspectorEffect(0, 1);
        auto masterEffects = gui.inspectorEffectsList();
        auto& masterList = edit.getMasterPluginList();
        if (!check(masterEffects.size() == 1 && dynamic_cast<te::ReverbPlugin*>(masterEffects.front())
                   && channelEQ(&masterList) && masterList.indexOf(masterEffects.front()) < masterList.indexOf(masterGate),
                   "Master EQ and effects precede the protected mute gate"))
            return false;

        gui.actionSelection.effects = { masterEffects.front()->itemID };
        gui.editInspectorEffect(2);
        if (!check(!masterEffects.front()->isEnabled(), "Master insert bypass uses the native effect state"))
            return false;
        gui.editInspectorEffect(2);
        const auto now = ju::Time::getCurrentTime();
        const ju::MouseEvent click(ju::Desktop::getInstance().getMainMouseSource(), {}, {},
            0, 0, 0, 0, 0, &gui.inspectorEffects, &gui.inspectorEffects, now, {}, now, 2, false);
        gui.inspectorEffectsModel.listBoxItemDoubleClicked(0, click);
        if (!check(gui.effectsEditor.isOpen() && gui.effectsEditor.isVisible() && gui.panels.mixerOpen
                   && gui.editingPanelArea.getRight() <= gui.inspectorDivider.getX()
                   && gui.effectsEditor.title.getText().contains("Master"), "Master effect editor opens in the Mixer"))
            return false;
        gui.closeEffectsEditor();

        gui.useInspectorSettings(false);
        select(1);
        gui.useInspectorSettings(true);
        const auto fxEffects = gui.inspectorEffectsList();
        auto* fxFader = audioRouting::fader(*fx1);
        if (!check(fx1Input && fx2Input && fxFader && fxEffects.size() == 1 && trackEQ(fx1)
                   && near(fxFader->getVolumeDb(), -8) && near(fxFader->getPan(), 0.25)
                   && near(trackEQ(fx1)->loGainValue.get(), 4)
                   && fx1->pluginList.indexOf(fx1Input) < fx1->pluginList.indexOf(fxEffects.front())
                   && fx1->pluginList.indexOf(fxEffects.front()) < fx1->pluginList.indexOf(fxFader)
                   && audioRouting::routingPlugin<te::AuxReturnPlugin>(*fx2, audioRouting::returnRole) == fx2Input,
                   "Copy and Apply transfer bus processing without replacing routing"))
            return false;
        gui.inspectorEffectsModel.listBoxItemDoubleClicked(0, click);
        if (!check(gui.effectsEditor.isOpen() && gui.effectsEditor.title.getText().contains("FX1"),
                   "FX return reuses the effect editor"))
            return false;
        select(2);
        if (!check(!gui.effectsEditor.isOpen() && gui.inspectorEffectsList().empty() && solo.isVisible(),
                   "switching buses closes the old editor and selects the new effect chain"))
            return false;

        mute.onClick();
        solo.onClick();
        select(1);
        solo.onClick();
        select(0);
        if (!check(fx2->isMuted(false) && audioRouting::isBusSoloed(edit, Bus::fx1)
                   && !audioRouting::isBusSoloed(edit, Bus::fx2) && !solo.isVisible()
                   && source->state.isEquivalentTo(sourceState), "FX mute and exclusive audition preserve source routing"))
            return false;
        select(1);
        solo.onClick();
        select(2);
        mute.onClick();
        if (!check(!fx2->isMuted(false) && !audioRouting::isBusSoloed(edit, Bus::fx1),
                   "FX mute and audition release independently"))
            return false;

        ju::AudioBuffer<float> audio(2, 64);
        std::fill_n(audio.getWritePointer(0), audio.getNumSamples(), 0.125f);
        std::fill_n(audio.getWritePointer(1), audio.getNumSamples(), 0.75f);
        gui.pollMeters();
        auto* fx2Meter = fx2->getLevelMeterPlugin();
        if (!fx2Meter)
            return false;
        fx2Meter->measurer.processBuffer(audio, 0, audio.getNumSamples());
        gui.pollMeters();
        gui.updateControls();
        if (!check(gui.inspectorMeterTrack == fx2->itemID && gui.inspectorMeter.reading[1].peak > -3.0f
                   && gui.inspectorMeter.reading[0].peak < -17.0f, "FX2 Inspector reads independent stereo from its own tap"))
            return false;
        gui.masterMixerMeter = std::make_unique<Meter>(masterTap);
        masterTap.processBuffer(audio, 0, audio.getNumSamples());
        gui.masterMixerMeter->poll(0.0f, true);
        select(0);
        if (!check(gui.inspectorMeterSource() == gui.masterMixerMeter.get()
                   && gui.inspectorMeter.reading[1].peak > -3.0f, "Master Inspector reads the output meter model"))
            return false;

        gui.mixerButton->onClick();
        if (!check(!gui.inspector.isVisible() && !gui.busSelectors[0].isVisible()
                   && gui.actionSelection.singleTrack() == source->itemID, "Arrangement restores the prior Inspector visibility and selection"))
            return false;
        gui.panels.inspectorOpen = true;
        gui.resized();
        gui.updateControls();
        return check(gui.inspectorMasterSend.isVisible() && near(gui.inspectorSends[0].getValue(), -12)
                     && source->state.isEquivalentTo(sourceState), "Track Inspector restores B2 sends and source state");
    }
