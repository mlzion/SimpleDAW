// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

#if JUCE_WINDOWS
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#ifdef near
#undef near
#endif
#ifdef far
#undef far
#endif
#endif

namespace audioExport
{
enum class Mode { mix, tracks, clips };

constexpr std::array bitrates { 96, 128, 160, 192, 224, 256, 320 };
constexpr std::array mp3Rates { 32000, 44100, 48000 };

struct Options
{
    Mode mode = Mode::mix;
    bool mp3 = false;
    int bitrate = 320;
    bool selectedTracks = false, selectedClips = false, window = false;
    std::optional<bool> tails;
    int silenceTenths = 20;
    int depth = 24, rate = 0; // zero follows the project audio device
    bool mono = false, countIn = false, metronome = false;
};

struct Selection
{
    std::set<te::EditItemID> tracks, clips;
    std::optional<te::TimeRange> window;

    void disableUnavailable(Options& options) const
    {
        options.selectedTracks &= !tracks.empty();
        options.selectedClips &= !clips.empty();
        options.window &= window && window->getLength().inSeconds() > 0;
    }
};

// Jobs borrow the stopped Edit only for the synchronous batch.
struct Job
{
    ju::File file;
    te::TimeRange time;
    ju::Array<te::Track*> tracks;
    ju::Array<te::Clip*> clips;
};

std::vector<Job> plan(te::Edit& edit, const Selection& selection, const Options& options,
                      const ju::File& target)
{
    std::vector<Job> jobs;
    auto available = options;
    selection.disableUnavailable(available);
    if (available.selectedTracks != options.selectedTracks || available.selectedClips != options.selectedClips
        || available.window != options.window)
        return jobs;
    const auto window = options.window ? selection.window : std::nullopt;
    auto start = te::TimePosition{};
    auto end = start + edit.getLength();
    struct Source { te::AudioTrack* track; te::Clip* clip; };
    std::vector<Source> sources;
    for (auto* track : te::getAudioTracks(edit))
    {
        if (audioRouting::isReturn(*track) || drumMaster::isLane(*track)
            || (options.selectedTracks && !selection.tracks.contains(track->itemID)))
            continue;
        for (auto* clip : track->getClips())
        {
            const auto span = clip->getPosition().time;
            if ((options.selectedClips && !selection.clips.contains(clip->itemID))
                || (window && (span.getEnd() <= window->getStart() || span.getStart() >= window->getEnd())))
                continue;
            if (options.selectedClips)
            {
                start = sources.empty() ? span.getStart() : std::min(start, span.getStart());
                end = sources.empty() ? span.getEnd() : std::max(end, span.getEnd());
            }
            sources.push_back({ track, clip });
        }
    }
    if (window)
    {
        start = window->getStart();
        end = window->getEnd();
    }
    if (sources.empty() || end <= start)
        return jobs;

    te::AudioTrack* last = nullptr;
    for (auto [track, clip] : sources)
    {
        if (jobs.empty() || options.mode == Mode::clips || (options.mode == Mode::tracks && track != last))
        {
            Job job;
            job.time = { start, end };
            job.file = target;
            if (options.mode != Mode::mix)
            {
                auto name = target.getFileNameWithoutExtension() + " - " + track->getName();
                if (options.mode == Mode::clips)
                {
                    name += " - " + clip->getName();
                    const auto span = clip->getPosition().time;
                    job.time = window ? te::TimeRange(std::max(start, span.getStart()), std::min(end, span.getEnd())) : span;
                }
                name = ju::File::createLegalFileName(name).substring(0, 58);
                int number = 1;
                do
                {
                    const auto suffix = number == 1 ? ju::String{} : " (" + ju::String(number) + ")";
                    job.file = target.getSiblingFile(name + suffix + (options.mp3 ? ".mp3" : ".wav"));
                    ++number;
                } while (job.file.exists() || std::any_of(jobs.begin(), jobs.end(),
                    [&](const Job& other) { return other.file == job.file; }));
            }
            for (auto* bus : te::getAudioTracks(edit))
                if (audioRouting::isReturn(*bus))
                    job.tracks.add(bus);
            jobs.push_back(std::move(job));
        }
        last = track;
        auto& job = jobs.back();
        job.clips.add(clip);
        if (job.tracks.addIfNotAlreadyThere(track))
        {
            if (drumMaster::isMaster(*track))
                for (auto* lane : drumMaster::lanes(*track))
                    job.tracks.addIfNotAlreadyThere(lane);
            for (auto* dest = track->getOutput().getDestinationTrack(); dest && job.tracks.addIfNotAlreadyThere(dest);
                 dest = dest->getOutput().getDestinationTrack()) {}
        }
    }
    // Preserve the complete native graph for an unrestricted mix, including
    // material beyond a window when native endAllowance is explicitly enabled.
    if (options.mode == Mode::mix && !options.selectedTracks && !options.selectedClips)
    {
        jobs.front().tracks = te::getAllTracks(edit);
        jobs.front().clips.clear();
    }
    return jobs;
}

// Use the same built-in sounds and resampler as Tracktion's live ClickGenerator.
ju::AudioBuffer<float> clickSound(const char* data, int bytes, double rate)
{
    ju::WavAudioFormat wav;
    std::unique_ptr<ju::AudioFormatReader> reader(wav.createReaderFor(new ju::MemoryInputStream(data, bytes, false), true));
    if (!reader)
        return {};
    const auto ratio = reader->sampleRate / rate;
    ju::AudioBuffer<float> sound(static_cast<int>(reader->numChannels), static_cast<int>(reader->lengthInSamples / ratio));
    ju::AudioFormatReaderSource source(reader.get(), false);
    ju::ResamplingAudioSource resampler(&source, false, sound.getNumChannels());
    resampler.setResamplingRatio(ratio);
    resampler.prepareToPlay(sound.getNumSamples(), rate);
    resampler.getNextAudioBlock(ju::AudioSourceChannelInfo(&sound, 0, sound.getNumSamples()));
    return sound;
}

using Frame = ju::int64;
struct Click { Frame frame; bool accent; };

Frame schedule(te::Edit& edit, te::TimeRange time, double rate, const Options& options,
               int bars, std::vector<Click>& clicks)
{
    auto& tempo = edit.tempoSequence;
    const auto start = time.getStart();
    Frame prefix = 0;
    if (options.countIn)
    {
        const auto meter = std::max(1, tempo.getTimeSigAt(start).numerator.get());
        const auto beatFrames = rate / std::max(0.1, tempo.getBeatsPerSecondAt(start, true));
        const auto beats = meter * ju::jlimit(1, 4, bars);
        for (int i = 0; i < beats; ++i)
            clicks.push_back({ std::llround(i * beatFrames), i % meter == 0 });
        prefix = std::llround(beats * beatFrames);
    }
    if (options.metronome)
    {
        const auto endBeat = tempo.toBeats(time.getEnd()).inBeats();
        for (auto beat = std::floor(tempo.toBeats(start).inBeats()); beat < endBeat; ++beat)
        {
            const auto at = tempo.toTime(te::BeatPosition::fromBeats(beat));
            const Frame offset = tracktion::toSamples(at - start, rate);
            if (offset >= 0 && at < time.getEnd())
                clicks.push_back({ prefix + offset, tempo.toBarsAndBeats(at).getWholeBeats() == 0 });
        }
    }
    return prefix;
}

// Stream the float render once. Mix clicks after Master, measure before
// integer quantisation, and keep both the native tail and padding click-free.
bool finish(te::Edit& edit, const Job& job, const Options& options, int bars,
            const ju::File& rendered, const ju::File& output, bool& clipped, ExportProgress& progress)
{
    ju::WavAudioFormat wav;
    std::unique_ptr<ju::AudioFormatReader> reader(wav.createReaderFor(rendered.createInputStream().release(), true));
    if (!reader || reader->numChannels != (options.mono ? 1u : 2u))
        return false;
    const auto rate = reader->sampleRate;
    const auto channels = static_cast<int>(reader->numChannels);
    const Frame music = tracktion::toSamples(job.time.getLength(), rate);
    if (reader->lengthInSamples < music)
        return false;
    std::vector<Click> clicks;
    const auto prefix = schedule(edit, job.time, rate, options, bars, clicks);
    ju::AudioBuffer<float> big, little;
    if (!clicks.empty())
    {
        using namespace te::TracktionBinaryData;
        big = clickSound(bigclick_wav, bigclick_wavSize, rate);
        little = clickSound(littleclick_wav, littleclick_wavSize, rate);
        if (!big.getNumSamples() || !little.getNumSamples())
            return false;
    }
    const auto gain = edit.simpleDawMetronome.gain.load();
    const auto accent = edit.simpleDawMetronome.accent.load();
    std::unique_ptr<ju::OutputStream> stream = output.createOutputStream();
    if (!stream)
        return false;
    std::unique_ptr<ju::AudioFormatWriter> writer(wav.createWriterFor(stream.get(), rate, reader->numChannels,
                                                                    options.mp3 ? 32 : options.depth, {}, 0));
    if (!writer)
        return false;
    stream.release();
    const Frame audioEnd = prefix + reader->lengthInSamples;
    const Frame total = audioEnd + std::llround(options.silenceTenths * rate / 10.0);
    constexpr int block = 8192;
    ju::AudioBuffer<float> buffer(channels, block);
    size_t next = 0;
    for (Frame first = 0; first < total; first += block)
    {
        if (!progress.step(ExportProgress::finishing, static_cast<float>(first) / total))
            return false;
        const auto stop = std::min(first + block, total);
        const auto count = static_cast<int>(stop - first);
        buffer.clear();
        const auto from = std::max(first, prefix);
        const auto to = std::min(stop, audioEnd);
        if (from < to && !reader->read(&buffer, static_cast<int>(from - first), static_cast<int>(to - from),
                                        from - prefix, true, true))
            return false;
        while (next < clicks.size() && clicks[next].frame < stop)
        {
            const auto event = clicks[next];
            const auto& sample = accent && event.accent ? big : little;
            const auto begin = std::max(first, event.frame);
            const auto end = std::min(event.frame + sample.getNumSamples(),
                                      event.frame < prefix ? prefix : prefix + music);
            for (int c = 0; c < channels && begin < end; ++c)
                buffer.addFrom(c, static_cast<int>(begin - first), sample, c % sample.getNumChannels(),
                               static_cast<int>(begin - event.frame), static_cast<int>(std::min(stop, end) - begin), gain);
            if (end > stop)
                break;
            ++next;
        }
        clipped |= buffer.getMagnitude(0, count) > 1.0f;
        if (!writer->writeFromAudioSampleBuffer(buffer, 0, count))
            return false;
    }
    return writer->flush();
}

ju::File encoder()
{
#if JUCE_WINDOWS
    constexpr auto encoderName = "lame.exe";
#else
    constexpr auto encoderName = "lame";
#endif
    return ju::File::getSpecialLocation(ju::File::currentExecutableFile).getSiblingFile(encoderName);
}

ju::Result encode(const ju::File& pcm, const ju::File& output, int bitrate, int rate, ExportProgress& progress)
{
#if JUCE_LINUX
    // Never invoke a shell or search PATH. Use explicit rate to prevent LAME
    // from downsampling at lower bitrates. Both paths are private temporaries.
    std::string args[] { encoder().getFullPathName().toStdString(), "--silent", "--noreplaygain",
                         "--cbr", "-b", std::to_string(bitrate), "--resample", std::to_string(rate),
                         pcm.getFullPathName().toStdString(), output.getFullPathName().toStdString() };
    std::vector<char*> argv;
    for (auto& arg : args)
        argv.push_back(arg.data());
    argv.push_back(nullptr);
    pid_t pid {};
    if (::posix_spawn(&pid, argv.front(), nullptr, nullptr, argv.data(), environ) != 0)
        return ju::Result::fail("Cannot start bundled LAME encoder");
    ju::WavAudioFormat wav;
    std::unique_ptr<ju::AudioFormatReader> reader(wav.createReaderFor(pcm.createInputStream().release(), true));
    const double bytes = reader ? reader->lengthInSamples * (bitrate * 125.0 / rate) : 0;
    int status = 0;
    for (;;)
    {
        const float fraction = bytes > 0 ? static_cast<float>(output.getSize() / bytes) : 0;
        if (!progress.step(ExportProgress::encoding, fraction))
        {
            ::kill(pid, SIGKILL);
            while (::waitpid(pid, &status, 0) < 0 && errno == EINTR) {}
            return ju::Result::fail("Export cancelled");
        }
        const auto result = ::waitpid(pid, &status, WNOHANG);
        if (result == pid)
            break;
        if (result < 0 && errno != EINTR)
            return ju::Result::fail("Cannot check MP3 encoder status");
        ju::Thread::sleep(15);
    }
    if (WIFEXITED(status) && WEXITSTATUS(status) == 0 && output.getSize() > 0)
        return ju::Result::ok();
#elif JUCE_WINDOWS
    ju::ChildProcess process;
    // Direct argv launch preserves Unicode arguments and never invokes a shell.
    const ju::StringArray args { encoder().getFullPathName(), "--silent", "--noreplaygain",
        "--cbr", "-b", ju::String(bitrate), "--resample", ju::String(rate),
        pcm.getFullPathName(), output.getFullPathName() };
    if (!process.start(args))
        return ju::Result::fail("Cannot start bundled LAME encoder");
    ju::WavAudioFormat wav;
    std::unique_ptr<ju::AudioFormatReader> reader(wav.createReaderFor(pcm.createInputStream().release(), true));
    const double expectedBytes = reader ? reader->lengthInSamples * (bitrate * 125.0 / rate) : 0;
    for (;;)
    {
        const float fraction = expectedBytes > 0 ? static_cast<float>(output.getSize() / expectedBytes) : 0;
        if (!progress.step(ExportProgress::encoding, fraction))
        {
            const bool terminationRequested = process.kill();
            bool stopped = process.waitForProcessToFinish(5000);
            if (!stopped)
            {
                const bool retryRequested = process.kill();
                stopped = process.waitForProcessToFinish(5000);
                if (!stopped)
                    return ju::Result::fail(terminationRequested || retryRequested
                        ? "LAME encoder did not terminate after cancellation"
                        : "Could not terminate LAME encoder after cancellation");
            }
            if (!terminationRequested && process.getExitCode() != 0)
                return ju::Result::fail("Could not terminate LAME encoder after cancellation");
            return ju::Result::fail("Export cancelled");
        }
        if (process.waitForProcessToFinish(15))
            break;
    }
    if (process.getExitCode() == 0 && output.getSize() > 0)
        return ju::Result::ok();
#endif
    return ju::Result::fail("MP3 encoding failed");
}

ju::Result render(te::Edit& edit, const std::vector<Job>& jobs, const Options& options,
                  bool paused, int bars, bool& clipped, ExportProgress progress = {})
{
    clipped = false;
    if (jobs.empty())
        return ju::Result::fail("No clips match the export filters");
    if (options.silenceTenths < 0 || options.silenceTenths > 300
        || (options.depth != 16 && options.depth != 24 && options.depth != 32))
        return ju::Result::fail("Invalid WAV settings");
    ju::WavAudioFormat wav;
    const auto deviceRate = edit.engine.getDeviceManager().getSampleRate();
    const double rate = options.rate ? options.rate : (deviceRate > 0 ? deviceRate : 44100.0);
    if (options.mp3)
    {
        if (std::find(mp3Rates.begin(), mp3Rates.end(), rate) == mp3Rates.end())
            return ju::Result::fail("MP3 requires 32, 44.1 or 48 kHz");
        if (std::find(bitrates.begin(), bitrates.end(), options.bitrate) == bitrates.end())
            return ju::Result::fail("Unsupported MP3 bitrate");
        if (!encoder().existsAsFile())
            return ju::Result::fail("Bundled LAME encoder is missing");
    }
    if (!wav.getPossibleSampleRates().contains(static_cast<int>(rate)))
        return ju::Result::fail("Unsupported WAV sample rate");
    for (const auto& job : jobs)
        if (job.file.exists())
            return ju::Result::fail("File already exists: " + job.file.getFileName());

    progress.total = static_cast<int>(jobs.size());
    ju::ScopedValueSetter<ExportProgress*> active(SimpleDawUIBehaviour::exportMonitor, &progress);
    mixerAutomation::followTransport(edit, true, {});
    const ju::ScopeGuard restoreMix { [&] {
        mixerAutomation::followTransport(edit, paused, edit.getTransport().getPosition());
    } };
    const te::Edit::ScopedRenderStatus rendering(edit, true);
    for (const auto& job : jobs)
    {
        ++progress.index;
        if (!progress.step(ExportProgress::preparing, 0))
            return ju::Result::fail("Export cancelled");
        ju::TemporaryFile output(job.file);
        const ju::TemporaryFile pcm(".wav");
        const ju::TemporaryFile raw(".wav");
        te::Renderer::Parameters params(edit);
        params.destFile = raw.getFile();
        params.audioFormat = &wav;
        params.sampleRateForAudio = rate;
        params.bitDepth = 32;
        params.time = job.time;
        params.tracksToDo = te::toBitSet(job.tracks);
        params.allowedClips = job.clips;
        params.canRenderInMono = params.mustRenderInMono = options.mono;
        params.useMasterPlugins = true;
        params.checkNodesForAudio = false; // A muted stem still has a valid duration.
        if (options.tails.value_or(!options.window))
            params.endAllowance = te::TimeDuration::fromSeconds(30);
        if (te::Renderer::renderToFile("Export WAV", params) != raw.getFile()
            || progress.cancelled
            || !finish(edit, job, options, bars, raw.getFile(), options.mp3 ? pcm.getFile() : output.getFile(),
                       clipped, progress))
            return ju::Result::fail(progress.cancelled ? ju::String("Export cancelled")
                                                       : "Could not render " + job.file.getFileName());
        if (options.mp3)
        {
            auto result = encode(pcm.getFile(), output.getFile(), options.bitrate, static_cast<int>(rate), progress);
            if (result.failed())
                return result;
        }
        if (!progress.step(ExportProgress::publishing, 1))
            return ju::Result::fail("Export cancelled");
        // Atomically publish beside the destination without replacing a file
        // created while the render was running.
#if JUCE_LINUX
        if (::renameat2(AT_FDCWD, output.getFile().getFullPathName().toRawUTF8(),
                        AT_FDCWD, job.file.getFullPathName().toRawUTF8(), RENAME_NOREPLACE) != 0)
            return ju::Result::fail("Could not save " + job.file.getFileName() + ": " + ju::String(std::strerror(errno)));
#else
#if JUCE_WINDOWS
        if (!CreateHardLinkW(job.file.getFullPathName().toWideCharPointer(),
                             output.getFile().getFullPathName().toWideCharPointer(), nullptr))
            return ju::Result::fail("Could not save " + job.file.getFileName() + ": Windows error "
                                    + ju::String(static_cast<int>(GetLastError())));
#else
        std::error_code error;
        std::filesystem::create_hard_link(output.getFile().getFullPathName().toStdString(),
                                          job.file.getFullPathName().toStdString(), error);
        if (error)
            return ju::Result::fail("Could not save " + job.file.getFileName() + ": " + ju::String(error.message()));
#endif
#endif
    }
    return ju::Result::ok();
}
} // namespace audioExport
