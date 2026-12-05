// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "CabinetIR.h"
#include "PlexiComparison.h"

namespace americanClean
{
using Block = ju::dsp::AudioBlock<float>;
using libraryFx::Parameter;
using libraryFx::Units;
inline constexpr std::array parameters {
    Parameter { "input", "Input", Units::db, -24, 12, 0 },
    Parameter { "drive", "Drive", Units::db, 0, 18, 4 },
    Parameter { "bass", "Bass", Units::percent, 0, 10, 5 },
    Parameter { "mid", "Mid", Units::percent, 0, 10, 4 },
    Parameter { "treble", "Treble", Units::percent, 0, 10, 6 },
    Parameter { "bright", "Bright", Units::percent, 0, 1, 0 },
    Parameter { "output", "Output", Units::db, -24, 12, -6 }
};
using Values = std::array<float, parameters.size()>;
inline constexpr std::array plexiParameters {
    Parameter { "input", "Input", Units::db, -24, 12, 0 },
    Parameter { "drive", "Gain", Units::db, 0, 30, 12 },
    Parameter { "bass", "Bass", Units::percent, 0, 10, 5 },
    Parameter { "mid", "Mid", Units::percent, 0, 10, 6 },
    Parameter { "treble", "Treble", Units::percent, 0, 10, 5 },
    Parameter { "presence", "Presence", Units::percent, 0, 10, 5 },
    Parameter { "output", "Output", Units::db, -24, 12, -6 }
};
inline constexpr auto plexiCabinet = "modelled_4x12_ceramic_cone";

class Core
{
public:
    void prepare(ju::dsp::ProcessSpec spec, int stages, const Values& values)
    {
        oversampling.reset();
        if (stages)
        {
            oversampling = std::make_unique<ju::dsp::Oversampling<float>>(spec.numChannels,
                static_cast<size_t>(stages), ju::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
            oversampling->initProcessing(spec.maximumBlockSize);
        }
        const auto rate = spec.sampleRate * (1 << stages);
        const auto coefficient = [rate](double hz) {
            return static_cast<float>(1.0 - std::exp(-2.0 * ju::MathConstants<double>::pi * hz / rate));
        };
        inputHP = coefficient(52);
        bassCorner = coefficient(175);
        trebleCorner = coefficient(1750);
        brightCorner = coefficient(2700);
        dcCorner = coefficient(11);
        attack = coefficient(22);
        recovery = coefficient(2.4);
        for (auto& parameter : smoothed)
            parameter.reset(rate, .02);
        last.fill(std::numeric_limits<float>::quiet_NaN());
        set(values);
        for (auto& parameter : smoothed)
            parameter.setCurrentAndTargetValue(parameter.getTargetValue());
        for (auto& channel : channels)
            channel = {};
    }

    float latency() const { return oversampling ? oversampling->getLatencyInSamples() : 0; }

    void process(Block block, const Values& values)
    {
        set(values);
        if (oversampling)
        {
            auto high = oversampling->processSamplesUp(block);
            run(high);
            oversampling->processSamplesDown(block);
        }
        else
            run(block);
    }

private:
    struct Channel
    {
        float inputLow = 0, bass = 0, top = 0, bright = 0, dc = 0, envelope = 0;
    };

    void set(const Values& values)
    {
        for (size_t i = 0; i < values.size(); ++i)
            if (last[i] != values[i])
            {
                smoothed[i].setTargetValue(i == 0 || i == 1 || i == 6
                    ? ju::Decibels::decibelsToGain(values[i]) : values[i]);
                last[i] = values[i];
            }
    }

    static float triode(float value)
    {
        const float knee = value >= 0 ? 1.45f : 1.9f;
        const float normal = value / knee;
        return value / std::sqrt(1.0f + normal * normal);
    }

    void run(Block block)
    {
        for (size_t i = 0; i < block.getNumSamples(); ++i)
        {
            const auto input = smoothed[0].getNextValue();
            const auto drive = smoothed[1].getNextValue();
            const auto bass = smoothed[2].getNextValue();
            const auto mid = smoothed[3].getNextValue();
            const auto treble = smoothed[4].getNextValue();
            const auto bright = smoothed[5].getNextValue();
            const auto output = smoothed[6].getNextValue();
            for (size_t channel = 0; channel < block.getNumChannels(); ++channel)
            {
                auto& c = channels[channel];
                auto& sample = block.getChannelPointer(channel)[i];
                c.inputLow += inputHP * (sample - c.inputLow);
                const auto highPassed = sample - c.inputLow;
                c.bright += brightCorner * (highPassed - c.bright);
                const auto voiced = highPassed + .42f * bright * (highPassed - c.bright);
                const auto preamp = triode(voiced * input * drive);
                c.bass += bassCorner * (preamp - c.bass);
                c.top += trebleCorner * (preamp - c.top);
                const auto tone = (.47f + bass * .106f) * c.bass
                    + (.28f + mid * .112f) * (c.top - c.bass)
                    + (.42f + treble * .12f) * (preamp - c.top);
                const auto level = std::abs(tone);
                c.envelope += (level > c.envelope ? attack : recovery) * (level - c.envelope);
                const auto power = 1.7f * triode(tone / (1.7f + .28f * c.envelope));
                c.dc += dcCorner * (power - c.dc);
                sample = (power - c.dc) * output;
            }
        }
    }

    std::unique_ptr<ju::dsp::Oversampling<float>> oversampling;
    std::array<ju::LinearSmoothedValue<float>, parameters.size()> smoothed;
    Values last = [] { Values v; v.fill(std::numeric_limits<float>::quiet_NaN()); return v; }();
    std::array<Channel, 2> channels;
    float inputHP{}, bassCorner{}, trebleCorner{}, brightCorner{}, dcCorner{}, attack{}, recovery{};
};

class Insert : public te::Plugin
{
public:
    static constexpr auto xmlTypeName = "simpleDawAmericanClean";
    static constexpr int stages = 1; // Fixed 2x, validated by the pilot probe.
    static const char* getPluginName() { return "American Clean"; }

    explicit Insert(te::PluginCreationInfo info, bool usePlexi = false) : Plugin(info)
    {
        if (usePlexi)
            plexi = std::make_unique<dspComparison::Plexi>();
        for (size_t i = 0; i < knobDefinitions().size(); ++i)
        {
            const auto& p = knobDefinitions()[i];
            values[i] = { *this, p.id, ju::Identifier(p.id), p.name, p.initial, { p.low, p.high } };
        }
        cabinetBypassed.store(static_cast<bool>(state.getProperty(cabinetIR::bypass, false)));
        useB.store(static_cast<bool>(state.getProperty(dspComparison::variant, false)));
    }

    ~Insert() override
    {
        notifyListenersOfDeletion();
        for (auto& value : values)
            value.reset();
    }

    const std::array<Parameter, parameters.size()>& knobDefinitions() const { return plexi ? plexiParameters : parameters; }
    const char* defaultCabinetId() const { return plexi ? plexiCabinet : cabinetIR::defaultCabinet; }
    ju::String cabinetId() const { return state.getProperty(cabinetIR::selection, defaultCabinetId()).toString(); }
    bool canCompare() const { return plexi != nullptr; }

    ju::String getName() const override { return getPluginName(); }
    ju::String getPluginType() override { return xmlTypeName; }
    ju::String getSelectableDescription() override { return getName(); }
    int getNumOutputChannelsGivenInputs(int channels) override { return std::min(channels, 2); }

    void initialise(const te::PluginInitialisationInfo& info) override
    {
        sampleRate = info.sampleRate;
        maxFrames = std::max(1, info.blockSizeSamples);
        const ju::dsp::ProcessSpec spec { sampleRate, static_cast<ju::uint32>(maxFrames), 2 };
        if (plexi)
            plexi->prepare(spec, currentValues(), useB.load());
        else
            core.prepare(spec, stages, currentValues());
        const auto id = cabinetId();
        cabinet.prepare(spec, id, cabinetIR::fileFor(edit, id), cabinetBypassed.load());
    }

    void deinitialise() override {}
    double getLatencySeconds() override { return (plexi ? plexi->latency() : core.latency()) / sampleRate; }

    void restorePluginStateFromValueTree(const ju::ValueTree& saved) override
    {
        for (auto& value : values)
            value.setFromValueTree(saved);
        for (const auto& property : { cabinetIR::selection, cabinetIR::name, cabinetIR::bypass, dspComparison::variant })
        {
            if (saved.hasProperty(property))
                state.setProperty(property, saved.getProperty(property), getUndoManager());
            else
                state.removeProperty(property, getUndoManager());
        }
    }

    void applyToBuffer(const te::PluginRenderContext& context) override
    {
        if (!context.destBuffer || context.bufferNumSamples <= 0 || context.destBuffer->getNumChannels() == 0)
            return;
        const ju::ScopedNoDenormals guard;
        auto view = Block(*context.destBuffer).getSubsetChannelBlock(0, std::min(2, context.destBuffer->getNumChannels()));
        const auto current = currentValues();
        for (int offset = 0; offset < context.bufferNumSamples; offset += maxFrames)
        {
            auto block = view.getSubBlock(static_cast<size_t>(context.bufferStartSample + offset),
                static_cast<size_t>(std::min(maxFrames, context.bufferNumSamples - offset)));
            if (plexi)
                plexi->process(block, current, useB.load(std::memory_order_relaxed));
            else
                core.process(block, current);
            cabinet.process(block, cabinetBypassed.load(std::memory_order_relaxed));
        }
    }

    void reloadCabinet()
    {
        const auto id = cabinetId();
        cabinet.request(id, cabinetIR::fileFor(edit, id));
    }

    bool missingCabinet() const { return cabinet.missing(); }
    bool loadingCabinet() const { return cabinet.loading(); }

private:
    void valueTreePropertyChanged(ju::ValueTree& tree, const ju::Identifier& property) override
    {
        if (tree == state)
        {
            if (property == cabinetIR::selection)
                reloadCabinet();
            if (property == dspComparison::variant)
                useB.store(static_cast<bool>(state.getProperty(property, false)), std::memory_order_relaxed);
            if (property == cabinetIR::bypass)
                cabinetBypassed.store(static_cast<bool>(state.getProperty(cabinetIR::bypass, false)));
        }
        Plugin::valueTreePropertyChanged(tree, property);
    }

    Values currentValues() const
    {
        Values result {};
        for (size_t i = 0; i < result.size(); ++i)
        {
            const auto v = values[i].getCurrentValue();
            const auto& knob = knobDefinitions()[i];
            result[i] = std::isfinite(v) ? ju::jlimit(knob.low, knob.high, v) : knob.initial;
        }
        return result;
    }

    std::array<te::ParameterWithStateValue, parameters.size()> values;
    Core core;
    std::unique_ptr<dspComparison::Plexi> plexi;
    std::atomic<bool> useB { false };
    cabinetIR::Processor cabinet;
    std::atomic<bool> cabinetBypassed { false };
    double sampleRate = 44100;
    int maxFrames = 1;
};
class BritishPlexi final : public Insert
{
public:
    static constexpr auto xmlTypeName = "simpleDawBritishPlexiComparison";
    static const char* getPluginName() { return "British Plexi"; }

    explicit BritishPlexi(te::PluginCreationInfo info) : Insert(info, true) {}
    ju::String getName() const override { return getPluginName(); }
    ju::String getPluginType() override { return xmlTypeName; }
};
}
