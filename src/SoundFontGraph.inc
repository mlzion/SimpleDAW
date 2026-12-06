class SimpleDawSoundFontGraph final : public graph::Node
{
public:
    using Renderer = simpleDaw::SoundFontRenderContext;
    static constexpr int maxEvents = 1024;
    // Only the worker owns allocations. A ready slot is immutable until the
    // audio thread releases it. The worker never calls an active renderer.
    enum SlotState { empty, preparing, ready, active, tail, released };
    struct Slot
    {
        std::atomic<SlotState> state { empty };
        std::atomic<uint32_t> generation { 0 };
        std::unique_ptr<Renderer> renderer;
    };
    struct Runtime
    {
        std::array<Slot, 8> slots;
        int current = -1;
        uint32_t prepared = 0;
        std::array<int, 128> cc;
        int pitch = 8192, pressure = 0;
        Runtime() { cc.fill(-1); }
    };

    struct Track
    {
        std::unique_ptr<graph::Node> input;
        juce::File file;
        int bank;
        int program;
        std::array<float, 7> controls;
        std::shared_ptr<AudioTrack::SoundFontDisplay> display;
        std::array<uint64_t, 2> pressed {};
        std::unique_ptr<Runtime> runtime;
        uint32_t initialRequest = 0;
        uint32_t stopGeneration = 0;
        std::array<Renderer::MidiEvent, maxEvents> events {};
    };

    explicit SimpleDawSoundFontGraph(const graph::PlayHeadState& state) : playHeadState(state) {}

    graph::NodeProperties getNodeProperties() override
    {
        graph::NodeProperties props;
        props.hasAudio = true;
        props.numberOfChannels = static_cast<int>(2 * tracks.size());
        return props;
    }

    std::vector<graph::Node*> getDirectInputNodes() override
    {
        std::vector<graph::Node*> nodes;
        nodes.reserve(tracks.size());
        for (const auto& track : tracks)
            nodes.push_back(track.input.get());
        return nodes;
    }

    bool isReadyToProcess() override
    {
        return std::all_of(tracks.begin(), tracks.end(), [](auto& track) { return track.input->hasProcessed(); });
    }

    void prepareToPlay(const graph::PlaybackInitialisationInfo& info) override
    {
        if (worker.joinable())
        {
            worker.request_stop();
            worker.join();
        }
        rate = info.sampleRate;
        blockSize = info.blockSize;
        if (rate < 8000.0 || rate > 96000.0 || blockSize <= 0 || blockSize > 65536)
        {
            blockSize = 0;
            return;
        }
        for (auto& channel : scratch)
            channel.resize(static_cast<std::size_t>(blockSize));
        for (auto& track : tracks)
        {
            track.runtime = std::make_unique<Runtime>();
            track.runtime->prepared = track.initialRequest;
            auto& slot = track.runtime->slots.front();
            slot.renderer = prepare(track.file, track.bank, track.program);
            if (slot.renderer)
            {
                configure(*slot.renderer, track.controls);
                slot.state.store(active, std::memory_order_relaxed);
                track.runtime->current = 0;
                if (track.display)
                    track.display->active.store(track.initialRequest, std::memory_order_release);
            }
        }
        if (std::any_of(tracks.begin(), tracks.end(), [](auto& track) { return track.display != nullptr; }))
            worker = std::jthread([this](std::stop_token stop) { loadRequests(stop); });
    }

    void process(ProcessContext& context) override
    {
        const int frames = static_cast<int>(context.buffers.audio.getNumFrames());
        if (frames <= 0 || frames > blockSize)
        {
            context.buffers.audio.clear();
            return;
        }
        Renderer::StereoOutputs stereo {};
        const bool playingNow = playHeadState.playHead.isPlaying();
        const bool stopped = wasPlaying && !playingNow;
        wasPlaying = playingNow;
        for (std::size_t i = 0; i < tracks.size(); ++i)
        {
            auto& track = tracks[i];
            auto& runtime = *track.runtime;
            bool resetNotes = stopped;
            if (track.display)
            {
                const auto generation = track.display->stopGeneration.load(std::memory_order_relaxed);
                resetNotes |= generation != track.stopGeneration;
                track.stopGeneration = generation;
                if (track.display->controlsChanged.load(std::memory_order_acquire))
                {
                    auto updated = track.controls;
                    for (std::size_t n = 0; n < updated.size(); ++n)
                        updated[n] = track.display->controls[n].load(std::memory_order_relaxed);
                    if (updated != track.controls)
                    {
                        track.controls = updated;
                        for (auto& slot : runtime.slots)
                        {
                            const auto status = slot.state.load(std::memory_order_relaxed);
                            if (status == active || status == tail)
                                configure(*slot.renderer, updated);
                        }
                    }
                }
                activate(track);
            }
            auto& source = track.input->getProcessedOutput().midi;
            if (resetNotes || source.isAllNotesOff)
            {
                panic(runtime);
                track.pressed = {};
                if (track.display)
                    for (auto& transient : track.display->struck)
                        transient.store(0, std::memory_order_relaxed);
            }

            std::array<uint64_t, 2> struck {};
            std::size_t count = 0;
            for (const auto& event : source)
            {
                if (stopped)
                    break;
                const auto& message = event;
                if (message.getChannel() == 0 || message.getRawDataSize() < 2)
                    continue;
                if (count == track.events.size())
                {
                    panic(runtime);
                    count = 0;
                    track.pressed = {};
                    struck = {};
                    break;
                }
                if (track.display)
                {
                    if (message.isAllNotesOff() || message.isAllSoundOff())
                        track.pressed = {};
                    else if (message.isNoteOnOrOff())
                    {
                        const auto note = static_cast<unsigned>(message.getNoteNumber());
                        const auto bit = uint64_t{1} << (note % 64);
                        if (message.isNoteOn())
                        {
                            track.pressed[note / 64] |= bit;
                            struck[note / 64] |= bit;
                        }
                        else
                            track.pressed[note / 64] &= ~bit;
                    }
                }
                const auto* data = message.getRawData();
                const int frame = juce::jlimit(0, juce::jmax(0, frames - 1),
                                               juce::roundToInt(message.getTimeStamp() * rate));
                auto value = message.getRawDataSize() >= 3 ? data[2] : static_cast<unsigned char>(0);
                if (message.isNoteOn())
                    value = static_cast<unsigned char>(juce::jlimit(1, 127,
                        juce::roundToInt(64.0f + (value - 64.0f) * track.controls[5] / 100.0f)));
                track.events[count++] = {frame, data[0], data[1], value};
                if ((data[0] & 0xf0) == 0xb0)
                {
                    runtime.cc[data[1] & 127] = value;
                    if (data[1] == 121)
                        runtime.cc.fill(-1);
                }
                if ((data[0] & 0xf0) == 0xe0)
                    runtime.pitch = (data[1] & 127) | ((value & 127) << 7);
                if ((data[0] & 0xf0) == 0xd0)
                    runtime.pressure = data[1] & 127;
            }
            if (track.display)
                for (std::size_t half = 0; half < struck.size(); ++half)
                {
                    track.display->pressed[half].store(track.pressed[half], std::memory_order_relaxed);
                    if (struck[half] != 0)
                        track.display->struck[half].fetch_or(struck[half], std::memory_order_relaxed);
                }
            stereo[i] = {context.buffers.audio.getChannel(static_cast<choc::buffer::ChannelCount>(2 * i)).data.data,
                         context.buffers.audio.getChannel(static_cast<choc::buffer::ChannelCount>(2 * i + 1)).data.data};
            renderTrack(runtime, frames, {track.events.data(), count}, stereo[i]);
        }
        for (std::size_t i = 0; i < tracks.size(); ++i)
            {
                const float gain = juce::Decibels::decibelsToGain(tracks[i].controls[0]);
                for (std::size_t ch = 0; ch < stereo[i].size(); ++ch)
                {
                    auto* channel = stereo[i][ch];
                    juce::FloatVectorOperations::multiply(channel, gain, frames);
                    if (auto& display = tracks[i].display)
                    {
                        const auto peak = juce::FloatVectorOperations::findMinAndMax(channel, frames);
                        const float value = std::max(std::abs(peak.getStart()), std::abs(peak.getEnd()));
                        auto& destination = display->peak[ch];
                        auto previous = destination.load(std::memory_order_relaxed);
                        while (value > previous
                               && !destination.compare_exchange_weak(previous, value, std::memory_order_relaxed))
                        {}
                    }
                }
            }
    }

    std::vector<Track> tracks;

private:
    static void configure(Renderer& renderer, const std::array<float, 7>& controls)
    {
        renderer.setPitchBendRange(0, static_cast<int>(controls[6]));
        renderer.setShaping(0, controls[1], controls[2], controls[3], controls[4]);
    }

    std::unique_ptr<Renderer> prepare(const juce::File& file, int bank, int program) const
    {
        if (!file.existsAsFile())
            return {};
        try
        {
            auto engine = std::make_unique<Renderer>(rate, blockSize, 256, true);
            const int id = engine->loadLibrary(file.getFullPathName().toStdString());
            if (engine->select(0, {id, bank, program}))
                return engine;
        }
        catch (const std::exception& error)
        {
            DBG("SoundFont Player: " << error.what());
        }
        return {};
    }

    void loadRequests(std::stop_token stop)
    {
        std::map<juce::File, std::pair<juce::Time, juce::String>> hashes;
        while (!stop.stop_requested())
        {
            for (auto& track : tracks)
            {
                if (stop.stop_requested())
                    break;
                if (!track.display)
                    continue;
                auto& display = *track.display;
                auto& runtime = *track.runtime;
                const auto generation = display.request.load(std::memory_order_acquire);
                Slot* freeSlot = nullptr;
                for (auto& slot : runtime.slots)
                {
                    auto status = slot.state.load(std::memory_order_acquire);
                    if (status == released ||
                        (status == ready && slot.generation != generation
                         && slot.state.compare_exchange_strong(status, preparing, std::memory_order_acq_rel)))
                    {
                        slot.renderer.reset();
                        slot.state.store(empty, std::memory_order_release);
                        status = empty;
                    }
                    if (status == empty && !freeSlot)
                        freeSlot = &slot;
                }
                if (generation == runtime.prepared || !freeSlot)
                    continue;
                juce::File file;
                int bank = 0, program = 0;
                juce::Time verifiedTime;
                juce::String verifiedHash;
                {
                    const juce::ScopedLock lock(display.requestLock);
                    if (display.request.load(std::memory_order_relaxed) != generation)
                        continue;
                    file = display.requestedFile;
                    bank = display.bank;
                    program = display.program;
                    if (display.verifiedFile == file)
                    {
                        verifiedTime = display.verifiedTime;
                        verifiedHash = display.fingerprint;
                    }
                }
                runtime.prepared = generation;
                auto& [time, hash] = hashes[file];
                const auto modified = file.getLastModificationTime();
                if (hash.isEmpty() || modified != time)
                {
                    hash = verifiedHash.isNotEmpty() && verifiedTime == modified
                        ? verifiedHash : simpleDaw::soundFontFingerprint(file);
                    time = modified;
                }
                auto engine = hash.isNotEmpty() ? prepare(file, bank, program) : nullptr;
                {
                    const juce::ScopedLock lock(display.requestLock);
                    if (display.request.load(std::memory_order_relaxed) != generation)
                        continue;
                    if (!engine)
                    {
                        display.failed.store(generation, std::memory_order_release);
                        continue;
                    }
                    display.verifiedFile = file;
                    display.verifiedTime = modified;
                    display.fingerprint = hash;
                    freeSlot->renderer = std::move(engine);
                    freeSlot->generation = generation;
                    freeSlot->state.store(ready, std::memory_order_release);
                }
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
    }

    static void activate(Track& track)
    {
        auto& runtime = *track.runtime;
        const auto generation = track.display->request.load(std::memory_order_acquire);
        for (std::size_t i = 0; i < runtime.slots.size(); ++i)
        {
            auto& slot = runtime.slots[i];
            auto status = ready;
            if (slot.state.load(std::memory_order_acquire) != ready
                || slot.generation != generation
                || !slot.state.compare_exchange_strong(status, active, std::memory_order_acq_rel))
                continue;
            if (slot.generation.load(std::memory_order_relaxed) != generation
                || track.display->request.load(std::memory_order_acquire) != generation)
            {
                slot.state.store(ready, std::memory_order_release);
                continue;
            }
            if (runtime.current >= 0)
                runtime.slots[static_cast<std::size_t>(runtime.current)].state.store(tail, std::memory_order_relaxed);
            runtime.current = static_cast<int>(i);
            configure(*slot.renderer, track.controls);
            for (std::size_t n = 0; n < runtime.cc.size(); ++n)
                if (runtime.cc[n] >= 0 && n < 120)
                    slot.renderer->applyMidi(0, {0, 0xb0, static_cast<unsigned char>(n), static_cast<unsigned char>(runtime.cc[n])});
            slot.renderer->applyMidi(0, {0, 0xe0, static_cast<unsigned char>(runtime.pitch & 127),
                                                     static_cast<unsigned char>(runtime.pitch >> 7)});
            slot.renderer->applyMidi(0, {0, 0xd0, static_cast<unsigned char>(runtime.pressure), 0});
            track.display->active.store(generation, std::memory_order_release);
            return;
        }
    }

    static void panic(Runtime& runtime)
    {
        runtime.cc[64] = 0;
        for (auto& slot : runtime.slots)
        {
            const auto status = slot.state.load(std::memory_order_relaxed);
            if (status == active || status == tail)
                slot.renderer->panic(0);
        }
    }

    void renderTrack(Runtime& runtime, int frames, std::span<const Renderer::MidiEvent> events,
                     const std::array<float*, 2>& output)
    {
        for (auto* channel : output)
            std::fill_n(channel, frames, 0.0f);
        Renderer::MidiInputs midi {};
        midi[0] = events;
        Renderer::StereoOutputs stereo {};
        stereo[0] = {scratch[0].data(), scratch[1].data()};
        for (auto& slot : runtime.slots)
        {
            const auto status = slot.state.load(std::memory_order_relaxed);
            if (status != active && status != tail)
                continue;
            if (slot.renderer->render(frames, midi, stereo, status == active))
                for (std::size_t ch = 0; ch < output.size(); ++ch)
                    juce::FloatVectorOperations::add(output[ch], scratch[ch].data(), frames);
            if (status == tail && slot.renderer->activeVoices() == 0)
                slot.state.store(released, std::memory_order_release);
        }
    }

    const graph::PlayHeadState& playHeadState;
    bool wasPlaying = false;
    double rate = 44100;
    int blockSize = 0;
    std::array<std::vector<float>, 2> scratch;
    // Last member so its destructor joins before track and scratch destruction.
    std::jthread worker;
};

class SimpleDawSoundFontOutput final : public graph::Node
{
public:
    SimpleDawSoundFontOutput(std::shared_ptr<SimpleDawSoundFontGraph> source, unsigned channel)
        : input(std::move(source)), firstChannel(channel) {}

    graph::NodeProperties getNodeProperties() override
    {
        graph::NodeProperties props;
        props.hasAudio = true;
        props.numberOfChannels = 2;
        return props;
    }

    std::vector<graph::Node*> getDirectInputNodes() override { return {input.get()}; }
    bool isReadyToProcess() override { return input->hasProcessed(); }

    void process(ProcessContext& context) override
    {
        const auto source = input->getProcessedOutput().audio;
        const auto frames = context.buffers.audio.getNumFrames();
        for (unsigned ch = 0; ch < 2; ++ch)
            std::copy_n(source.getChannel(firstChannel + ch).data.data, frames, context.buffers.audio.getChannel(ch).data.data);
    }

private:
    std::shared_ptr<SimpleDawSoundFontGraph> input;
    unsigned firstChannel;
};

class SimpleDawSoundFontGraphScope;
static thread_local SimpleDawSoundFontGraphScope* currentSoundFontGraph = nullptr;

class SimpleDawSoundFontGraphScope
{
public:
    SimpleDawSoundFontGraphScope() : previous(std::exchange(currentSoundFontGraph, this)) {}
    ~SimpleDawSoundFontGraphScope() { currentSoundFontGraph = previous; }

    std::unique_ptr<graph::Node> add(AudioTrack& track, std::unique_ptr<graph::Node> input,
                                     const graph::PlayHeadState& playHeadState, bool offline)
    {
        if (!source)
            source = std::make_shared<SimpleDawSoundFontGraph>(playHeadState);
        if (source->tracks.size() >= simpleDaw::SoundFontRenderContext::maxTracks)
            return std::make_unique<SilentNode>(2);
        const auto index = static_cast<unsigned>(source->tracks.size());
        const auto path = track.state.getProperty("simpleDawSoundFontFile").toString();
        const auto relative = track.state.getProperty("simpleDawSoundFontRelative").toString();
        const auto fingerprint = track.state.getProperty("simpleDawSoundFontSHA256").toString();
        const auto key = std::make_tuple(path, relative, fingerprint);
        auto [entry, inserted] = libraries.try_emplace(key);
        if (inserted)
        {
            const auto root = std::atomic_load(&track.edit.simpleDawSoundFontRoot);
            entry->second = simpleDaw::resolveSoundFontLibrary(root ? *root : juce::File(), relative, path, fingerprint);
        }
        const auto value = [&](const char* key, float fallback, float low, float high) {
            const auto number = static_cast<float>(track.state.getProperty(key, fallback));
            return std::isfinite(number) ? juce::jlimit(low, high, number) : fallback;
        };
        source->tracks.push_back({std::move(input), entry->second,
                                 int(track.state.getProperty("simpleDawSoundFontBank", 0)),
                                 int(track.state.getProperty("simpleDawSoundFontProgram", 0)),
                                 {value("simpleDawSoundFontGain", 0, -60, 12),
                                  value("simpleDawSoundFontAttack", 0, -2400, 2400),
                                  value("simpleDawSoundFontRelease", 0, -2400, 2400),
                                  value("simpleDawSoundFontCutoff", 0, -2400, 2400),
                                  value("simpleDawSoundFontResonance", 0, -12, 12),
                                  value("simpleDawSoundFontVelocity", 100, 0, 200),
                                  value("simpleDawSoundFontBend", 2, 0, 24)},
                                 offline ? nullptr : track.soundFontDisplay,
                                 {}, nullptr, offline ? 0u : track.soundFontDisplay->request.load(std::memory_order_relaxed)});
        return std::make_unique<SimpleDawSoundFontOutput>(source, 2 * index);
    }

private:
    SimpleDawSoundFontGraphScope* previous;
    std::shared_ptr<SimpleDawSoundFontGraph> source;
    std::map<std::tuple<juce::String, juce::String, juce::String>, juce::File> libraries;
};
