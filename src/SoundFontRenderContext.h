#pragma once

#include <array>
#include <cstddef>
#include <memory>
#include <span>
#include <string>

namespace simpleDaw
{
// One instance belongs to one playback or offline render graph. Preparation,
// destruction, and file access require a non-render thread. After handoff the
// graph owns the context exclusively and calls its render methods serially.
class SoundFontRenderContext
{
public:
    static constexpr int maxTracks = 24;

    struct Instrument
    {
        int library = -1;
        int bank = 0;
        int program = 0;
    };

    struct MidiEvent
    {
        int frame;
        unsigned char status;
        unsigned char data1;
        unsigned char data2;
    };

    using MidiInputs = std::array<std::span<const MidiEvent>, maxTracks>;
    using StereoOutputs = std::array<std::array<float*, 2>, maxTracks>;

    explicit SoundFontRenderContext(double sampleRate, int maxBlockSize, int polyphony = 256, bool dynamicSingleTrack = false);
    ~SoundFontRenderContext();

    // Supply a canonical, UTF-8 file path. Each path is loaded at most once in
    // this prepared graph. Resolve missing or mismatched files before calling.
    int loadLibrary(const std::string& canonicalPath, double* enumerationMs = nullptr);
    int libraryCount() const noexcept;
    bool hasInstrument(Instrument instrument) const noexcept;

    // Select only verified instruments at a graph boundary. Switching within
    // the prepared banks leaves existing voices alive until released.
    bool select(int track, Instrument instrument) noexcept;
    void setShaping(int track, float attack, float release, float cutoff, float resonance) noexcept;
    void setPitchBendRange(int track, int semitones) noexcept;
    void applyMidi(int track, MidiEvent event) noexcept;
    void panic(int track) noexcept;
    int activeVoices() const noexcept;

    // Each track's events must be ordered by frame. Each supplied output pair
    // must cover frames samples. A null pointer discards that output channel.
    bool render(int frames, const MidiInputs&, const StereoOutputs&, bool acceptNoteOns = true) noexcept;

private:
    struct State;
    std::unique_ptr<State> state;
};
}
