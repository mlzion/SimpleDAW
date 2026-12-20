// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

    void applyMetronomeSettings()
    {
        if (!edit)
            return;
        auto& click = edit->simpleDawMetronome;
        click.enabled.store(settings.getBoolValue("metronomeEnabled"), std::memory_order_relaxed);
        click.playback.store(settings.getBoolValue("metronomePlayback", true), std::memory_order_relaxed);
        click.recording.store(settings.getBoolValue("metronomeRecording", true), std::memory_order_relaxed);
        click.accent.store(settings.getBoolValue("metronomeAccent", true), std::memory_order_relaxed);
        click.gain.store(static_cast<float>(ju::jlimit(0.0, 1.0,
            settings.getDoubleValue("metronomeGain", 0.6))), std::memory_order_relaxed);
    }

    enum class PendingTransport { none, playback, recording };

    bool countInPending() const { return pendingTransport != PendingTransport::none; }

    bool beginCountIn(PendingTransport action, te::TimePosition target)
    {
        const auto key = action == PendingTransport::recording ? "countInRecording" : "countInPlayback";
        if (!settings.getBoolValue("countInEnabled") || !settings.getBoolValue(key, true))
            return false;
        auto& transport = edit->getTransport();
        transport.ensureContextAllocated();
        transport.setPosition(target);
        const auto tempo = edit->tempoSequence.getBeatsPerSecondAt(target, true);
        const auto meter = std::max(1, edit->tempoSequence.getTimeSigAt(target).numerator.get());
        const auto bars = ju::jlimit(1, 4, settings.getIntValue("countInBars", 1));
        auto& count = edit->simpleDawCountIn;
        count.beats.store(meter * bars, std::memory_order_relaxed);
        count.remaining.store(meter * bars, std::memory_order_relaxed);
        count.beatsInBar.store(meter, std::memory_order_relaxed);
        count.secondsPerBeat.store(1.0 / std::max(0.1, tempo), std::memory_order_relaxed);
        resetRulerDrag();
        markerRow.cancel();
        pendingTransport = action;
        edit->simpleDawTransportStart.waitingForStart.store(true, std::memory_order_release);
        edit->simpleDawTransportStart.preparing.store(true, std::memory_order_release);
        return true;
    }

    void finishCountInPreparation()
    {
        auto& start = edit->simpleDawTransportStart;
        if (edit->getTransport().isPlaying())
            pendingCountGeneration = edit->simpleDawCountIn.generation.fetch_add(1, std::memory_order_release) + 1;
        else
        {
            pendingTransport = PendingTransport::none;
            start.waitingForStart.store(false, std::memory_order_release);
        }
        start.preparing.store(false, std::memory_order_release);
    }

    void cancelCountIn()
    {
        if (!countInPending())
            return;
        auto& generation = edit->simpleDawCountIn.generation;
        auto expected = pendingCountGeneration;
        if ((expected & 1) != 0)
            generation.compare_exchange_strong(expected, expected + 1, std::memory_order_acq_rel);
        pendingTransport = PendingTransport::none;
        edit->simpleDawTransportStart.waitingForStart.store(false, std::memory_order_release);
        edit->simpleDawTransportStart.preparing.store(false, std::memory_order_release);
    }

    void serviceCountIn()
    {
        if (!countInPending())
            return;
        if (!hasPlaybackOutput())
        {
            stop();
            reportNoPlaybackOutput();
            return;
        }
        if (edit->simpleDawTransportStart.started.load(std::memory_order_acquire) == pendingCountGeneration)
        {
            discardProtectedVmiCommands();
            const auto action = pendingTransport;
            pendingTransport = PendingTransport::none;
            if (action == PendingTransport::recording)
                report("Recording");
        }
    }

    void showMetronomeSettings()
    {
        ju::ToggleButton playback("During playback"), recording("During recording"), accent("Accent first beat of bar");
        ju::ToggleButton beforePlayback("Before playback"), beforeRecording("Before recording");
        ju::Slider volume(ju::Slider::LinearHorizontal, ju::Slider::TextBoxRight);
        ju::Label volumeLabel({}, "Click volume"), countLabel({}, "Count-in length");
        ju::ComboBox bars;
        ju::AlertWindow dialog("Metronome & Count-in", "Metronome", ju::MessageBoxIconType::NoIcon, this);
        playback.setToggleState(settings.getBoolValue("metronomePlayback", true), ju::dontSendNotification);
        recording.setToggleState(settings.getBoolValue("metronomeRecording", true), ju::dontSendNotification);
        accent.setToggleState(settings.getBoolValue("metronomeAccent", true), ju::dontSendNotification);
        for (auto* toggle : { &playback, &recording, &accent })
        {
            toggle->setSize(260, 30);
            dialog.addCustomComponent(toggle);
        }
        volume.setScrollWheelEnabled(false);
        volume.setSize(260, 36);
        volume.setTitle("Click volume");
        volume.setRange(0, 100, 1);
        volume.setTextValueSuffix(" %");
        volume.setValue(settings.getDoubleValue("metronomeGain", 0.6) * 100.0);
        volumeLabel.setSize(260, 24);
        dialog.addCustomComponent(&volumeLabel);
        dialog.addCustomComponent(&volume);
        countLabel.setSize(260, 30);
        dialog.addCustomComponent(&countLabel);
        bars.setSize(260, 30);
        for (int i = 1; i <= 4; ++i)
            bars.addItem(ju::String(i) + (i == 1 ? " bar" : " bars"), i);
        bars.setSelectedId(ju::jlimit(1, 4, settings.getIntValue("countInBars", 1)));
        dialog.addCustomComponent(&bars);
        beforePlayback.setToggleState(settings.getBoolValue("countInPlayback", true), ju::dontSendNotification);
        beforeRecording.setToggleState(settings.getBoolValue("countInRecording", true), ju::dontSendNotification);
        for (auto* toggle : { &beforePlayback, &beforeRecording })
        {
            toggle->setSize(260, 30);
            dialog.addCustomComponent(toggle);
        }
        dialog.addButton("Apply", 1, ju::KeyPress(ju::KeyPress::returnKey));
        dialog.addButton("Cancel", 0, ju::KeyPress(ju::KeyPress::escapeKey));
        if (dialog.runModalLoop() != 1)
            return;
        settings.setValue("metronomePlayback", playback.getToggleState());
        settings.setValue("metronomeRecording", recording.getToggleState());
        settings.setValue("metronomeAccent", accent.getToggleState());
        settings.setValue("metronomeGain", volume.getValue() / 100.0);
        settings.setValue("countInPlayback", beforePlayback.getToggleState());
        settings.setValue("countInRecording", beforeRecording.getToggleState());
        settings.setValue("countInBars", bars.getSelectedId());
        if (!settings.saveIfNeeded())
            report("Could not save metronome preferences");
        applyMetronomeSettings();
    }
