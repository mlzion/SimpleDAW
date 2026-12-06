// Compare the CB2 shared whole-bank renderer and the CB3 isolated dynamic renderers.
#include "SoundFontRenderContext.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

using Render = simpleDaw::SoundFontRenderContext;
using Clock = std::chrono::steady_clock;

static double elapsed(Clock::time_point start)
{
    return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
}

static long rss()
{
    std::ifstream status("/proc/self/status");
    std::string line;
    while (std::getline(status, line))
        if (line.starts_with("VmRSS:"))
            return std::stol(line.substr(6));
    return -1;
}

int main(int argc, char** argv)
{
    if (argc != 5)
        return 2;
    const std::string file = argv[1];
    const bool dynamic = std::stoi(argv[2]) != 0;
    const int tracks = std::stoi(argv[3]);
    const bool varied = std::stoi(argv[4]) != 0;
    if (tracks < 1 || tracks > Render::maxTracks)
        return 2;

    constexpr std::array programs {0, 4, 24, 33, 40, 48, 56, 73};
    const auto baseline = rss();
    const auto start = Clock::now();
    std::vector<std::unique_ptr<Render>> renderers;
    const auto addRenderer = [&] {
        renderers.push_back(std::make_unique<Render>(48000, 128, dynamic ? 64 : 256, dynamic));
        return renderers.back()->loadLibrary(file);
    };
    int bank = addRenderer();
    auto& first = *renderers.front();
    if (!first.select(0, {bank, 0, 0}))
        return 1;
    const auto firstMs = elapsed(start);
    const auto firstRss = rss();

    for (int track = 1; track < tracks; ++track)
    {
        const auto program = varied ? programs[static_cast<std::size_t>(track) % programs.size()] : 0;
        if (dynamic)
            bank = addRenderer();
        if (!renderers.back()->select(dynamic ? 0 : track, {bank, 0, program}))
            return 1;
    }
    const auto allMs = elapsed(start);
    const auto allRss = rss();

    Render::MidiInputs inputs {};
    Render::StereoOutputs outputs {};
    std::array<Render::MidiEvent, Render::maxTracks> notes {};
    for (int track = 0; track < tracks; ++track)
        notes[static_cast<std::size_t>(track)] = {0, 0x90, static_cast<unsigned char>(60 + track % 12), 105};
    for (std::size_t i = 0; i < notes.size(); ++i)
        inputs[i] = {&notes[i], 1};
    for (auto& renderer : renderers)
        if (!renderer->render(128, inputs, outputs))
            return 1;
    auto switched = Clock::now();
    if (dynamic)
        bank = addRenderer();
    if (!renderers.back()->select(0, {bank, 0, 88}))
        return 1;
    const auto switchMs = elapsed(switched);
    const auto overlapRss = rss();

    std::array<double, 400> times {};
    for (auto& time : times)
    {
        const auto block = Clock::now();
        for (auto& renderer : renderers)
            if (!renderer->render(128, {}, outputs))
                return 1;
        time = elapsed(block);
    }
    std::sort(times.begin(), times.end());
    renderers.clear();
    std::printf("%d,%d,%d,%.3f,%.3f,%.3f,%ld,%ld,%ld,%ld,%ld,%.3f,%.3f,%zu\n",
                dynamic, tracks, varied, firstMs, allMs, switchMs, baseline, firstRss, allRss, overlapRss,
                rss(), times[395], times.back(),
                static_cast<std::size_t>(std::count_if(times.begin(), times.end(), [](double t) { return t > 2.667; })));
}
