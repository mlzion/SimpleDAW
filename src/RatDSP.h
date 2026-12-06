// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include <numbers>
#include <optional>

#include "third_party/rat/MouseDriveWDF.h"

namespace libraryFx
{
class RatProcessor
{
public:
    using Block = ju::dsp::AudioBlock<float>;
    using Values = std::array<float, 10>;

    void prepare(const ju::dsp::ProcessSpec& spec, const Values& initial)
    {
        const ju::ScopedNoDenormals noDenormals;
        oversampling.initProcessing(spec.maximumBlockSize);
        circuitRate = 2 * spec.sampleRate;
        dcCoefficient = static_cast<float>(1 - std::exp(-2 * std::numbers::pi * 15 / circuitRate));

        const auto settleSamples = static_cast<int>(.7 * circuitRate);
        for (auto& slot : channels)
        {
            auto& channel = slot.emplace();
            channel.circuit.prepare(circuitRate);
            channel.drive.reset(circuitRate, .025);
            channel.filter.reset(circuitRate, .025);
            channel.drive.setCurrentAndTargetValue(initial[0] / 10);
            channel.filter.setCurrentAndTargetValue(initial[1] / 10);
            // Settle the modeled 4.5 V bias before entering the callback.
            updateControls(channel);
            for (int i = 0; i < settleSamples; ++i)
                processSample(channel, 0);
            channel.dcLow = channel.filtered;
        }
        volume.reset(spec.sampleRate, .025);
        volume.setCurrentAndTargetValue(outputGain(initial[2]));
        reset();
    }

    void reset() noexcept
    {
        // Clear oversampling history and retain the settled analog circuit state.
        oversampling.reset();
    }

    float latency() const noexcept { return oversampling.getLatencyInSamples(); }

    void process(Block block, const Values& settings) noexcept
    {
        auto up = oversampling.processSamplesUp(block);
        for (size_t i = 0; i < up.getNumChannels(); ++i)
        {
            auto& channel = *channels[i];
            channel.drive.setTargetValue(settings[0] / 10);
            channel.filter.setTargetValue(settings[1] / 10);
            auto* samples = up.getChannelPointer(i);
            for (size_t frame = 0; frame < up.getNumSamples(); ++frame)
            {
                updateControls(channel);
                samples[frame] = processSample(channel, samples[frame]);
            }
        }

        oversampling.processSamplesDown(block);
        volume.setTargetValue(outputGain(settings[2]));
        if (!volume.isSmoothing())
            block.multiplyBy(volume.getCurrentValue());
        else
            for (size_t frame = 0; frame < block.getNumSamples(); ++frame)
            {
                const auto gain = volume.getNextValue();
                for (size_t ch = 0; ch < block.getNumChannels(); ++ch)
                    block.getChannelPointer(ch)[frame] *= gain;
            }
    }

private:
    struct Channel
    {
        ratCircuit::MouseDriveWDF circuit;
        ju::SmoothedValue<float> drive, filter;
        float lastDrive = -1, lastFilter = -1;
        float filterCoefficient = 0, filtered = 0, dcLow = 0;
    };

    static float outputGain(float db) noexcept
    {
        return ju::Decibels::decibelsToGain(db - 12.f);
    }

    void updateControls(Channel& channel) const noexcept
    {
        const auto drive = channel.drive.getNextValue();
        const auto filter = channel.filter.getNextValue();
        if (drive != channel.lastDrive)
        {
            const auto square = drive * drive;
            channel.circuit.Rd_C4.setResistanceValue(
                1.f + ratCircuit::MouseDriveWDF::Rdistortion * square * square * drive);
            channel.lastDrive = drive;
        }
        if (filter != channel.lastFilter)
        {
            const auto resistance = 1500.f + 100000.f * filter;
            channel.filterCoefficient = static_cast<float>(1 - std::exp(-1 / (resistance * 3.3e-9 * circuitRate)));
            channel.lastFilter = filter;
        }
    }

    float processSample(Channel& channel, float input) const noexcept
    {
        channel.filtered += channel.filterCoefficient * (channel.circuit.process(input) - channel.filtered);
        channel.dcLow += dcCoefficient * (channel.filtered - channel.dcLow);
        return channel.filtered - channel.dcLow;
    }

    ju::dsp::Oversampling<float> oversampling { 2, 1,
        ju::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true };
    std::array<std::optional<Channel>, 2> channels;
    ju::SmoothedValue<float> volume;
    double circuitRate = 88200;
    float dcCoefficient = 0;
};
}
