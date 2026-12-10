// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

    using VmiTargets = std::array<te::VolumeAndPanPlugin::Ptr, simpleDaw::vmi::mixerSlots>;

    struct VmiInput final : ju::MidiInputCallback
    {
        ~VmiInput() override { close(); }

        void close()
        {
            if (port)
                port->stop();
            port.reset();
            const std::scoped_lock lock(mutex);
            count = 0;
        }

        void handleIncomingMidiMessage(ju::MidiInput*, const ju::MidiMessage& message) override
        {
            if (!message.isController())
                return;
            const auto command = simpleDaw::vmi::decode(message.getChannel(), message.getControllerNumber(),
                                                        message.getControllerValue());
            if (command)
            {
                const std::scoped_lock lock(mutex);
                if (count < commands.size())
                    commands[count++] = *command;
            }
        }

        std::unique_ptr<ju::MidiInput> port;
        std::mutex mutex;
        std::array<simpleDaw::vmi::Command, 512> commands {};
        size_t count = 0;
    };

    VmiInput vmiInput;
    std::unique_ptr<ju::MidiOutput> vmiOutput;
    ju::MidiDeviceInfo vmiInputSelection, vmiOutputSelection;
    simpleDaw::vmi::Feedback vmiFeedback;
    double nextVmiPortScan = 0;

    void loadVmiPorts()
    {
        vmiInputSelection = { settings.getValue("vmiInputName"), settings.getValue("vmiInputID") };
        vmiOutputSelection = { settings.getValue("vmiOutputName"), settings.getValue("vmiOutputID") };
        reserveVmiPorts();
    }

    void reserveVmiPorts()
    {
        auto& manager = engine.getDeviceManager();
        manager.setSimpleDawRemoteMidiPorts(vmiInputSelection, vmiOutputSelection);
        nextVmiPortScan = 0;
    }

    void selectVmiPort(bool input, const ju::MidiDeviceInfo& device)
    {
        if (edit && !editingStopped())
            return;

        auto& selection = input ? vmiInputSelection : vmiOutputSelection;
        if (selection != device)
        {
            if (input)
                vmiInput.close();
            else
            {
                vmiOutput.reset();
                vmiFeedback.reset();
            }
            selection = device;
            settings.setValue(input ? "vmiInputName" : "vmiOutputName", selection.name);
            settings.setValue(input ? "vmiInputID" : "vmiOutputID", selection.identifier);
            reserveVmiPorts();
            if (!settings.saveIfNeeded())
                report("Could not save remote MIDI preferences");
        }
    }

    void addVmiPortMenu(ju::PopupMenu& menu, bool input)
    {
        const auto devices = input ? ju::MidiInput::getAvailableDevices() : ju::MidiOutput::getAvailableDevices();
        const auto& selection = input ? vmiInputSelection : vmiOutputSelection;
        const auto selected = simpleDaw::vmi::resolvePort(devices, selection);
        ju::PopupMenu ports;
        ports.addItem("None", true, selection.identifier.isEmpty(), [this, input] { selectVmiPort(input, {}); });
        for (const auto& device : devices)
        {
            const auto sameName = std::count_if(devices.begin(), devices.end(), [&](const auto& candidate) {
                return candidate.name == device.name;
            });
            const auto label = sameName > 1 ? device.name + " (" + device.identifier + ")" : device.name;
            ports.addItem(label, true, device == selected, [this, input, device] { selectVmiPort(input, device); });
        }
        if (selection.identifier.isNotEmpty() && selected.identifier.isEmpty())
            ports.addItem(selection.name + " (disconnected)", false, true, [] {});
        menu.addSubMenu(input ? "Remote MIDI Input" : "Remote MIDI Output", ports, !edit || editingStopped());
    }

    void scanVmiPorts()
    {
        using simpleDaw::vmi::resolvePort;
        const auto now = ju::Time::getMillisecondCounterHiRes();
        if (now < nextVmiPortScan)
            return;
        nextVmiPortScan = now + 1000;

        if (vmiInputSelection.identifier.isNotEmpty())
        {
            const auto device = resolvePort(ju::MidiInput::getAvailableDevices(), vmiInputSelection);
            if (vmiInput.port && vmiInput.port->getIdentifier() != device.identifier)
                vmiInput.close();
            if (!vmiInput.port && device.identifier.isNotEmpty())
            {
                vmiInput.port = ju::MidiInput::openDevice(device.identifier, &vmiInput);
                if (vmiInput.port)
                    vmiInput.port->start();
            }
        }
        if (vmiOutputSelection.identifier.isNotEmpty())
        {
            const auto device = resolvePort(ju::MidiOutput::getAvailableDevices(), vmiOutputSelection);
            if (vmiOutput && vmiOutput->getIdentifier() != device.identifier)
                vmiOutput.reset();
            if (!vmiOutput && device.identifier.isNotEmpty())
            {
                vmiOutput = ju::MidiOutput::openDevice(device.identifier);
                vmiFeedback.reset();
            }
        }
    }

    VmiTargets vmiTargets() const
    {
        using namespace simpleDaw::vmi;
        VmiTargets targets {};
        int standard = 0;
        for (auto* track : audioRouting::arrangementTracks(*edit))
            if (!drumMaster::isDrum(*track) && standard < standardTracks)
                targets[standard++] = audioRouting::fader(*track);

        const auto busStart = standardTracks + drumLanes;
        targets[busStart] = edit->getMasterVolumePlugin();
        for (size_t index = 0; index < audioRouting::buses.size(); ++index)
            if (auto* track = audioRouting::returnTrack(*edit, audioRouting::buses[index]))
                targets[busStart + 1 + index] = audioRouting::fader(*track);
        if (auto* master = drumMaster::find(*edit))
        {
            targets[busStart + 3] = audioRouting::fader(*master);
            const auto lanes = drumMaster::lanes(*master);
            for (int index = 0; index < std::min(lanes.size(), drumLanes); ++index)
                targets[standardTracks + index] = audioRouting::fader(*lanes[index]);
        }
        return targets;
    }

    static int vmiMixerValue(const te::VolumeAndPanPlugin& fader, simpleDaw::vmi::Control control)
    {
        using namespace simpleDaw::vmi;
        return control == Control::volume ? volumeToMidi(fader.getVolumeDb()) : panToMidi(fader.getPan());
    }

    void applyVmiCommand(const simpleDaw::vmi::Command& command, const VmiTargets& targets)
    {
        using namespace simpleDaw::vmi;
        if (command.mixerSlot >= 0)
        {
            const auto& fader = targets[command.mixerSlot];
            // Feedback sent back by a controller is already the current quantized value.
            if (mixerLive() && fader && command.value != vmiMixerValue(*fader, command.control))
            {
                if (command.control == Control::volume)
                    fader->setVolumeDb(volumeFromMidi(command.value));
                else
                    fader->setPan(panFromMidi(command.value));
            }
            return;
        }

        switch (command.control)
        {
            case Control::play:
                if (pendingTransport != PendingTransport::recording)
                    play();
                break;
            case Control::stop:
                if (!vmiTransportStopped()
#if SIMPLEDAW_ENABLE_SOUNDFONT
                    || pendingSoundFontPlay
#endif
                    )
                    stop();
                break;
            case Control::record:
                if (editingStopped())
                    record();
                break;
            case Control::recordingMode: setRecordingPunch(command.value == 127); break;
            default: break;
        }
    }

    bool vmiTransportStopped() const { return editingStopped() && !paused; }

    void serviceVmi()
    {
        using namespace simpleDaw::vmi;
        if (vmiInputSelection.identifier.isEmpty() && vmiOutputSelection.identifier.isEmpty())
            return;
        scanVmiPorts();

        decltype(vmiInput.commands) commands;
        size_t count = 0;
        {
            const std::scoped_lock lock(vmiInput.mutex);
            count = std::exchange(vmiInput.count, 0);
            std::copy_n(vmiInput.commands.begin(), count, commands.begin());
        }
        if (!edit || (!vmiOutput && count == 0))
            return;

        const auto targets = vmiTargets();
        for (size_t index = 0; index < count; ++index)
            applyVmiCommand(commands[index], targets);

        if (!vmiOutput)
            return;
        const auto send = [this](Address address, std::uint64_t destination, int value) {
            if (vmiFeedback.update(address, destination, value))
                vmiOutput->sendMessageNow(ju::MidiMessage::controllerEvent(address.channel, address.cc, value));
        };
        for (int slot = 0; slot < mixerSlots; ++slot)
            for (const auto control : { Control::volume, Control::pan })
            {
                const auto address = mixerAddress(slot, control);
                if (const auto& fader = targets[slot])
                    send(address, fader->itemID.getRawID(), vmiMixerValue(*fader, control));
                else
                    vmiFeedback.forget(address);
            }

        send({ transportChannel, 0 }, 0, playActive() ? 127 : 0);
        send({ transportChannel, 1 }, 0, vmiTransportStopped() ? 127 : 0);
        send({ transportChannel, 2 }, 0, recordActive() ? 127 : 0);
        send({ transportChannel, 5 }, 0, edit->recordingPunchInOut ? 127 : 0);
    }
