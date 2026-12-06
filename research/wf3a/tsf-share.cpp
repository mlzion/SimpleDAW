// Prototype against the separately fetched, pinned TinySoundFont header.
#define TSF_IMPLEMENTATION
#include <tsf.h>
#include <algorithm>
#include <array>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

long rss()
{
    std::ifstream status("/proc/self/status");
    std::string line;
    while (std::getline(status, line))
        if (line.rfind("VmRSS:", 0) == 0)
            return std::stol(line.substr(6));
    return -1;
}

int main(int argc, char** argv)
{
    if (argc != 2)
        return 2;
    const auto baseline = rss();
    auto* bank = tsf_load_filename(argv[1]);
    if (!bank)
        return 1;
    const auto loaded = rss();
    std::vector<tsf*> tracks;
    for (int i = 0; i < 16; ++i)
    {
        auto* track = tsf_copy(bank);
        if (!track || track->fontSamples != bank->fontSamples || track->presets != bank->presets)
            return 1;
        tsf_set_output(track, TSF_STEREO_INTERLEAVED, 48000, 0);
        if (!tsf_set_max_voices(track, 64) || !tsf_channel_set_presetnumber(track, 0, i % 2 ? 4 : 0, 0))
            return 1;
        tracks.push_back(track);
    }
    const auto copied = rss();
    tsf_close(bank);
    tsf_channel_note_on(tracks[0], 0, 60, .8f);
    std::array<float, 1024> instrument{}, silent{};
    tsf_render_float(tracks[0], instrument.data(), 512, 0);
    tsf_render_float(tracks[1], silent.data(), 512, 0);
    if (std::none_of(instrument.begin(), instrument.end(), [](float v) { return v != 0; }) ||
        std::any_of(silent.begin(), silent.end(), [](float v) { return v != 0; }))
        return 1;
    for (auto* track : tracks)
        tsf_close(track);
    std::cout << "baseline_kib,loaded_kib,copied_kib,released_kib\n";
    std::cout << baseline << ',' << loaded << ',' << copied << ',' << rss() << '\n';
}
