// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

namespace libraryFx
{
inline constexpr std::array subdivisionNames {
    "1/1", "1/1 D", "1/1 T", "1/2", "1/2 D", "1/2 T", "1/4", "1/4 D", "1/4 T",
    "1/8", "1/8 D", "1/8 T", "1/16", "1/16 D", "1/16 T", "1/32", "1/32 D", "1/32 T"
};
inline constexpr bool hasSync(Kind kind)
{
    return kind == delay || kind == chorus || kind == flanger || kind == phaser || kind == tremolo || kind == vibrato;
}

inline float syncedPeriod(double bpm, int division)
{
    constexpr std::array multipliers { 1.0, 1.5, 2.0 / 3.0 };
    const auto beats = 4.0 / (1 << (division / 3)) * multipliers[static_cast<size_t>(division % 3)];
    return static_cast<float>(60.0 * beats / std::clamp(bpm, 20.0, 300.0));
}

// Tracktion's public getBpmAt can service pending editor updates. Copy its
// completed sequence on the message thread and only read the copies in DSP.
class TempoSnapshot final : private te::SelectableListener
{
public:
    explicit TempoSnapshot(te::TempoSequence& source) : sequence(&source)
    {
        sequence->getBpmAt({});
        publish();
        sequence->addSelectableListener(this);
    }

    ~TempoSnapshot() override
    {
        if (sequence)
            sequence->removeSelectableListener(this);
    }

    double bpmAt(te::TimePosition time)
    {
        readers.fetch_add(1);
        const auto bpm = published.load()->getBpmAt(time);
        readers.fetch_sub(1);
        return bpm;
    }

private:
    void selectableObjectChanged(te::Selectable*) override { publish(); }
    void selectableObjectAboutToBeDeleted(te::Selectable*) override { sequence = nullptr; }

    void publish()
    {
        auto next = std::make_unique<const tracktion::tempo::Sequence>(sequence->getInternalSequence());
        if (current)
            retired.push_back(std::move(current));
        current = std::move(next);
        published.store(current.get());
        if (readers.load() == 0)
            retired.clear();
    }

    te::TempoSequence* sequence;
    std::atomic<const tracktion::tempo::Sequence*> published { nullptr };
    std::atomic<int> readers { 0 };
    std::unique_ptr<const tracktion::tempo::Sequence> current;
    std::vector<std::unique_ptr<const tracktion::tempo::Sequence>> retired;
};

template<Kind kind>
class ModulationProcessor
{
public:
    void prepare(ju::dsp::ProcessSpec spec, const Values& values)
    {
        rate = static_cast<float>(spec.sampleRate);
        referenceDelay = ju::roundToInt(rate * .018f);
        if constexpr (kind == flanger || kind == vibrato || kind == doubler)
        {
            line.setMaximumDelayInSamples(static_cast<int>(std::ceil(rate * .155f)) + 4);
            line.prepare(spec);
        }
        for (auto& control : controls)
            control.reset(rate, .025);
        for (auto& weight : modes)
            weight.reset(rate, .012);
        set(values);
        for (auto& control : controls)
            control.setCurrentAndTargetValue(control.getTargetValue());
        for (auto& weight : modes)
            weight.setCurrentAndTargetValue(weight.getTargetValue());
        reset();
    }

    float latency() const { return static_cast<float>(referenceDelay); }

    void reset()
    {
        phase = .25f;
        grains = { .25f, .75f };
        channels = {};
        envelope = 0;
        if constexpr (kind == flanger || kind == vibrato || kind == doubler)
            line.reset();
    }

    void process(Block block, const Values& settings)
    {
        set(settings);
        for (size_t frame = 0; frame < block.getNumSamples(); ++frame)
        {
            Values v {};
            for (size_t i = 0; i < definitions[kind].parameters.size() - (hasSync(kind) ? 2 : 0); ++i)
                v[i] = controls[i].getNextValue();
            std::array<float, 4> weights {};
            if constexpr (kind == phaser || kind == tremolo)
                for (size_t i = 0; i < modes.size(); ++i)
                    weights[i] = modes[i].getNextValue();

            if constexpr (kind == wah)
            {
                float peak = 0;
                for (size_t ch = 0; ch < block.getNumChannels(); ++ch)
                    peak = std::max(peak, std::abs(block.getSample(static_cast<int>(ch), static_cast<int>(frame))));
                envelope += (peak > envelope ? v[3] : v[4]) * (peak - envelope);
            }
            for (size_t ch = 0; ch < block.getNumChannels(); ++ch)
            {
                auto& sample = block.getChannelPointer(ch)[frame];
                auto& c = channels[ch];
                if constexpr (kind == flanger)
                {
                    const auto lfo = wave(ch, v[4]);
                    const auto delayMs = v[2] + std::min(v[2] - .22f, 5.0f) * v[1] * lfo;
                    const auto wet = line.popSample(static_cast<int>(ch), delayMs * rate * .001f);
                    line.pushSample(static_cast<int>(ch), sample + v[3] * ju::jlimit(-4.f, 4.f, wet));
                    sample = (sample + v[5] * (wet - sample)) * v[6];
                }
                else if constexpr (kind == phaser)
                {
                    const auto hz = ju::jlimit(25.f, rate * .38f, v[2] * std::exp2(2.25f * v[1] * wave(ch, v[5])));
                    const auto g = std::tan(pi * hz / rate);
                    const auto coefficient = (g - 1) / (g + 1);
                    auto stage = sample + v[3] * ju::jlimit(-4.f, 4.f, c.feedback);
                    float wet = 0;
                    for (size_t i = 0; i < c.allpass.size(); ++i)
                    {
                        const auto out = coefficient * stage + c.allpass[i];
                        c.allpass[i] = stage - coefficient * out;
                        stage = out;
                        if (i == 3) wet += weights[0] * out;
                        if (i == 5) wet += weights[1] * out;
                        if (i == 7) wet += weights[2] * out;
                        if (i == 11) wet += weights[3] * out;
                    }
                    c.feedback = wet;
                    sample = (sample + v[6] * (wet - sample)) * v[7];
                }
                else if constexpr (kind == tremolo)
                {
                    const auto p = channelPhase(ch, v[3]);
                    const auto sine = std::sin(2 * pi * p);
                    const auto triangle = 1 - 4 * std::abs(wrap(p + .25f) - .5f);
                    // Rounded square edges, at least 1.5 ms at the current rate.
                    const auto square = ju::jlimit(-1.f, 1.f, sine / ju::jlimit(.012f, .8f, 2 * pi * v[0] * .0015f));
                    const auto lfo = weights[0] * sine + weights[1] * triangle + weights[2] * square;
                    sample *= (1 - .5f * v[1] * (1 - lfo)) * v[4];
                }
                else if constexpr (kind == vibrato)
                {
                    const auto offset = std::min(.016f, (std::exp2(v[1] / 1200.f) - 1.f) / (2 * pi * v[0]));
                    const auto dry = line.popSample(static_cast<int>(ch), static_cast<float>(referenceDelay), false);
                    const auto wet = line.popSample(static_cast<int>(ch), referenceDelay + offset * rate * wave(ch, v[2]));
                    line.pushSample(static_cast<int>(ch), sample);
                    sample = (dry + v[3] * (wet - dry)) * v[4];
                }
                else if constexpr (kind == doubler)
                {
                    constexpr float grain = .018f;
                    const auto p = grains[ch];
                    const auto q = p < .5f ? p + .5f : p - .5f;
                    const auto weight = .5f - .5f * std::cos(2 * pi * p);
                    const auto first = line.popSample(static_cast<int>(ch), (v[0] + p * grain) * rate, false);
                    const auto second = line.popSample(static_cast<int>(ch), (v[0] + q * grain) * rate);
                    line.pushSample(static_cast<int>(ch), sample);
                    const auto wet = weight * first + (1 - weight) * second;
                    const auto drift = (std::exp2(v[1] * (ch == 0 ? -1.f : 1.f) / 1200.f) - 1.f) / (grain * rate);
                    grains[ch] = wrap(p - drift);
                    c.feedback = wet;
                }
                else
                {
                    const auto amount = 1 - 1 / (1 + envelope * v[0]);
                    const auto hz = ju::jlimit(35.f, rate * .38f, v[1] * std::exp2(3.4f * amount * v[5]));
                    const auto g = std::tan(pi * hz / rate);
                    const auto damping = 1 / v[2];
                    const auto band = (c.integrator1 + g * (sample - c.integrator2)) / (1 + g * (g + damping));
                    const auto low = c.integrator2 + g * band;
                    c.integrator1 = 2 * band - c.integrator1;
                    c.integrator2 = 2 * low - c.integrator2;
                    sample = (sample + v[6] * (band * damping * 1.5f - sample)) * v[7];
                }
            }
            if constexpr (kind == doubler)
            {
                const auto mono = block.getNumChannels() == 2 ? .5f * (channels[0].feedback + channels[1].feedback)
                                                               : channels[0].feedback;
                for (size_t ch = 0; ch < block.getNumChannels(); ++ch)
                {
                    auto& sample = block.getChannelPointer(ch)[frame];
                    const auto wet = mono + v[2] * (channels[ch].feedback - mono);
                    sample = (sample + v[3] * (wet - sample)) * v[4];
                }
            }
            else if constexpr (hasSync(kind))
                phase = wrap(phase + v[0] / rate);
        }
    }

private:
    static constexpr auto pi = ju::MathConstants<float>::pi;
    static float wrap(float p) { return p - std::floor(p); }
    float channelPhase(size_t ch, float spread) const { return wrap(phase + static_cast<float>(ch) * .5f * spread); }
    float wave(size_t ch, float spread) const { return std::sin(2 * pi * channelPhase(ch, spread)); }

    void set(Values v)
    {
        constexpr auto n = definitions[kind].parameters.size() - (hasSync(kind) ? 2 : 0);
        for (size_t i = 0; i < n; ++i)
        {
            if (definitions[kind].parameters[i].units == Units::percent)
                v[i] *= .01f;
            if (i == n - 1)
                v[i] = ju::Decibels::decibelsToGain(v[i]);
        }
        if constexpr (kind == doubler)
            v[0] *= .001f;
        if constexpr (kind == wah)
        {
            v[0] = ju::Decibels::decibelsToGain(v[0]) * 4;
            v[3] = 1 - std::exp(-1000 / (v[3] * rate));
            v[4] = 1 - std::exp(-1000 / (v[4] * rate));
            v[5] = v[5] >= .5f ? -1.f : 1.f;
        }
        if constexpr (kind == phaser || kind == tremolo)
        {
            const auto selected = ju::roundToInt(v[kind == phaser ? 4 : 2]);
            for (size_t i = 0; i < modes.size(); ++i)
                modes[i].setTargetValue(static_cast<int>(i) == selected ? 1.f : 0.f);
        }
        for (size_t i = 0; i < n; ++i)
            controls[i].setTargetValue(v[i]);
    }

    struct Channel
    {
        std::array<float, 12> allpass {};
        float feedback = 0, integrator1 = 0, integrator2 = 0;
    };
    std::array<Channel, 2> channels {};
    std::array<Smooth, Values{}.size()> controls;
    std::array<Smooth, 4> modes;
    struct NoDelay {};
    std::conditional_t<kind == flanger || kind == vibrato || kind == doubler, DelayLine, NoDelay> line;
    std::array<float, 2> grains {};
    int referenceDelay = 0;
    float rate = 44100, phase = .25f, envelope = 0;
};
}
