// WF3A research harness. Link to libfluidsynth using pkg-config.
#include <fluidsynth.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iostream>
#include <numeric>
#include <stdexcept>
#include <string>
#include <vector>

using Clock = std::chrono::steady_clock;

#ifdef __linux__
#include <sys/resource.h>
extern "C" void wf3a_probe_scope(int) __attribute__((weak));
extern "C" unsigned long wf3a_probe_count(int) __attribute__((weak));
#endif

static long rssKiB()
{
    std::ifstream status("/proc/self/status");
    std::string line;
    while (std::getline(status, line))
        if (line.rfind("VmRSS:", 0) == 0)
            return std::stol(line.substr(6));
    return -1;
}

static void check(int result)
{
    if (result == FLUID_FAILED)
        throw std::runtime_error("FluidSynth call failed");
}

static double elapsedUs(Clock::time_point begin)
{
    return std::chrono::duration<double, std::micro>(Clock::now() - begin).count();
}

int main(int argc, char** argv)
{
    if (argc != 5 && argc != 6)
    {
        std::cerr << "usage: bench bank.sf2 rate frames soundfont_tracks [mixed|musical]\n";
        return 2;
    }
    const int rate = std::stoi(argv[2]);
    const int frames = std::stoi(argv[3]);
    const int tracks = std::stoi(argv[4]);
    const std::string mode = argc == 6 ? argv[5] : "";
    const bool musical = mode == "musical";
    const bool mixed = mode == "mixed" || musical;
    if (argc == 6 && (!mixed || tracks != 8))
        return 2;
    if (tracks < 1 || tracks > 24 || frames < 64 || frames > 512 || rate < 44100 || rate > 96000)
        return 2;

    const long baseline = rssKiB();
    auto* settings = new_fluid_settings();
    fluid_settings_setnum(settings, "synth.sample-rate", rate);
    fluid_settings_setint(settings, "synth.midi-channels", ((tracks + 15) / 16) * 16);
    fluid_settings_setint(settings, "synth.audio-channels", tracks);
    fluid_settings_setint(settings, "synth.audio-groups", tracks);
    fluid_settings_setint(settings, "synth.polyphony", 256);
    fluid_settings_setint(settings, "synth.threadsafe-api", 0);
    fluid_settings_setint(settings, "synth.cpu-cores", 1);
    fluid_settings_setint(settings, "synth.dynamic-sample-loading", 0);
    fluid_settings_setint(settings, "synth.reverb.active", 0);
    fluid_settings_setint(settings, "synth.chorus.active", 0);
    auto* synth = new_fluid_synth(settings);
    if (!synth)
        return 1;
    const long beforeLoad = rssKiB();
    const auto loadBegin = Clock::now();
    const int bank = fluid_synth_sfload(synth, argv[1], 0);
    const double loadUs = elapsedUs(loadBegin);
    check(bank);
    const long loaded = rssKiB();
    const int programs[] = {0, 4, 24, 27, 32, 33, 48, 56, 73, 19};
    for (int ch = 0; ch < tracks; ++ch)
        check(fluid_synth_program_select(synth, ch, bank, 0, programs[ch % 10]));

    std::vector<float> audio(2 * tracks * frames);
    std::vector<float*> outputs(2 * tracks);
    for (int i = 0; i < 2 * tracks; ++i)
        outputs[i] = audio.data() + i * frames;
    std::vector<float> audioTracks(mixed ? 16 * frames * 2 : 0);
    std::vector<float> mix(frames * 2);
    for (std::size_t i = 0; i < audioTracks.size(); ++i)
        audioTracks[i] = 0.02f * std::sin(static_cast<float>(i) * 0.031f);
    volatile float mixProbe = 0.0f;
    const auto render = [&] {
        std::fill(audio.begin(), audio.end(), 0.0f);
        check(fluid_synth_process(synth, frames, 0, nullptr, 2 * tracks, outputs.data()));
        if (mixed)
        {
            std::fill(mix.begin(), mix.end(), 0.0f);
            for (int track = 0; track < 24; ++track)
            {
                const float* input = track < tracks ? outputs[track * 2]
                    : audioTracks.data() + (track - tracks) * frames * 2;
                for (int i = 0; i < frames * 2; ++i)
                    mix[i] += input[i] * (0.80f - 0.01f * track);
            }
            mixProbe = mix[0];
        }
    };

    check(fluid_synth_noteon(synth, 0, 60, 100));
    for (int i = 0; i < 8; ++i)
        render();
    const bool sourceAudible = std::any_of(audio.begin(), audio.begin() + 2 * frames,
                                           [](float value) { return value != 0.0f; });
    const bool otherSilent = std::all_of(audio.begin() + 2 * frames, audio.end(),
                                        [](float value) { return value == 0.0f; });
    if (!sourceAudible || !otherSilent || fluid_synth_sfcount(synth) != 1)
        return 1;
    check(fluid_synth_all_sounds_off(synth, 0));

    const int callbacks = 8 * rate / frames;
    const int step = std::max(3, rate / ((musical ? 4 : 16) * frames));
    std::vector<double> processing(callbacks);
    int peakVoices = 0;
    int nonFinite = 0;
    double switchUs = 0;
    const int chord[] = {0, 4, 7, 11, 14, 19};
#ifdef __linux__
    struct rusage beforeScope{}, afterScope{};
    if (wf3a_probe_scope)
    {
        std::cerr << "WF3A_TIMED_BEGIN\n";
        getrusage(RUSAGE_THREAD, &beforeScope);
    }
#endif
    for (int block = 0; block < callbacks; ++block)
    {
#ifdef __linux__
        if (wf3a_probe_scope)
            wf3a_probe_scope(1);
#endif
        const auto begin = Clock::now();
        if (block % step == 0)
        {
            const int phrase = block / step;
            for (int ch = 0; ch < tracks; ++ch)
            {
                if (musical)
                {
                    const int root = ch == 4 || ch == 5 ? 36 : 55 + ch;
                    const bool chordTrack = ch <= 3 || ch == 6;
                    const int notes = chordTrack ? 3 : 1;
                    const int duration = ch <= 1 || ch == 6 ? 2 : 1;
                    if (ch <= 1 && (phrase % 8 == 0 || phrase % 8 == 6))
                        check(fluid_synth_cc(synth, ch, 64, phrase % 8 == 0 ? 127 : 0));
                    for (int note = 0; note < notes; ++note)
                    {
                        if (phrase >= duration)
                            fluid_synth_noteoff(synth, ch, root + (phrase - duration) % 5 + chord[note]);
                        if ((ch != 6 && ch != 7) || phrase % 2 == 0)
                            check(fluid_synth_noteon(synth, ch, root + phrase % 5 + chord[note],
                                                    63 + (phrase * 3 + 9 * note + ch) % 39));
                    }
                    continue;
                }
                if (phrase % 16 == 0 || phrase % 16 == 12)
                    check(fluid_synth_cc(synth, ch, 64, phrase % 16 == 0 ? 127 : 0));
                if (phrase > 2)
                    for (int interval : chord)
                        fluid_synth_noteoff(synth, ch, 43 + ((phrase - 3) % 5) + interval);
                for (int interval : chord)
                    fluid_synth_noteon(synth, ch, 43 + (phrase % 5) + interval, 61 + (phrase + ch + interval) % 53);
            }
        }
        if (block == callbacks / 2)
        {
            const auto switchBegin = Clock::now();
            check(fluid_synth_program_select(synth, 0, bank, 0, 4));
            switchUs = elapsedUs(switchBegin);
        }
        render();
        processing[block] = elapsedUs(begin);
#ifdef __linux__
        if (wf3a_probe_scope)
            wf3a_probe_scope(0);
#endif
        peakVoices = std::max(peakVoices, fluid_synth_get_active_voice_count(synth));
        nonFinite += static_cast<int>(std::count_if(audio.begin(), audio.end(),
                                                   [](float value) { return !std::isfinite(value); }));
    }
#ifdef __linux__
    if (wf3a_probe_scope)
    {
        getrusage(RUSAGE_THREAD, &afterScope);
        std::cerr << "WF3A_TIMED_END\n";
    }
#endif
    const long active = rssKiB();
    for (int ch = 0; ch < tracks; ++ch)
    {
        check(fluid_synth_cc(synth, ch, 64, 0));
        check(fluid_synth_all_notes_off(synth, ch));
    }
    for (int block = 0; block < rate * 8 / frames; ++block)
        render();
    const int tailVoices = fluid_synth_get_active_voice_count(synth);
    std::sort(processing.begin(), processing.end());
    const auto percentile = [&](double q) { return processing[std::ceil(q * callbacks) - 1]; };
    const auto deadlineUs = 1.0e6 * frames / rate;
    std::cout << rate << ',' << frames << ',' << tracks << ',' << callbacks << ','
              << std::accumulate(processing.begin(), processing.end(), 0.0) / callbacks << ','
              << percentile(.95) << ',' << percentile(.99) << ',' << processing.back() << ','
              << deadlineUs << ',' << std::count_if(processing.begin(), processing.end(),
                                                     [&](double us) { return us > deadlineUs; }) << ','
              << baseline << ',' << beforeLoad << ',' << loaded << ',' << active << ','
              << loadUs << ',' << switchUs << ',' << peakVoices << ',' << tailVoices << ',' << nonFinite << '\n';
    if (!std::isfinite(mixProbe))
        return 1;
#ifdef __linux__
    if (wf3a_probe_count)
        std::cerr << "alloc_like=" << wf3a_probe_count(0) << " free=" << wf3a_probe_count(1)
                  << " mutex_lock=" << wf3a_probe_count(2)
                  << " voluntary_switches=" << afterScope.ru_nvcsw - beforeScope.ru_nvcsw
                  << " involuntary_switches=" << afterScope.ru_nivcsw - beforeScope.ru_nivcsw << '\n';
#endif
    delete_fluid_synth(synth);
    delete_fluid_settings(settings);
    return nonFinite == 0 && tailVoices == 0 ? 0 : 1;
}
