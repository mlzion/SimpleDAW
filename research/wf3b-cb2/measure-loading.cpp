// FluidSynth 2.4.4, one fresh process per library, mode and track count.
#include <fluidsynth.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <memory>
#include <string>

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
    if (argc != 4)
        return 2;
    const int dynamic = std::stoi(argv[2]), tracks = std::stoi(argv[3]);
    constexpr int blockSize = 128;
    constexpr int sampleRate = 48000;
    constexpr double budget = 1000.0 * blockSize / sampleRate;
    if (tracks < 1 || tracks > 24)
        return 2;

    std::unique_ptr<fluid_settings_t, decltype(&delete_fluid_settings)> settings(new_fluid_settings(), delete_fluid_settings);
    fluid_settings_setint(settings.get(), "synth.dynamic-sample-loading", dynamic);
    fluid_settings_setint(settings.get(), "synth.midi-channels", 32);
    fluid_settings_setint(settings.get(), "synth.audio-channels", 24);
    fluid_settings_setint(settings.get(), "synth.audio-groups", 24);
    fluid_settings_setint(settings.get(), "synth.polyphony", 256);
    fluid_settings_setint(settings.get(), "synth.threadsafe-api", 0);
    fluid_settings_setint(settings.get(), "synth.reverb.active", 0);
    fluid_settings_setint(settings.get(), "synth.chorus.active", 0);
    fluid_settings_setnum(settings.get(), "synth.sample-rate", sampleRate);
    std::unique_ptr<fluid_synth_t, decltype(&delete_fluid_synth)> synth(new_fluid_synth(settings.get()), delete_fluid_synth);
    const auto baseline = rss();
    auto start = Clock::now();
    const int bank = fluid_synth_sfload(synth.get(), argv[1], 0);
    const double load = elapsed(start);
    if (bank < 0 || fluid_synth_sfcount(synth.get()) != 1)
        return 1;
    const auto loaded = rss();
    start = Clock::now();
    if (fluid_synth_program_select(synth.get(), 0, bank, 0, 0) != FLUID_OK)
        return 1;
    const auto first = elapsed(start);
    const auto one = rss();
    constexpr std::array programs {0, 4, 24, 33, 40, 48, 56, 73};
    for (int t = 1; t < tracks; ++t)
        if (fluid_synth_program_select(synth.get(), t, bank, 0, programs[t % programs.size()]) != FLUID_OK)
            return 1;
    const auto selected = rss();

    std::array<std::array<float, blockSize>, 48> audio {};
    std::array<float*, 48> channels {};
    const auto render = [&] {
        for (std::size_t n = 0; n < channels.size(); ++n)
        {
            audio[n].fill(0);
            channels[n] = audio[n].data();
        }
        return fluid_synth_process(synth.get(), blockSize, 0, nullptr, 48, channels.data()) == FLUID_OK;
    };
    for (int track = 0; track < tracks; ++track)
        fluid_synth_noteon(synth.get(), track, 60 + track % 12, 100);
    for (int n = 0; n < 16; ++n)
        if (!render())
            return 1;

    std::array<double, 24> switchTimes {};
    unsigned overBudget = 0, silent = 0;
    double maxStep = 0.0;
    for (std::size_t n = 0; n < switchTimes.size(); ++n)
    {
        // Match the production same-bank handoff: select, clear old voices,
        // then accept a new note in this block. Count synthetic block misses.
        const float prior = audio[0].back();
        start = Clock::now();
        if (fluid_synth_program_select(synth.get(), 0, bank, 0, programs[(n + 1) % programs.size()]) != FLUID_OK)
            return 1;
        switchTimes[n] = elapsed(start);
        fluid_synth_cc(synth.get(), 0, 64, 0);
        fluid_synth_all_sounds_off(synth.get(), 0);
        fluid_synth_noteon(synth.get(), 0, int(60 + n % 7), 100);
        if (!render())
            return 1;
        overBudget += elapsed(start) > budget;
        maxStep = std::max(maxStep, std::abs(double(audio[0].front()) - prior));
        silent += std::all_of(audio[0].begin(), audio[0].end(), [](float v) { return v == 0; });
        for (int block = 0; block < 7; ++block)
            if (!render())
                return 1;
    }
    const auto switched = rss();
    for (int t = 0; t < tracks; ++t)
    {
        fluid_synth_all_sounds_off(synth.get(), t);
        fluid_synth_unset_program(synth.get(), t);
    }
    if (!render())
        return 1;
    const auto deselected = rss();
    synth.reset();
    const auto destroyed = rss();
    std::sort(switchTimes.begin(), switchTimes.end());
    std::printf("%d,%d,%.3f,%.3f,%.3f,%.3f,%ld,%ld,%ld,%ld,%ld,%ld,%ld,%u,%u,%.6f\n",
                dynamic, tracks, load, first, switchTimes[switchTimes.size() / 2], switchTimes.back(),
                baseline, loaded, one, selected, switched, deselected, destroyed, overBudget, silent, maxStep);
}
