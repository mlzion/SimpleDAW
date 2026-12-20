#include "SoundFontRenderContext.h"

#include <fluidsynth.h>

#include <algorithm>
#include <cmath>
#include <chrono>
#include <mutex>
#include <stdexcept>
#include <unordered_map>
#include <vector>

namespace simpleDaw
{
namespace
{
constexpr int channelCount = 2 * SoundFontRenderContext::maxTracks;
thread_local bool suppressFluidLog = false;
std::once_flag configureFluidLog;

struct FluidRenderScope
{
    const bool previous = suppressFluidLog;
    FluidRenderScope() { suppressFluidLog = true; }
    ~FluidRenderScope() { suppressFluidLog = previous; }
};

void fluidLog(int level, const char* message, void* data)
{
    if (!suppressFluidLog)
        fluid_default_log_function(level, message, data);
}

bool validTrack(int track) noexcept
{
    return track >= 0 && track < SoundFontRenderContext::maxTracks;
}

void dispatch(fluid_synth_t* synth, int channel, SoundFontRenderContext::MidiEvent event) noexcept
{
    const int first = event.data1 & 127;
    const int second = event.data2 & 127;
    switch (event.status & 0xf0)
    {
        case 0x80: fluid_synth_noteoff(synth, channel, first); break;
        case 0x90:
            if (second == 0)
                fluid_synth_noteoff(synth, channel, first);
            else
                fluid_synth_noteon(synth, channel, first, second);
            break;
        case 0xa0: fluid_synth_key_pressure(synth, channel, first, second); break;
        case 0xb0: fluid_synth_cc(synth, channel, first, second); break;
        case 0xd0: fluid_synth_channel_pressure(synth, channel, first); break;
        case 0xe0: fluid_synth_pitch_bend(synth, channel, first | (second << 7)); break;
        default: break;
    }
}
}

struct SoundFontRenderContext::State
{
    using Settings = std::unique_ptr<fluid_settings_t, decltype(&delete_fluid_settings)>;
    using Synth = std::unique_ptr<fluid_synth_t, decltype(&delete_fluid_synth)>;

    Settings settings { new_fluid_settings(), delete_fluid_settings };
    Synth synth { nullptr, delete_fluid_synth };
    std::unordered_map<std::string, int> libraries;
    std::vector<std::array<int, 3>> instruments;
    std::array<bool, maxTracks> selected {};
    std::vector<float> discard;
    int blockSize;
    int groups;

    State(double rate, int frames, int polyphony, bool dynamic)
        : discard(static_cast<std::size_t>(frames) * (dynamic ? 2 : channelCount)),
          blockSize(frames), groups(dynamic ? 1 : maxTracks)
    {
        std::call_once(configureFluidLog, [] {
            fluid_set_log_function(FLUID_WARN, fluidLog, nullptr);
            fluid_set_log_function(FLUID_ERR, fluidLog, nullptr);
        });
        if (!settings)
            throw std::runtime_error("Could not create FluidSynth settings");
        auto* config = settings.get();
        if (fluid_settings_setnum(config, "synth.sample-rate", rate) != FLUID_OK
            || fluid_settings_setint(config, "synth.midi-channels", 32) != FLUID_OK
            || fluid_settings_setint(config, "synth.audio-channels", groups) != FLUID_OK
            || fluid_settings_setint(config, "synth.audio-groups", groups) != FLUID_OK
            || fluid_settings_setint(config, "synth.cpu-cores", 1) != FLUID_OK
            || fluid_settings_setint(config, "synth.polyphony", polyphony) != FLUID_OK
            || fluid_settings_setint(config, "synth.threadsafe-api", 0) != FLUID_OK
            || fluid_settings_setint(config, "synth.dynamic-sample-loading", dynamic ? 1 : 0) != FLUID_OK
            || fluid_settings_setint(config, "synth.reverb.active", 0) != FLUID_OK
            || fluid_settings_setint(config, "synth.chorus.active", 0) != FLUID_OK)
            throw std::runtime_error("FluidSynth rejected the graph settings");
        synth.reset(new_fluid_synth(config));
        if (!synth)
            throw std::runtime_error("Could not create FluidSynth renderer");
    }
};

SoundFontRenderContext::SoundFontRenderContext(double rate, int frames, int polyphony, bool dynamicSingleTrack)
{
    if (!std::isfinite(rate) || rate < 8000 || rate > 96000
        || frames <= 0 || frames > 65536 || polyphony <= 0)
        throw std::invalid_argument("Invalid FluidSynth render configuration");
    state = std::make_unique<State>(rate, frames, polyphony, dynamicSingleTrack);
}

SoundFontRenderContext::~SoundFontRenderContext() = default;

int SoundFontRenderContext::loadLibrary(const std::string& path, double* enumerationMs)
{
    if (const auto existing = state->libraries.find(path); existing != state->libraries.end())
        return existing->second;
    const int id = fluid_synth_sfload(state->synth.get(), path.c_str(), 0);
    if (id == FLUID_FAILED)
        return id;

    auto* bank = fluid_synth_get_sfont_by_id(state->synth.get(), id);
    if (!bank)
        return FLUID_FAILED;
    const auto start = std::chrono::steady_clock::now();
    fluid_sfont_iteration_start(bank);
    while (auto* preset = fluid_sfont_iteration_next(bank))
        state->instruments.push_back({id, fluid_preset_get_banknum(preset), fluid_preset_get_num(preset)});
    std::sort(state->instruments.begin(), state->instruments.end());
    if (enumerationMs)
        *enumerationMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    state->libraries.emplace(path, id);
    return id;
}

int SoundFontRenderContext::libraryCount() const noexcept
{
    return fluid_synth_sfcount(state->synth.get());
}

bool SoundFontRenderContext::hasInstrument(Instrument instrument) const noexcept
{
    return std::binary_search(state->instruments.begin(), state->instruments.end(),
                              std::array {instrument.library, instrument.bank, instrument.program});
}

bool SoundFontRenderContext::select(int track, Instrument instrument) noexcept
{
    if (!validTrack(track) || !hasInstrument(instrument))
        return false;
    const bool selected = fluid_synth_program_select(state->synth.get(), track, instrument.library,
                                                     instrument.bank, instrument.program) == FLUID_OK;
    if (selected)
        state->selected[static_cast<std::size_t>(track)] = true;
    return selected;
}

void SoundFontRenderContext::setShaping(int track, float attack, float release, float cutoff, float resonance) noexcept
{
    if (!validTrack(track))
        return;
    auto* synth = state->synth.get();
    fluid_synth_set_gen(synth, track, GEN_VOLENVATTACK, attack);
    fluid_synth_set_gen(synth, track, GEN_VOLENVRELEASE, release);
    fluid_synth_set_gen(synth, track, GEN_FILTERFC, cutoff);
    fluid_synth_set_gen(synth, track, GEN_FILTERQ, resonance * 10.0f);
}

void SoundFontRenderContext::setPitchBendRange(int track, int semitones) noexcept
{
    if (validTrack(track))
        fluid_synth_pitch_wheel_sens(state->synth.get(), track, std::clamp(semitones, 0, 127));
}

void SoundFontRenderContext::applyMidi(int track, MidiEvent event) noexcept
{
    const FluidRenderScope renderScope;
    dispatch(state->synth.get(), track, event);
}

void SoundFontRenderContext::panic(int track) noexcept
{
    if (validTrack(track))
    {
        fluid_synth_cc(state->synth.get(), track, 64, 0);
        fluid_synth_all_sounds_off(state->synth.get(), track);
    }
}

int SoundFontRenderContext::activeVoices() const noexcept
{
    return fluid_synth_get_active_voice_count(state->synth.get());
}

bool SoundFontRenderContext::render(int frames, const MidiInputs& inputs, const StereoOutputs& outputs, bool acceptNoteOns) noexcept
{
    if (frames < 0 || frames > state->blockSize)
        return false;
    if (frames == 0)
        return true;

    std::array<float*, channelCount> buffer {};
    for (std::size_t track = 0; track < static_cast<std::size_t>(state->groups); ++track)
        for (std::size_t channel = 0; channel < 2; ++channel)
        {
            const auto index = 2 * track + channel;
            buffer[index] = outputs[track][channel];
            if (!buffer[index])
                buffer[index] = state->discard.data() + index * static_cast<std::size_t>(state->blockSize);
            std::fill_n(buffer[index], frames, 0.0f);
        }

    const FluidRenderScope renderScope;
    auto* synth = state->synth.get();
    std::array<std::size_t, maxTracks> offsets {};
    for (int cursor = 0; cursor < frames;)
    {
        int next = frames;
        for (std::size_t track = 0; track < static_cast<std::size_t>(state->groups); ++track)
        {
            if (!state->selected[track])
                continue;
            const auto events = inputs[track];
            auto& offset = offsets[track];
            while (offset < events.size() && events[offset].frame <= cursor)
            {
                const auto event = events[offset++];
                if (acceptNoteOns || (event.status & 0xf0) != 0x90 || event.data2 == 0)
                    dispatch(synth, static_cast<int>(track), event);
            }
            if (offset < events.size())
                next = std::min(next, events[offset].frame);
        }

        auto segment = buffer;
        for (int channel = 0; channel < state->groups * 2; ++channel)
            segment[static_cast<std::size_t>(channel)] += cursor;
        if (fluid_synth_process(synth, next - cursor, 0, nullptr, state->groups * 2, segment.data()) != FLUID_OK)
            return false;
        cursor = next;
    }
    return true;
}
}
