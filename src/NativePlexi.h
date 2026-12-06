// SPDX-License-Identifier: AGPL-3.0-only
#pragma once


namespace americanClean
{
using Block = ju::dsp::AudioBlock<float>;
using PlexiKnobs = std::array<float, 7>;

using Block = ju::dsp::AudioBlock<float>;

class NativePlexi
{
public:
    void prepare(ju::dsp::ProcessSpec spec, const PlexiKnobs& values)
    {
        oversampler.initProcessing(spec.maximumBlockSize);
        oversampler.reset();
        voices = {};
        rate = spec.sampleRate * 2;
        lowCorner = coefficient(115);
        midCorner = coefficient(1250);
        dcCorner = coefficient(17);
        coupling = coefficient(155);
        sagAttack = coefficient(35);
        sagRelease = coefficient(2.5);
        for (auto& knob : controls)
            knob.reset(rate, .025);
        update(values);
        for (auto& knob : controls)
            knob.setCurrentAndTargetValue(knob.getTargetValue());
    }

    float latency() const { return oversampler.getLatencyInSamples(); }

    void process(Block block, const PlexiKnobs& values)
    {
        update(values);
        auto high = oversampler.processSamplesUp(block);
        const auto frames = high.getNumSamples();
        const auto channels = high.getNumChannels();
        for (size_t i = 0; i < frames; ++i)
        {
            const auto inputGain = controls[0].getNextValue();
            for (size_t ch = 0; ch < channels; ++ch)
                high.getChannelPointer(ch)[i] *= inputGain;
        }

        for (size_t frame = 0; frame < frames; ++frame)
        {
            const auto drive = controls[1].getNextValue();
            const auto bass = controls[2].getNextValue(), mid = controls[3].getNextValue();
            const auto treble = controls[4].getNextValue(), presence = controls[5].getNextValue();
            const auto output = controls[6].getNextValue();
            for (size_t ch = 0; ch < channels; ++ch)
            {
                auto& sample = high.getChannelPointer(ch)[frame];
                auto& native = voices[ch];
                native.coupled += coupling * (sample - native.coupled);
                const auto first = asymmetric((sample - .57f * native.coupled) * drive * 1.30f, .074f);
                native.second += coupling * (first - native.second);
                const auto a = shaped(native, asymmetric((first - .42f * native.second) * 1.22f, -.042f),
                    bass, mid, treble, presence);
                sample = output * a;
            }
        }
        oversampler.processSamplesDown(block);
    }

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

    void update(const PlexiKnobs& values)
    {
        for (size_t i = 0; i < values.size(); ++i)
            controls[i].setTargetValue(i == 0 || i == 1 || i == 6 ? ju::Decibels::decibelsToGain(values[i]) : values[i]);
    }

    ju::dsp::Oversampling<float> oversampler { 2, 1, ju::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true };
    std::array<Voice, 2> voices {};
    std::array<ju::LinearSmoothedValue<float>, 7> controls;
    double rate = 96000;
    float lowCorner{}, midCorner{}, dcCorner{}, coupling{}, sagAttack{}, sagRelease{};
};
}
