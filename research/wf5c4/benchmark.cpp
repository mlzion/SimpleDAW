// SPDX-License-Identifier: AGPL-3.0-only
#include <juce_dsp/juce_dsp.h>
#include "NAM/get_dsp.h"
#include "NAM/slimmable.h"
#include <numbers>
namespace iplug { inline constexpr double PI = std::numbers::pi; }
inline constexpr int DEFAULT_BLOCK_SIZE = 512;
#include "ResamplingContainer.h"
#include <chrono>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <numbers>
#include <string_view>
#if defined(__linux__)
#include <dlfcn.h>
#endif

namespace ju = juce;
namespace libraryFx
{
enum class Units { db, percent };
struct Parameter { const char* id; const char* name; Units units; float low, high, initial; };
}
#include "NativePlexi.h"
#include "AmplifierVoices.h"

namespace
{
using Clock = std::chrono::steady_clock;
using Audio = ju::AudioBuffer<float>;
using Block = ju::dsp::AudioBlock<float>;

class Processor
{
public:
    virtual ~Processor() = default;
    virtual void process(Audio&) = 0;
    virtual int latency() const = 0;
};

template<int channels>
class Capture final : public Processor
{
public:
    Capture(const std::filesystem::path& path, bool lite, int rate, int block)
    {
        nam::DspLoadOptions options;
        options.prewarm = false;
        for (auto& model : models)
        {
            model = nam::get_dsp(path, options);
            if (lite)
            {
                auto* slimmable = dynamic_cast<nam::SlimmableModel*>(model.get());
                if (!slimmable)
                    throw std::runtime_error("Lite requires a slimmable model");
                slimmable->SetSlimmableSize(0.0);
            }
        }
        const auto expected = models.front()->GetExpectedSampleRate();
        const double modelRate = expected > 0 ? expected : 48000.0;
        if (modelRate != rate)
        {
            converter = std::make_unique<Converter>(modelRate);
            converter->Reset(rate, block);
        }
        for (auto& model : models)
            model->Reset(modelRate, block * 2 + 32);
        render = [this](float** input, float** output, int frames) {
            for (int channel = 0; channel < channels; ++channel)
                models[channel]->process(input + channel, output + channel, frames);
        };
    }

    void process(Audio& audio) override
    {
        std::array<float*, channels> pointers {};
        for (int i = 0; i < channels; ++i)
            pointers[i] = audio.getWritePointer(i);
        if (converter)
            converter->ProcessBlock(pointers.data(), pointers.data(), audio.getNumSamples(), render);
        else
            render(pointers.data(), pointers.data(), audio.getNumSamples());
    }

    int latency() const override { return converter ? converter->GetLatency() : 0; }

private:
    using Converter = dsp::ResamplingContainer<float, channels>;
    std::array<std::unique_ptr<nam::DSP>, channels> models;
    std::unique_ptr<Converter> converter;
    typename Converter::BlockProcessFunc render;
};

class Plexi final : public Processor
{
public:
    Plexi(int rate, int block) { voice.prepare({ double(rate), ju::uint32(block), 2 }, knobs); }
    void process(Audio& audio) override { voice.process(Block(audio), knobs); }
    int latency() const override { return ju::roundToInt(voice.latency()); }

private:
    const americanClean::PlexiKnobs knobs { 0, 12, 5, 6, 5, 5, -6 };
    americanClean::NativePlexi voice;
};

class NativeVoice final : public Processor
{
public:
    NativeVoice(int rate, int block) : voice(americanClean::Model::modern)
    {
        voice.prepare({ double(rate), ju::uint32(block), 2 }, knobs, knobs.size(), 2);
    }
    void process(Audio& audio) override { voice.process(Block(audio), knobs); }
    int latency() const override { return ju::roundToInt(voice.latency()); }

private:
    const americanClean::Knobs knobs { 0, 20, 4, 5, 5, 5, 4, -6 };
    americanClean::AmplifierVoice voice;
};

long rssKiB()
{
    std::ifstream stream("/proc/self/status");
    for (std::string line; std::getline(stream, line);)
        if (line.starts_with("VmRSS:"))
            return std::stol(line.substr(6));
    return -1;
}

using Path = std::filesystem::path;
std::unique_ptr<Processor> create(std::string_view kind, int channels, int rate, int block, const Path& a2, const Path& a1)
{
    if (kind == "plexi")
        return std::make_unique<Plexi>(rate, block);
    if (kind == "modern")
        return std::make_unique<NativeVoice>(rate, block);
    const auto& path = kind == "a1" ? a1 : a2;
    return channels == 1 ? std::unique_ptr<Processor>(std::make_unique<Capture<1>>(path, kind == "lite", rate, block))
                         : std::unique_ptr<Processor>(std::make_unique<Capture<2>>(path, kind == "lite", rate, block));
}

void initialiseInput(Audio& fixture, int rate)
{
    for (int channel = 0; channel < fixture.getNumChannels(); ++channel)
        for (int i = 0; i < fixture.getNumSamples(); ++i)
        {
            const auto phase = 2 * std::numbers::pi * i / rate;
            fixture.setSample(channel, i, float(.15 * std::sin(phase * (173 + 23 * channel))
                + .06 * std::sin(phase * (1543 + 17 * channel))));
        }
}

// Prepared A/B crossfade for bounded model handoff. Both engines stay warm
// in this experiment. A production worker would retire A off the audio thread.
void renderFixture(std::string_view kind, const Path& a2, const Path& a1, const Path& input, const Path& output)
{
    constexpr int rate = 48000, block = 128;
    auto first = create(kind == "switch" ? "full" : kind, 1, rate, block, a2, a1);
    auto second = kind == "switch" ? create("lite", 1, rate, block, a2, a1) : nullptr;
    std::ifstream source(input, std::ios::binary);
    std::ofstream destination(output, std::ios::binary);
    if (!source || !destination)
        throw std::runtime_error("cannot open input or output");
    Audio a(1, block), b(1, block);
    int64_t processed = 0;
    const auto switchFrame = rate + rate / 4;
    while (source.read(reinterpret_cast<char*>(a.getWritePointer(0)), sizeof(float) * block))
    {
        if (second)
            b.copyFrom(0, 0, a, 0, 0, block);
        first->process(a);
        if (second)
            second->process(b);
        for (int i = 0; i < block; ++i)
        {
            auto& sample = a.getWritePointer(0)[i];
            if (second)
            {
                const auto alpha = std::clamp(float(processed + i - switchFrame) / 1680.f, 0.f, 1.f);
                sample = (1.f - alpha) * sample + alpha * b.getSample(0, i);
            }
            if (!std::isfinite(sample))
                throw std::runtime_error("non-finite render");
        }
        destination.write(reinterpret_cast<const char*>(a.getReadPointer(0)), sizeof(float) * block);
        processed += block;
    }
    if (processed == 0 || source.gcount() != 0 || !destination)
        throw std::runtime_error("use a nonempty float32 fixture padded to a 128-frame multiple");
}


int benchmark(std::string_view kind, int rate, int block, int channels, int tracks, const Path& a2, const Path& a1)
{
    constexpr int blocks = 384;
    const auto mixed = kind.starts_with("mixed-");
    const auto rssStart = rssKiB();
    std::vector<std::unique_ptr<Processor>> processors;
    auto modelLatency = -1;
    const auto loadStart = Clock::now();
    for (int i = 0; i < tracks; ++i)
    {
        auto type = kind;
        if (mixed)
            type = i % 4 == 0 ? kind.substr(6) : i % 2 == 0 ? "modern" : "plexi";
        processors.push_back(create(type, channels, rate, block, a2, a1));
        if (i == 0)
            modelLatency = processors.back()->latency();
    }
    const double loadMs = std::chrono::duration<double, std::milli>(Clock::now() - loadStart).count();
    Audio fixture(channels, block), work(channels, block);
    initialiseInput(fixture, rate);
    const auto run = [&] {
        for (const auto& processor : processors)
        {
            for (int channel = 0; channel < channels; ++channel)
                work.copyFrom(channel, 0, fixture, channel, 0, block);
            processor->process(work);
        }
    };
    for (int i = 0; i < 8; ++i)
        run();
    const auto rssEnd = rssKiB();

#if defined(__linux__)
    const auto begin = reinterpret_cast<void(*)()>(dlsym(RTLD_DEFAULT, "wf5c_begin"));
    const auto end = reinterpret_cast<void(*)(uint64_t*)>(dlsym(RTLD_DEFAULT, "wf5c_end"));
    std::array<uint64_t, 3> audit {};
    if (begin && end)
    {
        begin();
        for (int i = 0; i < 32; ++i)
            run();
        end(audit.data());
    }
#else
    const std::array<uint64_t, 3> audit {};
#endif
    std::array<double, blocks> times {};
    for (auto& time : times)
    {
        const auto start = Clock::now();
        run();
        time = std::chrono::duration<double, std::micro>(Clock::now() - start).count();
    }
    if (!std::isfinite(work.getMagnitude(0, block)))
        throw std::runtime_error("non-finite output");
    std::sort(times.begin(), times.end());
    std::cout << kind << ',' << rate << ',' << block << ',' << channels << ',' << tracks << ',' << std::fixed
              << std::setprecision(3) << times[364] << ',' << times[380] << ',' << times.back() << ',' << modelLatency
              << ',' << rssEnd - rssStart << ',' << loadMs << ',' << audit[0] << ',' << audit[1] << ',' << audit[2] << '\n';
    return 0;
}
}

int main(int argc, char** argv)
try
{
    if (argc == 7 && std::string_view(argv[1]) == "render")
    {
        renderFixture(argv[2], argv[3], argv[4], argv[5], argv[6]);
        return 0;
    }
    if (argc != 8)
        throw std::runtime_error("usage: wf5c4 KIND RATE BLOCK CHANNELS TRACKS A2.nam A1.nam");
    return benchmark(argv[1], std::stoi(argv[2]), std::stoi(argv[3]), std::stoi(argv[4]), std::stoi(argv[5]), argv[6], argv[7]);
}
catch (const std::exception& exception)
{
    std::cerr << exception.what() << '\n';
    return 1;
}
