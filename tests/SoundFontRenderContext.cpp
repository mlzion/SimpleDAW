#include "SoundFontRenderContext.h"

#include <algorithm>
#include <cstdlib>
#include <iostream>
#ifdef _WIN32
#include <filesystem>
#endif

int main()
{
    const auto fail = [](int code, const char* reason) {
        std::cerr << "SoundFont renderer: " << reason << " (code " << code << ")\n";
        return code;
    };
#ifdef _WIN32
    const auto* wide = _wgetenv(L"SIMPLEDAW_TEST_SF2");
    if (!wide)
        return fail(77, "SIMPLEDAW_TEST_SF2 is not set");
    const auto utf8 = std::filesystem::path(wide).u8string();
    const std::string path(utf8.begin(), utf8.end());
#else
    const auto* path = std::getenv("SIMPLEDAW_TEST_SF2");
    if (!path)
        return fail(77, "SIMPLEDAW_TEST_SF2 is not set");
#endif
    using Context = simpleDaw::SoundFontRenderContext;
    Context renderer(48000, 512);
    const int bank = renderer.loadLibrary(path);
    if (bank < 0 || renderer.loadLibrary(path) != bank || renderer.libraryCount() != 1)
        return fail(1, "Library load, reuse or count failed");
    for (int track = 0; track < Context::maxTracks; ++track)
        if (!renderer.select(track, {bank, 0, 0}))
            return fail(2, "Instrument selection failed");
    if (renderer.select(23, {bank, 9999, 0}))
        return fail(3, "Invalid bank selection unexpectedly succeeded");

    std::array<std::array<std::array<float, 512>, 2>, Context::maxTracks> samples {};
    Context::StereoOutputs stereo {};
    for (std::size_t track = 0; track < stereo.size(); ++track)
        for (std::size_t channel = 0; channel < 2; ++channel)
            stereo[track][channel] = samples[track][channel].data();

    const std::array<Context::MidiEvent, 3> held {{
        {0, 0xb0, 64, 127}, {64, 0x90, 60, 100}, {128, 0x80, 60, 0}
    }};
    Context::MidiInputs midi;
    midi[23] = held;
    if (!renderer.render(512, midi, stereo) || renderer.activeVoices() == 0)
        return fail(4, "Render failed or sustained voice missing");

    const auto nonzero = [](float sample) { return sample != 0.0f; };
    for (std::size_t track = 0; track < samples.size(); ++track)
        for (const auto& channel : samples[track])
        {
            if (std::any_of(channel.begin(), channel.begin() + 64, nonzero))
                return fail(5, "Audio present before scheduled note onset");
            const bool audible = std::any_of(channel.begin() + 64, channel.end(), nonzero);
            if (audible != (track == 23))
                return fail(6, "Stereo output isolation or audibility failed");
        }

    if (!renderer.select(23, {bank, 0, 4}) || renderer.activeVoices() == 0)
        return fail(7, "Patch switch failed or held voice lost");
    renderer.panic(23);
    if (!renderer.render(512, {}, stereo) || renderer.activeVoices() != 0)
        return fail(8, "Panic failed to clear active voices");

    std::cout << "One loaded bank, 24 instrument slots, isolated track-24 stereo output, sustained patch switch and panic passed\n";
}
