// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

    static bool testSendTransactions(te::Engine& engine)
    {
        using audioRouting::Bus;
        const auto check = [](bool passed, const char* step) {
            if (!passed)
                std::fprintf(stderr, "Send transactions: %s\n", step);
            return passed;
        };
        const auto near = [](double actual, double expected) { return std::abs(actual - expected) < 0.06; };
        const auto sendIs = [&](te::AudioTrack& track, Bus bus, double expected) {
            const auto actual = audioRouting::sendLevel(track, bus);
            return actual && near(*actual, expected);
        };

        const ju::TemporaryFile file(".tracktionedit"), settingsFile(".settings");
        MainGui gui(engine, settingsFile.getFile());
        auto project = te::createEmptyEdit(engine, file.getFile());
        ensureTypedAudioTracks(*project, 2);
        const auto ordinary = te::getAudioTracks(*project);
        auto* first = ordinary[0];
        auto* second = ordinary[1];
        auto* drum = drumMaster::provision(*project, true);
        if (!check(first && second && drum, "create two ordinary tracks and Drum Master"))
            return false;
        const auto firstID = first->itemID;
        auto* lane = drumMaster::lanes(*drum).getFirst();
        if (!check(lane != nullptr, "find a drum lane"))
            return false;
        drum->state.setProperty(drumMaster::collapsedProperty, false, nullptr);
        gui.setProject(std::move(project), file.getFile());
        gui.setSize(1060, 580);
        gui.panels.inspectorOpen = true;
        gui.selectTrack(gui.visibleTracks().indexOf(first));
        auto* fader = audioRouting::fader(*first);
        auto* meter = first->getLevelMeterPlugin();
        if (!check(fader && meter, "find original track fader and meter"))
            return false;
        fader->setVolumeDb(-9.0f);
        fader->setPan(0.27f);
        const auto destination = first->getOutput().state.createCopy();
        const auto silent = audioRouting::silentSendDb;
        const auto expect = [&](const char* field, double actual, double expected) {
            if (near(actual, expected))
                return true;
            std::fprintf(stderr, "Send transactions %s expected=%g actual=%g\n", field, expected, actual);
            return false;
        };
        const auto direct = audioRouting::masterSend(*first);
        bool defaults = expect("engine Master", direct ? int(*direct) : -1, 1);
        defaults &= expect("Inspector Master visible", gui.inspectorMasterSend.isVisible(), 1);
        defaults &= expect("Inspector Master enabled", gui.inspectorMasterSend.isEnabled(), 1);
        defaults &= expect("Inspector Master", gui.inspectorMasterSend.getToggleState(), 1);
        for (size_t i = 0; i < 2; ++i)
        {
            const auto level = audioRouting::sendLevel(*first, audioRouting::buses[i]);
            defaults &= expect(i ? "engine FX2" : "engine FX1", level.value_or(-999), silent);
            defaults &= expect(i ? "Inspector FX2" : "Inspector FX1", gui.inspectorSends[i].getValue(), silent);
        }

        gui.mixerButton->onClick();
        const auto stripFor = [&gui](te::EditItemID id) -> MixerStrip* {
            for (const auto& strip : gui.mixerStrips)
                if (strip->id == id)
                    return strip.get();
            return nullptr;
        };
        auto* firstStrip = stripFor(firstID);
        auto* secondStrip = stripFor(second->itemID);
        auto* drumStrip = stripFor(drum->itemID);
        if (!check(firstStrip && secondStrip && drumStrip && !stripFor(lane->itemID),
                   "Mixer shows ordinary tracks and Drum Master, with no lane strips"))
            return false;
        defaults &= expect("Mixer Master", firstStrip->masterSendButton.getToggleState(), 1);
        for (size_t i = 0; i < 2; ++i)
        {
            const auto& send = firstStrip->sends[i];
            defaults &= expect(i ? "FX2 enabled" : "FX1 enabled", send.isEnabled(), 1);
            defaults &= expect(i ? "FX2 minimum" : "FX1 minimum", send.getMinimum(), silent);
            defaults &= expect(i ? "FX2 maximum" : "FX1 maximum", send.getMaximum(), 6.0);
            defaults &= expect(i ? "Mixer FX2" : "Mixer FX1", send.getValue(), silent);
            defaults &= expect(i ? "FX2 selector" : "FX1 selector", gui.busSelectors[i + 1].isVisible(), 1);
        }
        if (!defaults)
            return false;

        firstStrip->sends[0].setValue(-12, ju::sendNotificationSync);
        firstStrip->sends[1].setValue(6, ju::sendNotificationSync);
        firstStrip->masterSendButton.onClick();
        if (!check(sendIs(*first, Bus::fx1, -12) && sendIs(*first, Bus::fx2, 6)
                   && audioRouting::masterSend(*first) == false
                   && sendIs(*second, Bus::fx1, silent) && sendIs(*second, Bus::fx2, silent),
                   "Mixer changes the selected track's native sends"))
            return false;
        gui.mixerButton->onClick();
        if (!check(gui.inspectorMasterSend.isVisible() && !gui.inspectorMasterSend.getToggleState()
                   && near(gui.inspectorSends[0].getValue(), -12) && near(gui.inspectorSends[1].getValue(), 6),
                   "restored Track Inspector reads Mixer send values"))
            return false;
        gui.inspectorSends[1].setValue(silent, ju::sendNotificationSync);
        gui.inspectorMasterSend.onClick();
        if (!check(sendIs(*first, Bus::fx2, silent) && audioRouting::masterSend(*first) == true
                   && near(firstStrip->sends[1].getValue(), silent)
                   && firstStrip->masterSendButton.getToggleState(),
                   "Inspector refreshes Mixer and restores exact send silence"))
            return false;

        gui.mixerButton->onClick();
        secondStrip->sends[0].setValue(-6, ju::sendNotificationSync);
        gui.selectMixerTrack(second->itemID, true);
        if (!check(firstStrip->selected && secondStrip->selected && !gui.inspectorMasterSend.isVisible()
                   && !gui.inspectorSends[0].isEnabled(),
                   "multi-selection retains Mixer selection and hides single-track Inspector sends"))
            return false;
        auto& history = gui.edit->getUndoManager();
        history.clearUndoHistory();
        firstStrip->sends[0].onDragStart();
        firstStrip->sends[0].setValue(-7, ju::sendNotificationSync);
        firstStrip->sends[0].setValue(4, ju::sendNotificationSync);
        firstStrip->sends[0].onDragEnd();
        if (!check(sendIs(*first, Bus::fx1, 0) && sendIs(*second, Bus::fx1, 6)
                   && sendIs(*first, Bus::fx2, silent) && sendIs(*second, Bus::fx2, silent),
                   "grouped FX1 drag preserves offsets and the upper bound without affecting FX2"))
            return false;
        gui.useHistory(false);
        if (!check(sendIs(*first, Bus::fx1, -12) && sendIs(*second, Bus::fx1, -6) && !history.canUndo(),
                   "one undo restores both send levels"))
            return false;
        gui.useHistory(true);
        if (!check(sendIs(*first, Bus::fx1, 0) && sendIs(*second, Bus::fx1, 6), "redo restores the grouped send levels"))
            return false;
        firstStrip->masterSendButton.onClick();
        if (!check(audioRouting::masterSend(*first) == false && audioRouting::masterSend(*second) == false
                   && audioRouting::masterSend(*drum) == true,
                   "Master Send applies the leader state to the selected group only"))
            return false;
        gui.useHistory(false);
        if (!check(audioRouting::masterSend(*first) == true && audioRouting::masterSend(*second) == true,
                   "one undo restores the group's Master Send states"))
            return false;

        gui.selectMixerTrack(drum->itemID, false);
        drumStrip->sends[1].setValue(-15, ju::sendNotificationSync);
        gui.mixerButton->onClick();
        if (!check(gui.inspectorMasterSend.isVisible() && near(gui.inspectorSends[1].getValue(), -15),
                   "Drum Master uses the same controls in both views"))
            return false;
        gui.selectTrack(gui.visibleTracks().indexOf(lane));
        if (!check(!gui.inspectorMasterSend.isVisible() && !gui.inspectorSends[0].isVisible()
                   && !audioRouting::masterSend(*lane) && !audioRouting::sendLevel(*lane, Bus::fx1)
                   && lane->getOutput().getDestinationTrack() == drum,
                   "drum lane stays routed through Drum Master without user sends"))
            return false;

        gui.selectTrack(gui.visibleTracks().indexOf(first));
        gui.inspectorMasterSend.onClick();
        if (!check(audioRouting::masterSend(*first) == false && fader == audioRouting::fader(*first)
                   && near(fader->getVolumeDb(), -9) && near(fader->getPan(), 0.27)
                   && meter == first->getLevelMeterPlugin() && first->getOutput().state.isEquivalentTo(destination)
                   && audioInserts(first).empty(), "send controls preserve fader, pan, meter, destination and effects bindings"))
            return false;

        if (!gui.save())
            return false;
        auto reopened = te::loadEditFromFile(engine, file.getFile());
        if (!reopened)
            return false;
        gui.setProject(std::move(reopened), file.getFile());
        auto* restored = gui.trackForID(firstID);
        if (!restored)
            return false;
        gui.selectTrack(gui.visibleTracks().indexOf(restored));
        return check(!gui.inspectorMasterSend.getToggleState() && near(gui.inspectorSends[0].getValue(), 0)
                     && near(gui.inspectorSends[1].getValue(), silent), "reopen reflects saved Master and FX send values");
    }
