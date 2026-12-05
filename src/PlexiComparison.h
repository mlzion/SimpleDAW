// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include "airwindows/LeadPreamp.h"

namespace dspComparison
{
using Block = ju::dsp::AudioBlock<float>;
using Knobs = std::array<float, 7>;

class Plexi
{
public:
    void prepare(ju::dsp::ProcessSpec spec, const Knobs& values, bool useB)
    {
        oversampler.initProcessing(spec.maximumBlockSize);
        oversampler.reset();
        alternative = {};
        voices = {};
        rate = spec.sampleRate * 2;
        scratch.setSize(2, static_cast<int>(spec.maximumBlockSize * 2));
        lowCorner = coefficient(115);
        midCorner = coefficient(1250);
        dcCorner = coefficient(17);
        coupling = coefficient(155);
        sagAttack = coefficient(35);
        sagRelease = coefficient(2.5);
        crossfade.reset(rate, .035);
        crossfade.setCurrentAndTargetValue(useB ? 1 : 0);
        for (auto& knob : controls)
            knob.reset(rate, .025);
        update(values);
        for (auto& knob : controls)
            knob.setCurrentAndTargetValue(knob.getTargetValue());
    }

    float latency() const { return oversampler.getLatencyInSamples(); }

    enum class Paths { both, nativeOnly, airwindowsOnly };

    template<Paths paths = Paths::both>
    void process(Block block, const Knobs& values, bool useB)
    {
        update(values);
        crossfade.setTargetValue(useB ? 1 : 0);
        auto high = oversampler.processSamplesUp(block);
        const auto frames = high.getNumSamples();
        const auto channels = high.getNumChannels();
        auto alternate = Block(scratch).getSubBlock(0, frames);
        const float gain = controls[1].getCurrentValue();
        for (size_t i = 0; i < frames; ++i)
        {
            const auto inputGain = controls[0].getNextValue();
            for (size_t ch = 0; ch < channels; ++ch)
            {
                auto& sample = high.getChannelPointer(ch)[i];
                sample *= inputGain;
                if constexpr (paths != Paths::nativeOnly)
                    alternate.getChannelPointer(ch)[i] = sample;
            }
        }
        if constexpr (paths != Paths::nativeOnly)
        {
            if (channels == 1)
                ju::FloatVectorOperations::copy(alternate.getChannelPointer(1), alternate.getChannelPointer(0), static_cast<int>(frames));
            alternative.process(alternate.getChannelPointer(0), alternate.getChannelPointer(1),
                static_cast<int>(frames), rate, ju::jlimit(.2, .98, .37 + gain * .105),
                .38 + .025 * controls[4].getCurrentValue());
        }

        for (size_t frame = 0; frame < frames; ++frame)
        {
            const auto blend = crossfade.getNextValue();
            const auto drive = controls[1].getNextValue();
            const auto bass = controls[2].getNextValue(), mid = controls[3].getNextValue();
            const auto treble = controls[4].getNextValue(), presence = controls[5].getNextValue();
            const auto output = controls[6].getNextValue();
            for (size_t ch = 0; ch < channels; ++ch)
            {
                auto& sample = high.getChannelPointer(ch)[frame];
                float a = 0, b = 0;
                if constexpr (paths != Paths::airwindowsOnly)
                {
                    auto& native = voices[0][ch];
                    native.coupled += coupling * (sample - native.coupled);
                    const auto first = asymmetric((sample - .57f * native.coupled) * drive * 1.30f, .074f);
                    native.second += coupling * (first - native.second);
                    a = shaped(native, asymmetric((first - .42f * native.second) * 1.22f, -.042f),
                        bass, mid, treble, presence);
                }
                if constexpr (paths != Paths::nativeOnly)
                    b = shaped(voices[1][ch], alternate.getChannelPointer(ch)[frame] * leadMatch,
                        bass, mid, treble, presence);
                if constexpr (paths == Paths::both)
                    sample = output * (a + blend * (b - a));
                else
                    sample = output * (a + b);
            }
        }
        oversampler.processSamplesDown(block);
    }

    static constexpr float leadMatch = .292f;

private:
    struct Voice { float coupled{}, second{}, low{}, mid{}, sag{}, dc{}; };

    float coefficient(double frequency) const
    {
        return static_cast<float>(1 - std::exp(-2 * std::numbers::pi_v<double> * frequency / rate));
    }

    static float asymmetric(float x, float bias)
    {
        return std::tanh(x + bias) - std::tanh(bias);
    }

    float shaped(Voice& voice, float input, float bass, float mid, float treble, float presence) const
    {
        voice.low += lowCorner * (input - voice.low);
        voice.mid += midCorner * (input - voice.mid);
        const auto tone = (.42f + bass * .095f) * voice.low
            + (.24f + mid * .119f) * (voice.mid - voice.low)
            + (.45f + treble * .091f + presence * .033f) * (input - voice.mid);
        const auto magnitude = std::abs(tone);
        voice.sag += (magnitude > voice.sag ? sagAttack : sagRelease) * (magnitude - voice.sag);
        const auto power = 1.25f * asymmetric(tone / (1 + .40f * voice.sag), .045f);
        voice.dc += dcCorner * (power - voice.dc);
        return power - voice.dc;
    }

    void update(const Knobs& values)
    {
        for (size_t i = 0; i < values.size(); ++i)
            controls[i].setTargetValue(i == 0 || i == 1 || i == 6 ? ju::Decibels::decibelsToGain(values[i]) : values[i]);
    }

    ju::dsp::Oversampling<float> oversampler { 2, 1, ju::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true };
    airwindows::LeadPreamp alternative;
    ju::AudioBuffer<float> scratch;
    std::array<std::array<Voice, 2>, 2> voices {};
    std::array<ju::LinearSmoothedValue<float>, 7> controls;
    ju::LinearSmoothedValue<float> crossfade;
    double rate = 96000;
    float lowCorner{}, midCorner{}, dcCorner{}, coupling{}, sagAttack{}, sagRelease{};
};
}
