// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

    static bool testMixerB2(te::Engine& engine)
    {
        using Strip = MixerStrip;
        const auto check = [](bool passed, const char* step) {
            if (!passed)
                std::fprintf(stderr, "Mixer B2: %s\n", step);
            return passed;
        };
        const auto near = [](double actual, double expected) { return std::abs(actual - expected) < 0.06; };
        const auto directory = ju::File::getSpecialLocation(ju::File::tempDirectory)
            .getNonexistentChildFile("SimpleDAW-mixer-b2", {});
        if (directory.createDirectory().failed())
            return false;
        const ju::ScopeGuard cleanup { [&] { directory.deleteRecursively(); } };

        auto& manager = engine.getDeviceManager();
        auto& host = manager.getHostedAudioDeviceInterface();
        const te::HostedAudioDeviceInterface::Parameters parameters;
        host.initialise(parameters);
        host.prepareToPlay(parameters.sampleRate, parameters.blockSize);
        manager.dispatchPendingUpdates();
        for (int i = 0; i < manager.getNumWaveInDevices(); ++i)
            if (auto* wave = manager.getWaveInDevice(i))
                wave->setEnabled(true);
        manager.deviceManager.dispatchPendingMessages();
        manager.dispatchPendingUpdates();
        ju::MessageManager::getInstance()->runDispatchLoopUntil(100);

        const auto file = directory.getChildFile("mixer.tracktionedit");
        MainGui gui(engine, directory.getChildFile("mixer.settings"));
        auto project = te::createEmptyEdit(engine, file);
        ensureTypedAudioTracks(*project, 12);
        auto* drum = drumMaster::provision(*project, true);
        if (!check(drum != nullptr, "create Drum Master"))
            return false;
        const auto drumID = drum->itemID;
        gui.setProject(std::move(project), file);
        auto tracks = gui.visibleTracks();
        tracks.removeIf([](auto* track) { return drumMaster::isDrum(*track); });
        if (!check(tracks.size() == 12, "create ordinary tracks"))
            return false;
        auto* first = tracks[0];
        auto* second = tracks[1];
        const auto firstID = first->itemID;
        const auto secondID = second->itemID;
        auto* firstPlugin = audioRouting::fader(*first);
        auto* secondPlugin = audioRouting::fader(*second);
        auto* master = gui.edit->getMasterVolumePlugin().get();
        if (!check(firstPlugin && secondPlugin && master && audioRouting::fader(*drum), "native volume plugins"))
            return false;

        gui.selectTrack(gui.visibleTracks().indexOf(first));
        gui.mixerButton->onClick();
        const auto stripFor = [&gui](te::EditItemID id) -> Strip* {
            const auto found = std::find_if(gui.mixerStrips.begin(), gui.mixerStrips.end(),
                [id](const auto& strip) { return strip->id == id; });
            return found == gui.mixerStrips.end() ? nullptr : found->get();
        };
        auto* leader = stripFor(firstID);
        auto* peer = stripFor(secondID);
        auto* drumStrip = stripFor(drumID);
        if (!check(leader && peer && drumStrip, "find B2 channel fixtures"))
            return false;
        leader->volume.setValue(-14, ju::sendNotificationSync);
        leader->pan.setValue(-35, ju::sendNotificationSync);
        leader->controls[Strip::mute].onClick();
        leader->controls[Strip::solo].onClick();
        if (!check(near(firstPlugin->getVolumeDb(), -14) && near(firstPlugin->getPan(), -0.35)
                   && first->isMuted(false) && first->isSolo(false), "R11/R12 Mixer writes native track controls"))
            return false;

        gui.mixerButton->onClick();
        if (!check(near(gui.inspectorVolume.getValue(), -14) && near(gui.inspectorPan.getValue(), -35)
                   && static_cast<ju::Button*>(gui.trackInspectorToggles[0])->getToggleState()
                   && static_cast<ju::Button*>(gui.trackInspectorToggles[1])->getToggleState(),
                   "R15 Inspector reads Mixer changes"))
            return false;
        gui.inspectorVolume.setValue(-12, ju::sendNotificationSync);
        gui.inspectorPan.setValue(25, ju::sendNotificationSync);
        static_cast<ju::Button*>(gui.trackInspectorToggles[0])->onClick();
        static_cast<ju::Button*>(gui.trackInspectorToggles[1])->onClick();
        gui.mixerButton->onClick();
        if (!check(near(leader->volume.getValue(), -12) && near(leader->pan.getValue(), 25)
                   && !leader->controls[Strip::mute].getToggleState() && !leader->controls[Strip::solo].getToggleState(),
                   "R15 Mixer reads Inspector changes"))
            return false;

        gui.edit->getTransport().ensureContextAllocated();
        te::InputDeviceInstance* input = nullptr;
        for (auto* route : gui.edit->getAllInputDevices())
            if (route->getInputDevice().isEnabled()
                && route->getInputDevice().getDeviceType() == te::InputDevice::waveDevice)
            {
                input = route;
                break;
            }
        if (!check(input && input->setTarget(firstID, false, nullptr, 0), "assign hosted input"))
            return false;
        const auto automatic = te::InputDevice::MonitorMode::automatic;
        input->getInputDevice().setMonitorMode(automatic);
        input->setRecordingEnabled(firstID, false);
        gui.updateControls();
        auto* armButton = static_cast<ju::Button*>(gui.trackInputButtons[1]);
        gui.mixerButton->onClick();
        if (!check(armButton->isEnabled() && !armButton->getToggleState() && !input->isLivePlayEnabled(*first),
                   "R13 unarmed Automatic input is silent"))
            return false;
        armButton->onClick();
        gui.mixerButton->onClick();
        if (!check(isArmed(*input, firstID) && input->getInputDevice().getMonitorMode() == automatic
                   && input->isLivePlayEnabled(*first),
                   "R13 opening the Mixer preserves Inspector arming and Automatic monitoring"))
            return false;
        gui.mixerButton->onClick();
        armButton->onClick();
        gui.mixerButton->onClick();
        if (!check(!isArmed(*input, firstID) && input->getTargets().contains(firstID)
                   && input->getInputDevice().getMonitorMode() == automatic && !input->isLivePlayEnabled(*first),
                   "R13 Inspector disarms without removing the route or changing Automatic"))
            return false;

        const auto mouse = [](ju::Component& component, int buttons) {
            const auto now = ju::Time::getCurrentTime();
            return ju::MouseEvent(ju::Desktop::getInstance().getMainMouseSource(), {}, ju::ModifierKeys(buttons),
                0, 0, 0, 0, 0, &component, &component, now, {}, now, 1, false);
        };
        const auto left = ju::ModifierKeys::leftButtonModifier;
        const auto right = ju::ModifierKeys::rightButtonModifier;
        leader->mouseDown(mouse(*leader, left));
        peer->volume.mouseDown(mouse(peer->volume, right));
        if (!check(gui.actionSelection.tracks == ItemSelection { firstID, secondID }
                   && leader->selected && peer->selected, "R16 left select and right add without modifiers"))
            return false;
        peer->mouseDown(mouse(*peer, right));
        if (!check(gui.actionSelection.tracks == ItemSelection { firstID }, "R16 right click removes an already selected strip"))
            return false;

        auto& history = gui.edit->getUndoManager();
        history.clearUndoHistory();
        leader->volume.onDragStart();
        leader->volume.setValue(-10, ju::sendNotificationSync);
        leader->volume.setValue(-8, ju::sendNotificationSync);
        leader->volume.onDragEnd();
        gui.useHistory(false);
        if (!check(near(firstPlugin->getVolumeDb(), -12) && !history.canUndo(),
                   "R18 one undo reverses an entire single fader gesture"))
            return false;
        gui.useHistory(true);
        if (!check(near(firstPlugin->getVolumeDb(), -8), "R18 one redo restores the single gesture"))
            return false;

        leader->volume.setValue(-12, ju::sendNotificationSync);
        peer->volume.setValue(-3, ju::sendNotificationSync);
        peer->mouseDown(mouse(*peer, right));
        history.clearUndoHistory();
        leader->volume.onDragStart();
        leader->volume.setValue(-8, ju::sendNotificationSync);
        leader->volume.setValue(1, ju::sendNotificationSync);
        leader->volume.onDragEnd();
        if (!check(near(firstPlugin->getVolumeDb(), -3) && near(secondPlugin->getVolumeDb(), 6),
                   "R17 group preserves 9 dB offset at upper limit"))
            return false;
        gui.useHistory(false);
        if (!check(near(firstPlugin->getVolumeDb(), -12) && near(secondPlugin->getVolumeDb(), -3)
                   && !history.canUndo(), "R18 one undo restores both grouped faders"))
            return false;
        gui.useHistory(true);
        if (!check(near(firstPlugin->getVolumeDb(), -3) && near(secondPlugin->getVolumeDb(), 6),
                   "R18 one redo restores both grouped faders"))
            return false;
        peer->volume.onDragStart();
        peer->volume.setValue(-58, ju::sendNotificationSync);
        peer->volume.onDragEnd();
        if (!check(near(firstPlugin->getVolumeDb(), -60) && near(secondPlugin->getVolumeDb(), -51),
                   "R17 group preserves offset at lower limit when dragged from the other strip"))
            return false;

        history.clearUndoHistory();
        leader->pan.onDragStart();
        leader->pan.setValue(-100, ju::sendNotificationSync);
        leader->pan.onDragEnd();
        if (!check(near(firstPlugin->getPan(), -0.75) && near(secondPlugin->getPan(), -1.0),
                   "grouped pan preserves its offset at the lower limit"))
            return false;
        gui.useHistory(false);
        if (!check(near(firstPlugin->getPan(), 0.25) && near(secondPlugin->getPan(), 0) && !history.canUndo(),
                   "one undo restores both pan values"))
            return false;

        leader->eq[0].setValue(2, ju::sendNotificationSync);
        peer->eq[0].setValue(5, ju::sendNotificationSync);
        const auto* firstEQ = trackEQ(first);
        const auto lowGain = [](te::AudioTrack* track, bool explicitValue = false) {
            if (auto* eq = trackEQ(track))
                if (auto gain = eq->getAutomatableParameterByID(eqGainIDs[0]))
                    return double(explicitValue ? gain->getCurrentExplicitValue() : gain->getCurrentValue());
            return -999.0;
        };
        const auto traceEQ = [&](const char* stage) {
            auto* target = gui.inspectorChannelTrack();
            std::fprintf(stderr, "Mixer B2 %s mixer=%d expectedID=%llu selected=%llu target=%llu "
                         "leaderCurrent=%g leaderExplicit=%g peerExplicit=%g targetExplicit=%g displayed=%g "
                         "sliderDown=%d (-999 missing track EQ)\n", stage, int(gui.panels.mixerOpen),
                         static_cast<unsigned long long>(firstID.getRawID()),
                         static_cast<unsigned long long>(gui.actionSelection.singleTrack().getRawID()),
                         target ? static_cast<unsigned long long>(target->itemID.getRawID()) : 0ULL,
                         lowGain(first), lowGain(first, true), lowGain(second, true), lowGain(target, true),
                         gui.inspectorEQ[0].getValue(), int(gui.inspectorEQ[0].isMouseButtonDown()));
        };
        if (!check(firstEQ && trackEQ(second), "Mixer creates the Inspector's tagged track EQ"))
            return false;
        history.clearUndoHistory();
        leader->eq[0].onDragStart();
        leader->eq[0].setValue(12, ju::sendNotificationSync);
        leader->eq[0].onDragEnd();
        if (!check(near(lowGain(first), 9) && near(lowGain(second), 12), "grouped EQ respects the shared gain limit"))
            return false;
        gui.useHistory(false);
        traceEQ("group EQ Undo");
        if (!check(near(lowGain(first), 2) && near(lowGain(second), 5) && !history.canUndo(),
                   "one undo restores both EQ gains"))
            return false;

        leader->controls[Strip::mute].onClick();
        leader->controls[Strip::solo].onClick();
        if (!check(first->isMuted(false) && second->isMuted(false) && first->isSolo(false) && second->isSolo(false),
                   "ganged Mute and Solo apply the leader's requested state"))
            return false;
        gui.useHistory(false);
        gui.useHistory(false);
        if (!check(!first->isMuted(false) && !second->isMuted(false) && !first->isSolo(false) && !second->isSolo(false),
                   "undo restores both tracks' switch states"))
            return false;

        traceEQ("switch Undo");
        leader->mouseDown(mouse(*leader, left));
        traceEQ("leader selected");
        gui.mixerButton->onClick();
        traceEQ("arrangement");
        if (!check(!gui.panels.mixerOpen && gui.trackForID(firstID) == first && trackEQ(first) == firstEQ,
                   "workspace transition retains leader and EQ instance")
            || !check(gui.actionSelection.singleTrack() == firstID, "leader remains selected")
            || !check(gui.inspectorChannelTrack() == first, "Inspector resolves selected leader")
            || !check(near(lowGain(first, true), 2), "explicit leader gain restored to 2 dB")
            || !check(near(gui.inspectorEQ[0].getValue(), 2), "Inspector refresh shows 2 dB"))
            return false;
        gui.inspectorEQ[0].setValue(-4, ju::sendNotificationSync);
        gui.mixerButton->onClick();
        if (!check(trackEQ(first) == firstEQ && near(leader->eq[0].getValue(), -4),
                   "Mixer reads the Inspector gain from the same EQ instance"))
            return false;

        gui.inspectorPan.setValue(40, ju::sendNotificationSync);
        const auto initialMaster = master->getVolumeDb();
        history.clearUndoHistory();
        gui.inspectorVolume.onDragStart();
        gui.inspectorVolume.setValue(-4, ju::sendNotificationSync);
        gui.inspectorVolume.setValue(-7, ju::sendNotificationSync);
        gui.inspectorVolume.onDragEnd();
        gui.useHistory(false);
        if (!check(near(master->getVolumeDb(), initialMaster) && !history.canUndo()
                   && near(firstPlugin->getVolumeDb(), -60), "R18 one undo restores only the Master fader"))
            return false;
        gui.useHistory(true);
        if (!check(near(master->getVolumeDb(), -7) && near(master->getPan(), 0.4), "R14 native Master volume and pan"))
            return false;
        drumStrip->volume.setValue(-6, ju::sendNotificationSync);
        drumStrip->pan.setValue(-20, ju::sendNotificationSync);
        drumStrip->controls[Strip::mute].onClick();
        drumStrip->controls[Strip::solo].onClick();
        if (!check(near(audioRouting::fader(*drum)->getVolumeDb(), -6) && near(audioRouting::fader(*drum)->getPan(), -0.2)
                   && drum->isMuted(false) && drum->isSolo(false),
                   "R19 Drum Master uses standard mixing controls"))
            return false;

        ju::MouseWheelDetails wheel {};
        wheel.deltaY = -1.0f;
        gui.mixerViewport.setViewPosition(0, 0);
        leader->volume.mouseWheelMove(mouse(leader->volume, 0), wheel);
        const auto afterFader = gui.mixerViewport.getViewPositionX();
        leader->pan.mouseWheelMove(mouse(leader->pan, 0), wheel);
        if (!check(afterFader > 0 && gui.mixerViewport.getViewPositionX() > afterFader
                   && near(firstPlugin->getVolumeDb(), -60) && near(firstPlugin->getPan(), 0.25),
                   "R20 scrolling over active fader and pan changes only the viewport"))
            return false;
        if (!check(gui.busSelectors[1].isEnabled() && gui.busSelectors[2].isEnabled(),
                   "FX returns are accessible through the fixed bus selectors"))
            return false;

        leader->controls[Strip::mute].onClick();
        gui.mixerButton->onClick();
        armButton->onClick();
        gui.mixerButton->onClick();
        // Exercise a lane that is visible only in the Mixer.
        drum->state.setProperty(drumMaster::collapsedProperty, true, nullptr);
        drumStrip->expandDrums.onClick();
        const auto lanes = drumMaster::lanes(*drum);
        if (!check(!lanes.isEmpty(), "provision drum lanes"))
            return false;
        auto* lane = lanes[0];
        const auto laneID = lane->itemID;
        auto* child = stripFor(laneID);
        auto* ordinary = stripFor(tracks[2]->itemID);
        if (!check(child && ordinary && !gui.visibleTracks().contains(lane), "independent Mixer expansion"))
            return false;
        const auto lanePan = child->destinationFor(child->pan);
        if (!check(lanePan && *lanePan == Strip::Destination { laneID, Strip::balance }
                   && drumStrip->destinationFor(drumStrip->pan) == Strip::Destination { drumID, Strip::balance }
                   && child->destinationFor(child->controls[Strip::solo]) == Strip::Destination { laneID, Strip::solo }
                   && !child->destinationFor(child->sends[0]) && !child->destinationFor(child->masterSendButton)
                   && !drumStrip->destinationFor(drumStrip->expandDrums), "identify only supported Mixer controls"))
            return false;
        child->mouseDown(mouse(*child, left));
        child->volume.setValue(-4, ju::sendNotificationSync);
        ordinary->volume.setValue(-8, ju::sendNotificationSync);
        ordinary->mouseDown(mouse(*ordinary, right));
        if (!check(child->selected && ordinary->selected, "mixed strip selection"))
            return false;
        history.clearUndoHistory();
        child->volume.onDragStart();
        child->volume.setValue(-7, ju::sendNotificationSync);
        child->volume.onDragEnd();
        gui.useHistory(false);
        if (!check(near(child->volume.getValue(), -4) && near(ordinary->volume.getValue(), -8)
                   && !history.canUndo(), "one undo restores mixed faders"))
            return false;
        gui.useHistory(true);
        if (!check(near(child->volume.getValue(), -7) && near(ordinary->volume.getValue(), -11),
                   "redo preserves the mixed fader offset"))
            return false;

        using simpleDaw::vmi::Control;
        constexpr int slot = simpleDaw::vmi::standardTracks;
        gui.applyVmiMixerCommand({ Control::pan, 32, slot }, gui.vmiTargets()[slot]);
        ordinary->eq[0].onDragStart();
        ordinary->eq[0].setValue(3, ju::sendNotificationSync);
        ordinary->eq[0].onDragEnd();
        child->controls[Strip::mute].onClick();
        ordinary->controls[Strip::solo].onClick();
        if (!check(near(child->pan.getValue(), -50) && near(ordinary->pan.getValue(), -50)
                   && near(child->eq[0].getValue(), 3) && lane->isMuted(false) && tracks[2]->isMuted(false)
                   && lane->isSolo(false) && tracks[2]->isSolo(false), "mixed remote pan, EQ, mute and solo"))
            return false;
        child->mouseDown(mouse(*child, right));
        if (!check(!child->selected && ordinary->selected, "toggle a lane out of the selection"))
            return false;
        drumStrip->expandDrums.onClick();
        if (!check(!stripFor(laneID) && gui.mixerValue(*lanePan) == -50.0 && near(audioRouting::fader(*lane)->getVolumeDb(), -7)
                   && lane->isSolo(false) && lane->isMuted(false), "collapse preserves lane settings"))
            return false;
        drum->state.setProperty(drumMaster::collapsedProperty, false, nullptr);
        gui.selectMixerTrack(laneID, false);
        gui.mixerButton->onClick();
        if (!check(gui.inspectorDestinationFor(gui.inspectorPan) == lanePan
                   && near(gui.inspectorPan.getValue(), -50) && near(gui.inspectorEQ[0].getValue(), 3),
                   "Drum Inspector reads remote and Mixer settings"))
            return false;
        gui.inspectorPan.setValue(25, ju::sendNotificationSync);
        gui.mixerButton->onClick();
        if (!check(gui.vmiMixerValue(gui.vmiTargets()[slot], Control::pan) == simpleDaw::vmi::panToMidi(0.25),
                   "remote feedback reads Inspector pan"))
            return false;

        if (!check(gui.save(), "save project through normal application path"))
            return false;
        auto reopened = te::loadEditFromFile(engine, file);
        if (!check(reopened != nullptr, "reopen project"))
            return false;
        gui.setProject(std::move(reopened), file);
        gui.edit->getTransport().ensureContextAllocated();
        gui.updateControls();
        const auto* savedAudio = gui.trackForID(firstID);
        const auto* savedTrack = stripFor(firstID);
        const auto* savedPeer = stripFor(secondID);
        const auto* savedDrum = stripFor(drumID);
        if (!check(savedDrum != nullptr, "restore Drum Master"))
            return false;
        savedDrum->expandDrums.onClick();
        auto* savedLane = stripFor(laneID);
        if (!check(savedLane && savedLane->destinationFor(savedLane->pan) == lanePan
                   && near(gui.mixerValue(*lanePan).value_or(-100), 25), "resolve original identity in reopened Edit"))
            return false;
        if (!check(savedLane && near(savedLane->volume.getValue(), -7) && near(savedLane->pan.getValue(), 25)
                   && near(savedLane->eq[0].getValue(), 3) && savedLane->controls[Strip::mute].getToggleState()
                   && savedLane->controls[Strip::solo].getToggleState(), "reopen individual drum mix"))
            return false;
        return check(savedTrack && savedPeer && savedDrum
            && near(savedTrack->volume.getValue(), -60) && near(savedTrack->pan.getValue(), 25)
            && savedTrack->controls[Strip::mute].getToggleState()
            && savedAudio && gui.trackIsArmed(*savedAudio)
            && near(savedPeer->volume.getValue(), -51)
            && near(savedDrum->volume.getValue(), -6) && near(savedDrum->pan.getValue(), -20)
            && savedDrum->controls[Strip::solo].getToggleState()
            && near(gui.inspectorVolume.getValue(), -7) && near(gui.inspectorPan.getValue(), 40),
            "R22 reopened track, Drum Master and output controls read saved values");
    }
