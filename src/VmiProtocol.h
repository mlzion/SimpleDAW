// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>

namespace simpleDaw::vmi
{
constexpr int standardTracks = 24, drumLanes = 16, buses = 4;
constexpr int mixerSlots = standardTracks + drumLanes + buses;
constexpr int transportChannel = 6;
constexpr double floorDb = -60, ceilingDb = 6, midpointDb = -12;

enum class Control { volume, pan, play, stop, record, recordingMode };

struct Address
{
    int channel, cc;
};

struct Command
{
    Control control;
    int value;
    int mixerSlot = -1;
};

constexpr Address mixerAddress(int slot, Control control)
{
    const int groupIndex = slot < standardTracks ? slot
                         : slot < standardTracks + drumLanes ? slot - standardTracks
                         : slot - standardTracks - drumLanes;
    const int firstChannel = slot < standardTracks ? 1 : slot < standardTracks + drumLanes ? 3 : 5;
    return { firstChannel + groupIndex / 12, 10 * (groupIndex % 12) + (control == Control::pan ? 1 : 0) };
}

constexpr std::optional<Command> decode(int channel, int cc, int value)
{
    if (channel < 1 || channel > transportChannel || cc < 0 || cc >= 120 || value < 0 || value > 127)
        return {};
    if (channel == transportChannel)
    {
        if (cc == 5 && (value == 0 || value == 127))
            return Command { Control::recordingMode, value };
        if (value == 127)
        {
            switch (cc)
            {
                case 0: return Command { Control::play, value };
                case 1: return Command { Control::stop, value };
                case 2: return Command { Control::record, value };
                default: break;
            }
        }
        return {};
    }

    constexpr std::array counts { 12, 12, 12, 4, buses };
    constexpr std::array starts { 0, 12, standardTracks, standardTracks + 12, standardTracks + drumLanes };
    const int block = cc / 10, offset = cc % 10;
    if (block >= counts[channel - 1] || offset > 1)
        return {};
    return Command { offset == 0 ? Control::volume : Control::pan, value, starts[channel - 1] + block };
}

inline const double volumeSkew = std::log(0.5) / std::log((midpointDb - floorDb) / (ceilingDb - floorDb));

inline float volumeFromMidi(int value)
{
    return static_cast<float>(floorDb + (ceilingDb - floorDb) * std::pow(value / 127.0, 1.0 / volumeSkew));
}

inline int volumeToMidi(double db)
{
    const auto normalized = std::clamp((db - floorDb) / (ceilingDb - floorDb), 0.0, 1.0);
    return static_cast<int>(std::lround(127 * std::pow(normalized, volumeSkew)));
}

inline float panFromMidi(int value)
{
    return static_cast<float>(value - 64) / (value < 64 ? 64 : 63);
}

inline int panToMidi(double pan)
{
    return static_cast<int>(std::lround(64 + std::clamp(pan, -1.0, 1.0) * (pan < 0 ? 64 : 63)));
}

class Feedback
{
public:
    bool update(Address address, std::uint64_t destination, int value)
    {
        auto& entry = cache[address.channel - 1][address.cc];
        if (entry.destination == destination && entry.value == value)
            return false;
        entry = { destination, value };
        return true;
    }

    void forget(Address address) { cache[address.channel - 1][address.cc] = {}; }
    void reset() { cache = {}; }

private:
    struct Entry
    {
        std::uint64_t destination = 0;
        int value = -1;
    };
    std::array<std::array<Entry, 120>, transportChannel> cache {};
};
}
