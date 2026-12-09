// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

#pragma once

namespace audioRouting
{
enum class Bus { fx1 = 0, fx2 };
constexpr std::array buses { Bus::fx1, Bus::fx2 };
const ju::Identifier returnProperty { "simpleDawFxReturn" };
const ju::Identifier internalProperty { "simpleDawRoutingPlugin" };
constexpr auto directRole = 3;
constexpr auto returnRole = 4;

inline int busRole(Bus bus) { return static_cast<int>(bus) + 1; }

inline bool isReturn(const te::AudioTrack& track)
{
    return track.state.hasProperty(returnProperty);
}

inline bool isInternal(const te::Plugin& plugin)
{
    return plugin.state.hasProperty(internalProperty);
}

inline ju::Array<te::AudioTrack*> arrangementTracks(te::Edit& edit)
{
    auto tracks = te::getAudioTracks(edit);
    tracks.removeIf([](auto* track) { return isReturn(*track); });
    return tracks;
}

inline te::VolumeAndPanPlugin* fader(te::AudioTrack& track)
{
    const auto volumes = track.pluginList.getPluginsOfType<te::VolumeAndPanPlugin>();
    for (int index = volumes.size(); --index >= 0;)
        if (!isInternal(*volumes[index]))
            return volumes[index];
    return nullptr;
}

template<typename PluginType>
PluginType* routingPlugin(te::AudioTrack& track, int role)
{
    for (auto* plugin : track.pluginList)
        if (static_cast<int>(plugin->state.getProperty(internalProperty, 0)) == role)
            return dynamic_cast<PluginType*>(plugin);
    return nullptr;
}

inline te::AudioTrack* returnTrack(te::Edit& edit, Bus bus)
{
    for (auto* track : te::getAudioTracks(edit))
        if (static_cast<int>(track->state.getProperty(returnProperty, 0)) == busRole(bus))
            return track;
    return nullptr;
}

inline ju::ValueTree pluginState(const char* type, int role)
{
    ju::ValueTree state(te::IDs::PLUGIN);
    state.setProperty(te::IDs::type, type, nullptr);
    state.setProperty(internalProperty, role, nullptr);
    return state;
}

inline bool prepareSource(te::AudioTrack& track)
{
    if (isReturn(track) || drumMaster::isLane(track))
        return true;

    for (auto bus : buses)
    {
        if (routingPlugin<te::AuxSendPlugin>(track, busRole(bus)))
            continue;
        auto* destination = returnTrack(track.edit, bus);
        auto* input = destination ? routingPlugin<te::AuxReturnPlugin>(*destination, returnRole) : nullptr;
        if (!input)
            return false;
        auto state = pluginState(te::AuxSendPlugin::xmlTypeName, busRole(bus));
        state.setProperty(te::IDs::busNum, input->busNumber.get(), nullptr);
        state.setProperty(te::IDs::auxSendSliderPos, 0.0f, nullptr);
        auto* gate = routingPlugin<te::VolumeAndPanPlugin>(track, directRole);
        if (!track.pluginList.insertPlugin(state, gate ? track.pluginList.indexOf(gate) : -1))
            return false;
    }

    if (routingPlugin<te::VolumeAndPanPlugin>(track, directRole))
        return true;

    // Explicit linear center gives unity on both channels independent of the
    // edit's pan law. Fader position zero is native exact zero gain.
    auto state = pluginState(te::VolumeAndPanPlugin::xmlTypeName, directRole);
    state.setProperty(te::IDs::panLaw, static_cast<int>(te::PanLawLinear), nullptr);
    state.setProperty(te::IDs::ignoreVca, true, nullptr);
    return track.pluginList.insertPlugin(state, -1) != nullptr;
}

inline bool prepare(te::Edit& edit)
{
    std::set<int> occupied;
    for (auto plugin : te::getAllPlugins(edit, true))
    {
        if (auto* send = dynamic_cast<te::AuxSendPlugin*>(plugin))
            occupied.insert(send->busNumber.get());
        if (auto* input = dynamic_cast<te::AuxReturnPlugin*>(plugin))
            occupied.insert(input->busNumber.get());
    }

    for (auto bus : buses)
    {
        if (returnTrack(edit, bus))
            continue;

        int number = 0;
        while (occupied.contains(number) || edit.getAuxBusName(number).isNotEmpty())
            ++number;
        occupied.insert(number);

        auto track = edit.insertNewAudioTrack(te::TrackInsertPoint::getEndOfTracks(edit), nullptr);
        if (!track)
            return false;
        track->state.setProperty(returnProperty, busRole(bus), nullptr);
        const auto name = bus == Bus::fx1 ? "FX1" : "FX2";
        track->setName(name);
        // Native source solo filters the sends. Keep the returns audible so
        // those sends and any existing return tails reach the Master.
        track->setSoloIsolate(true);
        if (auto* volume = fader(*track))
            volume->setPanLaw(te::PanLawLinear);
        else
            return false;
        auto state = pluginState(te::AuxReturnPlugin::xmlTypeName, returnRole);
        state.setProperty(te::IDs::busNum, number, nullptr);
        if (!track->pluginList.insertPlugin(state, 0))
            return false;
        edit.setAuxBusName(number, name);
    }

    for (auto* track : arrangementTracks(edit))
        if (!prepareSource(*track))
            return false;
    return true;
}

inline bool setSendLevel(te::AudioTrack& track, Bus bus, float db)
{
    if (auto* send = routingPlugin<te::AuxSendPlugin>(track, busRole(bus)))
    {
        send->setGainDb(ju::jlimit(-100.0f, 6.0f, db));
        return true;
    }
    return false;
}

inline bool setMasterSend(te::AudioTrack& track, bool enabled)
{
    if (auto* gate = routingPlugin<te::VolumeAndPanPlugin>(track, directRole))
    {
        gate->setSliderPos(enabled ? te::decibelsToVolumeFaderPosition(0.0f) : 0.0f);
        return true;
    }
    return false;
}
}
