// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include <span>

#include "RatDSP.h"
#include "RetiredComparison.h"

namespace libraryFx
{
enum Kind { delay, chorus, boost, soft, mid, hard, fuzz, flanger, phaser, tremolo, vibrato, doubler, wah, rat, count };
enum class Units { db, hz, ms, percent, cents, q, dial, choice };
struct Parameter
{
    const char* id;
    const char* name;
    Units units;
    float low, high, initial;
};
struct Preset
{
    const char* id;
    const char* name;
    std::array<float, 10> values;
};
struct Definition
{
    const char* id;
    const char* name;
    std::span<const Parameter> parameters;
    std::array<Preset, 3> presets;
};

inline constexpr Parameter time { "time", "Time", Units::ms, 1, 2000, 250 },
    feedback { "feedback", "Feedback", Units::percent, 0, 95, 30 },
    rate { "rate", "Rate", Units::hz, .05f, 10, .8f },
    depth { "depth", "Depth", Units::percent, 0, 100, 25 },
    centre { "centreDelay", "Centre Delay", Units::ms, 1, 50, 15 },
    chorusFeedback { "feedback", "Feedback", Units::percent, -90, 90, 0 },
    boostGain { "gain", "Gain", Units::db, 0, 24, 0 },
    drive { "drive", "Drive", Units::db, 0, 24, 6 },
    hardDrive { "drive", "Drive", Units::db, 0, 36, 12 },
    fuzzDrive { "drive", "Drive", Units::db, 0, 36, 18 },
    tone { "tone", "Tone", Units::hz, 500, 12000, 5000 },
    level { "level", "Level", Units::db, -24, 12, 0 },
    midFrequency { "midFrequency", "Mid Frequency", Units::hz, 400, 1600, 800 },
    midBoost { "midBoost", "Mid Boost", Units::db, 0, 12, 6 },
    bias { "bias", "Bias", Units::percent, -100, 100, 0 },
    mix { "mix", "Mix", Units::percent, 0, 100, 100 },
    delayMix { "mix", "Mix", Units::percent, 0, 100, 25 },
    chorusMix { "mix", "Mix", Units::percent, 0, 100, 30 };

inline constexpr Parameter sync { "sync", "Clock", Units::choice, 0, 1, 0 },
    division { "division", "Sync Note", Units::choice, 0, 17, 6 },
    lfoRate { "rate", "Rate", Units::hz, .05f, 12, .8f },
    spread { "spread", "Stereo Spread", Units::percent, 0, 100, 35 },
    modFeedback { "feedback", "Feedback", Units::percent, -85, 85, 20 },
    output { "output", "Output", Units::db, -24, 12, 0 },
    manual { "manual", "Manual Delay", Units::ms, .25f, 12, 2.5f },
    phaserHz { "center", "Center Frequency", Units::hz, 100, 4000, 750 },
    stages { "stages", "Stages", Units::choice, 0, 3, 1 },
    waveShape { "shape", "Waveform", Units::choice, 0, 2, 0 },
    pitchDepth { "pitchDepth", "Pitch Depth", Units::cents, 0, 50, 14 },
    doubleDelay { "delay", "Delay", Units::ms, 5, 45, 18 },
    detune { "detune", "Detune", Units::cents, 0, 20, 8 },
    width { "width", "Stereo Width", Units::percent, 0, 100, 85 },
    doubleMix { "mix", "Mix", Units::percent, 0, 70, 32 },
    sensitivity { "sensitivity", "Sensitivity", Units::db, -24, 24, 8 },
    wahFrequency { "frequency", "Frequency", Units::hz, 65, 3500, 330 },
    resonance { "resonance", "Resonance", Units::q, .5f, 10, 3 },
    attack { "attack", "Attack", Units::ms, 1, 100, 8 },
    release { "release", "Release", Units::ms, 10, 800, 115 },
    direction { "direction", "Sweep", Units::choice, 0, 1, 0 };

inline constexpr std::array flangerParameters { lfoRate, depth, manual, modFeedback, spread, chorusMix, output, sync, division };
inline constexpr std::array phaserParameters { lfoRate, depth, phaserHz, modFeedback, stages, spread, chorusMix, output, sync, division };
inline constexpr std::array tremoloParameters { lfoRate, depth, waveShape, spread, output, sync, division };
inline constexpr std::array vibratoParameters { lfoRate, pitchDepth, spread, mix, output, sync, division };
inline constexpr std::array doublerParameters { doubleDelay, detune, width, doubleMix, output };
inline constexpr std::array wahParameters { sensitivity, wahFrequency, resonance, attack, release, direction, mix, output };
inline constexpr std::array ratParameters {
    Parameter { "distortion", "Distortion", Units::dial, 0, 10, 4 },
    Parameter { "filter", "Filter", Units::dial, 0, 10, 4 },
    Parameter { "volume", "Volume", Units::db, -24, 12, -3 }
};

inline constexpr std::array delayParameters { time, feedback, delayMix, sync, division };
inline constexpr std::array chorusParameters { rate, depth, centre, chorusFeedback, chorusMix, sync, division };
inline constexpr std::array boostParameters { boostGain };
inline constexpr std::array softParameters { drive, tone, level, mix };
inline constexpr std::array midParameters { drive, tone, level, mix, midFrequency, midBoost };
inline constexpr std::array hardParameters { hardDrive, tone, level, mix };
inline constexpr std::array fuzzParameters { fuzzDrive, tone, level, mix, bias };

inline constexpr std::array<Definition, count> definitions {{
    { "simpleDawDelay", "Delay", delayParameters, {{
        { "factory.slap.v1", "Slapback", { 95, 12, 22, 0, 6 } },
        { "factory.echo.v1", "Long Echo", { 430, 46, 28, 0, 6 } },
        { "factory.dotted-eighth.v1", "Dotted Eighth", { 250, 32, 28, 1, 10 } } }} },
    { "simpleDawChorus", "Chorus", chorusParameters, {{
        { "factory.subtle.v1", "Subtle", { .45f, 18, 14, 0, 22, 0, 6 } },
        { "factory.deep.v1", "Deep Chorus", { 1.1f, 48, 22, -15, 38, 0, 6 } },
        { "factory.beat-chorus.v1", "Beat Chorus", { .8f, 25, 15, 0, 32, 1, 3 } } }} },
    { "simpleDawCleanBoost", "Clean Boost", boostParameters, {{
        { "factory.trim.v1", "Lift 3 dB", { 3 } },
        { "factory.boost.v1", "Lift 6 dB", { 6 } } }} },
    { "simpleDawSoftOverdrive", "Soft Overdrive", softParameters, {{
        { "factory.edge.v1", "Edge", { 4, 6500, -1, 70 } },
        { "factory.smooth.v1", "Smooth Drive", { 13, 4200, -3, 100 } } }} },
    { "simpleDawMidBoostOverdrive", "Mid-Boost Overdrive", midParameters, {{
        { "factory.focus.v1", "Focused", { 8, 5700, -3, 100, 800, 6 } },
        { "factory.upper-mid.v1", "Upper Mids", { 12, 4800, -4, 100, 1200, 8 } } }} },
    { "simpleDawHardDistortion", "Hard Distortion", hardParameters, {{
        { "factory.crunch.v1", "Crunch", { 11, 5700, -3, 80 } },
        { "factory.hard.v1", "Hard Clip", { 23, 4000, -5, 100 } } }} },
    { "simpleDawFuzz", "Fuzz", fuzzParameters, {{
        { "factory.thick.v1", "Thick Fuzz", { 19, 3300, -4, 100, 0 } },
        { "factory.offset.v1", "Biased Fuzz", { 25, 4500, -5, 100, -50 } } }} },
    { "simpleDawFlanger", "Flanger", flangerParameters, {{
        { "factory.flange-glass.v1", "Glass Sweep", { .26f, 25, 2.2f, 15, 25, 25, 0, 0, 6 } },
        { "factory.flange-classic.v1", "Classic Flange", { .4f, 76, 3.2f, 58, 32, 49, 0, 0, 6 } },
        { "factory.flange-jet.v1", "Jet Sweep", { .2f, 100, 5, -72, 78, 56, -2, 0, 6 } } }} },
    { "simpleDawPhaser", "Phaser", phaserParameters, {{
        { "factory.phase-gentle.v1", "Gentle Phase", { .32f, 36, 680, 12, 0, 26, 32, 0, 0, 6 } },
        { "factory.phase-classic.v1", "Classic Six", { .6f, 65, 820, 36, 1, 40, 50, 0, 0, 6 } },
        { "factory.phase-deep.v1", "Deep Twelve", { .38f, 92, 900, -64, 3, 75, 49, -2, 0, 6 } } }} },
    { "simpleDawTremolo", "Tremolo", tremoloParameters, {{
        { "factory.trem-gentle.v1", "Gentle Trem", { 2.3f, 27, 0, 0, 0, 0, 6 } },
        { "factory.trem-triangle.v1", "Triangle Pulse", { 4, 64, 1, 18, 1, 0, 6 } },
        { "factory.trem-sync.v1", "Sync Chop", { 4, 96, 2, 0, 0, 1, 9 } } }} },
    { "simpleDawVibrato", "Vibrato", vibratoParameters, {{
        { "factory.vib-gentle.v1", "Gentle Drift", { 2.1f, 7, 10, 100, 0, 0, 6 } },
        { "factory.vib-classic.v1", "Classic Vibrato", { 4.5f, 21, 30, 100, 0, 0, 6 } },
        { "factory.vib-pronounced.v1", "Pitch Sway", { 2.1f, 44, 70, 100, -1, 0, 6 } } }} },
    { "simpleDawStereoDoubler", "Stereo Doubler", doublerParameters, {{
        { "factory.double-tight.v1", "Tight Double", { 8, 4, 65, 23, 0 } },
        { "factory.double-wide.v1", "Classic Double", { 16, 8, 85, 34, 0 } },
        { "factory.double-split.v1", "Wide Detune", { 27, 16, 100, 51, -1 } } }} },
    { "simpleDawAutoWah", "Auto Wah", wahParameters, {{
        { "factory.wah-gentle.v1", "Gentle Sweep", { 1, 470, 2, 9, 150, 0, 45, 0 } },
        { "factory.wah-classic.v1", "Classic Wah", { 9, 360, 4, 6, 105, 0, 88, 0 } },
        { "factory.wah-down.v1", "Deep Down Sweep", { 13, 1500, 6, 4, 180, 1, 93, -1 } } }} },
    { "simpleDawRatStyleV1", "RAT-Style Distortion", ratParameters, {{
        { "factory.rat-tight-crunch.v1", "Tight Crunch", { 3.7f, 2, -3 } },
        { "factory.rat-classic.v1", "Classic Distortion", { 6.4f, 4.5f, -2 } },
        { "factory.rat-dark-sustain.v1", "Dark Sustain", { 9.3f, 7, -2 } } }} }
}};
inline const Definition* find(const ju::String& id)
{
    for (const auto& definition : definitions)
        if (id == definition.id)
            return &definition;
    return nullptr;
}

using Block = ju::dsp::AudioBlock<float>;
using Smooth = ju::SmoothedValue<float, ju::ValueSmoothingTypes::Linear>;
using DelayLine = ju::dsp::DelayLine<float, ju::dsp::DelayLineInterpolationTypes::Linear>;
using Values = std::array<float, 10>;

}
#include "ModulationDSP.h"
namespace libraryFx
{

class DelayProcessor
{
public:
    void prepare(ju::dsp::ProcessSpec spec, const Values& values)
    {
        rate = spec.sampleRate;
        line.setMaximumDelayInSamples(static_cast<int>(std::ceil(18 * rate)) + 2);
        line.prepare(spec);
        feedback.reset(rate, .02);
        mix.reset(rate, .02);
        length = values[0] * static_cast<float>(rate / 1000);
        nextLength = length;
        progress = 1.0f;
        feedback.setCurrentAndTargetValue(values[1] * .01f);
        mix.setCurrentAndTargetValue(values[2] * .01f);
    }

    void reset()
    {
        line.reset();
        length = nextLength;
        progress = 1;
    }

    void process(Block block, const Values& values)
    {
        const auto requested = values[0] * static_cast<float>(rate / 1000);
        feedback.setTargetValue(values[1] * .01f);
        mix.setTargetValue(values[2] * .01f);
        const auto step = static_cast<float>(1.0 / (rate * .02));
        for (size_t i = 0; i < block.getNumSamples(); ++i)
        {
            if (progress >= 1 && requested != length)
            {
                nextLength = requested;
                progress = 0;
            }
            const auto wet = mix.getNextValue();
            const auto amount = feedback.getNextValue();
            for (size_t ch = 0; ch < block.getNumChannels(); ++ch)
            {
                auto& sample = block.getChannelPointer(ch)[i];
                const auto channel = static_cast<int>(ch);
                const auto old = line.popSample(channel, length, progress >= 1);
                const auto delayed = progress >= 1 ? old
                    : old + progress * (line.popSample(channel, nextLength, true) - old);
                line.pushSample(channel, sample + delayed * amount);
                sample += wet * (delayed - sample);
            }
            if (progress < 1)
            {
                progress += step;
                if (progress >= 1)
                    length = nextLength;
            }
        }
    }

private:
    DelayLine line;
    Smooth feedback, mix;
    double rate = 44100;
    float length = 1, nextLength = 1, progress = 1;
};

class ChorusProcessor
{
public:
    void prepare(ju::dsp::ProcessSpec spec, const Values& values)
    {
        centre.reset(spec.sampleRate, .1);
        centre.setCurrentAndTargetValue(values[2]);
        update(values);
        for (size_t i = 0; i < processors.size(); ++i)
        {
            spec.numChannels = static_cast<ju::uint32>(i + 1);
            processors[i].setCentreDelay(values[2]);
            processors[i].prepare(spec);
        }
    }

    void reset()
    {
        for (auto& processor : processors)
            processor.reset();
    }

    void process(Block block, const Values& values)
    {
        update(values);
        auto& processor = processors[block.getNumChannels() - 1];
        centre.setTargetValue(values[2]);
        size_t offset = 0;
        while (offset < block.getNumSamples() && centre.isSmoothing())
        {
            const auto frames = std::min<size_t>(8, block.getNumSamples() - offset);
            processor.setCentreDelay(centre.skip(static_cast<int>(frames)));
            auto slice = block.getSubBlock(offset, frames);
            processor.process(ju::dsp::ProcessContextReplacing<float>(slice));
            offset += frames;
        }
        if (offset < block.getNumSamples())
        {
            processor.setCentreDelay(centre.getCurrentValue());
            auto rest = block.getSubBlock(offset);
            processor.process(ju::dsp::ProcessContextReplacing<float>(rest));
        }
    }

private:
    void update(const Values& values)
    {
        if (values == last)
            return;
        for (auto& processor : processors)
        {
            processor.setRate(values[0]);
            processor.setDepth(values[1] * .01f);
            processor.setFeedback(values[3] * .01f);
            processor.setMix(values[4] * .01f);
        }
        last = values;
    }

    Values last {};
    std::array<ju::dsp::Chorus<float>, 2> processors;
    Smooth centre;
};

class BoostProcessor
{
public:
    void prepare(ju::dsp::ProcessSpec spec, const Values& values)
    {
        gain.reset(spec.sampleRate, .02);
        gain.setCurrentAndTargetValue(ju::Decibels::decibelsToGain(values[0]));
    }

    void reset() { gain.setCurrentAndTargetValue(gain.getTargetValue()); }

    void process(Block block, const Values& values)
    {
        gain.setTargetValue(ju::Decibels::decibelsToGain(values[0]));
        block.multiplyBy(gain);
    }

private:
    Smooth gain;
};

template<Kind kind>
class DriveProcessor
{
public:
    static constexpr bool oversampled = kind == hard || kind == fuzz;
    void prepare(ju::dsp::ProcessSpec spec, const Values& values)
    {
        baseRate = spec.sampleRate;
        rate = baseRate * (oversampled ? 2 : 1);
        for (auto* smoother : { &drive, &bias, &tone })
            smoother->reset(rate, .02);
        level.reset(baseRate, .02);
        mix.reset(baseRate, .02);
        dry.setSize(static_cast<int>(spec.numChannels), static_cast<int>(spec.maximumBlockSize));
        if constexpr (oversampled)
        {
            oversampling.initProcessing(spec.maximumBlockSize);
            dryDelay.setMaximumDelayInSamples(128);
            dryDelay.prepare(spec);
            dryDelay.setDelay(oversampling.getLatencyInSamples());
            dcPole = std::exp(-ju::MathConstants<double>::twoPi * 20 / rate);
        }
        last.fill(std::numeric_limits<float>::quiet_NaN());
        update(values);
        for (auto* smoother : { &drive, &bias, &tone, &level, &mix })
            smoother->setCurrentAndTargetValue(smoother->getTargetValue());
        reset();
    }

    void reset()
    {
        for (auto& filter : mids)
            filter.reset();
        low.fill(0);
        previousInput.fill(0);
        previousOutput.fill(0);
        if constexpr (oversampled)
        {
            oversampling.reset();
            dryDelay.reset();
        }
    }

    float latency() const noexcept
    {
        if constexpr (oversampled)
            return oversampling.getLatencyInSamples();
        return 0;
    }

    void process(Block block, const Values& values)
    {
        update(values);
        const auto frames = static_cast<int>(block.getNumSamples());
        for (size_t ch = 0; ch < block.getNumChannels(); ++ch)
        {
            const auto channel = static_cast<int>(ch);
            const auto* input = block.getChannelPointer(ch);
            if constexpr (oversampled)
            {
                auto* delayed = dry.getWritePointer(channel);
                for (int i = 0; i < frames; ++i)
                {
                    dryDelay.pushSample(channel, input[i]);
                    delayed[i] = dryDelay.popSample(channel);
                }
            }
            else
                dry.copyFrom(channel, 0, input, frames);
        }
        if constexpr (oversampled)
        {
            auto up = oversampling.processSamplesUp(block);
            processWet(up);
            oversampling.processSamplesDown(block);
        }
        else
            processWet(block);
        for (int i = 0; i < frames; ++i)
        {
            const auto wet = mix.getNextValue();
            const auto out = level.getNextValue();
            for (size_t ch = 0; ch < block.getNumChannels(); ++ch)
            {
                auto& sample = block.getChannelPointer(ch)[i];
                const auto original = dry.getSample(static_cast<int>(ch), i);
                sample = original + wet * (out * sample - original);
            }
        }
    }

private:
    // Separate soft saturation, asymmetric mid-focused saturation, hard
    // clipping and a biased, asymmetric fuzz transfer.
    static float shape(float x, float offset) noexcept
    {
        if constexpr (kind == soft)
            return x / std::sqrt(1 + x * x);
        else if constexpr (kind == mid)
            return x >= 0 ? std::tanh(x) : .72f * std::tanh(x / .72f);
        else if constexpr (kind == hard)
            return std::clamp(x, -.82f, .82f);
        else
        {
            const auto shifted = x + offset;
            return shifted >= 0 ? .9f * (1 - std::exp(-3 * shifted))
                                : -.55f * (1 - std::exp(5 * shifted));
        }
    }

    void processWet(Block block)
    {
        for (size_t i = 0; i < block.getNumSamples(); ++i)
        {
            const auto inputGain = drive.getNextValue();
            const auto offset = bias.getNextValue();
            const auto zero = kind == fuzz ? shape(0, offset) : 0.0f;
            const auto coefficient = tone.getNextValue();
            for (size_t ch = 0; ch < block.getNumChannels(); ++ch)
            {
                auto& sample = block.getChannelPointer(ch)[i];
                auto input = sample;
                if constexpr (kind == mid)
                    input = mids[ch].processSingleSampleRaw(input);
                auto value = shape(input * inputGain, offset) - zero;
                if constexpr (kind == fuzz || kind == mid)
                {
                    const auto high = value - previousInput[ch] + dcPole * previousOutput[ch];
                    previousInput[ch] = value;
                    previousOutput[ch] = high;
                    value = high;
                }
                low[ch] += coefficient * (value - low[ch]);
                sample = low[ch];
            }
        }
    }

    void update(const Values& values)
    {
        if (last == values)
            return;
        drive.setTargetValue(ju::Decibels::decibelsToGain(values[0]));
        const auto hz = std::min<double>(values[1], baseRate * .49);
        tone.setTargetValue(static_cast<float>(1 - std::exp(-ju::MathConstants<double>::twoPi * hz / rate)));
        level.setTargetValue(ju::Decibels::decibelsToGain(values[2]));
        mix.setTargetValue(values[3] * .01f);
        if constexpr (kind == mid)
        {
            if (last[4] != values[4] || last[5] != values[5])
            {
                const auto frequency = std::min<double>(values[4], baseRate * .49);
                const auto coefficients = ju::IIRCoefficients::makePeakFilter(
                    rate, frequency, .8f, ju::Decibels::decibelsToGain(values[5]));
                for (auto& filter : mids)
                    filter.setCoefficients(coefficients);
            }
            dcPole = std::exp(-ju::MathConstants<double>::twoPi * 20 / rate);
        }
        if constexpr (kind == fuzz)
            bias.setTargetValue(values[4] * .008f);
        last = values;
    }

    Values last {};
    double baseRate = 44100, rate = 44100;
    float dcPole = 0;
    Smooth drive, bias, tone, level, mix;
    ju::AudioBuffer<float> dry;
    struct NoOversampling {};
    std::conditional_t<oversampled, ju::dsp::Oversampling<float>, NoOversampling> oversampling = [] {
        if constexpr (oversampled)
            return ju::dsp::Oversampling<float>(2, 1,
                ju::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
        else
            return NoOversampling {};
    }();
    std::conditional_t<oversampled, DelayLine, NoOversampling> dryDelay;
    std::array<ju::SingleThreadedIIRFilter, 2> mids;
    std::array<float, 2> low {}, previousInput {}, previousOutput {};
};

template<Kind kind>
class Insert final : public te::Plugin
{
public:
    static constexpr auto effectKind = kind;
    static constexpr auto xmlTypeName = definitions[kind].id;
    static const char* getPluginName() { return definitions[kind].name; }

    explicit Insert(te::PluginCreationInfo info) : Plugin(info)
    {
        if constexpr (hasSync(kind))
            tempo = std::make_unique<TempoSnapshot>(edit.tempoSequence);
        size_t i = 0;
        for (const auto& spec : definitions[kind].parameters)
            parameters[i++] = { *this, spec.id, ju::Identifier(spec.id), spec.name, spec.initial, { spec.low, spec.high } };
    }

    ~Insert() override
    {
        notifyListenersOfDeletion();
        for (size_t i = 0; i < definitions[kind].parameters.size(); ++i)
            parameters[i].reset();
    }

    ju::String getName() const override { return getPluginName(); }
    ju::String getPluginType() override { return xmlTypeName; }
    ju::String getSelectableDescription() override { return getName(); }
    int getNumOutputChannelsGivenInputs(int channels) override { return std::min(channels, 2); }

    void initialise(const te::PluginInitialisationInfo& info) override
    {
        sampleRate = info.sampleRate;
        maxFrames = std::max(1, info.blockSizeSamples);
        processor.prepare({ sampleRate, static_cast<ju::uint32>(maxFrames), 2 }, playbackValues(readValues(), {}));
        if constexpr (kind == soft || kind == hard || kind == fuzz)
        {
            retired.prepare(ju::roundToInt(getLatencySeconds() * sampleRate));
            retired.update(state);
        }
    }

    void deinitialise() override {}
    void reset() override
    {
        processor.reset();
        if constexpr (kind == soft || kind == hard || kind == fuzz)
            retired.reset();
    }

    double getLatencySeconds() override
    {
        if constexpr (kind == hard || kind == fuzz || kind == vibrato || kind == rat)
            return processor.latency() / sampleRate;
        return 0;
    }

    void restorePluginStateFromValueTree(const ju::ValueTree& saved) override
    {
        for (size_t i = 0; i < definitions[kind].parameters.size(); ++i)
            parameters[i].setFromValueTree(saved);
        if constexpr (kind == soft || kind == hard || kind == fuzz)
            retiredComparison::restore(state, saved, getUndoManager());
    }

    void applyToBuffer(const te::PluginRenderContext& context) override
    {
        if (!context.destBuffer || context.bufferNumSamples <= 0 || context.destBuffer->getNumChannels() == 0)
            return;
        const ju::ScopedNoDenormals noDenormals;
        auto block = Block(*context.destBuffer).getSubsetChannelBlock(0,
            static_cast<size_t>(std::min(2, context.destBuffer->getNumChannels())));
        const auto values = readValues();
        for (int offset = 0; offset < context.bufferNumSamples; offset += maxFrames)
        {
            auto slice = block.getSubBlock(static_cast<size_t>(context.bufferStartSample + offset),
                static_cast<size_t>(std::min(maxFrames, context.bufferNumSamples - offset)));
            if constexpr (kind == soft || kind == hard || kind == fuzz)
                if (retired.passDry(slice))
                    continue;
            processor.process(slice, playbackValues(values,
                context.editTime.getStart() + (context.isPlaying || context.isRendering
                    ? te::TimeDuration::fromSeconds(offset / sampleRate) : te::TimeDuration{})));
        }
    }

private:
    void valueTreePropertyChanged(ju::ValueTree& tree, const ju::Identifier& property) override
    {
        if (tree == state && property == retiredComparison::variant)
            retired.update(state);
        Plugin::valueTreePropertyChanged(tree, property);
    }

    Values playbackValues(Values values, te::TimePosition position)
    {
        if constexpr (hasSync(kind))
        {
            constexpr auto size = definitions[kind].parameters.size();
            if (values[size - 2] >= .5f)
            {
                const auto seconds = syncedPeriod(tempo->bpmAt(position), ju::roundToInt(values[size - 1]));
                values[0] = kind == delay ? seconds * 1000 : 1 / seconds;
            }
        }
        return values;
    }

    Values readValues() const
    {
        Values values {};
        for (size_t i = 0; i < definitions[kind].parameters.size(); ++i)
        {
            const auto& spec = definitions[kind].parameters[i];
            const auto value = parameters[i].getCurrentValue();
            values[i] = std::isfinite(value) ? std::clamp(value, spec.low, spec.high) : spec.initial;
        }
        return values;
    }

    std::array<te::ParameterWithStateValue, 10> parameters;
    std::conditional_t<kind == delay, DelayProcessor, std::conditional_t<kind == chorus, ChorusProcessor,
        std::conditional_t<kind == boost, BoostProcessor, std::conditional_t<kind == rat, RatProcessor,
        std::conditional_t<(kind >= flanger), ModulationProcessor<kind>, DriveProcessor<kind>>>>>> processor;
    std::unique_ptr<TempoSnapshot> tempo;
    retiredComparison::PassThrough retired;
    double sampleRate = 44100;
    int maxFrames = 1;
};

template<typename Function, size_t... indices>
void forEachType(Function&& action, std::index_sequence<indices...>)
{
    (action.template operator()<Insert<static_cast<Kind>(indices)>>(), ...);
}
template<typename Function>
void forEachType(Function&& action)
{
    forEachType(std::forward<Function>(action), std::make_index_sequence<count>{});
}
}
