#include <ysfx.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#ifdef WF5A_COUNT_ALLOCATIONS
namespace {
thread_local bool measuring = false;
thread_local unsigned long allocations = 0;
}
extern "C" {
void* __real_malloc(size_t);
void* __real_calloc(size_t, size_t);
void* __real_realloc(void*, size_t);
void* __wrap_malloc(size_t size)
{
    allocations += measuring;
    return __real_malloc(size);
}
void* __wrap_calloc(size_t count, size_t size)
{
    allocations += measuring;
    return __real_calloc(count, size);
}
void* __wrap_realloc(void* ptr, size_t size)
{
    allocations += measuring;
    return __real_realloc(ptr, size);
}
}
#endif

using Clock = std::chrono::steady_clock;
using Effect = std::unique_ptr<ysfx_t, decltype(&ysfx_free)>;

double us(Clock::duration value)
{
    return std::chrono::duration<double, std::micro>(value).count();
}

long memory(const char* field)
{
    std::ifstream in("/proc/self/smaps_rollup");
    std::string key;
    while (in >> key)
    {
        if (key == field)
        {
            long value = -1;
            in >> value;
            return value;
        }
        std::getline(in, key);
    }
    return -1;
}

using Audio = std::array<std::vector<float>, 2>;

void midi(ysfx_t* effect, uint32_t frame, uint8_t status, uint8_t a, uint8_t b)
{
    const uint8_t data[] = {status, a, b};
    const ysfx_midi_event_t event{0, frame, 3, data};
    if (!ysfx_send_midi(effect, &event))
        throw std::runtime_error("MIDI queue rejected an event");
}

int main(int argc, char** argv) try
{
    if (argc != 11)
        throw std::runtime_error(
            "usage: bench native|script|mixed|probe|instrument SCRIPT COUNT RATE FRAMES CHANNELS "
            "serial|tracks active|bypass|adjust BLOCKS VOICES");
    const std::string mode = argv[1], path = argv[2], topology = argv[7], state = argv[8];
    const char* secondary = std::getenv("WF5A_ALTERNATE_SCRIPT");
    const int count = std::stoi(argv[3]), rate = std::stoi(argv[4]);
    const int frames = std::stoi(argv[5]), channels = std::stoi(argv[6]);
    const int blocks = std::stoi(argv[9]), voices = std::stoi(argv[10]);
    if (count < 1 || count > 192 || rate < 1 || frames < 1 || frames > 4096 ||
        channels < 1 || channels > 2 || blocks < 2 || voices < 0 || voices > 64 ||
        (mode != "native" && mode != "script" && mode != "mixed" && mode != "probe" && mode != "instrument") ||
        (topology != "serial" && topology != "tracks") ||
        (state != "active" && state != "bypass" && state != "adjust"))
        throw std::runtime_error("invalid benchmark configuration");

    const bool instrument = mode == "instrument";
    const bool polyFixture = std::getenv("WF5A_POLYPHONY_FIXTURE") != nullptr;
    const bool calibration = mode == "native" || mode == "script" || (mode == "mixed" && !secondary);
    const long baseline = memory("Pss:");
    auto config = std::unique_ptr<ysfx_config_t, decltype(&ysfx_config_free)>(
        ysfx_config_new(), ysfx_config_free);
    ysfx_register_builtin_audio_formats(config.get());
    if (const char* root = std::getenv("WF5A_DATA_ROOT"))
        ysfx_set_data_root(config.get(), root);
    ysfx_set_log_reporter(config.get(), [](intptr_t, ysfx_log_level, const char* msg) {
        std::cerr << msg << '\n';
    });
    const long shared = memory("Pss:");
    std::vector<Effect> effects;
    effects.reserve(count);
    double compile = 0, init = 0, latency = 0;
    for (int i = 0; i < count; ++i)
    {
        const bool scripted = mode != "native" && (mode != "mixed" || i % 4 == 0);
        effects.emplace_back(scripted ? ysfx_new(config.get()) : nullptr, ysfx_free);
        if (!scripted)
            continue;
        auto* effect = effects.back().get();
        auto start = Clock::now();
        const char* source = secondary && i % 8 == 4 ? secondary : path.c_str();
        if (!ysfx_load_file(effect, source, 0) ||
            !ysfx_compile(effect, ysfx_compile_no_gfx))
            throw std::runtime_error("script load or compile failed: " + path);
        compile += us(Clock::now() - start);
        start = Clock::now();
        ysfx_set_sample_rate(effect, rate);
        ysfx_set_block_size(effect, frames);
        ysfx_set_midi_capacity(effect, 4096, false);
        ysfx_init(effect);
        if (instrument && !polyFixture && ysfx_slider_exists(effect, 22))
            ysfx_slider_set_value(effect, 22, 1, true); // Tale mono_synth Poly mode
        if (i == 0 && !std::getenv("WF5A_SKIP_STATE"))
        {
            auto snapshot = std::unique_ptr<ysfx_state_t, decltype(&ysfx_state_free)>(
                ysfx_save_state(effect), ysfx_state_free);
            if (!snapshot || !ysfx_load_state(effect, snapshot.get()))
                throw std::runtime_error("state round trip failed");
        }
        latency = ysfx_get_pdc_delay(effect);
        init += us(Clock::now() - start);
    }
    if (const char* value = std::getenv("WF5A_SLIDER19"))
        for (const auto& effect : effects)
            if (effect && ysfx_slider_exists(effect.get(), 18))
                ysfx_slider_set_value(effect.get(), 18, std::stod(value), true);
    const long prepared = memory("Pss:");
    Audio signal, a, b, sum, silence;
    for (auto* bus : {&signal, &a, &b, &sum, &silence})
        for (auto& ch : *bus)
            ch.resize(frames);
    std::vector<float> reference;
    if (const char* path = std::getenv("WF5A_REFERENCE_F32"))
    {
        std::ifstream stream(path, std::ios::binary | std::ios::ate);
        const auto bytes = stream.tellg();
        if (bytes <= 0 || bytes % (sizeof(float) * channels) != 0)
            throw std::runtime_error("reference must contain interleaved float32 frames");
        reference.resize(bytes / sizeof(float));
        stream.seekg(0);
        if (!stream.read(reinterpret_cast<char*>(reference.data()), bytes))
            throw std::runtime_error("could not read reference");
    }
    std::vector<double> times;
    times.reserve(blocks);
    double worstError = 0, peak = 0, jump = 0;
    float previous = 0;
    int firstSignal = -1, misses = 0;
    double heldVoices = 0, releasePeak = 0;
    const double deadline = 1e6 * frames / rate;
    const auto cpu = std::clock();
    for (int block = 0; block <= blocks; ++block)
    {
        for (int ch = 0; ch < channels; ++ch)
            for (int n = 0; n < frames; ++n)
            {
                const int index = block * frames + n;
                if (!reference.empty())
                {
                    const auto offset = (static_cast<size_t>(index) * channels + ch) % reference.size();
                    signal[ch][n] = reference[offset];
                    continue;
                }
                const double seconds = static_cast<double>(index) / rate;
                const double carrier = std::sin(6.283185307 * (220 + 110 * ch) * seconds);
                signal[ch][n] = block == 0 ? 0 : block == 1 ? (n == 0 ? 0.83f : 0) :
                    block % 3 == 0 ? 0.2 * carrier :
                    0.19 * carrier + 0.11 * std::sin(6.283185307 * 692 * seconds)
                    + 0.05 * std::sin(6.283185307 * 1319 * seconds);
            }
        for (int ch = 0; ch < channels; ++ch)
            std::fill(sum[ch].begin(), sum[ch].end(), 0);
        const auto start = Clock::now();
#ifdef WF5A_COUNT_ALLOCATIONS
        measuring = true;
#endif
        Audio* input = instrument ? &silence : &signal;
        Audio* output = &a;
        const float gain = state != "adjust" ? 0.5f : block % 2 ? 0.97f : 1.02f;
        for (int i = 0; i < count && state != "bypass"; ++i)
        {
            if (auto* effect = effects[i].get())
            {
                if (calibration && state == "adjust")
                    ysfx_slider_set_value(effect, 0, gain, true);
                if (instrument && (block == 0 || block == blocks / 2))
                    for (int note = 0; note < voices; ++note)
                        midi(effect, frames / 4, block == 0 ? 0x90 : 0x80, 32 + note, 96);
                const float* in[] = {(*input)[0].data(), (*input)[1].data()};
                float* out[] = {(*output)[0].data(), (*output)[1].data()};
                ysfx_process_float(effect, in, out, channels, channels, frames);
            }
            else
                for (int ch = 0; ch < channels; ++ch)
                    for (int n = 0; n < frames; ++n)
                        (*output)[ch][n] = (*input)[ch][n] * gain;
            if (topology == "serial")
            {
                input = output;
                output = output == &a ? &b : &a;
            }
            else
                for (int ch = 0; ch < channels; ++ch)
                    for (int n = 0; n < frames; ++n)
                        sum[ch][n] += (*output)[ch][n];
        }
        #ifdef WF5A_COUNT_ALLOCATIONS
        measuring = false;
#endif
        const auto elapsed = us(Clock::now() - start);
        if (block > 0)
        {
            times.push_back(elapsed);
            misses += elapsed > deadline;
        }
        if (instrument && block == blocks / 2 - 1)
            heldVoices = ysfx_read_var(effects.front().get(), "num_osc");
        const Audio& result = state == "bypass" ? signal : topology == "serial" ? *input : sum;
        for (int ch = 0; ch < channels; ++ch)
            for (int n = 0; n < frames; ++n)
            {
                const float sample = result[ch][n];
                if (!std::isfinite(sample))
                    throw std::runtime_error("nonfinite output");
                peak = std::max(peak, std::abs(double(sample)));
                if (instrument && block >= blocks * 3 / 4)
                    releasePeak = std::max(releasePeak, std::abs(double(sample)));
                if (ch == 0)
                {
                    if (firstSignal < 0 && std::abs(sample) > 1e-6)
                        firstSignal = block * frames + n;
                    jump = std::max(jump, std::abs(double(sample - previous)));
                    previous = sample;
                }
                if (calibration)
                {
                    const double scale = state == "bypass" ? 1 :
                        topology == "serial" ? std::pow(gain, count) : count * gain;
                    worstError = std::max(worstError, std::abs(sample - signal[ch][n] * scale));
                }
            }
    }
    const double cpuUs = 1e6 * (std::clock() - cpu) / CLOCKS_PER_SEC;
    if (auto* effect = effects.back().get())
        latency = ysfx_get_pdc_delay(effect);
    if (const char* pathSlider = std::getenv("WF5A_SLIDER19"))
        if (auto* effect = effects.front().get())
            if (const char* label = ysfx_slider_get_enum_name(effect, 18, std::stoi(pathSlider)))
                std::cerr << "slider19 enum=" << label << '\n';
    if (const char* var = std::getenv("WF5A_READ_VAR"))
        if (auto* effect = effects.front().get())
            std::cerr << var << '=' << ysfx_read_var(effect, var) << '\n';
#ifdef WF5A_COUNT_ALLOCATIONS
    std::cerr << "wrapped processing allocation calls=" << allocations << '\n';
#endif
    const long processed = memory("Pss:");
    const auto destroyStart = Clock::now();
    effects.clear();
    const double destroy = us(Clock::now() - destroyStart);
    double total = 0;
    for (double t : times)
        total += t;
    std::sort(times.begin(), times.end());
    const auto p = [&](double q) { return times[static_cast<size_t>(std::ceil(q * times.size())) - 1]; };
    std::cout << std::setprecision(9) << mode << ',' << count << ',' << rate << ',' << frames << ','
        << channels << ',' << topology << ',' << state << ',' << blocks << ',' << voices << ','
        << total / blocks << ',' << p(0.95) << ',' << p(0.99) << ',' << times.back() << ','
        << 100 * p(0.99) / deadline << ',' << misses << ',' << cpuUs << ','
        << baseline << ',' << shared << ',' << prepared << ',' << processed << ','
        << compile << ',' << init << ',' << destroy << ',' << latency << ','
        << peak << ',' << jump << ',' << worstError << ',' << firstSignal << '\n';
    if (calibration && worstError > std::max(0.00002, peak * 0.00002))
        return 2;
    if (instrument && voices > 0)
    {
        std::cerr << "Held voices=" << heldVoices << ", late release peak=" << releasePeak << '\n';
        if (firstSignal < frames / 4 || firstSignal >= frames ||
            heldVoices != (polyFixture ? voices : std::min(16, voices)) || releasePeak > 1e-6)
            return 3;
    }
    return 0;
}
catch (const std::exception& error)
{
    std::cerr << error.what() << '\n';
    return 1;
}
