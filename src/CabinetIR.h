// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "CabinetAssets.h"
#include <mutex>
#include <span>

namespace cabinetIR
{
inline constexpr double windowSeconds = 8192.0 / 48000;
inline constexpr int64_t maxFileSize = 32 * 1024 * 1024;
inline const ju::Identifier selection { "simpleDawCabinet" }, bypass { "simpleDawCabinetBypass" },
    name { "simpleDawCabinetName" };
inline constexpr const char* defaultCabinet = "modelled_1x12_combo_cone";
struct Factory { const char* id; const char* label; };
inline constexpr std::array factories {
    Factory{ defaultCabinet, "Modelled 1x12 Combo Cone" },
    Factory{ "modelled_2x12_alnico_cone", "Modelled 2x12 Alnico Cone" },
    Factory{ "modelled_4x12_ceramic_cone", "Modelled 4x12 Ceramic Cone" },
    Factory{ "modelled_4x12_ceramic_edge", "Modelled 4x12 Ceramic Edge" },
    Factory{ "modelled_4x12_ceramic_room", "Modelled 4x12 Room" },
    Factory{ "modelled_1x15_vintage", "Modelled 1x15 Vintage" },
    Factory{ "modelled_4x10_horn", "Modelled 4x10 Horn" },
    Factory{ "modelled_8x10_cone", "Modelled 8x10 Cone" },
    Factory{ "modelled_8x10_edge", "Modelled 8x10 Edge" },
    Factory{ "emerald_01", "Captured · Marshall 1960AX Greenback SM57" },
    Factory{ "brutal_01", "Captured · 4x12 Vintage 30 SM57" },
    Factory{ "brutal_03", "Captured · 4x12 Rockdriver Jr e606" },
    Factory{ "emerald_04", "Captured · Marshall 1960AX Greenback e606" },
    Factory{ "brutal_02", "Captured · 4x12 DV-77 SM57" }
};

inline bool isUser(const ju::String& id)
{
    constexpr auto prefix = "Samples/CabinetIR/";
    return id.startsWith(prefix) && id.endsWith(".wav") && id.length() == 38
        && id.substring(18, 34).containsOnly("0123456789abcdef");
}

inline ju::String selected(const ju::ValueTree& tree)
{
    return tree.getProperty(selection, defaultCabinet).toString();
}

struct Decoded
{
    ju::AudioBuffer<float> audio;
    double rate = 0;
    bool truncated = false;
};

inline Decoded decode(std::unique_ptr<ju::InputStream> stream)
{
    if (!stream)
        return {};
    ju::WavAudioFormat format;
    std::unique_ptr<ju::AudioFormatReader> reader(format.createReaderFor(stream.release(), true));
    if (!reader || reader->numChannels < 1 || reader->numChannels > 2 || reader->lengthInSamples < 1
        || reader->sampleRate < 8000 || reader->sampleRate > 384000)
        return {};
    const auto frames = static_cast<int>(std::min<int64_t>(reader->lengthInSamples,
        std::llround(windowSeconds * reader->sampleRate)));
    Decoded result { ju::AudioBuffer<float>(static_cast<int>(reader->numChannels), frames),
        reader->sampleRate, reader->lengthInSamples > frames };
    if (!reader->read(&result.audio, 0, frames, 0, true, true))
        return {};
    float peak = 0, energy = 0;
    for (int channel = 0; channel < result.audio.getNumChannels(); ++channel)
    {
        const auto* values = result.audio.getReadPointer(channel);
        for (int i = 0; i < frames; ++i)
        {
            if (!std::isfinite(values[i]))
                return {};
            peak = std::max(peak, std::abs(values[i]));
            energy += values[i] * values[i];
        }
    }
    if (peak < 1.0e-7f || !std::isfinite(energy))
        return {};
    // Preserve relative stereo balance and attenuate exceptional source levels.
    const auto gain = std::min({ 1.0f, 1.0f / peak, 1.0f / std::sqrt(energy) });
    result.audio.applyGain(gain);
    if (result.truncated)
    {
        const auto tail = std::min(frames, ju::roundToInt(result.rate * .005));
        result.audio.applyGainRamp(frames - tail, tail, 1.0f, 0.0f);
    }
    return result;
}

inline ju::File fileFor(te::Edit& edit, const ju::String& id)
{
    return isUser(id) ? te::SourceFileReference::findFileFromString(edit, id) : ju::File{};
}

inline Decoded read(const ju::String& id, const ju::File& file)
{
    if (isUser(id))
        return file.existsAsFile() && file.getSize() <= maxFileSize ? decode(file.createInputStream()) : Decoded{};
    for (const auto& item : factories)
        if (id == item.id)
        {
            int bytes = 0;
            const auto symbol = ju::String(item.id) + "_wav";
            const auto* data = CabinetAssets::getNamedResource(symbol.toRawUTF8(), bytes);
            if (data && bytes > 0)
                return decode(std::make_unique<ju::MemoryInputStream>(data, static_cast<size_t>(bytes), false));
        }
    return {};
}

inline ju::String contentId(const ju::MemoryBlock& data)
{
    uint64_t hash = 14695981039346656037ull;
    for (auto octet : std::span(static_cast<const unsigned char*>(data.getData()), data.getSize()))
        hash = (hash ^ octet) * 1099511628211ull;
    return ("0000000000000000" + ju::String::toHexString(static_cast<ju::int64>(hash))).getLastCharacters(16);
}

inline ju::String importFile(const ju::File& source, const ju::File& directory, bool& truncated)
{
    ju::MemoryBlock bytes;
    if (source.getSize() < 1 || source.getSize() > maxFileSize || !source.loadFileAsData(bytes)
        || bytes.getSize() > static_cast<size_t>(maxFileSize))
        return {};
    auto decoded = decode(std::make_unique<ju::MemoryInputStream>(bytes, false));
    if (decoded.rate == 0)
        return {};
    truncated = decoded.truncated;
    const auto relative = "Samples/CabinetIR/" + contentId(bytes) + ".wav";
    const auto target = directory.getChildFile(relative);
    if (target.existsAsFile())
    {
        ju::MemoryBlock existing;
        if (target.getSize() != static_cast<int64_t>(bytes.getSize()) || !target.loadFileAsData(existing) || existing != bytes)
            return {};
    }
    else if (target.getParentDirectory().createDirectory().failed()
        || !target.replaceWithData(bytes.getData(), bytes.getSize()))
        return {};
    return relative;
}

// Initialise lazily. Members are destroyed in reverse order so pending
// worker jobs finish before the shared JUCE message queue is stopped.
struct Background
{
    ju::dsp::ConvolutionMessageQueue convolutionQueue;
    std::mutex preparation;
    ju::ThreadPool worker { 1 };
};
inline Background& background()
{
    static Background instance;
    return instance;
}

class Processor
{
    using Block = ju::dsp::AudioBlock<float>;
    struct Kernel
    {
        explicit Kernel(Decoded&& ir, ju::dsp::ProcessSpec spec)
        {
            if (ir.rate > 0)
            {
                auto& services = background();
                // The shared JUCE queue has one producer. This code runs only
                // during graph preparation or on the cabinet worker.
                const std::scoped_lock prepareLock(services.preparation);
                convolution = std::make_unique<ju::dsp::Convolution>(services.convolutionQueue);
                const auto stereo = ir.audio.getNumChannels() == 2;
                convolution->loadImpulseResponse(std::move(ir.audio), ir.rate,
                    stereo ? ju::dsp::Convolution::Stereo::yes : ju::dsp::Convolution::Stereo::no,
                    ju::dsp::Convolution::Trim::no, ju::dsp::Convolution::Normalise::no);
                convolution->prepare(spec);
            }
        }

        void process(Block block)
        {
            if (convolution)
                convolution->process(ju::dsp::ProcessContextReplacing<float>(block));
        }

        std::unique_ptr<ju::dsp::Convolution> convolution;
        unsigned generation = 0;
        Kernel* nextRetired = nullptr;
    };

    struct Mailbox
    {
        ~Mailbox()
        {
            delete pending.exchange(nullptr);
            reclaim();
        }

        void reclaim()
        {
            auto* old = retired.exchange(nullptr);
            while (old)
            {
                auto* next = old->nextRetired;
                delete old;
                old = next;
            }
        }

        void retire(Kernel* old) noexcept
        {
            auto* head = retired.load(std::memory_order_relaxed);
            do { old->nextRetired = head; }
            while (!retired.compare_exchange_weak(head, old, std::memory_order_release, std::memory_order_relaxed));
        }

        static_assert(std::atomic<Kernel*>::is_always_lock_free);
        std::atomic<Kernel*> pending { nullptr }, retired { nullptr };
        std::atomic<unsigned> generation { 0 };
        std::atomic<bool> missing { false };
        std::atomic<bool> loading { false };
    };

public:
    void prepare(ju::dsp::ProcessSpec spec, const ju::String& id, const ju::File& file, bool bypassed)
    {
        specification = spec;
        mailbox = std::make_shared<Mailbox>();
        auto decoded = read(id, file);
        mailbox->missing.store(decoded.rate == 0);
        current = std::make_unique<Kernel>(std::move(decoded), spec);
        fading.reset();
        fade.reset(spec.sampleRate, .025);
        fade.setCurrentAndTargetValue(1);
        wet.reset(spec.sampleRate, .02);
        wet.setCurrentAndTargetValue(bypassed ? 0 : 1);
        for (auto* scratch : { &dry, &old })
            scratch->setSize(static_cast<int>(spec.numChannels), static_cast<int>(spec.maximumBlockSize));
    }

    void request(const ju::String& id, const ju::File& file)
    {
        if (!mailbox)
            return;
        auto state = mailbox;
        const auto generation = ++state->generation;
        state->loading.store(true);
        state->reclaim();
        delete state->pending.exchange(nullptr);
        background().worker.addJob(std::function<void()>([state, generation, id, file, spec = specification] {
            if (state->generation.load() != generation)
                return;
            auto decoded = read(id, file);
            const auto missing = decoded.rate == 0;
            auto next = std::make_unique<Kernel>(std::move(decoded), spec);
            if (state->generation.load() != generation)
                return;
            next->generation = generation;
            delete state->pending.exchange(next.release());
            state->missing.store(missing);
            state->loading.store(false);
        }));
    }

    bool missing() const { return mailbox && mailbox->missing.load(); }
    bool loading() const { return mailbox && mailbox->loading.load(); }
    int latency() const { return current && current->convolution ? current->convolution->getLatency() : 0; }

    void process(Block block, bool bypassed)
    {
        if (!current)
            return;
        wet.setTargetValue(bypassed ? 0 : 1);
        if (!fading)
            if (auto* next = mailbox->pending.exchange(nullptr))
            {
                if (next->generation != mailbox->generation.load())
                    mailbox->retire(next);
                else
                {
                    fading = std::move(current);
                    current.reset(next);
                    fade.setCurrentAndTargetValue(0);
                    fade.setTargetValue(1);
                }
            }

        const auto frames = block.getNumSamples();
        const auto channels = block.getNumChannels();
        auto original = Block(dry).getSubsetChannelBlock(0, channels).getSubBlock(0, frames);
        original.copyFrom(block);
        auto previous = Block(old).getSubsetChannelBlock(0, channels).getSubBlock(0, frames);
        if (fading)
        {
            previous.copyFrom(block);
            fading->process(previous);
        }
        current->process(block);
        for (size_t frame = 0; frame < frames; ++frame)
        {
            const auto amount = wet.getNextValue();
            const auto blend = fade.getNextValue();
            for (size_t ch = 0; ch < channels; ++ch)
            {
                auto& sample = block.getChannelPointer(ch)[frame];
                if (fading)
                {
                    const auto oldValue = previous.getChannelPointer(ch)[frame];
                    sample = oldValue + blend * (sample - oldValue);
                }
                const auto drySample = original.getChannelPointer(ch)[frame];
                sample = drySample + amount * (sample - drySample);
            }
        }
        if (fading && !fade.isSmoothing())
            mailbox->retire(fading.release());
    }

private:
    std::shared_ptr<Mailbox> mailbox;
    ju::dsp::ProcessSpec specification {};
    std::unique_ptr<Kernel> current, fading;
    ju::AudioBuffer<float> dry, old;
    ju::LinearSmoothedValue<float> wet, fade;
};
}
