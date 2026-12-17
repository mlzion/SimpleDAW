// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

#pragma once

#include <mutex>
#include <optional>

namespace audioRouting
{
enum class Bus { fx1 = 0, fx2 };
constexpr std::array buses { Bus::fx1, Bus::fx2 };
constexpr float silentSendDb = -100.0f;
constexpr float maxSendDb = 6.0f;
const ju::Identifier returnProperty { "simpleDawFxReturn" };
const ju::Identifier internalProperty { "simpleDawRoutingPlugin" };
constexpr auto directRole = 3;
constexpr auto returnRole = 4;
constexpr auto auditionRole = 5;
constexpr auto masterMuteRole = auditionRole + 3;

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
PluginType* routingPlugin(te::Track& track, int role)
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

// Each graph instance reads the same edit-local audition selection. Plugin
// creation can share it across duplicated tracks and graph rebuilds without
// writing audition state to the project. Processing reads an atomic selection.
class BusSoloGate final : public te::Plugin
{
public:
    static constexpr auto xmlTypeName = "simpleDawBusSoloGate";

    explicit BusSoloGate(te::PluginCreationInfo info)
        : Plugin(info), solo(sharedSelection(edit)),
          bus(static_cast<int>(state.getProperty(internalProperty, auditionRole)) - auditionRole)
    {
    }

    ~BusSoloGate() override { notifyListenersOfDeletion(); }

    ju::String getName() const override { return "FX Bus Solo Gate"; }
    ju::String getSelectableDescription() override { return getName(); }
    ju::String getPluginType() override { return xmlTypeName; }
    int getNumOutputChannelsGivenInputs(int channels) override { return channels; }
    bool canBeAddedToClip() override { return false; }
    bool canBeAddedToRack() override { return false; }
    bool canBeAddedToMaster() override { return false; }
    bool canBeMoved() override { return false; }
    bool canBeDisabled() override { return false; }
    bool shouldMeasureCpuUsage() const noexcept override { return false; }

    void initialise(const te::PluginInitialisationInfo& info) override
    {
        initialiseWithoutStopping(info);
        gain.reset(info.sampleRate, 0.01);
        gain.setCurrentAndTargetValue(targetGain());
    }

    void initialiseWithoutStopping(const te::PluginInitialisationInfo&) override
    {
        auto* owner = getOwnerTrack();
        auto* output = owner ? te::getTrackOutput(*owner) : nullptr;
        // Leave track-to-track and submix inputs running. The gate on their
        // destination handles the direct output after its own sends.
        const bool isExit = output && !output->getDestinationTrack() && !owner->isPartOfSubmix();
        terminal.store(isExit, std::memory_order_relaxed);
    }

    void deinitialise() override {}
    void restorePluginStateFromValueTree(const ju::ValueTree&) override {}

    void applyToBuffer(const te::PluginRenderContext& context) override
    {
        if (!context.destBuffer || context.bufferNumSamples == 0)
            return;

        gain.setTargetValue(targetGain());
        if (!gain.isSmoothing() && gain.getCurrentValue() == 1.0f)
            return;

        auto block = ju::dsp::AudioBlock<float>(*context.destBuffer).getSubBlock(
            static_cast<size_t>(context.bufferStartSample), static_cast<size_t>(context.bufferNumSamples));
        block.multiplyBy(gain);
    }

    void select(bool enabled)
    {
        if (enabled)
            solo->store(bus);
        else
        {
            auto current = bus;
            solo->compare_exchange_strong(current, 0);
        }
    }

    bool isSelected() const { return solo->load() == bus; }

private:
    static std::shared_ptr<std::atomic<int>> sharedSelection(te::Edit& edit)
    {
        static std::mutex mutex;
        static std::map<te::Edit*, std::weak_ptr<std::atomic<int>>> selections;
        const std::scoped_lock lock(mutex);
        std::erase_if(selections, [](const auto& entry) { return entry.second.expired(); });
        auto& selection = selections[&edit];
        if (auto existing = selection.lock())
            return existing;
        auto created = std::make_shared<std::atomic<int>>(0);
        selection = created;
        return created;
    }

    float targetGain() const
    {
        // An actual project render must use the underlying mix.
        if (!terminal.load(std::memory_order_relaxed) || edit.isRendering())
            return 1.0f;
        const auto selected = solo->load();
        return selected == 0 || selected == bus ? 1.0f : 0.0f;
    }

    static_assert(std::atomic<int>::is_always_lock_free && std::atomic<bool>::is_always_lock_free);
    const std::shared_ptr<std::atomic<int>> solo;
    const int bus;
    std::atomic<bool> terminal { false };
    ju::SmoothedValue<float> gain;
};

inline bool prepareAuditionGate(te::Track& track, int role)
{
    return routingPlugin<BusSoloGate>(track, role)
        || track.pluginList.insertPlugin(pluginState(BusSoloGate::xmlTypeName, role), -1) != nullptr;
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

    if (!routingPlugin<te::VolumeAndPanPlugin>(track, directRole))
    {
        // Linear center gives unity independent of the edit's pan law.
        auto state = pluginState(te::VolumeAndPanPlugin::xmlTypeName, directRole);
        state.setProperty(te::IDs::panLaw, static_cast<int>(te::PanLawLinear), nullptr);
        state.setProperty(te::IDs::ignoreVca, true, nullptr);
        if (!track.pluginList.insertPlugin(state, -1))
            return false;
    }
    return prepareAuditionGate(track, auditionRole);
}

inline te::VolumeAndPanPlugin* masterMuteGate(te::Edit& edit)
{
    for (auto* plugin : edit.getMasterPluginList())
        if (static_cast<int>(plugin->state.getProperty(internalProperty, 0)) == masterMuteRole)
            return dynamic_cast<te::VolumeAndPanPlugin*>(plugin);
    return nullptr;
}

inline bool prepare(te::Edit& edit)
{
    if (!masterMuteGate(edit))
    {
        auto state = pluginState(te::VolumeAndPanPlugin::xmlTypeName, masterMuteRole);
        state.setProperty(te::IDs::panLaw, static_cast<int>(te::PanLawLinear), nullptr);
        state.setProperty(te::IDs::ignoreVca, true, nullptr);
        if (!edit.getMasterPluginList().insertPlugin(state, -1))
            return false;
    }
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

    for (auto bus : buses)
        if (auto* track = returnTrack(edit, bus); !track || !prepareAuditionGate(*track, auditionRole + busRole(bus)))
            return false;
    for (auto* track : te::getTracksOfType<te::FolderTrack>(edit, true))
        if (track->isSubmixFolder() && !prepareAuditionGate(*track, auditionRole))
            return false;
    for (auto* track : arrangementTracks(edit))
        if (!prepareSource(*track))
            return false;
    return true;
}

inline bool setBusSolo(te::Edit& edit, Bus bus, bool enabled)
{
    if (auto* track = returnTrack(edit, bus))
        if (auto* gate = routingPlugin<BusSoloGate>(*track, auditionRole + busRole(bus)))
        {
            gate->select(enabled);
            return true;
        }
    return false;
}

inline std::optional<bool> busSoloValue(te::Edit& edit, Bus bus)
{
    if (auto* track = returnTrack(edit, bus))
        if (auto* gate = routingPlugin<BusSoloGate>(*track, auditionRole + busRole(bus)))
            return gate->isSelected();
    return std::nullopt;
}

inline bool isBusSoloed(te::Edit& edit, Bus bus)
{
    return busSoloValue(edit, bus).value_or(false);
}

inline std::optional<float> sendLevel(te::AudioTrack& track, Bus bus)
{
    if (auto* send = routingPlugin<te::AuxSendPlugin>(track, busRole(bus)))
        return te::volumeFaderPositionToDB(send->gain->getCurrentExplicitValue());
    return std::nullopt;
}

inline std::optional<bool> masterSend(te::AudioTrack& track)
{
    if (auto* gate = routingPlugin<te::VolumeAndPanPlugin>(track, directRole))
        return gate->getSliderPos() > 0.0f;
    return std::nullopt;
}

inline bool setSendLevel(te::AudioTrack& track, Bus bus, float db)
{
    if (auto* send = routingPlugin<te::AuxSendPlugin>(track, busRole(bus)))
    {
        send->setGainDb(ju::jlimit(silentSendDb, maxSendDb, db));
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
