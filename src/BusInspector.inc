// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

    enum class InspectorBus { master, fx1, fx2 };

    InspectorBus inspectorBus = InspectorBus::master;
    std::array<ju::TextButton, 3> busSelectors;
    std::optional<EditingArea> arrangementInspectorArea;
    int arrangementInspectorScroll = 0, busInspectorScroll = 0;

    struct BusSettings
    {
        TrackSettings processing;
        float volume, pan;
    };
    std::optional<BusSettings> busSettings;

    std::optional<audioRouting::Bus> selectedFxBus() const
    {
        if (inspectorBus == InspectorBus::master)
            return std::nullopt;
        return inspectorBus == InspectorBus::fx1 ? audioRouting::Bus::fx1 : audioRouting::Bus::fx2;
    }

    MixerTarget resolveInspectorChannel() const
    {
        if (panels.mixerOpen)
            return resolveMixerChannel(inspectorBus);
        if (inspectorContext == EditingArea::tracks)
            if (auto* track = actionTrack())
                return mixerTarget(*track);
        return {};
    }

    te::AudioTrack* inspectorChannelTrack() const { return resolveInspectorChannel().track; }

    Meter* inspectorMeterSource() const
    {
        if (panels.mixerOpen && !selectedFxBus())
            return masterMixerMeter.get();
        const auto found = meters.find(inspectorMeterTrack);
        return found != meters.end() ? found->second.get() : nullptr;
    }

    bool isBusEffectsEditor() const
    {
        if (!edit || !effectsEditor.target)
            return false;
        const auto id = effectsEditor.target->track;
        if (!id.isValid())
            return true;
        auto* track = te::findAudioTrackForID(*edit, id);
        return track && audioRouting::isReturn(*track);
    }

    void selectInspectorBus(InspectorBus bus)
    {
        if (!panels.mixerOpen || inspectorBus == bus)
            return;
        if (parameterGesture)
            finishParameterGesture(*parameterGesture);
        if (isBusEffectsEditor())
            closeEffectsEditor();
        inspectorBus = bus;
        actionSelection.requestedArea = EditingArea::inspector;
        actionSelection.effects.clear();
        resized();
        updateControls();
    }

    std::optional<bool> busMuteValue(te::AudioTrack* returnTrack) const
    {
        if (returnTrack)
            return returnTrack->isMuted(false);
        if (auto* gate = audioRouting::masterMuteGate(*edit))
            return gate->getSliderPos() == 0.0f;
        return std::nullopt;
    }

    bool inspectorBusMuted() const
    {
        auto* track = inspectorChannelTrack();
        return edit && (track || !selectedFxBus()) && busMuteValue(track).value_or(false);
    }

    void setBusMuted(te::AudioTrack* returnTrack, bool mute)
    {
        if (!mixerLive())
            return;
        if (!returnTrack && !ordinaryTransport())
        {
            auto* gate = audioRouting::masterMuteGate(*edit);
            if (!gate || gate->volParam->hasAutomationPoints())
                return;
        }
        auto& history = edit->getUndoManager();
        history.beginNewTransaction("Mute bus");
        if (returnTrack)
            returnTrack->state.setProperty(te::IDs::mute, mute, &history);
        else if (auto* gate = audioRouting::masterMuteGate(*edit))
            gate->setSliderPos(mute ? 0.0f : te::decibelsToVolumeFaderPosition(0.0f));
        history.beginNewTransaction();
        updateControls();
    }

    void toggleInspectorBusMute()
    {
        auto* track = inspectorChannelTrack();
        if (edit && (track || !selectedFxBus()))
            setBusMuted(track, !inspectorBusMuted());
    }

    void setBusSoloed(audioRouting::Bus bus, bool enabled)
    {
        if (mixerLive() && audioRouting::setBusSolo(*edit, bus, enabled))
            updateControls();
    }

    void toggleInspectorBusSolo()
    {
        if (const auto bus = selectedFxBus(); edit && bus)
            setBusSoloed(*bus, !audioRouting::isBusSoloed(*edit, *bus));
    }

    static bool isBusSettingsPlugin(te::Plugin& plugin)
    {
        return !audioRouting::isInternal(plugin) && !dynamic_cast<te::AuxSendPlugin*>(&plugin)
            && !dynamic_cast<te::AuxReturnPlugin*>(&plugin)
            && (isInspectorEffect(plugin) || static_cast<bool>(plugin.state.getProperty(inspectorEQProperty, false)));
    }

    void useBusSettings(bool apply)
    {
        const auto target = resolveInspectorChannel();
        auto* list = target.plugins;
        auto volume = target.fader;
        if (!editingStopped() || !list || !volume)
            return;
        if (!apply)
        {
            BusSettings settings { {}, te::volumeFaderPositionToDB(volume->volParam->getCurrentExplicitValue()),
                                   volume->panParam->getCurrentExplicitValue() };
            for (auto* plugin : *list)
                if (isBusSettingsPlugin(*plugin))
                    settings.processing.plugins.push_back(copyEffectSettings(*plugin));
            busSettings = std::move(settings);
        }
        else if (busSettings)
        {
            TrackSettingsApply item { target.track, &busSettings->processing, {}, {}, true };
            if (!applyPluginSettings(item, volume.get()))
                return;
            setMixerParameter(target, MixerStrip::gain, busSettings->volume);
            setMixerParameter(target, MixerStrip::balance, busSettings->pan * 100.0);
            edit->getUndoManager().beginNewTransaction();
        }
        updateControls();
    }
