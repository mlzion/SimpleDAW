// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

    static bool testTunerLifecycle(te::Engine& engine)
    {
        const auto check = [](bool condition, const char* step) {
            if (!condition)
                std::fprintf(stderr, "Tuner lifecycle failed at %s\n", step);
            return condition;
        };

        auto& manager = engine.getDeviceManager();
        auto& host = manager.getHostedAudioDeviceInterface();
        te::HostedAudioDeviceInterface::Parameters params;
        params.sampleRate = 44100;
        params.blockSize = 256;
        host.initialise(params);
        host.prepareToPlay(params.sampleRate, params.blockSize);
        manager.dispatchPendingUpdates();
        for (auto* wave : manager.getWaveInputDevices())
            wave->setEnabled(true);
        manager.deviceManager.dispatchPendingMessages();
        manager.dispatchPendingUpdates();

        ju::TemporaryFile temporary(".tracktionedit");
        const auto path = temporary.getFile();
        ju::TemporaryFile preferences(".settings");
        MainGui gui(engine, preferences.getFile());
        gui.stopTimer();
        gui.openTuner();
        if (!check(!gui.tunerWindow && !gui.tunerButton.isEnabled(), "no project"))
            return false;

        auto project = te::createEmptyEdit(engine, path);
        project->ensureNumberOfAudioTracks(2);
        gui.setProject(std::move(project), path);
        gui.openTuner();
        if (!check(gui.tunerWindow && !gui.tunerCapture && gui.tunerSources.empty(), "no armed source"))
            return false;

        auto tracks = te::getAudioTracks(*gui.edit);
        te::InputDeviceInstance* input = nullptr;
        for (auto* candidate : gui.edit->getAllInputDevices())
            if (candidate->getInputDevice().getDeviceType() == te::InputDevice::waveDevice)
            {
                input = candidate;
                break;
            }
        if (!check(input && tracks.size() >= 2, "hosted input setup"))
            return false;
        tracks[0]->state.setProperty(trackTypeProperty, trackTypeName(TrackType::audio), nullptr);
        tracks[1]->state.setProperty(trackTypeProperty, trackTypeName(TrackType::audio), nullptr);
        if (!check(toggleInput(*input, *tracks[0]).wasOk(), "arm first track"))
            return false;
        gui.updateTuner();
        if (!check(gui.tunerCapture && gui.tunerTrack == tracks[0]->itemID
                    && !gui.tunerWindow->display.source.isEnabled(), "select sole source"))
            return false;

        const auto feedTone = [&](double rate) {
            ju::AudioBuffer<float> block(2, params.blockSize);
            ju::MidiBuffer midi;
            for (int offset = 0; offset < static_cast<int>(0.16 * rate); offset += params.blockSize)
            {
                for (int sample = 0; sample < params.blockSize; ++sample)
                {
                    const auto value = static_cast<float>(0.4 * std::sin(2 * std::numbers::pi * 440
                                                                        * (offset + sample) / rate));
                    for (int channel = 0; channel < block.getNumChannels(); ++channel)
                        block.setSample(channel, sample, value);
                }
                midi.clear();
                host.processBlock(block, midi);
            }
            const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);
            while (std::chrono::steady_clock::now() < deadline)
            {
                if (const auto reading = gui.tunerCapture->latest())
                    return std::abs(reading->frequency - 440.0) < 0.26;
                std::this_thread::sleep_for(std::chrono::milliseconds(2));
            }
            return false;
        };
        if (!check(feedTone(params.sampleRate), "stopped pre-effects input"))
            return false;

        if (!check(toggleInput(*input, *tracks[1]).wasOk(), "arm second track"))
            return false;
        gui.updateTuner();
        auto& picker = gui.tunerWindow->display.source;
        if (!check(picker.isEnabled() && picker.getNumItems() == 2, "multiple armed sources"))
            return false;
        picker.setSelectedId(2, ju::dontSendNotification);
        gui.updateTuner();
        if (!check(gui.tunerCapture && gui.tunerTrack == tracks[1]->itemID
                    && !gui.tunerCapture->latest(), "source switch clears previous pitch"))
            return false;

        params.sampleRate = 48000;
        host.prepareToPlay(params.sampleRate, params.blockSize);
        manager.dispatchPendingUpdates();
        gui.updateTuner();
        if (!check(gui.tunerCapture && gui.tunerRate == params.sampleRate && !gui.tunerCapture->latest()
                    && feedTone(params.sampleRate), "sample-rate switch"))
            return false;

        gui.settings.setValue("countInEnabled", true);
        gui.settings.setValue("countInBars", 1);
        gui.applyMetronomeSettings();
        gui.play();
        if (!check(gui.countInPending() && !gui.tunerWindow && !gui.tunerCapture
                    && !gui.tunerButton.isEnabled(), "close before playback count-in"))
            return false;
        gui.openTuner();
        gui.stop();
        gui.updateControls();
        if (!check(!gui.tunerWindow && gui.tunerButton.isEnabled(), "stop leaves tuner closed"))
            return false;

        gui.openTuner();
        gui.record();
        if (!check(gui.countInPending() && !gui.tunerWindow && !gui.tunerCapture
                    && !gui.tunerButton.isEnabled(), "close before record count-in"))
            return false;
        gui.stop();
        gui.settings.setValue("countInEnabled", false);
        gui.openTuner();
        gui.play();
        if (!check(gui.edit->getTransport().isPlaying() && !gui.tunerWindow
                    && !gui.tunerCapture && !gui.tunerButton.isEnabled(), "close before direct playback"))
            return false;
        gui.stop();
        gui.openTuner();
        if (!check(gui.tunerWindow && gui.tunerCapture, "reopen after playback stops"))
            return false;
        gui.tunerWindow->closeButtonPressed();
        if (!check(!gui.tunerWindow && !gui.tunerCapture, "window close detaches capture"))
            return false;

        gui.openTuner();
        ju::TemporaryFile next(".tracktionedit");
        gui.setProject(te::createEmptyEdit(engine, next.getFile()), next.getFile());
        return check(!gui.tunerWindow && !gui.tunerCapture, "edit replacement detaches capture");
    }
