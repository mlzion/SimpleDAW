// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

    static bool testNativeAutomation(te::Engine& engine)
    {
        const auto fail = [](const char* check) {
            std::fprintf(stderr, "ma1_b1 failed: %s\n", check);
            return false;
        };
        using Strip = MixerStrip;
        const auto seconds = [](double t) { return te::TimePosition::fromSeconds(t); };
        const ju::TemporaryFile file(".tracktionedit"), preferences(".settings");
        MainGui gui(engine, preferences.getFile());
        auto project = te::createEmptyEdit(engine, file.getFile());
        if (!project)
            return fail("create empty edit");
        project->ensureNumberOfAudioTracks(1);
        const auto id = te::getAudioTracks(*project)[0]->itemID;
        auto* drum = drumMaster::provision(*project, true);
        if (!drum || drumMaster::lanes(*drum).isEmpty())
            return fail("drum fixture");
        const auto lane = drumMaster::lanes(*drum)[0]->itemID;
        gui.setProject(std::move(project), file.getFile());
        if (!gui.edit)
            return fail("set project");

        constexpr const char* channels[] { "track", "Drum Master", "lane", "master", "FX1", "FX2" };
        int index = 0;
        for (const auto& channel : std::array<MixerChannel, 6> {
                 id, drum->itemID, lane, InspectorBus::master, InspectorBus::fx1, InspectorBus::fx2 })
        {
            const bool sends = channel == MixerChannel(id) || channel == MixerChannel(drum->itemID);
            for (auto control : { Strip::gain, Strip::balance, Strip::lowEQ, Strip::fx1Send, Strip::fx2Send })
            {
                const bool expected = control == Strip::gain || control == Strip::balance
                    || (sends && (control == Strip::fx1Send || control == Strip::fx2Send));
                if ((gui.mixerAutomationParameter({ channel, control }) != nullptr) != expected)
                {
                    std::fprintf(stderr, "ma1_b1: %s parameter %d expected available=%d\n",
                                 channels[index], static_cast<int>(control), expected);
                    return false;
                }
            }
            ++index;
        }

        const Strip::Destination pan { id, Strip::balance };
        auto* parameter = gui.mixerAutomationParameter(pan);
        gui.setMixerParameter(gui.resolveMixerChannel(id), Strip::balance, 25);
        const auto feedback = [&] {
            return gui.vmiMixerValue(gui.resolveMixerChannel(id), simpleDaw::vmi::Control::pan);
        };
        const auto staticFeedback = feedback();
        const auto failPan = [&](const char* check) {
            std::fprintf(stderr, "ma1_b1: %s points=%d active=%d static=%.6f effective=%.6f MIDI=%d expected=%d\n",
                         check, parameter->getCurve().getNumPoints(), parameter->isAutomationActive(),
                         gui.mixerValue(pan).value_or(-999), gui.effectiveMixerValue(pan).value_or(-999),
                         feedback().value_or(-1), staticFeedback.value_or(-1));
            return false;
        };
        auto& curve = parameter->getCurve();
        auto& history = gui.edit->getUndoManager();
        history.clearUndoHistory();
        if (curve.getNumPoints() || gui.effectiveMixerValue(pan) != 25.0)
            return failPan("empty curve");

        history.beginNewTransaction("Single point");
        if (!gui.editMixerCurve(pan, [&](auto& c) { c.addPoint(seconds(1), -0.5f, 0); }))
            return failPan("add first node");
        mixerAutomation::followTransport(*gui.edit, true, seconds(3));
        if (!staticFeedback || feedback() != staticFeedback || gui.mixerValue(pan) != 25.0
            || gui.effectiveMixerValue(pan) != -50.0
            || curve.getValueAt(seconds(0)) != -0.5f)
            return failPan("single node and feedback");

        history.beginNewTransaction("Ramp");
        if (!gui.editMixerCurve(pan, [&](auto& c) { c.addPoint(seconds(3), 0.5f, 0); }))
            return failPan("add second node");
        if (!parameter->isAutomationActive())
            return failPan("ramp activation");
        if (curve.getValueAt(seconds(2)) != 0.0f)
            return failPan("curve midpoint");
        if (curve.getValueAt(seconds(4)) != 0.5f)
            return failPan("curve endpoint");
        mixerAutomation::followTransport(*gui.edit, true, seconds(1));
        parameter->updateFromAutomationSources(seconds(2));
        if (std::abs(gui.effectiveMixerValue(pan).value_or(100)) > 0.6 || gui.mixerValue(pan) != 25.0)
            return failPan("native stream midpoint");
        mixerAutomation::followTransport(*gui.edit, false, {});
        history.beginNewTransaction();
        if (gui.effectiveMixerValue(pan) != 25.0)
            return failPan("bypass");
        gui.useHistory(false);
        if (curve.getNumPoints() != 1 || parameter->isAutomationActive())
            return failPan("undo ramp");
        gui.useHistory(true);
        if (curve.getNumPoints() != 2 || !parameter->isAutomationActive() || gui.mixerValue(pan) != 25.0)
            return failPan("redo ramp");

        const auto checkTimes = [&](const char* stage) {
            const auto& envelope = parameter->getCurve();
            if (envelope.getNumPoints() != 2)
                return failPan(stage);
            if (envelope.getPointTime(0) == seconds(1) && envelope.getPointTime(1) == seconds(3))
                return true;
            std::fprintf(stderr, "ma1_b1: %s expected 1, 3 s, got %.12g, %.12g s (remap=%d)\n", stage,
                         envelope.getPointTime(0).inSeconds(), envelope.getPointTime(1).inSeconds(),
                         parameter->automatableEditElement.remapOnTempoChange.get());
            return false;
        };
        if (!checkTimes("before tempo change"))
            return false;
        auto& tempo = gui.edit->tempoSequence.getTempoAt(te::TimePosition{});
        tempo.setBpm(90);
        if (tempo.getBpm() != 90)
            return fail("set tempo to 90 BPM");
        if (!checkTimes("after tempo change"))
            return false;
        gui.paused = true;
        mixerAutomation::followTransport(*gui.edit, true, {});
        if (!gui.save())
            return fail("paused save");
        if (gui.effectiveMixerValue(pan) != -50.0 || feedback() != staticFeedback)
            return failPan("paused save restoration");
        auto reopened = te::loadEditFromFile(engine, file.getFile());
        if (!reopened)
            return fail("load file");
        gui.setProject(std::move(reopened), file.getFile());
        parameter = gui.mixerAutomationParameter(pan);
        if (!parameter)
            return fail("resolve pan after reopen");
        if (!checkTimes("after reopen"))
            return false;
        if (gui.mixerValue(pan) != 25.0)
            return failPan("reopened static pan");
        mixerAutomation::followTransport(*gui.edit, true, seconds(4));
        if (gui.effectiveMixerValue(pan) != 50.0 || feedback() != staticFeedback)
            return failPan("reopened endpoint and feedback");
        if (!gui.editMixerCurve(pan, [](auto& c) { c.removePoint(1); c.removePoint(0); }))
            return fail("clear curve");
        if (parameter->getCurve().state.getParent().isValid() || gui.effectiveMixerValue(pan) != 25.0)
            return failPan("detached empty curve and restored static pan");
        return true;
    }
