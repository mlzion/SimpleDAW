// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include <juce_audio_devices/juce_audio_devices.h>

namespace simpleDaw::vmi
{
inline juce::MidiDeviceInfo resolvePort(const juce::Array<juce::MidiDeviceInfo>& devices,
                                       const juce::MidiDeviceInfo& selection)
{
    if (selection.identifier.isEmpty())
        return {};
    if (devices.contains(selection))
        return selection;

    // ALSA can assign a different identifier to a reconnected port.
    juce::MidiDeviceInfo match;
    for (const auto& device : devices)
        if (device.name == selection.name)
        {
            if (match.identifier.isNotEmpty())
                return {};
            match = device;
        }
    return match;
}
}
