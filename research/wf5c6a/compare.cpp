// SPDX-License-Identifier: AGPL-3.0-only
#include "pch.h"
#include <span>
#include <numbers>
#include <chrono>
#include <fstream>
#include <iostream>
#include <iomanip>
#include <dlfcn.h>

namespace ju = juce;
#include "native_pedals.h"
#include "native_clean.h"
#include "native_plexi.h"
#include "processors/drive/tube_screamer/TubeScreamerWDF.h"
#include "processors/tone/tube_screamer_tone/TubeScreamerToneWDF.h"
#include "processors/drive/mouse_drive/MouseDriveWDF.h"

using Audio = ju::AudioBuffer<float>;
using Block = ju::dsp::AudioBlock<float>;
using Clock = std::chrono::steady_clock;
struct Effect
{
    virtual ~Effect() = default;
    virtual void set(float, float) = 0;
    virtual void run(Block) = 0;
    virtual float latency() const = 0;
};

template<bool ts> class Candidate final : public Effect
{
public:
    Candidate(const ju::dsp::ProcessSpec& spec, int stages, float drive, float tone)
    {
        if (stages != 0)
        {
            over = std::make_unique<ju::dsp::Oversampling<float>>(spec.numChannels, stages,
                ju::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
            over->initProcessing(spec.maximumBlockSize);
        }
        rate = spec.sampleRate * (1 << stages);
        for (auto& c : channels)
        {
            c.drive.prepare(rate);
            if constexpr (ts) c.tone.prepare(rate);
            c.pot.reset(rate, .025);
            c.filter.reset(rate, .025);
            c.pot.setCurrentAndTargetValue(drive);
            c.filter.setCurrentAndTargetValue(tone);
        }
        dc = static_cast<float>(1 - std::exp(-2 * std::numbers::pi * 15 / rate));
        targetDrive = drive;
        targetTone = tone;
        Audio warm(spec.numChannels, spec.maximumBlockSize);
        for (int i = 0; i < 32768; i += spec.maximumBlockSize)
        {
            warm.clear();
            run(Block(warm));
        }
    }

    void set(float drive, float tone) override { targetDrive = drive; targetTone = tone; }
    float latency() const override { return over ? over->getLatencyInSamples() : 0; }

    void run(Block block) override
    {
        auto up = over ? over->processSamplesUp(block) : block;
        for (size_t ch = 0; ch < up.getNumChannels(); ++ch)
        {
            auto& c = channels[ch];
            c.pot.setTargetValue(targetDrive);
            c.filter.setTargetValue(targetTone);
            for (size_t i = 0; i < up.getNumSamples(); ++i)
            {
                auto& sample = up.getChannelPointer(ch)[i];
                const auto drive = c.pot.getNextValue();
                const auto tone = c.filter.getNextValue();
                if (drive != c.lastDrive)
                {
                    if constexpr (ts)
                        c.drive.setParameters(.05f * (std::pow(21.f, drive) - 1.f), 4.352e-9f, 1.906f, true);
                    else
                        c.drive.Rd_C4.setResistanceValue(1.f + MouseDriveWDF::Rdistortion * std::pow(drive, 5.f));
                    c.lastDrive = drive;
                }
                float result;
                if constexpr (ts)
                {
                    if (tone != c.lastTone)
                        c.tone.setParams(tone);
                    result = .5f * c.tone.processSample(c.drive.processSample(.5f * sample));
                }
                else
                {
                    if (tone != c.lastTone)
                    {
                        // Original harness post-clipping RAT Filter approximation.
                        const auto resistance = 1500.f + 100000.f * tone;
                        c.ratPole = static_cast<float>(1 - std::exp(-1 / (resistance * 3.3e-9 * rate)));
                    }
                    c.ratLow += c.ratPole * (c.drive.process(sample) - c.ratLow);
                    result = c.ratLow;
                }
                c.lastTone = tone;
                c.dcLow += dc * (result - c.dcLow);
                sample = result - c.dcLow;
            }
        }
        if (over)
            over->processSamplesDown(block);
    }

private:
    struct Channel
    {
        std::conditional_t<ts, TubeScreamerWDF, MouseDriveWDF> drive;
        struct NoTone {};
        std::conditional_t<ts, TubeScreamerToneWDF, NoTone> tone;
        ju::LinearSmoothedValue<float> pot, filter;
        float lastDrive = -1, lastTone = -1, ratLow = 0, ratPole = 0, dcLow = 0;
    };
    std::array<Channel, 2> channels;
    std::unique_ptr<ju::dsp::Oversampling<float>> over;
    double rate = 48000;
    float targetDrive = 0, targetTone = 0, dc = 0;
};

template<libraryFx::Kind kind> class Native final : public Effect
{
public:
    Native(ju::dsp::ProcessSpec spec, float drive, float tone)
    {
        values = kind == libraryFx::mid ? libraryFx::Values {8, 5000, 0, 100, 800, 6}
                                        : libraryFx::Values {12, 5000, 0, 100};
        set(drive, tone);
        core.prepare(spec, values);
    }
    void set(float drive, float tone) override
    {
        values[0] = (kind == libraryFx::mid ? 24 : 36) * drive;
        values[1] = 500.f * std::pow(24.f, tone);
    }
    void run(Block block) override { core.process(block, values); }
    float latency() const override { return core.latency(); }
private:
    libraryFx::DriveProcessor<kind> core;
    libraryFx::Values values {};
};

std::unique_ptr<Effect> make(std::string_view kind, const ju::dsp::ProcessSpec& s, int stages, float drive, float tone)
{
    if (kind == "ts") return std::make_unique<Candidate<true>>(s, stages, drive, tone);
    if (kind == "rat") return std::make_unique<Candidate<false>>(s, stages, drive, tone);
    if (kind == "native-mid") return std::make_unique<Native<libraryFx::mid>>(s, drive, tone);
    if (kind == "native-hard") return std::make_unique<Native<libraryFx::hard>>(s, drive, tone);
    throw std::runtime_error("unknown processor");
}

long rss()
{
    std::ifstream status("/proc/self/status");
    for (std::string line; std::getline(status, line);)
        if (line.starts_with("VmRSS:"))
            return std::stol(line.substr(6));
    return -1;
}

int benchmark(std::string_view kind, int rate, int frames, int channels, int count, int stages, bool sweep)
{
    auto base = rss();
    std::vector<std::unique_ptr<Effect>> effects;
    for (int n = 0; n < count; ++n)
        effects.push_back(make(kind, { double(rate), unsigned(frames), unsigned(channels) }, stages, .55f, .5f));
    Audio input(channels, frames), work(channels, frames);
    for (int ch = 0; ch < channels; ++ch)
        for (int i = 0; i < frames; ++i)
            input.setSample(ch, i, float(.21 * std::sin(2 * std::numbers::pi * i * (173 + ch * 22) / rate)
                + .06 * std::sin(2 * std::numbers::pi * i * (1379 + ch * 12) / rate)));
    auto run = [&](int iteration) {
        for (auto& effect : effects)
        {
            if (sweep)
            {
                const auto fraction = iteration % 2 == 0 ? .2f : .85f;
                effect->set(fraction, 1 - fraction);
            }
            for (int ch = 0; ch < channels; ++ch)
                work.copyFrom(ch, 0, input, ch, 0, frames);
            effect->run(Block(work));
        }
    };
    const ju::ScopedNoDenormals guard;
    for (int i = 0; i < 8; ++i) run(i);
    const auto resident = rss() - base;
    const auto startAudit = reinterpret_cast<void(*)()>(dlsym(RTLD_DEFAULT, "wf5c_begin"));
    const auto finishAudit = reinterpret_cast<void(*)(uint64_t*)>(dlsym(RTLD_DEFAULT, "wf5c_end"));
    std::array<uint64_t, 3> audit {};
    if (startAudit && finishAudit)
    {
        startAudit();
        for (int i = 0; i < 32; ++i) run(i);
        finishAudit(audit.data());
    }
    std::array<double, 384> times {};
    for (size_t i = 0; i < times.size(); ++i)
    {
        const auto start = Clock::now();
        run(static_cast<int>(i));
        times[i] = std::chrono::duration<double, std::micro>(Clock::now() - start).count();
    }
    for (int ch = 0; ch < channels; ++ch)
        for (int i = 0; i < frames; ++i)
            if (!std::isfinite(work.getSample(ch, i))) throw std::runtime_error("nonfinite");
    std::sort(times.begin(), times.end());
    std::cout << kind << ',' << rate << ',' << frames << ',' << channels << ',' << count << ',' << (kind == "native-mid" ? 1 : kind == "native-hard" ? 2 : 1 << stages)
              << ',' << sweep << ',' << std::fixed << std::setprecision(3) << times[364] << ',' << times[380] << ','
              << times.back() << ',' << effects.front()->latency() << ',' << resident << ',' << audit[0] << ','
              << audit[1] << ',' << audit[2] << '\n';
    return 0;
}

int render(std::string_view kind, float drive, float tone, int stages, std::string_view amp,
           const char* input, const char* output)
{
    constexpr int frames = 128, rate = 48000;
    const ju::dsp::ProcessSpec spec { rate, frames, 1 };
    auto effect = make(kind, spec, stages, drive, tone);
    americanClean::Core clean;
    const americanClean::Values cleanSettings { 0, 4, 5, 4, 6, 0, -6 };
    americanClean::NativePlexi plexi;
    const americanClean::PlexiKnobs plexiSettings {0, 12, 5, 6, 5, 5, -6};
    if (amp == "clean") clean.prepare(spec, 1, cleanSettings);
    if (amp == "plexi") plexi.prepare(spec, plexiSettings);
    std::ifstream source(input, std::ios::binary);
    std::ofstream destination(output, std::ios::binary);
    if (!source || !destination) throw std::runtime_error("cannot open fixture");
    Audio work(1, frames);
    const ju::ScopedNoDenormals guard;
    while (source.read(reinterpret_cast<char*>(work.getWritePointer(0)), frames * sizeof(float)))
    {
        effect->run(Block(work));
        if (amp == "clean") clean.process(Block(work), cleanSettings);
        if (amp == "plexi") plexi.process(Block(work), plexiSettings);
        for (int i = 0; i < frames; ++i)
            if (!std::isfinite(work.getSample(0, i))) throw std::runtime_error("nonfinite");
        destination.write(reinterpret_cast<const char*>(work.getReadPointer(0)), frames * sizeof(float));
    }
    if (source.gcount() != 0) throw std::runtime_error("expected full blocks");
    std::cout << effect->latency() + (amp == "clean" ? clean.latency() : amp == "plexi" ? plexi.latency() : 0) << '\n';
    return !destination;
}

int main(int argc, char** argv)
try
{
    if (argc != 9) throw std::runtime_error("bench KIND RATE FRAMES CHANNELS COUNT STAGES SWEEP | render KIND DRIVE TONE STAGES AMP INPUT OUTPUT");
    if (std::string_view(argv[1]) == "render")
        return render(argv[2], std::stof(argv[3]), std::stof(argv[4]), std::stoi(argv[5]), argv[6], argv[7], argv[8]);
    return benchmark(argv[2], std::stoi(argv[3]), std::stoi(argv[4]), std::stoi(argv[5]), std::stoi(argv[6]),
                     std::stoi(argv[7]), std::stoi(argv[8]) != 0);
}
catch (const std::exception& error)
{
    std::cerr << error.what() << '\n';
    return 1;
}
