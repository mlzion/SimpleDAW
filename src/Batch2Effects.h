// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

#pragma once

namespace batch2
{
inline const ju::Identifier threshold { "threshold" }, release { "release" },
    attack { "attack" }, ratio { "ratio" };

class Equaliser final : public te::EqualiserPlugin
{
public:
    static constexpr auto xmlTypeName = "simpleDawParametricEQ";
    static const char* getPluginName() { return "Parametric EQ"; }

    explicit Equaliser(te::PluginCreationInfo info) : EqualiserPlugin(info)
    {
        useSimpleDawInsertPath();
        const auto setDefault = [&](auto& value, const auto& property, float initial) {
            value.referTo(state, property, getUndoManager(), initial);
        };
        setDefault(loFreqValue, te::IDs::loFreq, 100);
        setDefault(midFreqValue1, te::IDs::midFreq1, 400);
        setDefault(midFreqValue2, te::IDs::midFreq2, 2500);
        setDefault(hiFreqValue, te::IDs::hiFreq, 8000);
        setDefault(loQValue, te::IDs::loQ, 0.7f);
        setDefault(midQValue1, te::IDs::midQ1, 0.7f);
        setDefault(midQValue2, te::IDs::midQ2, 0.7f);
        setDefault(hiQValue, te::IDs::hiQ, 0.7f);
        for (auto parameter : getAutomatableParameters())
            parameter->updateFromAttachedValue();
    }

    ju::String getName() const override { return getPluginName(); }
    ju::String getPluginType() override { return xmlTypeName; }
};

template<bool isGate>
class Dynamics final : public te::Plugin
{
public:
    static constexpr auto xmlTypeName = isGate ? "simpleDawNoiseGate" : "simpleDawLimiter";
    static const char* getPluginName() { return isGate ? "Noise Gate" : "Limiter"; }

    explicit Dynamics(te::PluginCreationInfo info) : Plugin(info)
    {
        thresholdDb = { *this, threshold.toString(), threshold, "Threshold", isGate ? -48.0f : -1.0f, { isGate ? -80.0f : -24.0f, 0.0f } };
        releaseMs = { *this, release.toString(), release, "Release", isGate ? 120.0f : 100.0f, { isGate ? 5.0f : 10.0f, isGate ? 1000.0f : 500.0f } };
        if constexpr (isGate)
        {
            attackMs = { *this, attack.toString(), attack, "Attack", 2.0f, { 0.1f, 100.0f } };
            expansion = { *this, ratio.toString(), ratio, "Ratio", 10.0f, { 1.0f, 20.0f } };
        }
    }

    ~Dynamics() override
    {
        notifyListenersOfDeletion();
        thresholdDb.reset();
        releaseMs.reset();
        if constexpr (isGate)
        {
            attackMs.reset();
            expansion.reset();
        }
    }

    ju::String getName() const override { return getPluginName(); }
    ju::String getPluginType() override { return xmlTypeName; }
    ju::String getSelectableDescription() override { return getName(); }
    int getNumOutputChannelsGivenInputs(int channels) override { return std::min(channels, 2); }

    void initialise(const te::PluginInitialisationInfo& info) override
    {
        configured.fill(std::numeric_limits<float>::quiet_NaN());
        updateProcessor();
        processor.prepare({ info.sampleRate, static_cast<ju::uint32>(info.blockSizeSamples), 2 });
    }

    void deinitialise() override {}
    void reset() override { processor.reset(); }

    void restorePluginStateFromValueTree(const ju::ValueTree& saved) override
    {
        thresholdDb.setFromValueTree(saved);
        releaseMs.setFromValueTree(saved);
        if constexpr (isGate)
        {
            attackMs.setFromValueTree(saved);
            expansion.setFromValueTree(saved);
        }
    }

    void applyToBuffer(const te::PluginRenderContext& context) override
    {
        if (!context.destBuffer || context.bufferNumSamples == 0)
            return;
        updateProcessor();
        const ju::ScopedNoDenormals noDenormals;
        ju::dsp::AudioBlock<float> block(*context.destBuffer);
        const auto channels = std::min<size_t>(2, block.getNumChannels());
        if (channels == 0)
            return;
        auto samples = block.getSubsetChannelBlock(0, channels).getSubBlock(
            static_cast<size_t>(context.bufferStartSample), static_cast<size_t>(context.bufferNumSamples));
        const auto observe = !context.isRendering && simpleDawMeter.active.load(std::memory_order_relaxed);
        float minimumGain = 1.0f;
        if constexpr (isGate)
        {
            for (size_t channel = 0; channel < channels; ++channel)
            {
                auto* data = samples.getChannelPointer(channel);
                for (size_t i = 0; i < samples.getNumSamples(); ++i)
                {
                    const auto input = data[i];
                    const auto output = processor.processSample(static_cast<int>(channel), input);
                    if (observe && std::abs(input) > 1.0e-9f)
                        minimumGain = std::min(minimumGain, std::abs(output / input));
                    data[i] = output;
                }
            }
        }
        else
            processor.process(ju::dsp::ProcessContextReplacing<float>(samples), observe ? &minimumGain : nullptr);

        if (observe)
            SimpleDawMeter::publish(simpleDawMeter.reduction, -ju::Decibels::gainToDecibels(minimumGain, -100.0f));
    }

private:
    void updateProcessor()
    {
        const auto update = [&](size_t index, float value, auto setter) {
            if (configured[index] != value)
            {
                (processor.*setter)(value);
                configured[index] = value;
            }
        };
        using Processor = std::conditional_t<isGate, ju::dsp::NoiseGate<float>, ju::dsp::Limiter<float>>;
        update(0, thresholdDb.getCurrentValue(), &Processor::setThreshold);
        update(1, releaseMs.getCurrentValue(), &Processor::setRelease);
        if constexpr (isGate)
        {
            update(2, attackMs.getCurrentValue(), &Processor::setAttack);
            update(3, expansion.getCurrentValue(), &Processor::setRatio);
        }
    }

    te::ParameterWithStateValue thresholdDb, releaseMs, attackMs, expansion;
    std::conditional_t<isGate, ju::dsp::NoiseGate<float>, ju::dsp::Limiter<float>> processor;
    std::array<float, 4> configured {};
};

using Limiter = Dynamics<false>;
using NoiseGate = Dynamics<true>;
}
