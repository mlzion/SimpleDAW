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

enum class Control
{
    volume, pan, mute, solo, arm, fx1Send, fx2Send, lowEQ, midEQ, highEQ,
    play, stop, record, pause, loop, recordingMode
};

constexpr std::array mixerControls { Control::volume, Control::pan, Control::mute, Control::solo,
    Control::arm, Control::fx1Send, Control::fx2Send, Control::lowEQ, Control::midEQ, Control::highEQ };
constexpr std::array transportControls { Control::play, Control::stop, Control::record,
    Control::pause, Control::loop, Control::recordingMode };

constexpr bool isStateValue(int value) { return value == 0 || value == 127; }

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
    return { firstChannel + groupIndex / 12, 10 * (groupIndex % 12) + static_cast<int>(control) };
}

constexpr std::optional<Command> decode(int channel, int cc, int value)
{
    if (channel < 1 || channel > transportChannel || cc < 0 || cc >= 120 || value < 0 || value > 127)
        return {};
    if (channel == transportChannel)
    {
        if (cc >= static_cast<int>(transportControls.size()))
            return {};
        const auto control = transportControls[cc];
        const bool absolute = control == Control::loop || control == Control::recordingMode;
        if (absolute ? isStateValue(value) : value == 127)
            return Command { control, value };
        return {};
    }

    constexpr std::array counts { 12, 12, 12, 4, buses };
    constexpr std::array starts { 0, 12, standardTracks, standardTracks + 12, standardTracks + drumLanes };
    const int block = cc / 10, offset = cc % 10;
    if (block >= counts[channel - 1])
        return {};
    const auto control = mixerControls[offset];
    if (control >= Control::mute && control <= Control::arm && !isStateValue(value))
        return {};
    return Command { control, value, starts[channel - 1] + block };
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

inline double sendSkew(double minimum, double maximum, double midpoint)
{
    return std::log(0.5) / std::log((midpoint - minimum) / (maximum - minimum));
}

inline double sendFromMidi(int value, double minimum, double maximum, double skew)
{
    return std::round(10 * (minimum + (maximum - minimum) * std::pow(value / 127.0, 1.0 / skew))) / 10;
}

inline int sendToMidi(double db, double minimum, double maximum, double skew)
{
    const auto normalized = std::clamp((db - minimum) / (maximum - minimum), 0.0, 1.0);
    return static_cast<int>(std::lround(127 * std::pow(normalized, skew)));
}

inline double eqFromMidi(int value, double minimum, double maximum)
{
    const auto db = panFromMidi(value) * (value < 64 ? -minimum : maximum);
    return std::round(10 * db) / 10;
}

inline int eqToMidi(double db, double minimum, double maximum)
{
    return panToMidi(db / (db < 0 ? -minimum : maximum));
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
