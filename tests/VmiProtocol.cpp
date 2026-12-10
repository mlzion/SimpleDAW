// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

#include "VmiProtocol.h"
#include <iostream>

using namespace simpleDaw::vmi;

int main()
{
    int failures = 0;
    const auto check = [&](bool passed, const char* description) {
        if (!passed)
        {
            std::cerr << description << '\n';
            ++failures;
        }
    };

    constexpr std::array starts { 0, 12, 24, 36, 40 };
    constexpr std::array counts { 12, 12, 12, 4, 4 };
    for (int channel = 1; channel <= 16; ++channel)
        for (int cc = 0; cc <= 127; ++cc)
        {
            const auto press = decode(channel, cc, 127);
            const auto release = decode(channel, cc, 0);
            const bool mixer = channel <= 5 && cc / 10 < counts[channel - 1] && cc % 10 < 2;
            const bool transport = channel == 6 && (cc <= 2 || cc == 5);
            check(press.has_value() == (mixer || transport), "Press address validity");
            check(release.has_value() == (mixer || (channel == 6 && cc == 5)), "Release address validity");
            if (mixer && press)
            {
                const auto control = cc % 10 == 0 ? Control::volume : Control::pan;
                check(press->mixerSlot == starts[channel - 1] + cc / 10 && press->control == control,
                      "Mixer destination and control");
                const auto address = mixerAddress(press->mixerSlot, control);
                check(address.channel == channel && address.cc == cc, "Feedback address matches command");
            }
        }
    const auto checkTransport = [&](int cc, int value, Control control) {
        const auto command = decode(6, cc, value);
        check(command && command->control == control && command->value == value && command->mixerSlot == -1,
              "Transport command");
    };
    checkTransport(0, 127, Control::play);
    checkTransport(1, 127, Control::stop);
    checkTransport(2, 127, Control::record);
    checkTransport(5, 0, Control::recordingMode);
    checkTransport(5, 127, Control::recordingMode);
    for (int value = 1; value < 127; ++value)
    {
        check(!decode(6, 5, value), "Reject intermediate recording mode values");
        for (int cc = 0; cc <= 2; ++cc)
            check(!decode(6, cc, value), "Reject intermediate button values");
    }
    check(!decode(0, 0, 127) && !decode(17, 0, 127) && !decode(1, -1, 127)
        && !decode(1, 0, -1) && !decode(1, 0, 128), "Reject out-of-range input");

    check(volumeFromMidi(0) == -60 && volumeFromMidi(127) == 6
        && std::abs(volumeFromMidi(64) + 12) < 0.25, "Volume range and midpoint");
    check(panFromMidi(0) == -1 && panFromMidi(64) == 0 && panFromMidi(127) == 1, "Pan endpoints and exact centre");
    check(volumeToMidi(-100) == 0 && volumeToMidi(12) == 127
        && panToMidi(-2) == 0 && panToMidi(2) == 127, "Feedback clamps out-of-range values");
    for (int value = 0; value <= 127; ++value)
    {
        check(volumeToMidi(volumeFromMidi(value)) == value, "Volume round trip");
        check(panToMidi(panFromMidi(value)) == value, "Pan round trip");
        if (value > 0)
        {
            check(volumeFromMidi(value) > volumeFromMidi(value - 1), "Volume is strictly increasing");
            check(panFromMidi(value) > panFromMidi(value - 1), "Pan is strictly increasing");
        }
    }

    Feedback feedback;
    const Address volume { 1, 0 }, pan { 1, 1 }, play { 6, 0 };
    check(feedback.update(volume, 10, 44), "Send initial value");
    check(!feedback.update(volume, 10, 44), "Suppress duplicate value");
    check(feedback.update(pan, 10, 44) && feedback.update(play, 0, 0), "Track addresses independently");
    check(feedback.update(volume, 10, 45), "Send changed value");
    check(feedback.update(volume, 11, 45), "Refresh same value after reorder");
    check(!feedback.update(volume, 11, 45), "Suppress duplicates after reorder");
    feedback.forget(volume);
    check(feedback.update(volume, 11, 45), "Refresh destination that reappears");
    feedback.reset();
    check(feedback.update(volume, 11, 45) && feedback.update(play, 0, 0), "Refresh after project open or reconnect");

    return failures != 0;
}
