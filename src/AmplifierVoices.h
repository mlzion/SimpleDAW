// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

namespace americanClean
{
using Block = ju::dsp::AudioBlock<float>;
using libraryFx::Parameter;
using libraryFx::Units;

enum class Model { american, plexi, classA, modern, bass };
using Knobs = std::array<float, 8>;

inline constexpr std::array classAParameters {
    Parameter { "input", "Input", Units::db, -24, 12, 0 },
    Parameter { "drive", "Gain", Units::db, 0, 24, 7 },
    Parameter { "bass", "Bass", Units::percent, 0, 10, 4 },
    Parameter { "treble", "Treble", Units::percent, 0, 10, 6 },
    Parameter { "cut", "Cut", Units::percent, 0, 10, 3 },
    Parameter { "output", "Output", Units::db, -24, 12, -6 }
};
inline constexpr std::array modernParameters {
    Parameter { "input", "Input", Units::db, -24, 12, 0 },
    Parameter { "drive", "Gain", Units::db, 0, 36, 20 },
    Parameter { "bass", "Bass", Units::percent, 0, 10, 4 },
    Parameter { "mid", "Mid", Units::percent, 0, 10, 5 },
    Parameter { "treble", "Treble", Units::percent, 0, 10, 5 },
    Parameter { "presence", "Presence", Units::percent, 0, 10, 5 },
    Parameter { "resonance", "Resonance", Units::percent, 0, 10, 4 },
    Parameter { "output", "Output", Units::db, -24, 12, -6 }
};
inline constexpr std::array bassParameters {
    Parameter { "input", "Input", Units::db, -24, 12, 0 },
    Parameter { "drive", "Gain", Units::db, 0, 24, 6 },
    Parameter { "bass", "Bass", Units::percent, 0, 10, 5 },
    Parameter { "mid", "Mid", Units::percent, 0, 10, 5 },
    Parameter { "treble", "Treble", Units::percent, 0, 10, 4 },
    Parameter { "depth", "Depth", Units::percent, 0, 10, 3 },
    Parameter { "output", "Output", Units::db, -24, 12, -6 }
};

class AmplifierVoice
{
public:
    explicit AmplifierVoice(Model voice) : model(voice) {}

    static int productionStages(Model model) { return model == Model::bass ? 1 : 2; }

    void prepare(ju::dsp::ProcessSpec spec, const Knobs& values, size_t count, int stages)
    {
        outputIndex = count - 1;
        oversampler.reset();
        if (stages > 0)
        {
            oversampler = std::make_unique<ju::dsp::Oversampling<float>>(2, static_cast<size_t>(stages),
                ju::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
            oversampler->initProcessing(spec.maximumBlockSize);
        }
        const auto rate = spec.sampleRate * (1 << stages);
        const auto coefficient = [rate](double hz) {
            return static_cast<float>(1 - std::exp(-2 * std::numbers::pi_v<double> * hz / rate));
        };
        const auto prepareFilters = [&](const std::array<float, 11>& hz) {
            std::transform(hz.begin(), hz.end(), filters.begin(), coefficient);
        };
        if (model == Model::classA)
            prepareFilters({ 90, 950, 190, 1650, 2250, 32, 3, 13, 0, 0, 0 });
        else if (model == Model::modern)
            prepareFilters({ 155, 4300, 285, 115, 680, 2800, 4800, 115, 3.5, 24, 17 });
        else
            prepareFilters({ 29, 115, 500, 2300, 3400, 16, 1.4f, 62, 0, 0, 0 });
        for (auto& control : controls)
            control.reset(rate, .025);
        set(values);
        for (auto& control : controls)
            control.setCurrentAndTargetValue(control.getTargetValue());
        channels = {};
    }

    float latency() const { return oversampler ? oversampler->getLatencyInSamples() : 0; }

    void process(Block block, const Knobs& values)
    {
        set(values);
        auto high = oversampler ? oversampler->processSamplesUp(block) : block;
        switch (model)
        {
            case Model::classA: run<&AmplifierVoice::classA>(high); break;
            case Model::modern: run<&AmplifierVoice::modern>(high); break;
            default: run<&AmplifierVoice::bass>(high); break;
        }
        if (oversampler)
            oversampler->processSamplesDown(block);
    }

private:
    struct Channel { std::array<float, 9> memory {}; float dc = 0; };

    float low(Channel& channel, size_t index, float value) const
    {
        auto& memory = channel.memory[index];
        memory += filters[index] * (value - memory);
        return memory;
    }

    float envelope(Channel& channel, size_t index, float value, size_t attack, size_t release) const
    {
        auto& state = channel.memory[index];
        state += filters[value > state ? attack : release] * (value - state);
        return state;
    }

    static float knee(float value, float positive, float negative)
    {
        const auto limit = value >= 0 ? positive : negative;
        const auto normal = value / limit;
        return value / std::sqrt(1 + normal * normal);
    }

    float classA(Channel& c, float input, const Knobs& k) const
    {
        const auto coupled = input - low(c, 0, input);
        const auto chime = coupled + .43f * (coupled - low(c, 1, coupled));
        const auto pre = knee(chime * k[1], 1.16f, 1.57f);
        const auto lows = low(c, 2, pre);
        const auto upper = pre - low(c, 3, pre);
        const auto tone = .76f * pre + (.08f * k[2] - .045f * k[3]) * lows + .11f * k[3] * upper;
        const auto sag = envelope(c, 5, std::abs(tone), 5, 6);
        const auto supply = 1.f + .7f * sag;
        const auto power = knee(1.18f * tone / supply, 1.08f, .98f);
        const auto cut = power - .087f * k[4] * (power - low(c, 4, power));
        c.dc += filters[7] * (cut - c.dc);
        return cut - c.dc;
    }

    float modern(Channel& c, float input, const Knobs& k) const
    {
        const auto tight = input - .92f * low(c, 0, input);
        const auto first = std::tanh(tight * k[1] * .58f);
        const auto coupled = first - .69f * low(c, 2, first);
        const auto second = knee(low(c, 1, coupled) * 2.35f, .81f, .58f);
        const auto third = std::tanh(2.05f * (second - .32f * low(c, 3, second)));
        const auto body = low(c, 4, third);
        const auto top = low(c, 5, third);
        const auto tone = (.25f + .095f * k[2]) * body
            + (.12f + .105f * k[3]) * (top - body) + (.19f + .11f * k[4]) * (third - top);
        const auto presence = tone - low(c, 6, tone);
        const auto resonance = low(c, 7, tone);
        const auto demand = envelope(c, 8, std::abs(tone), 9, 8);
        const auto power = knee((tone + .077f * k[5] * presence + .24f * k[6] * resonance)
            / (1 + .14f * demand), 1.22f, 1.22f);
        c.dc += filters[10] * (power - c.dc);
        return 1.2f * (power - c.dc);
    }

    float bass(Channel& c, float input, const Knobs& k) const
    {
        const auto coupled = input - low(c, 0, input);
        const auto fundamental = low(c, 1, coupled);
        const auto harmonics = knee((coupled - fundamental) * k[1], .92f, .70f);
        const auto top = low(c, 4, harmonics);
        const auto body = low(c, 2, top);
        const auto highMid = low(c, 3, top);
        const auto depth = low(c, 7, fundamental);
        const auto tone = (1.02f + .14f * k[2]) * fundamental + .18f * k[5] * depth
            + (.51f + .095f * k[3]) * body + (.48f + .055f * k[4]) * (highMid - body)
            + (.12f + .085f * k[4]) * (top - highMid);
        const auto demand = envelope(c, 5, std::abs(tone), 5, 6);
        const auto power = knee(tone / (1 + .40f * demand), 1.95f, 1.75f);
        c.dc += filters[6] * (power - c.dc);
        return power - c.dc;
    }

    void set(const Knobs& values)
    {
        for (size_t i = 0; i <= outputIndex; ++i)
            controls[i].setTargetValue(i < 2 || i == outputIndex ? ju::Decibels::decibelsToGain(values[i]) : values[i]);
    }

    template<float (AmplifierVoice::*voice)(Channel&, float, const Knobs&) const>
    void run(Block block)
    {
        for (size_t frame = 0; frame < block.getNumSamples(); ++frame)
        {
            Knobs values {};
            for (size_t i = 0; i <= outputIndex; ++i)
                values[i] = controls[i].getNextValue();
            for (size_t ch = 0; ch < block.getNumChannels(); ++ch)
            {
                auto& sample = block.getChannelPointer(ch)[frame];
                sample = (this->*voice)(channels[ch], sample * values[0], values) * values[outputIndex];
            }
        }
    }

    Model model;
    std::unique_ptr<ju::dsp::Oversampling<float>> oversampler;
    std::array<ju::LinearSmoothedValue<float>, 8> controls;
    std::array<float, 11> filters {};
    std::array<Channel, 2> channels {};
    size_t outputIndex = 7;
};
}
