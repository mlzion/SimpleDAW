// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>

namespace simpledaw::fourOsc
{
enum class Waveform { sine, triangle, saw, square };
enum class Destination { pitch, pulseWidth, amplitude, pan, cutoff };
enum class WheelAssignment { neither, first, second, both };

struct Route
{
    bool enabled = false;
    Waveform waveform = Waveform::sine;
    Destination destination = Destination::pitch;
    unsigned oscillatorMask = 0x0f;
};

using Routes = std::array<Route, 2>;

// One state property represents the complete pair of routes. A ValueTree
// property update can publish both routes to the audio thread in one store.
constexpr uint32_t encodeRoutes(const Routes& routes)
{
    uint32_t encoded = 0;
    for (unsigned i = 0; i < routes.size(); ++i)
    {
        const auto& route = routes[i];
        const auto value = unsigned(route.enabled)
            | (unsigned(route.waveform) << 1)
            | (unsigned(route.destination) << 3)
            | ((route.oscillatorMask & 0x0f) << 6);
        encoded |= value << (10 * i);
    }
    return encoded;
}

constexpr Routes decodeRoutes(uint32_t encoded)
{
    Routes routes;
    for (unsigned i = 0; i < routes.size(); ++i)
    {
        const auto value = encoded >> (10 * i);
        const auto destination = (value >> 3) & 7;
        routes[i] = { (value & 1) != 0 && destination <= 4,
                      Waveform((value >> 1) & 3),
                      Destination(std::min(destination, 4u)),
                      (value >> 6) & 0x0f };
    }
    return routes;
}

struct OscillatorModulation
{
    float cents = 0.0f;
    float width = 0.0f;
    float amplitude = 0.0f;
    float pan = 0.0f;
};

struct Modulation
{
    std::array<OscillatorModulation, 4> oscillators {};
    float cutoffOctaves = 0.0f;
};

inline float waveformAt(Waveform waveform, double phase)
{
    switch (waveform)
    {
        case Waveform::sine:     return float(std::sin(2.0 * std::numbers::pi * phase));
        case Waveform::triangle: return float(1.0 - 4.0 * std::abs(phase - 0.5));
        case Waveform::saw:      return float(2.0 * phase - 1.0);
        case Waveform::square:   return phase < 0.5 ? 1.0f : -1.0f;
    }
    return 0.0f;
}

class LfoClock
{
public:
    void reset() { phases = {}; }

    void advance(const std::array<float, 2>& rates, int frames, double sampleRate)
    {
        for (size_t i = 0; i < phases.size(); ++i)
        {
            phases[i] += frames * double(rates[i]) / sampleRate;
            phases[i] -= std::floor(phases[i]);
        }
    }

    Modulation evaluate(const Routes& routes, const std::array<float, 2>& depths,
                        WheelAssignment wheelAssignment, float wheel) const
    {
        Modulation result;
        for (unsigned i = 0; i < routes.size(); ++i)
        {
            const auto& route = routes[i];
            if (!route.enabled || depths[i] <= 0.0f
                || (route.destination != Destination::cutoff && route.oscillatorMask == 0))
                continue;

            const float sensitivity = (unsigned(wheelAssignment) & (1u << i)) != 0 ? wheel : 1.0f;
            if (sensitivity <= 0.0f)
                continue;

            const float value = waveformAt(route.waveform, phases[i]) * depths[i] * sensitivity;
            if (route.destination == Destination::cutoff)
            {
                result.cutoffOctaves += 4.0f * value;
                continue;
            }

            for (unsigned oscillator = 0; oscillator < result.oscillators.size(); ++oscillator)
            {
                if ((route.oscillatorMask & (1u << oscillator)) == 0)
                    continue;
                auto& target = result.oscillators[oscillator];
                switch (route.destination)
                {
                    case Destination::pitch:      target.cents += 1200.0f * value; break;
                    case Destination::pulseWidth: target.width += 0.5f * value; break;
                    case Destination::amplitude:  target.amplitude += value; break;
                    case Destination::pan:        target.pan += value; break;
                    case Destination::cutoff:     break;
                }
            }
        }
        return result;
    }

private:
    std::array<double, 2> phases {};
};
}
