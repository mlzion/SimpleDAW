// Compile with the production SoundFontRenderContext.cpp and link FluidSynth.
#include "SoundFontRenderContext.h"

#include <algorithm>
#include <chrono>
#include <fstream>
#include <iostream>
#include <numeric>
#include <string>
#include <vector>

namespace
{
using Context = simpleDaw::SoundFontRenderContext;
using Clock = std::chrono::steady_clock;

long residentKiB()
{
    std::ifstream status("/proc/self/status");
    std::string line;
    while (std::getline(status, line))
        if (line.starts_with("VmRSS:"))
            return std::stol(line.substr(6));
    return -1;
}

double since(Clock::time_point start)
{
    return std::chrono::duration<double, std::micro>(Clock::now() - start).count();
}
}

int main(int argc, char** argv)
{
    if (argc != 5)
        return 2;
    const int rate = std::stoi(argv[2]), frames = std::stoi(argv[3]), tracks = std::stoi(argv[4]);
    if (tracks < 1 || tracks > Context::maxTracks)
        return 2;
    const auto baseline = residentKiB();
    auto engine = std::make_unique<Context>(rate, frames);
    const auto loadStart = Clock::now();
    const int bank = engine->loadLibrary(argv[1]);
    const auto loadTime = since(loadStart);
    if (bank < 0 || engine->loadLibrary(argv[1]) != bank || engine->libraryCount() != 1)
        return 1;
    const auto loaded = residentKiB();
    std::vector<float> samples(static_cast<std::size_t>(2 * tracks * frames));
    Context::StereoOutputs output {};
    for (int track = 0; track < tracks; ++track)
    {
        output[track] = {samples.data() + 2 * track * frames, samples.data() + (2 * track + 1) * frames};
        constexpr std::array programs {0, 4, 24, 33, 48, 56, 73};
        if (!engine->select(track, {bank, 0, programs[track % programs.size()]}))
            return 1;
    }
    constexpr int blocks = 700;
    std::vector<double> times(blocks);
    int peakVoices = 0;
    for (int block = 0; block < blocks; ++block)
    {
        Context::MidiInputs input {};
        std::array<std::array<Context::MidiEvent, 5>, Context::maxTracks> events {};
        const auto phase = block % 64;
        if (phase == 0 || phase == 32)
            for (int track = 0; track < tracks; ++track)
            {
                const bool on = phase == 0;
                const auto root = static_cast<unsigned char>(42 + track % 12);
                events[track][0] = {0, 0xb0, 64, static_cast<unsigned char>(on ? 127 : 0)};
                for (unsigned i = 1; i < 5; ++i)
                    events[track][i] = {frames / 2, static_cast<unsigned char>(on ? 0x90 : 0x80),
                                        static_cast<unsigned char>(root + 4 * (i - 1)),
                                        static_cast<unsigned char>(on ? 84 + i : 0)};
                input[track] = events[track];
            }
        const auto start = Clock::now();
        if (!engine->render(frames, input, output))
            return 1;
        times[block] = since(start);
        peakVoices = std::max(peakVoices, engine->activeVoices());
    }
    const auto active = residentKiB();
    for (int track = 0; track < tracks; ++track)
        engine->panic(track);
    if (!engine->render(frames, {}, output) || engine->activeVoices() != 0)
        return 1;
    engine.reset();
    const auto released = residentKiB();
    std::sort(times.begin(), times.end());
    const auto deadline = 1.0e6 * frames / rate;
    std::cout << rate << ',' << frames << ',' << tracks << ','
              << std::accumulate(times.begin(), times.end(), 0.0) / blocks << ','
              << times[blocks * 95 / 100 - 1] << ',' << times[blocks * 99 / 100 - 1] << ','
              << times.back() << ',' << std::count_if(times.begin(), times.end(), [&](double t) { return t > deadline; })
              << ',' << peakVoices << ',' << baseline << ',' << loaded << ',' << active << ','
              << released << ',' << loadTime << '\n';
}
