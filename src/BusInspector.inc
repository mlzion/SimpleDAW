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

    te::AudioTrack* inspectorChannelTrack() const
    {
        if (!panels.mixerOpen)
            return inspectorContext == EditingArea::tracks ? actionTrack() : nullptr;
        const auto bus = selectedFxBus();
        return edit && bus ? audioRouting::returnTrack(*edit, *bus) : nullptr;
    }

    te::PluginList* inspectorChannelPlugins() const
    {
        if (auto* track = inspectorChannelTrack())
            return &track->pluginList;
        return edit && panels.mixerOpen && !selectedFxBus() ? &edit->getMasterPluginList() : nullptr;
    }

    te::VolumeAndPanPlugin::Ptr inspectorChannelVolume() const
    {
        if (auto* track = inspectorChannelTrack())
            return audioRouting::fader(*track);
        if (edit && panels.mixerOpen && !selectedFxBus())
            return edit->getMasterVolumePlugin();
        return {};
    }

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
        inspectorEffectID = {};
        resized();
        updateControls();
    }

    bool inspectorBusMuted() const
    {
        if (auto* track = inspectorChannelTrack())
            return track->isMuted(false);
        if (edit && !selectedFxBus())
            if (auto* gate = audioRouting::masterMuteGate(*edit))
                return gate->getSliderPos() == 0.0f;
        return false;
    }

    void toggleInspectorBusMute()
    {
        if (!mixerLive())
            return;
        auto& history = edit->getUndoManager();
        history.beginNewTransaction("Mute bus");
        const bool mute = !inspectorBusMuted();
        if (auto* track = inspectorChannelTrack())
            track->state.setProperty(te::IDs::mute, mute, &history);
        else if (!selectedFxBus())
            if (auto* gate = audioRouting::masterMuteGate(*edit))
                gate->setSliderPos(mute ? 0.0f : te::decibelsToVolumeFaderPosition(0.0f));
        history.beginNewTransaction();
        updateControls();
    }

    void toggleInspectorBusSolo()
    {
        if (const auto bus = selectedFxBus(); bus && mixerLive())
        {
            audioRouting::setBusSolo(*edit, *bus, !audioRouting::isBusSoloed(*edit, *bus));
            updateControls();
        }
    }

    static bool isBusSettingsPlugin(te::Plugin& plugin)
    {
        return !audioRouting::isInternal(plugin) && !dynamic_cast<te::AuxSendPlugin*>(&plugin)
            && !dynamic_cast<te::AuxReturnPlugin*>(&plugin)
            && (isInspectorEffect(plugin) || static_cast<bool>(plugin.state.getProperty(inspectorEQProperty, false)));
    }

    void useBusSettings(bool apply)
    {
        auto* list = inspectorChannelPlugins();
        auto volume = inspectorChannelVolume();
        if (!editingStopped() || !list || !volume)
            return;
        if (!apply)
        {
            BusSettings settings { {}, volume->getVolumeDb(), volume->getPan() };
            for (auto* plugin : *list)
                if (isBusSettingsPlugin(*plugin))
                    settings.processing.plugins.push_back(copyEffectSettings(*plugin));
            busSettings = std::move(settings);
        }
        else if (busSettings)
        {
            TrackSettingsApply item { inspectorChannelTrack(), &busSettings->processing, {}, {}, true };
            if (!prepareTrackPlugins(item))
                return report("Bus settings are incompatible with the selected bus");
            auto& history = edit->getUndoManager();
            history.beginNewTransaction("Apply bus settings");
            for (auto* plugin : list->getPlugins())
                if (isBusSettingsPlugin(*plugin))
                    plugin->removeFromParent();
            int index = audioInsertIndex(*list, volume.get());
            for (const auto& plugin : item.plugins)
                if (!list->insertPlugin(plugin->state, index++))
                {
                    history.undoCurrentTransactionOnly();
                    return report("Could not apply bus settings");
                }
            updateInspectorAutomationReferences(item);
            volume->setVolumeDb(busSettings->volume);
            volume->setPan(busSettings->pan);
            history.beginNewTransaction();
        }
        updateControls();
    }
