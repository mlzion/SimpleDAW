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
    using FileStamp = simpleDaw::SoundFontStamp;
    using Hash = std::function<juce::String(const juce::File&)>;

    struct Library
    {
        FileStamp relative, original;
        juce::String fingerprint;
        bool operator==(const Library&) const = default;
    };

    using Reporter = std::function<void(const juce::String&, double)>;

    struct Runtime
    {
        std::array<Slot, 8> slots;
        int current = -1;
        uint32_t initialGeneration = 0, prepared = 0;
        std::array<int, 128> cc;
        int pitch = 8192, pressure = 0;
        std::array<uint64_t, 2> pressed {};
        uint32_t stopGeneration = 0;
        bool wasPlaying = false;
        std::array<float, 7> appliedControls {};
        FileStamp workerFile;
        juce::String workerHash;
        int workerBank = -1, workerProgram = -1;
        uint32_t workerGeneration = 0;
        std::mutex workerMutex;
        Runtime() { cc.fill(-1); }
    };

    struct Track
    {
        std::unique_ptr<graph::Node> input;
        Library library;
        int bank;
        int program;
        std::array<float, 7> controls;
        std::shared_ptr<AudioTrack::SoundFontDisplay> display;
        std::shared_ptr<Runtime> runtime;
        uint32_t initialRequest = 0;
        juce::String identity;
        bool initialQueuedOrPrepared = false;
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

    ~SimpleDawSoundFontGraph() override { stopWorker(); }

    // Jobs own snapshots and runtime references only. Retiring a graph never
    // joins a blocked FluidSynth call or leaves a job pointing at a node.
    void stopWorker()
    {
        if (retired)
            retired->store(true, std::memory_order_release);
    }

    juce::ThreadPool* worker = nullptr;
    Hash hashFile;

    void prepareToPlay(const graph::PlaybackInitialisationInfo& info) override
    {
        const auto start = juce::Time::getMillisecondCounterHiRes();
        const juce::ScopeGuard completed { [&] {
            emit("SoundFont graph preparation completed", juce::Time::getMillisecondCounterHiRes() - start);
        } };
        stopWorker();
        const auto* previous = [&]() -> const SimpleDawSoundFontGraph* {
            if (info.nodeGraphToReplace)
                for (auto* node : info.nodeGraphToReplace->orderedNodes)
                    if (auto* graphNode = dynamic_cast<SimpleDawSoundFontGraph*>(node))
                        if (graphNode != this && &graphNode->playHeadState == &playHeadState
                            && graphNode->rate == info.sampleRate && graphNode->blockSize == info.blockSize)
                            return graphNode;
            return nullptr;
        }();

        rate = info.sampleRate;
        blockSize = info.blockSize;
        if (rate < 8000.0 || rate > 96000.0 || blockSize <= 0 || blockSize > 65536)
        {
            blockSize = 0;
            return;
        }
        for (auto& channel : scratch)
            channel.resize(static_cast<std::size_t>(blockSize));

        // Resolve each distinct library once during this build. A successor
        // graph can skip resolution entirely for a matching live runtime.
        std::vector<std::pair<Library, FileStamp>> resolved;
        for (auto& track : tracks)
        {
            const Track* old = nullptr;
            if (previous && track.display)
                for (const auto& candidate : previous->tracks)
                    if (candidate.display == track.display)
                    {
                        old = &candidate;
                        break;
                    }
            if (old && old->runtime && canReuse(track, *old))
            {
                // Tracktion processes only one graph per playback context at
                // a time. Neither graph touches the other's node buffers.
                track.runtime = old->runtime;
                track.initialQueuedOrPrepared = old->initialQueuedOrPrepared && track.library == old->library
                    && track.bank == old->bank && track.program == old->program
                    && track.initialRequest == old->initialRequest;
                ++track.display->runtimeReuses;
                emit("SoundFont graph runtime hit" + track.identity + " loads="
                     + juce::String(track.display->libraryLoads.load()) + " preparations="
                     + juce::String(track.display->patchPreparations.load()), -1);
                continue;
            }

            emit(juce::String("SoundFont graph runtime miss: ")
                 + (previous ? "track, resource or patch changed" : "first graph or audio configuration changed")
                 + track.identity, -1);
            track.runtime = std::make_shared<Runtime>();
            auto& runtime = *track.runtime;
            runtime.initialGeneration = runtime.prepared = track.initialRequest;
            runtime.appliedControls = track.controls;
            if (track.display && worker)
            {
                auto& display = *track.display;
                const juce::ScopedLock lock(display.requestLock);
                const bool available = track.library.relative.bytes >= 0 || track.library.original.bytes >= 0;
                // Give each cold live runtime a distinct generation, including
                // after Undo or device recreation. Never recycle a ticket.
                track.initialRequest = display.request.fetch_add(1, std::memory_order_acq_rel) + 1;
                runtime.initialGeneration = track.initialRequest;
                runtime.prepared = available ? track.initialRequest - 1 : track.initialRequest;
                track.initialQueuedOrPrepared = available; // also reusable while queued
                if (!available)
                    display.failed.store(track.initialRequest, std::memory_order_release);
                continue;
            }
            auto found = std::find_if(resolved.begin(), resolved.end(),
                                      [&](const auto& item) { return item.first == track.library; });
            if (found == resolved.end())
            {
                resolved.emplace_back(track.library, resolve(track));
                found = std::prev(resolved.end());
            }
            auto& slot = runtime.slots.front();
            slot.renderer = prepare(found->second, track.bank, track.program, rate, blockSize,
                                    track.display.get(), report, track.identity, "graph");
            track.initialQueuedOrPrepared = slot.renderer != nullptr;
            if (slot.renderer)
            {
                configure(*slot.renderer, track.controls);
                slot.state.store(active, std::memory_order_relaxed);
                runtime.current = 0;
                if (track.display)
                    track.display->active.store(track.initialRequest, std::memory_order_release);
            }
        }
        if (worker)
        {
            auto job = std::make_shared<Preparation>();
            for (const auto& track : tracks)
                if (track.display)
                    job->items.push_back({track.runtime, track.display, track.library, track.bank,
                                          track.program, track.identity});
            if (job->items.empty())
                return;
            if (job->trace)
                std::fprintf(stderr, "WF3B graph=%p job=%p queued tracks=%zu\n",
                             static_cast<void*>(this), static_cast<void*>(job.get()), job->items.size());
            job->rate = rate;
            job->blockSize = blockSize;
            job->report = report;
            job->hashFile = hashFile;
            retired = std::make_shared<std::atomic<bool>>(false);
            worker->addJob(std::function<juce::ThreadPoolJob::JobStatus()>(
                [job, done = retired] {
                    for (auto& item : job->items)
                    {
                        if (done->load(std::memory_order_acquire))
                        {
                            if (job->trace)
                                std::fprintf(stderr, "WF3B job=%p observed graph retirement\n", static_cast<void*>(job.get()));
                            return juce::ThreadPoolJob::jobHasFinished;
                        }
                        job->serviceRequest(item);
                    }
                    std::this_thread::sleep_for(std::chrono::milliseconds(2));
                    return juce::ThreadPoolJob::jobNeedsRunningAgain;
                }));
        }
    }

    Reporter report;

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
        for (std::size_t i = 0; i < tracks.size(); ++i)
        {
            auto& track = tracks[i];
            auto& runtime = *track.runtime;
            const bool stopped = runtime.wasPlaying && !playingNow;
            runtime.wasPlaying = playingNow;
            bool resetNotes = stopped;
            if (track.display)
            {
                const auto generation = track.display->stopGeneration.load(std::memory_order_relaxed);
                resetNotes |= generation != runtime.stopGeneration;
                runtime.stopGeneration = generation;
                if (track.display->controlsChanged.load(std::memory_order_acquire))
                {
                    for (std::size_t n = 0; n < track.controls.size(); ++n)
                        track.controls[n] = track.display->controls[n].load(std::memory_order_relaxed);
                }
                if (runtime.appliedControls != track.controls)
                {
                    runtime.appliedControls = track.controls;
                    for (auto& slot : runtime.slots)
                    {
                        const auto status = slot.state.load(std::memory_order_relaxed);
                        if (status == active || status == tail)
                            configure(*slot.renderer, track.controls);
                    }
                }
                activate(track);
            }
            auto& source = track.input->getProcessedOutput().midi;
            if (resetNotes || source.isAllNotesOff)
            {
                panic(runtime);
                runtime.pressed = {};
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
                    runtime.pressed = {};
                    struck = {};
                    break;
                }
                if (track.display)
                {
                    if (message.isAllNotesOff() || message.isAllSoundOff())
                        runtime.pressed = {};
                    else if (message.isNoteOnOrOff())
                    {
                        const auto note = static_cast<unsigned>(message.getNoteNumber());
                        const auto bit = uint64_t{1} << (note % 64);
                        if (message.isNoteOn())
                        {
                            runtime.pressed[note / 64] |= bit;
                            struck[note / 64] |= bit;
                        }
                        else
                            runtime.pressed[note / 64] &= ~bit;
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
                    track.display->pressed[half].store(runtime.pressed[half], std::memory_order_relaxed);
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

    void emit(const juce::String& message, double duration) const
    {
        if (report)
            report(message, duration);
    }

    FileStamp resolve(const Track& track) const
    {
        const auto matches = [&](const FileStamp& candidate) {
            if (candidate.bytes < 0)
                return false;
            if (track.library.fingerprint.isEmpty())
                return true;
            const auto start = juce::Time::getMillisecondCounterHiRes();
            const auto hash = simpleDaw::soundFontFingerprint(candidate.file);
            emit("SoundFont graph fingerprint" + track.identity + " file=" + candidate.file.getFileName()
                 + " bytes=" + juce::String(candidate.bytes), juce::Time::getMillisecondCounterHiRes() - start);
            return hash == track.library.fingerprint;
        };
        if (matches(track.library.relative))
            return track.library.relative;
        if (track.library.original != track.library.relative && matches(track.library.original))
            return track.library.original;
        return {};
    }

    static bool canReuse(const Track& track, const Track& old)
    {
        if (track.library == old.library && track.bank == old.bank && track.program == old.program
            && track.initialRequest == old.initialRequest
            && ((old.initialQueuedOrPrepared && track.display->failed.load() != track.initialRequest)
                || (track.library.relative.bytes < 0 && track.library.original.bytes < 0)))
            return true;

        const juce::ScopedLock lock(track.display->requestLock);
        const auto& runtime = *old.runtime;
        const auto& candidate = track.library.relative.bytes >= 0 ? track.library.relative : track.library.original;
        if (runtime.workerGeneration == track.initialRequest && runtime.workerBank == track.bank
            && runtime.workerProgram == track.program && runtime.workerFile.bytes >= 0
            && candidate == runtime.workerFile
            && (track.library.fingerprint.isEmpty() || track.library.fingerprint == runtime.workerHash))
            return true;

        // An explicit editor request is already queued on this runtime. Keep
        // its current voices and let the worker finish an unpinned library.
        // A persisted fingerprint still requires a verified match.
        return track.initialRequest != 0 && track.initialRequest == track.display->editorRequest
            && track.initialRequest != runtime.initialGeneration
            && track.display->failed.load(std::memory_order_acquire) != track.initialRequest
            && track.library.fingerprint.isEmpty() && candidate.bytes >= 0
            && candidate.file == track.display->requestedFile
            && track.bank == track.display->bank && track.program == track.display->program;
    }

    static std::unique_ptr<Renderer> prepare(const FileStamp& file, int bank, int program, double rate, int blockSize,
                                             AudioTrack::SoundFontDisplay* display, const Reporter& report,
                                             const juce::String& identity, const char* reason)
    {
        if (file.bytes < 0)
            return {};
        const auto event = [&](const char* operation, double start) {
            if (report)
                report(juce::String(operation) + identity + " reason=" + reason + " file=" + file.file.getFileName()
                       + " bytes=" + juce::String(file.bytes) + " bank=" + juce::String(bank)
                       + " program=" + juce::String(program), juce::Time::getMillisecondCounterHiRes() - start);
        };
        const auto initialisation = juce::Time::getMillisecondCounterHiRes();
        try
        {
            auto engine = std::make_unique<Renderer>(rate, blockSize, 256, true);
            event("SoundFont renderer initialization", initialisation);
            const auto load = juce::Time::getMillisecondCounterHiRes();
            if (display)
                ++display->libraryLoads;
            double enumerationMs = 0;
            const int id = engine->loadLibrary(file.file.getFullPathName().toStdString(), &enumerationMs);
            event("SoundFont FluidSynth bank load including presets", load);
            if (id >= 0 && report)
                report("SoundFont preset enumeration and sort" + identity, enumerationMs);
            if (id < 0)
                return {};
            const auto patch = juce::Time::getMillisecondCounterHiRes();
            if (display)
                ++display->patchPreparations;
            const bool selected = engine->select(0, {id, bank, program});
            event("SoundFont FluidSynth patch preparation", patch);
            if (selected)
                return engine;
        }
        catch (const std::exception& error)
        {
            DBG("SoundFont Player: " << error.what());
        }
        return {};
    }

    struct Preparation
    {
        struct Item
        {
            std::shared_ptr<Runtime> runtime;
            std::shared_ptr<AudioTrack::SoundFontDisplay> display;
            Library library;
            int bank, program;
            juce::String identity;
            uint32_t lastRequest = 0, lastActive = 0;
            const char* lastStage = nullptr;
        };
        // CTest-only worker diagnostics. Never print or lock from the audio callback.
        const bool trace = juce::SystemStats::getEnvironmentVariable("SIMPLEDAW_TRACE_PATCH", {}) == "1";
        std::vector<Item> items;
        double rate;
        int blockSize;
        Reporter report;
        Hash hashFile;

        void serviceRequest(Item& track)
        {
            auto& runtime = *track.runtime;
            auto& display = *track.display;
            // Graphs can overlap in lifetime during publication. Only one worker
            // may manage the shared slots. The audio callback never takes this lock.
            std::unique_lock lock(runtime.workerMutex, std::try_to_lock);
            const auto generation = display.request.load(std::memory_order_acquire);
            const auto record = [&](const char* stage) {
                if (!trace)
                    return;
                const auto activated = display.active.load(std::memory_order_acquire);
                if (track.lastRequest == generation && track.lastStage == stage && track.lastActive == activated)
                    return;
                track.lastRequest = generation;
                track.lastActive = activated;
                track.lastStage = stage;
                static constexpr const char* states[] { "empty", "preparing", "ready", "active", "tail", "released" };
                juce::String slots;
                for (const auto& slot : runtime.slots)
                    slots << " " << states[slot.state.load()] << "/" << juce::String(slot.generation.load());
                std::fprintf(stderr, "WF3B job=%p runtime=%p display=%p %s request=%u now=%u initial=%u "
                             "prepared=%lld active=%u failed=%u slots(state/generation)=%s\n",
                             static_cast<void*>(this), static_cast<void*>(&runtime), static_cast<void*>(&display),
                             stage, generation, display.request.load(), runtime.initialGeneration,
                             lock.owns_lock() ? static_cast<long long>(runtime.prepared) : -1LL,
                             activated, display.failed.load(), slots.toRawUTF8());
            };
            if (!lock.owns_lock())
                return record("runtime busy");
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
                return record(generation == runtime.prepared ? "already claimed" : "no free slot");
            const bool restoring = generation == runtime.initialGeneration;
            juce::File file;
            int bank = track.bank, program = track.program;
            if (!restoring)
            {
                const juce::ScopedLock lock(display.requestLock);
                if (display.request.load(std::memory_order_relaxed) != generation)
                    return record("superseded before editor snapshot");
                if (display.editorRequest != generation)
                    return record("editor generation mismatch");
                file = display.requestedFile;
                bank = display.bank;
                program = display.program;
            }
            record(restoring ? "eligible restore" : "eligible editor");
            runtime.prepared = generation;
            const auto start = juce::Time::getMillisecondCounterHiRes();
            FileStamp stamp;
            juce::String hash;
            if (restoring)
            {
                for (const auto* candidate : { &track.library.relative, &track.library.original })
                {
                    if (candidate->bytes < 0 || FileStamp::read(candidate->file) != *candidate)
                        continue;
                    hash = hashFile(candidate->file);
                    if (hash.isNotEmpty() && (track.library.fingerprint.isEmpty() || hash == track.library.fingerprint))
                    {
                        stamp = *candidate;
                        file = stamp.file;
                        break;
                    }
                }
            }
            else
            {
                stamp = FileStamp::read(file);
                if (stamp.bytes >= 0)
                    hash = hashFile(file);
            }
            if (display.request.load(std::memory_order_acquire) != generation)
                return record("superseded before prepare");
            record(stamp.bytes >= 0 && hash.isNotEmpty() ? "preparing" : "missing stamp or hash");
            auto engine = stamp.bytes >= 0 && hash.isNotEmpty()
                ? prepare(stamp, bank, program, rate, blockSize, &display, report, track.identity,
                          restoring ? "worker live restore" : "worker patch request")
                : nullptr;
            const bool unchanged = stamp.bytes >= 0 && FileStamp::read(file) == stamp;
            if (report)
                report("SoundFont worker request completed" + track.identity + " file=" + file.getFileName()
                               + " bytes=" + juce::String(stamp.bytes), juce::Time::getMillisecondCounterHiRes() - start);
            {
                const juce::ScopedLock lock(display.requestLock);
                if (display.request.load(std::memory_order_relaxed) != generation)
                    return record("superseded after prepare");
                if (!engine || !unchanged)
                {
                    display.failed.store(generation, std::memory_order_release);
                    return record(!engine ? "prepare failed" : "file changed");
                }
                display.verifiedFile = file;
                display.fingerprint = hash;
                runtime.workerFile = stamp;
                runtime.workerHash = hash;
                runtime.workerBank = bank;
                runtime.workerProgram = program;
                runtime.workerGeneration = generation;
                freeSlot->renderer = std::move(engine);
                freeSlot->generation = generation;
                freeSlot->state.store(ready, std::memory_order_release);
                record("ready published");
            }
        }
    };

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
    double rate = 44100;
    int blockSize = 0;
    std::array<std::vector<float>, 2> scratch;
    std::shared_ptr<std::atomic<bool>> retired;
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
        {
            source = std::make_shared<SimpleDawSoundFontGraph>(playHeadState);
            source->report = track.edit.simpleDawSoundFontReporter;
            if (!offline)
            {
                source->worker = track.edit.simpleDawSoundFontWorker;
                source->hashFile = track.edit.simpleDawSoundFontHash;
            }
        }
        if (source->tracks.size() >= simpleDaw::SoundFontRenderContext::maxTracks)
            return std::make_unique<SilentNode>(2);
        const auto index = static_cast<unsigned>(source->tracks.size());
        const auto path = track.state.getProperty("simpleDawSoundFontFile").toString();
        const auto relative = track.state.getProperty("simpleDawSoundFontRelative").toString();
        const auto fingerprint = track.state.getProperty("simpleDawSoundFontSHA256").toString();
        const auto root = std::atomic_load(&track.edit.simpleDawSoundFontRoot);
        juce::File relativeFile, originalFile;
        if (root && *root != juce::File() && relative.isNotEmpty() && !juce::File::isAbsolutePath(relative))
        {
            auto candidate = root->getChildFile(relative);
            if (candidate.isAChildOf(*root))
                relativeFile = candidate;
        }
        if (juce::File::isAbsolutePath(path))
            originalFile = juce::File(path);
        const SimpleDawSoundFontGraph::Library library {
            SimpleDawSoundFontGraph::FileStamp::read(relativeFile),
            SimpleDawSoundFontGraph::FileStamp::read(originalFile), fingerprint };
        const auto value = [&](const char* key, float fallback, float low, float high) {
            const auto number = static_cast<float>(track.state.getProperty(key, fallback));
            return std::isfinite(number) ? juce::jlimit(low, high, number) : fallback;
        };
        source->tracks.push_back({std::move(input), library,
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
                                 nullptr, offline ? 0u : track.soundFontDisplay->request.load(std::memory_order_acquire),
                                 " track=" + track.getName() + " id=" + juce::String(static_cast<juce::int64>(track.itemID.getRawID()))});
        return std::make_unique<SimpleDawSoundFontOutput>(source, 2 * index);
    }

private:
    SimpleDawSoundFontGraphScope* previous;
    std::shared_ptr<SimpleDawSoundFontGraph> source;
};
