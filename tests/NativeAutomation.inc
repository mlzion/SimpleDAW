// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

    static bool testNativeAutomation(te::Engine& engine)
    {
        using Strip = MixerStrip;
        const auto seconds = [](double t) { return te::TimePosition::fromSeconds(t); };
        const ju::TemporaryFile file(".tracktionedit"), preferences(".settings");
        MainGui gui(engine, preferences.getFile());
        auto project = te::createEmptyEdit(engine, file.getFile());
        project->ensureNumberOfAudioTracks(1);
        const auto id = te::getAudioTracks(*project)[0]->itemID;
        auto* drum = drumMaster::provision(*project, true);
        if (!drum || drumMaster::lanes(*drum).isEmpty())
            return false;
        const auto lane = drumMaster::lanes(*drum)[0]->itemID;
        gui.setProject(std::move(project), file.getFile());
        if (!gui.edit)
            return false;

        for (const auto& channel : std::array<MixerChannel, 6> {
                 id, drum->itemID, lane, InspectorBus::master, InspectorBus::fx1, InspectorBus::fx2 })
        {
            const bool sends = channel == MixerChannel(id) || channel == MixerChannel(drum->itemID);
            if (!gui.mixerAutomationParameter({ channel, Strip::gain })
                || !gui.mixerAutomationParameter({ channel, Strip::balance })
                || gui.mixerAutomationParameter({ channel, Strip::lowEQ }))
                return false;
            for (auto send : { Strip::fx1Send, Strip::fx2Send })
                if ((gui.mixerAutomationParameter({ channel, send }) != nullptr) != sends)
                    return false;
        }

        const Strip::Destination pan { id, Strip::balance };
        auto* parameter = gui.mixerAutomationParameter(pan);
        gui.setMixerParameter(gui.resolveMixerChannel(id), Strip::balance, 25);
        const auto feedback = [&] {
            return gui.vmiMixerValue(gui.resolveMixerChannel(id), simpleDaw::vmi::Control::pan);
        };
        const auto staticFeedback = feedback();
        auto& curve = parameter->getCurve();
        auto& history = gui.edit->getUndoManager();
        history.clearUndoHistory();
        if (curve.getNumPoints() || gui.effectiveMixerValue(pan) != 25.0)
            return false;

        history.beginNewTransaction("Single point");
        if (!gui.editMixerCurve(pan, [&](auto& c) { c.addPoint(seconds(1), -0.5f, 0); }))
            return false;
        mixerAutomation::followTransport(*gui.edit, true, seconds(3));
        if (!staticFeedback || feedback() != staticFeedback || gui.mixerValue(pan) != 25.0
            || gui.effectiveMixerValue(pan) != -50.0
            || curve.getValueAt(seconds(0)) != -0.5f)
            return false;

        history.beginNewTransaction("Ramp");
        if (!gui.editMixerCurve(pan, [&](auto& c) { c.addPoint(seconds(3), 0.5f, 0); })
            || !parameter->isAutomationActive() || curve.getValueAt(seconds(2)) != 0.0f
            || curve.getValueAt(seconds(4)) != 0.5f)
            return false;
        mixerAutomation::followTransport(*gui.edit, true, seconds(1));
        parameter->updateFromAutomationSources(seconds(2));
        if (std::abs(gui.effectiveMixerValue(pan).value_or(100)) > 0.6 || gui.mixerValue(pan) != 25.0)
            return false;
        mixerAutomation::followTransport(*gui.edit, false, {});
        history.beginNewTransaction();
        if (gui.effectiveMixerValue(pan) != 25.0)
            return false;
        gui.useHistory(false);
        if (curve.getNumPoints() != 1 || parameter->isAutomationActive())
            return false;
        gui.useHistory(true);
        if (curve.getNumPoints() != 2 || !parameter->isAutomationActive() || gui.mixerValue(pan) != 25.0)
            return false;

        gui.edit->tempoSequence.getTempoAt(te::TimePosition{}).setBpm(90);
        gui.paused = true;
        mixerAutomation::followTransport(*gui.edit, true, {});
        if (!gui.save() || gui.effectiveMixerValue(pan) != -50.0 || feedback() != staticFeedback)
            return false;
        auto reopened = te::loadEditFromFile(engine, file.getFile());
        if (!reopened)
            return false;
        gui.setProject(std::move(reopened), file.getFile());
        parameter = gui.mixerAutomationParameter(pan);
        if (!parameter || parameter->getCurve().getNumPoints() != 2
            || parameter->getCurve().getPointTime(1) != seconds(3)
            || gui.mixerValue(pan) != 25.0)
            return false;
        mixerAutomation::followTransport(*gui.edit, true, seconds(4));
        return gui.effectiveMixerValue(pan) == 50.0 && feedback() == staticFeedback
            && gui.editMixerCurve(pan, [](auto& c) { c.removePoint(1); c.removePoint(0); })
            && !parameter->getCurve().state.getParent().isValid()
            && gui.effectiveMixerValue(pan) == 25.0;
    }
