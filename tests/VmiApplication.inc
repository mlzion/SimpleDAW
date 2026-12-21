// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

    static bool testVmiApplication(te::Engine& engine)
    {
        using namespace simpleDaw::vmi;
        const auto check = [](bool passed, const char* step) {
            if (!passed)
                std::fprintf(stderr, "VMI application: %s\n", step);
            return passed;
        };
        const ju::TemporaryFile file(".tracktionedit"), preferences(".settings");
        MainGui gui(engine, preferences.getFile());
        gui.setVisible(true); // JUCE hit testing requires a visible root component.
        auto project = te::createEmptyEdit(engine, file.getFile());
        ensureTypedAudioTracks(*project, 2);
        gui.setProject(std::move(project), file.getFile());

        const auto targets = gui.vmiTargets();
        auto* first = targets[0].track;
        auto* second = targets[1].track;
        constexpr auto master = standardTracks + drumLanes;
        if (!check(first && second && targets[master].fader && targets[master + 1].track, "create fixture"))
            return false;

        std::map<std::pair<int, int>, int> sent;
        const auto poll = [&] {
            sent.clear();
            gui.sendVmiFeedback(gui.vmiTargets(), [&](Address address, int value) {
                sent[{ address.channel, address.cc }] = value;
            });
        };
        const auto command = [&](int slot, Control control, int value) {
            gui.applyVmiMixerCommand({ control, value, slot }, gui.vmiTargets()[slot]);
        };

        poll();
        if (!check(sent.contains({ 1, 9 }) && sent.contains({ 5, 2 }) && sent.contains({ 5, 13 })
                   && !sent.contains({ 5, 3 }) && !sent.contains({ 5, 14 }) && !sent.contains({ 5, 15 })
                   && !sent.contains({ 2, 0 }), "report only supported and occupied addresses"))
            return false;
        poll();
        if (!check(sent.empty(), "suppress idle feedback"))
            return false;

        const auto loopMatches = [&](bool enabled) {
            poll();
            return gui.loopButton->getToggleState() == enabled
                && gui.edit->getTransport().looping.get() == enabled
                && sent.contains({ 6, 4 }) && sent[{ 6, 4 }] == (enabled ? 127 : 0);
        };
        if (!check(gui.loopButton->isEnabled() && gui.getComponentAt(gui.loopButton->getBounds().getCentre()) == gui.loopButton,
                   "Loop remains clickable in the Z1 layout"))
            return false;
        for (const auto enabled : { true, false })
        {
            gui.loopButton->onClick();
            if (!check(loopMatches(enabled), "Loop button updates transport, indicator and outbound CC4"))
                return false;
        }
        for (const auto enabled : { true, false })
        {
            gui.applyVmiTransportCommand({ Control::loop, enabled ? 127 : 0 });
            if (!check(loopMatches(enabled), "incoming CC4 updates transport and Loop button"))
                return false;
        }

        gui.actionSelection.selectTrack(first->itemID, false);
        gui.actionSelection.selectTrack(second->itemID, true);
        {
            const ju::ScopedValueSetter<bool> transition(gui.recordingTransition, true);
            command(0, Control::mute, 127);
            command(master, Control::highEQ, 127);
            gui.setMixerSwitch(*first, MixerStrip::solo, true);
            if (!check(!first->isMuted(false) && !second->isMuted(false) && !first->isSolo(false)
                       && !gui.channelEQ(targets[master].plugins), "protected group and lazy EQ rejection"))
                return false;
        }
        command(0, Control::mute, 127);
        command(0, Control::mute, 127);
        command(0, Control::fx1Send, 73);
        command(master, Control::highEQ, 127);
        poll();
        if (!check(first->isMuted(false) && second->isMuted(false) && sent[{ 1, 2 }] == 127
                   && sent[{ 1, 12 }] == 127 && sent[{ 1, 5 }] == 73 && sent[{ 1, 15 }] == 73
                   && sent[{ 5, 9 }] == 127, "absolute grouped mute, grouped send and Master EQ"))
            return false;

        const auto feedback = [&](int channel, int cc, bool state, const char* label) {
            const auto found = sent.find({ channel, cc });
            const int actual = found == sent.end() ? -1 : found->second;
            const int expected = state ? 127 : 0;
            if (actual != expected)
                std::fprintf(stderr, "VMI %s expected=%d actual=%d (-1 absent)\n", label, expected, actual);
            return actual == expected;
        };
        command(0, Control::arm, 127);
        poll();
        const bool armed = gui.trackIsArmed(*first);
        bool valid = check(!armed, "Arm requires an assigned input");
        valid &= feedback(1, 4, armed, "Arm");

        command(master, Control::solo, 127);
        poll();
        valid &= check(!sent.contains({ 5, 3 }), "unsupported Master Solo sends no feedback");

        gui.applyVmiTransportCommand({ Control::recordingMode, 127 });
        poll();
        const bool punch = gui.edit->recordingPunchInOut;
        valid &= check(punch, "stopped Punch selection");
        valid &= feedback(6, 5, punch, "Punch");

        gui.applyVmiTransportCommand({ Control::loop, 127 });
        poll();
        const bool looping = gui.edit->getTransport().looping.get();
        valid &= check(looping, "Loop enables while stopped with Punch selected");
        valid &= feedback(6, 4, looping, "Loop during stopped Punch");
        valid &= check(gui.loopButton->getToggleState() == looping, "Loop indicator follows transport");
        valid &= check(gui.edit->recordingPunchInOut, "Loop command preserves Punch selection");
        valid &= check(!sent.contains({ 6, 5 }) || sent.at({ 6, 5 }) == 127,
                       "Loop command never reports Punch off");

        gui.vmiFeedback.reset();
        poll();
        valid &= feedback(6, 4, true, "Loop on full refresh");
        valid &= feedback(6, 5, true, "Punch on full refresh");
        poll();
        valid &= check(sent.empty(), "resume idle suppression after commands");
        if (!valid)
            return false;

        auto parent = first->state.getParent();
        parent.moveChild(parent.indexOf(first->state), parent.indexOf(second->state), &gui.edit->getUndoManager());
        gui.edit->dispatchPendingUpdatesSynchronously();
        poll();
        for (int cc = 0; cc < 20; ++cc)
            if (!check(sent.contains({ 1, cc }), "send all controls for reassigned track slots"))
                return false;
        gui.actionSelection.selectTrack(first->itemID, false);
        command(0, Control::mute, 0);
        poll();
        return check(gui.vmiTargets()[0].track == second && first->isMuted(false) && !second->isMuted(false)
                     && sent.contains({ 1, 2 }) && sent[{ 1, 2 }] == 0, "address the new slot occupant");
    }
