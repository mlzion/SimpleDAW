// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

    using VmiTargets = std::array<MixerTarget, simpleDaw::vmi::mixerSlots>;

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
#if JUCE_LINUX && JUCE_ALSA
    ju::MidiDeviceListConnection vmiDeviceChanges;
#endif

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
#if JUCE_LINUX && JUCE_ALSA
        vmiDeviceChanges.reset();
        if (vmiInputSelection.identifier.isNotEmpty() || vmiOutputSelection.identifier.isNotEmpty())
            vmiDeviceChanges = ju::MidiDeviceListConnection::make([this] { nextVmiPortScan = 0; });
#endif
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
        // ALSA announces port changes on the message thread. Keep retrying
        // unavailable ports at the original cadence, including failed opens.
#if JUCE_LINUX && JUCE_ALSA
        const bool changed = nextVmiPortScan == 0;
#else
        constexpr bool changed = true;
#endif
        const bool scanInput = vmiInputSelection.identifier.isNotEmpty() && (changed || !vmiInput.port);
        const bool scanOutput = vmiOutputSelection.identifier.isNotEmpty() && (changed || !vmiOutput);
        if (!scanInput && !scanOutput)
            return;
        const auto now = ju::Time::getMillisecondCounterHiRes();
        if (now < nextVmiPortScan)
            return;
        nextVmiPortScan = now + 1000;

        if (scanInput)
        {
            const auto device = resolvePort(ju::MidiInput::getAvailableDevices(), vmiInputSelection);
            if (vmiInput.port && vmiInput.port->getIdentifier() != device.identifier)
                vmiInput.close();
            if (!vmiInput.port && device.identifier.isNotEmpty())
            {
                vmiInput.port = ju::MidiInput::openDevice(device.identifier, &vmiInput);
                if (vmiInput.port)
                {
                    vmiInput.port->start();
                    vmiFeedback.reset();
                }
            }
        }
        if (scanOutput)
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
        const auto assignTrack = [&](int slot, te::AudioTrack& track,
                                     std::optional<audioRouting::Bus> bus = std::nullopt) {
            targets[slot] = mixerTarget(track, bus);
        };
        int standard = 0;
        for (auto* track : visibleTracks())
            if (!drumMaster::isDrum(*track) && standard < standardTracks)
                assignTrack(standard++, *track);

        const auto busStart = standardTracks + drumLanes;
        targets[busStart] = resolveMixerChannel(InspectorBus::master);
        for (size_t index = 0; index < audioRouting::buses.size(); ++index)
            if (auto* track = audioRouting::returnTrack(*edit, audioRouting::buses[index]))
                assignTrack(busStart + 1 + static_cast<int>(index), *track, audioRouting::buses[index]);
        if (auto* master = drumMaster::find(*edit))
        {
            assignTrack(busStart + 3, *master);
            const auto lanes = drumMaster::lanes(*master);
            for (int index = 0; index < std::min(lanes.size(), drumLanes); ++index)
                assignTrack(standardTracks + index, *lanes[index]);
        }
        return targets;
    }

    static MixerStrip::Parameter vmiMixerParameter(simpleDaw::vmi::Control control)
    {
        using namespace simpleDaw::vmi;
        constexpr std::array parameters { MixerStrip::gain, MixerStrip::balance,
            MixerStrip::fx1Send, MixerStrip::fx2Send, MixerStrip::lowEQ, MixerStrip::midEQ, MixerStrip::highEQ };
        const int index = static_cast<int>(control);
        return parameters[index <= 1 ? index : index - 3];
    }

    static double vmiSendSkew()
    {
        static const auto skew = simpleDaw::vmi::sendSkew(audioRouting::silentSendDb, audioRouting::maxSendDb,
                                                        sendSliderMidpoint);
        return skew;
    }

    static bool vmiTrackCanArm(const MixerTarget& target)
    {
        return target.track && !target.fxBus && !drumMaster::isDrum(*target.track);
    }

    std::optional<int> vmiMixerValue(const MixerTarget& target, simpleDaw::vmi::Control control) const
    {
        using namespace simpleDaw::vmi;
        if (!target.plugins)
            return std::nullopt;
        const auto stateValue = [](std::optional<bool> state) -> std::optional<int> {
            if (state)
                return *state ? 127 : 0;
            return std::nullopt;
        };
        if (control == Control::arm)
        {
            if (vmiTrackCanArm(target))
                return trackIsArmed(*target.track) ? 127 : 0;
            return std::nullopt;
        }
        if (control == Control::mute || control == Control::solo)
            return stateValue(mixerSwitchValue(target, control == Control::mute ? MixerStrip::mute : MixerStrip::solo));
        const auto value = mixerParameterValue(target, vmiMixerParameter(control));
        if (!value)
            return std::nullopt;
        switch (control)
        {
            case Control::volume: return volumeToMidi(*value);
            case Control::pan: return panToMidi(*value / 100);
            case Control::fx1Send:
            case Control::fx2Send:
                return sendToMidi(*value, audioRouting::silentSendDb, audioRouting::maxSendDb, vmiSendSkew());
            default: return eqToMidi(*value, trackEQMin, trackEQMax);
        }
    }

    void setVmiMixerParameter(const MixerTarget& target, const simpleDaw::vmi::Command& command)
    {
        using namespace simpleDaw::vmi;
        double minimum = trackEQMin, maximum = trackEQMax;
        double requested = eqFromMidi(command.value, minimum, maximum);
        const auto parameter = vmiMixerParameter(command.control);
        if (!canMixGroup(target, parameter))
            return;
        if (parameter == MixerStrip::gain)
        {
            minimum = floorDb;
            maximum = ceilingDb;
            requested = volumeFromMidi(command.value);
        }
        else if (parameter == MixerStrip::balance)
        {
            minimum = -100;
            maximum = 100;
            requested = panFromMidi(command.value) * 100.0;
        }
        else if (parameter >= MixerStrip::fx1Send)
        {
            minimum = audioRouting::silentSendDb;
            maximum = audioRouting::maxSendDb;
            requested = sendFromMidi(command.value, minimum, maximum, vmiSendSkew());
        }

        auto& undo = edit->getUndoManager();
        undo.beginNewTransaction("Remote mixer");
        const auto values = target.track && !target.fxBus && actionSelection.tracks.contains(target.track->itemID)
            ? selectedMixerValues(parameter, minimum, maximum) : MixerValues {};
        if (target.track && values.contains(target.track->itemID))
        {
            const auto actual = setGroupedMixerParameter(values, parameter, values.at(target.track->itemID),
                                                         requested, minimum, maximum);
            if (std::abs(actual - requested) > 0.0001)
                vmiFeedback.forget(mixerAddress(command.mixerSlot, command.control));
        }
        else
            setMixerParameter(target, parameter, requested);
        undo.beginNewTransaction();
        updateControls();
    }

    void applyVmiMixerCommand(const simpleDaw::vmi::Command& command, const MixerTarget& target)
    {
        using namespace simpleDaw::vmi;
        const auto current = vmiMixerValue(target, command.control);
        // A controller may return the last feedback value. Leave the native value intact.
        if (!current || *current == command.value)
            return;

        if (mixerLive())
        {
            const bool enabled = command.value == 127;
            switch (command.control)
            {
                case Control::arm:
                    if (editingStopped())
                        setTrackInputArmed(*target.track, enabled);
                    break;
                case Control::mute:
                    if (!target.track || target.fxBus)
                        setBusMuted(target.track, enabled);
                    else
                        setMixerSwitch(*target.track, MixerStrip::mute, enabled);
                    break;
                case Control::solo:
                    if (target.fxBus)
                        setBusSoloed(*target.fxBus, enabled);
                    else
                        setMixerSwitch(*target.track, MixerStrip::solo, enabled);
                    break;
                default: setVmiMixerParameter(target, command); break;
            }
        }
        if (vmiMixerValue(target, command.control) != command.value)
            vmiFeedback.forget(mixerAddress(command.mixerSlot, command.control));
    }

    int vmiTransportValue(simpleDaw::vmi::Control control) const
    {
        using namespace simpleDaw::vmi;
        switch (control)
        {
            case Control::play: return playActive() ? 127 : 0;
            case Control::stop: return vmiTransportStopped() ? 127 : 0;
            case Control::record: return recordActive() ? 127 : 0;
            case Control::pause: return paused ? 127 : 0;
            case Control::loop: return loopEnabled() ? 127 : 0;
            case Control::recordingMode: return edit->recordingPunchInOut ? 127 : 0;
            default: return 0;
        }
    }

    void applyVmiTransportCommand(const simpleDaw::vmi::Command& command)
    {
        using namespace simpleDaw::vmi;
        if (command.control != Control::stop && !ordinaryTransport())
        {
            const auto cc = static_cast<int>(command.control) - static_cast<int>(Control::play);
            vmiFeedback.forget({ transportChannel, cc });
            return;
        }
        if (command.control != Control::stop && vmiTransportValue(command.control) == command.value)
            return;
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
            case Control::pause:
                if (!countInPending())
                    pause();
                break;
            case Control::loop: setLoopEnabled(command.value == 127); break;
            case Control::recordingMode: setRecordingPunch(command.value == 127); break;
            default: break;
        }
        if (vmiTransportValue(command.control) != command.value)
        {
            const auto cc = static_cast<int>(command.control) - static_cast<int>(Control::play);
            vmiFeedback.forget({ transportChannel, cc });
        }
    }

    bool vmiTransportStopped() const { return editingStopped() && !paused; }

    // Do not replay commands received during protection after its release.
    void discardProtectedVmiCommands()
    {
        const std::scoped_lock lock(vmiInput.mutex);
        size_t kept = 0;
        for (size_t i = 0; i < vmiInput.count; ++i)
            if (vmiInput.commands[i].control == simpleDaw::vmi::Control::stop)
                vmiInput.commands[kept++] = vmiInput.commands[i];
        if (kept != vmiInput.count)
            vmiFeedback.reset();
        vmiInput.count = kept;
    }

    void serviceVmi()
    {
        using namespace simpleDaw::vmi;
        if (vmiInputSelection.identifier.isEmpty() && vmiOutputSelection.identifier.isEmpty())
            return;
        if (!edit || ordinaryTransport())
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
        {
            const auto& command = commands[index];
            if (command.mixerSlot >= 0)
                applyVmiMixerCommand(command, targets[command.mixerSlot]);
            else
            {
                const bool protectedBefore = !ordinaryTransport();
                applyVmiTransportCommand(command);
                if (protectedBefore && ordinaryTransport() && index + 1 < count)
                {
                    vmiFeedback.reset();
                    break;
                }
            }
        }

        if (!vmiOutput)
            return;
        sendVmiFeedback(targets, [this](Address address, int value) {
            vmiOutput->sendMessageNow(ju::MidiMessage::controllerEvent(address.channel, address.cc, value));
        });
    }

    template<typename Send>
    void sendVmiFeedback(const VmiTargets& targets, Send emit)
    {
        using namespace simpleDaw::vmi;
        const auto send = [&](Address address, std::uint64_t destination, int value) {
            if (vmiFeedback.update(address, destination, value))
                emit(address, value);
        };
        for (int slot = 0; slot < mixerSlots; ++slot)
            for (const auto control : mixerControls)
            {
                const auto address = mixerAddress(slot, control);
                const auto& target = targets[slot];
                if (const auto value = vmiMixerValue(target, control))
                {
                    const auto id = target.track ? target.track->itemID.getRawID() : 0;
                    send(address, id, *value);
                }
                else
                    vmiFeedback.forget(address);
            }

        for (size_t cc = 0; cc < transportControls.size(); ++cc)
            send({ transportChannel, static_cast<int>(cc) }, 0, vmiTransportValue(transportControls[cc]));
    }
