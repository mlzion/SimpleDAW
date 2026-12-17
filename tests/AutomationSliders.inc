// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

    static bool testAutomationSliders(te::Engine& engine)
    {
        using Strip = MixerStrip;
        const auto fail = [](const char* check) {
            std::fprintf(stderr, "ma1_b2 failed: %s\n", check);
            return false;
        };
        const auto near = [](double a, double b) { return std::abs(a - b) < 0.001; };
        const auto seconds = [](double t) { return te::TimePosition::fromSeconds(t); };
        const auto db = [](float value) { return te::decibelsToVolumeFaderPosition(value); };
        const ju::TemporaryFile file(".tracktionedit"), preferences(".settings");
        MainGui gui(engine, preferences.getFile());
        auto project = te::createEmptyEdit(engine, file.getFile());
        if (!project)
            return fail("create edit");
        project->ensureNumberOfAudioTracks(2);
        const auto id = te::getAudioTracks(*project)[0]->itemID;
        const auto peer = te::getAudioTracks(*project)[1]->itemID;
        gui.setProject(std::move(project), file.getFile());
        if (!gui.edit || !mixerAutomation::enabled(*gui.edit))
            return fail("default Auto ON");
        gui.selectTrack(gui.visibleTracks().indexOf(gui.trackForID(id)));
        gui.setMixerOpen(true);
        gui.updateControls();
        auto found = std::find_if(gui.mixerStrips.begin(), gui.mixerStrips.end(),
                                  [id](const auto& strip) { return strip->id == id; });
        if (found == gui.mixerStrips.end())
            return fail("resolve strip");
        auto& strip = **found;
        const auto mapping = [&](ju::Slider& slider, double low, double mid, double high, double interval) {
            return near(slider.getMinimum(), low) && near(slider.getMaximum(), high)
                && near(slider.proportionOfLengthToValue(0.5), mid) && near(slider.getInterval(), interval);
        };
        if (!mapping(strip.volume, -60, -12, 6, 0.1) || !mapping(gui.inspectorVolume, -60, -12, 6, 0.1)
            || !mapping(strip.pan, -100, 0, 100, 1) || !mapping(gui.inspectorPan, -100, 0, 100, 1)
            || !near(strip.pan.proportionOfLengthToValue(0.75), 50))
            return fail("volume and pan mappings");
        for (size_t i = 0; i < strip.sends.size(); ++i)
            if (!mapping(strip.sends[i], -100, -18, 6, 0.1) || !mapping(gui.inspectorSends[i], -100, -18, 6, 0.1))
                return fail("send mappings");

        const Strip::Destination gain { id, Strip::gain }, other { peer, Strip::gain };
        const Strip::Destination pan { InspectorBus::master, Strip::balance }, send { id, Strip::fx1Send };
        gui.setMixerParameter(gui.resolveMixerChannel(id), Strip::gain, -12);
        gui.setMixerParameter(gui.resolveMixerChannel(peer), Strip::gain, -3);
        gui.setMixerParameter(gui.resolveMixerChannel(id), Strip::fx1Send, -18);
        gui.setMixerParameter(gui.resolveMixerChannel(InspectorBus::master), Strip::balance, 0);
        if (!gui.editMixerCurve(gain, [&](auto& c) {
                c.addPoint(seconds(1), db(-59), 0);
                c.addPoint(seconds(3), db(-12), 0);
                c.addPoint(seconds(5), db(5), 0);
            }) || !gui.editMixerCurve(other, [&](auto& c) { c.addPoint(seconds(1), db(-20), 0); })
            || !gui.editMixerCurve(pan, [&](auto& c) { c.addPoint(seconds(1), 0.75f, 0); })
            || !gui.editMixerCurve(send, [&](auto& c) { c.addPoint(seconds(1), db(-99), 0); }))
            return fail("native envelope fixture");
        const auto point = [&](const Strip::Destination& d, int i) {
            return mixerDisplayValue(std::get<Strip::Parameter>(d.parameter),
                                     gui.mixerAutomationParameter(d)->getCurve().getPointValue(i));
        };
        const auto value = [&](const Strip::Destination& d) { return gui.mixerValue(d).value_or(-999); };
        const auto dot = [](ju::Slider& slider) {
            return static_cast<double>(slider.getProperties().getWithDefault("automationDot", -999.0));
        };
        gui.timeSelection.reset();
        gui.setAutoSelect(true);
        if (gui.autoSelecting)
            return fail("automation selection requires a window");
        gui.timeSelection = te::TimeRange(seconds(2), seconds(4));
        gui.setAutoSelect(true);
        const Strip::Destination empty { id, Strip::balance };
        const Strip::Destination missing { te::EditItemID{}, Strip::gain };
        gui.toggleAutomation(empty);
        gui.toggleAutomation(pan);
        gui.toggleAutomation({ id, Strip::lowEQ });
        gui.toggleAutomation({ InspectorBus::master, Strip::fx1Send });
        gui.toggleAutomation(missing);
        if (gui.automationSelection.size() != 2 || !gui.automationContains(empty)
            || !gui.automationContains(pan) || gui.mixerAutomationParameter(empty)->hasAutomationPoints())
            return fail("temporary track and bus filter excludes unsupported destinations");
        gui.toggleAutomation(empty);
        gui.automationSelection.push_back(missing);
        gui.displayedAutomation = missing;
        gui.reconcileAutomation();
        if (gui.automationSelection.size() != 1 || gui.displayedAutomation != pan)
            return fail("toggle and recover from unavailable destination");
        gui.setAutoSelect(false);
        if (!gui.automationSelection.empty() || gui.displayedAutomation || !near(point(pan, 0), 75))
            return fail("clearing selection preserves native data");
        gui.selectMixerTrack(id, false);
        gui.selectMixerTrack(peer, true);
        gui.updateControls();
        if (!near(dot(strip.volume), -59) || !near(dot(strip.pan), strip.pan.getValue())
            || !near(dot(gui.inspectorPan), 75) || !near(value(gain), -12))
            return fail("stopped preview, static fallback and independent handle");
        gui.seek(2.0, false);
        const auto preview = gui.mixerAutomationParameter(gain)->getCurve().getValueAt(seconds(2));
        if (!near(dot(strip.volume), mixerDisplayValue(Strip::gain, preview)) || !near(dot(strip.sends[0]), -99))
            return fail("stopped cursor preview and single-point hold");
        gui.seek(0.0, false);
        gui.paused = true;
        mixerAutomation::followTransport(*gui.edit, true, {});
        gui.updateControls();
        if (!near(dot(strip.volume), -59) || !near(dot(gui.inspectorPan), 75) || !near(dot(strip.pan), strip.pan.getValue()))
            return fail("paused effective dots and empty envelope");
        auto& history = gui.edit->getUndoManager();
        history.clearUndoHistory();
        strip.volume.onDragStart();
        strip.volume.setValue(1, ju::sendNotificationSync);
        if (!near(value(gain), -3) || !near(value(other), 6) || !near(point(other, 0), -20)
            || !near(point(gain, 0), -50) || !near(point(gain, 1), -3) || !near(point(gain, 2), 6))
            return fail("bounded gang, independent peer, whole curve and high clamp");
        strip.volume.setValue(-16, ju::sendNotificationSync);
        if (!near(point(gain, 0), -60) || !near(point(gain, 2), 1))
            return fail("reverse and low clamp");
        strip.volume.setValue(-12, ju::sendNotificationSync);
        if (!near(point(gain, 0), -59) || !near(point(gain, 1), -12) || !near(point(gain, 2), 5))
            return fail("return to gesture start");
        strip.volume.setValue(-11.9, ju::sendNotificationSync);
        strip.volume.onDragEnd();
        if (!near(point(gain, 0), -58.9) || !near(point(gain, 2), 5.1))
            return fail("restore shape at tenth dB resolution");
        gui.useHistory(false);
        if (history.canUndo() || !near(value(gain), -12) || !near(value(other), -3)
            || !near(point(gain, 0), -59) || !near(point(gain, 2), 5))
            return fail("single grouped undo");
        gui.useHistory(true);
        if (!near(value(gain), -11.9) || !near(point(gain, 2), 5.1))
            return fail("grouped redo");

        history.clearUndoHistory();
        gui.inspectorPan.onDragStart();
        gui.inspectorPan.setValue(60, ju::sendNotificationSync);
        if (!near(point(pan, 0), 100))
            return fail("single pan node clamp");
        gui.inspectorPan.setValue(-25, ju::sendNotificationSync);
        gui.inspectorPan.onDragEnd();
        const auto feedback = [&] {
            return gui.vmiMixerValue(gui.resolveMixerChannel(InspectorBus::master), simpleDaw::vmi::Control::pan);
        };
        const auto midi = feedback();
        if (!midi || !near(value(pan), -25) || !near(point(pan, 0), 50))
            return fail("single node reversal");
        gui.useHistory(false);
        if (history.canUndo() || !near(value(pan), 0) || !near(point(pan, 0), 75))
            return fail("single node undo");
        gui.useHistory(true);
        if (!near(value(pan), -25) || !near(point(pan, 0), 50))
            return fail("single node redo");
        gui.autoReadButton.onClick();
        if (mixerAutomation::enabled(*gui.edit) || !near(gui.effectiveMixerValue(pan).value_or(-999), -25)
            || dot(gui.inspectorPan) != -999 || dot(strip.volume) != -999 || feedback() != midi)
            return fail("bypass and static MIDI feedback");
        gui.selectMixerTrack(id, false);
        strip.sends[0].onDragStart();
        strip.sends[0].setValue(-24, ju::sendNotificationSync);
        if (!near(point(send, 0), -100))
            return fail("send silence clamp");
        strip.sends[0].setValue(-17.9, ju::sendNotificationSync);
        strip.sends[0].onDragEnd();
        if (!near(point(send, 0), -98.9) || !gui.save())
            return fail("bypassed send edit and save");
        auto reopened = te::loadEditFromFile(engine, file.getFile());
        if (!reopened)
            return fail("reopen");
        gui.setProject(std::move(reopened), file.getFile());
        mixerAutomation::followTransport(*gui.edit, true, {});
        if (!gui.mixerAutomationParameter(send) || mixerAutomation::enabled(*gui.edit)
            || !near(gui.effectiveMixerValue(pan).value_or(-999), -25) || !near(value(send), -17.9) || !near(point(send, 0), -98.9))
            return fail("persisted bypass, static value and envelope");
        gui.paused = true;
        gui.autoReadButton.onClick();
        if (!near(gui.effectiveMixerValue(pan).value_or(-999), 50) || feedback() != midi)
            return fail("resume native automation with static feedback");
        return true;
    }
