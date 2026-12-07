// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

#include "FourOscModulation.h"
#include <iostream>

using namespace simpledaw::fourOsc;

int main()
{
    bool passed = true;
    const auto check = [&passed](bool result, const char* message)
    {
        if (!result)
            std::cerr << message << '\n';
        passed &= result;
    };

    LfoClock clock;
    const Routes routes {{
        {true, Waveform::square, Destination::pitch, 0b0011},
        {true, Waveform::saw, Destination::pitch, 0b0110}
    }};
    const auto decoded = decodeRoutes(encodeRoutes(routes));
    check(encodeRoutes(decoded) == encodeRoutes(routes), "routes survive the state codec");
    const auto mod = clock.evaluate(decoded, {1.0f, 1.0f}, WheelAssignment::neither, 0.0f);
    check(mod.oscillators[0].cents == 1200.0f && mod.oscillators[1].cents == 0.0f
          && mod.oscillators[2].cents == -1200.0f && mod.oscillators[3].cents == 0.0f,
          "independent oscillator masks and cancellation");
    const Routes swapped {routes[1], routes[0]};
    const auto reversed = clock.evaluate(swapped, {1.0f, 1.0f}, WheelAssignment::neither, 0.0f);
    for (size_t i = 0; i < mod.oscillators.size(); ++i)
        check(mod.oscillators[i].cents == reversed.oscillators[i].cents, "routing order independence");

    const auto wheel = clock.evaluate(routes, {1.0f, 1.0f}, WheelAssignment::first, 0.0f);
    check(wheel.oscillators[0].cents == 0.0f && wheel.oscillators[1].cents == -1200.0f,
          "assigned LFO starts at zero without changing the unassigned LFO");
    const auto halfWheel = clock.evaluate(routes, {1.0f, 1.0f}, WheelAssignment::both, 0.5f);
    check(halfWheel.oscillators[0].cents == 600.0f && halfWheel.oscillators[2].cents == -600.0f,
          "CC1 scales either source equally");

    struct DestinationCase
    {
        Destination destination;
        float OscillatorModulation::*field;
        float maximum;
    };
    constexpr DestinationCase cases[] {
        {Destination::pulseWidth, &OscillatorModulation::width, 0.5f},
        {Destination::amplitude, &OscillatorModulation::amplitude, 1.0f},
        {Destination::pan, &OscillatorModulation::pan, 1.0f}
    };
    for (const auto& probe : cases)
    {
        const Routes overlapping {{
            {true, Waveform::square, probe.destination, 3},
            {true, Waveform::square, probe.destination, 6}
        }};
        const auto sum = clock.evaluate(overlapping, {1.0f, 0.5f}, WheelAssignment::neither, 0.0f);
        check(sum.oscillators[0].*probe.field == probe.maximum
              && sum.oscillators[1].*probe.field == 1.5f * probe.maximum
              && sum.oscillators[2].*probe.field == 0.5f * probe.maximum
              && sum.oscillators[3].*probe.field == 0.0f,
              "each destination sums before the voice applies its physical limit");
    }

    const Routes cutoff {{
        {true, Waveform::square, Destination::cutoff, 0},
        {false, Waveform::sine, Destination::cutoff, 0}
    }};
    check(clock.evaluate(cutoff, {1.0f, 1.0f}, WheelAssignment::neither, 0.0f).cutoffOctaves == 4.0f,
          "cutoff ignores the oscillator mask");
    clock.advance({2.0f, 4.0f}, 12000, 48000.0);
    check(clock.evaluate(cutoff, {1.0f, 1.0f}, WheelAssignment::neither, 0.0f).cutoffOctaves == -4.0f,
          "phase advances by sample count");
    LfoClock divided;
    for (int i = 0; i < 120; ++i)
        divided.advance({2.0f, 4.0f}, 100, 48000.0);
    const Routes smooth {{
        {true, Waveform::sine, Destination::cutoff, 0},
        {true, Waveform::triangle, Destination::cutoff, 0}
    }};
    check(std::abs(clock.evaluate(smooth, {1.0f, 1.0f}, WheelAssignment::neither, 0.0f).cutoffOctaves
          - divided.evaluate(smooth, {1.0f, 1.0f}, WheelAssignment::neither, 0.0f).cutoffOctaves) < 1.0e-5f,
          "phase remains coherent across callback partitions");
    clock.reset();
    check(clock.evaluate(cutoff, {1.0f, 1.0f}, WheelAssignment::neither, 0.0f).cutoffOctaves == 4.0f,
          "clock reset restores initial phase");

    return passed ? 0 : 1;
}
