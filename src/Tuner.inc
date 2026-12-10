// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

    struct TunerSource
    {
        te::EditItemID track;
        ju::String device;
        ju::String label;

        bool operator==(const TunerSource&) const = default;
    };

    void openTuner()
    {
        if (!editingStopped())
            return;
        if (tunerWindow)
        {
            tunerWindow->toFront(true);
            return;
        }
        edit->getTransport().ensureContextAllocated();
        tunerWindow = std::make_unique<chromaticTuner::Window>([this] { closeTuner(); });
        tunerWindow->display.source.onChange = [this] { updateTuner(); };
        updateTuner();
        tunerWindow->centreAroundComponent(getTopLevelComponent(), tunerWindow->getWidth(), tunerWindow->getHeight());
        tunerWindow->addToDesktop();
        tunerWindow->setVisible(true);
    }

    void detachTunerInput()
    {
        // Tracktion owns instances and rebuilds the list on the message thread.
        // Remove only from a still-live instance. Removed devices have already
        // unregistered their instances from the audio callback.
        if (tunerInput && edit && edit->getAllInputDevices().contains(tunerInput))
            tunerInput->removeConsumer(tunerCapture.get());
        tunerInput = nullptr;
        tunerCapture.reset();
        tunerRate = 0;
    }

    void closeTuner()
    {
        detachTunerInput();
        tunerWindow.reset();
        tunerSources.clear();
    }

    void updateTuner()
    {
        if (!tunerWindow)
            return;
        if (!editingStopped())
        {
            closeTuner();
            return;
        }

        auto& display = tunerWindow->display;
        auto& picker = display.source;
        const auto previous = picker.getSelectedItemIndex();
        const auto inputs = edit->getAllInputDevices();
        std::vector<TunerSource> sources;
        std::vector<te::InputDeviceInstance*> instances;
        for (auto* track : te::getAudioTracks(*edit))
        {
            if (trackType(*track) != TrackType::audio || audioRouting::isReturn(*track)
                || drumMaster::isDrum(*track))
                continue;
            const auto start = sources.size();
            for (auto* input : inputs)
            {
                auto& device = input->getInputDevice();
                if (device.getDeviceType() == te::InputDevice::waveDevice && isArmed(*input, track->itemID))
                {
                    sources.push_back({ track->itemID, device.getDeviceID(), track->getName() });
                    instances.push_back(input);
                }
            }
            if (sources.size() > start + 1)
                for (auto i = start; i < sources.size(); ++i)
                    sources[i].label += " (" + inputRouteLabel(instances[i]->getInputDevice()) + ")";
        }

        if (sources != tunerSources)
        {
            int selected = sources.empty() ? 0 : 1;
            picker.clear(ju::dontSendNotification);
            for (auto i = 0u; i < sources.size(); ++i)
            {
                const auto& source = sources[i];
                const int id = static_cast<int>(i) + 1;
                picker.addItem(source.label, id);
                if (previous >= 0 && source.track == tunerSources[static_cast<std::size_t>(previous)].track
                    && source.device == tunerSources[static_cast<std::size_t>(previous)].device)
                    selected = id;
            }
            picker.setSelectedId(selected, ju::dontSendNotification);
            tunerSources = std::move(sources);
        }
        picker.setEnabled(tunerSources.size() > 1);

        const auto index = picker.getSelectedItemIndex();
        auto& manager = engine.getDeviceManager().deviceManager;
        auto* device = manager.getCurrentAudioDevice();
        const double rate = device ? device->getCurrentSampleRate() : 0.0;
        auto* input = index >= 0 && rate >= 8000 && rate <= 384000
            ? instances[static_cast<std::size_t>(index)] : nullptr;
        const auto track = input ? tunerSources[static_cast<std::size_t>(index)].track : te::EditItemID {};
        const auto now = std::chrono::steady_clock::now();
        if (input != tunerInput || rate != tunerRate || track != tunerTrack || device != tunerDevice)
        {
            detachTunerInput();
            tunerRate = rate;
            tunerTrack = track;
            tunerDevice = device;
            if (input)
            {
                tunerCapture = std::make_unique<chromaticTuner::Capture>(rate);
                input->addConsumer(tunerCapture.get());
                tunerInput = input;
                tunerLastReading = now;
            }
        }

        const auto reading = tunerCapture ? tunerCapture->latest() : std::nullopt;
        if (reading)
            tunerLastReading = now;
        else if (tunerInput && now - tunerLastReading >= chromaticTuner::Capture::signalTimeout)
        {
            // Rebind if a device-list rebuild reused the instance address.
            // addConsumer is idempotent on Tracktion's wave input.
            tunerInput->addConsumer(tunerCapture.get());
            tunerLastReading = now;
        }
        display.showReading(reading.value_or(chromaticTuner::Reading {}));
    }

    ju::TextButton tunerButton { "Tuner" };
    std::unique_ptr<chromaticTuner::Window> tunerWindow;
    std::vector<TunerSource> tunerSources;
    std::unique_ptr<chromaticTuner::Capture> tunerCapture;
    te::InputDeviceInstance* tunerInput = nullptr;
    ju::AudioIODevice* tunerDevice = nullptr;
    te::EditItemID tunerTrack;
    double tunerRate = 0;
    std::chrono::steady_clock::time_point tunerLastReading;
