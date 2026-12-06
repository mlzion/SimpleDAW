class SimpleDawSoundFontGraph final : public graph::Node
{
public:
    using Renderer = simpleDaw::SoundFontRenderContext;
    static constexpr int maxEvents = 1024;
    struct Track
    {
        std::unique_ptr<graph::Node> input;
        juce::File file;
        int bank;
        int program;
        std::array<float, 7> controls;
        std::shared_ptr<std::atomic<uint32_t>> livePatch;
        std::shared_ptr<AudioTrack::SoundFontDisplay> display;
        std::array<uint64_t, 2> pressed {};
        int library = -1;
        uint32_t selected = 0;
        std::array<Renderer::MidiEvent, maxEvents> events {};
    };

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
        rate = info.sampleRate;
        renderer.reset();
        if (rate < 8000.0 || rate > 96000.0 || info.blockSize <= 0 || info.blockSize > 65536)
            return;
        try
        {
            renderer = std::make_unique<Renderer>(rate, info.blockSize);
        }
        catch (const std::exception& error)
        {
            DBG("SoundFont Player: " << error.what());
            return;
        }
        for (std::size_t i = 0; i < tracks.size(); ++i)
        {
            auto& track = tracks[i];
            if (track.file.existsAsFile())
            {
                track.library = renderer->loadLibrary(track.file.getFullPathName().toStdString());
                renderer->select(static_cast<int>(i), {track.library, track.bank, track.program});
                track.selected = track.livePatch ? track.livePatch->load(std::memory_order_relaxed) : 0;
                const auto& c = track.controls;
                renderer->setPitchBendRange(static_cast<int>(i), static_cast<int>(c[6]));
                renderer->setShaping(static_cast<int>(i), c[1], c[2], c[3], c[4]);
            }
        }
    }

    void process(ProcessContext& context) override
    {
        if (!renderer)
        {
            context.buffers.audio.clear();
            return;
        }
        const int frames = static_cast<int>(context.buffers.audio.getNumFrames());
        Renderer::MidiInputs midi {};
        Renderer::StereoOutputs stereo {};
        for (std::size_t i = 0; i < tracks.size(); ++i)
        {
            auto& track = tracks[i];
            if (track.livePatch && track.library >= 0)
            {
                const auto request = track.livePatch->load(std::memory_order_relaxed);
                if (request != 0 && request != track.selected)
                {
                    const auto patch = request - 1;
                    if (renderer->select(static_cast<int>(i),
                            {track.library, static_cast<int>(patch / 128), static_cast<int>(patch % 128)}))
                        track.selected = request;
                }
            }
            auto& source = track.input->getProcessedOutput().midi;
            if (source.isAllNotesOff)
            {
                renderer->panic(static_cast<int>(i));
                track.pressed = {};
            }

            std::array<uint64_t, 2> struck {};
            std::size_t count = 0;
            for (const auto& event : source)
            {
                const auto& message = event;
                if (message.getChannel() == 0 || message.getRawDataSize() < 2)
                    continue;
                if (count == track.events.size())
                {
                    renderer->panic(static_cast<int>(i));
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
            }
            if (track.display)
                for (std::size_t half = 0; half < struck.size(); ++half)
                {
                    track.display->pressed[half].store(track.pressed[half], std::memory_order_relaxed);
                    if (struck[half] != 0)
                        track.display->struck[half].fetch_or(struck[half], std::memory_order_relaxed);
                }
            midi[i] = {track.events.data(), count};
            stereo[i] = {context.buffers.audio.getChannel(static_cast<choc::buffer::ChannelCount>(2 * i)).data.data,
                         context.buffers.audio.getChannel(static_cast<choc::buffer::ChannelCount>(2 * i + 1)).data.data};
        }
        if (renderer->render(frames, midi, stereo))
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
    double rate = 44100;
    std::unique_ptr<Renderer> renderer;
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

    std::unique_ptr<graph::Node> add(AudioTrack& track, std::unique_ptr<graph::Node> input, bool offline)
    {
        if (!source)
            source = std::make_shared<SimpleDawSoundFontGraph>();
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
                                 offline ? nullptr : track.simpleDawSoundFontLivePatch,
                                 offline ? nullptr : track.soundFontDisplay});
        return std::make_unique<SimpleDawSoundFontOutput>(source, 2 * index);
    }

private:
    SimpleDawSoundFontGraphScope* previous;
    std::shared_ptr<SimpleDawSoundFontGraph> source;
    std::map<std::tuple<juce::String, juce::String, juce::String>, juce::File> libraries;
};
