// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <fstream>
#include <mutex>
#include <thread>
#if JUCE_WINDOWS
#include "WindowsTelemetry.h"
#elif JUCE_LINUX
#include <sys/resource.h>
#include <unistd.h>
#endif

class DiagnosticRecorder
{
public:
    enum Category { gui, selection, effects, engine, background, project, utilisation, warnings };
    inline static constexpr std::array names {
        "GUI responsiveness", "Track selection and Inspector", "Effects and instruments",
        "Audio engine and graph", "Background tasks and timers", "Project operations",
        "CPU and memory utilization", "Errors and warnings"
    };

    bool recording() const { return active.load(); }
    bool enabled(Category category) const { return recording() && checked(category); }
    bool checked(Category category) const { return (mask.load() & (1u << category)) != 0; }
    void setChecked(Category category, bool on)
    {
        if (on) mask.fetch_or(1u << category);
        else mask.fetch_and(~(1u << category));
    }

    // Message thread, graph preparation, SoundFont workers and watchdog only. Never enqueue from audio callbacks.
    void event(Category category, const ju::String& label, double duration = -1)
    {
        if (!enabled(category))
            return;
        enqueue(label, names[category], duration);
    }

    struct Scope
    {
        Scope(DiagnosticRecorder& owner, Category group, const char* operation, double minimum = 0)
            : recorder(owner), category(group), label(operation), minimumMs(minimum),
              start(owner.enabled(group) ? now() : 0) {}
        ~Scope() { finish(); }
        void finish()
        {
            if (start != 0)
            {
                const auto duration = now() - start;
                if (duration >= minimumMs)
                    recorder.event(category, label, duration);
                start = 0;
            }
        }
        DiagnosticRecorder& recorder;
        Category category;
        const char* label;
        double minimumMs, start;
    };

    ~DiagnosticRecorder()
    {
        stop();
        if (watcher.joinable()) watcher.join();
        if (writer.joinable()) writer.join();
    }

    void start(const ju::File& directory, const ju::String& metadata)
    {
        if (recording() || busy.load())
            return;
        if (watcher.joinable()) watcher.join();
        if (writer.joinable()) writer.join();
        file = directory.getChildFile("SimpleDAW-" + ju::Time::getCurrentTime().formatted("%Y%m%d-%H%M%S")
                                      + "-" + ju::Uuid().toString().substring(0, 8) + ".log");
        dropped = 0;
        epoch = now();
        heartbeat();
        busy = true;
        active = true;
        result = 0;
        writer = std::thread([this, metadata] { write(metadata); });
        watcher = std::thread([this] { watch(); });
    }

    void stop()
    {
        active = false;
        ready.notify_one();
    }

    void heartbeat() { lastBeat.store(now()); }
    ju::File logFile() const { return file; }
    bool canStart() const { return !busy.load(); }
    bool canExport() const { return !busy.load() && (result == 1 || result == 2 || result == -2); }
    ju::String status() const
    {
        if (recording()) return "Recording";
        if (busy.load()) return "Finishing log";
        switch (result.load())
        {
            case -1: return "Could not write diagnostic log";
            case -2: return "Could not export diagnostic log";
            case 2: return "Log exported";
            default: return "Recording off";
        }
    }

    void exportTo(const ju::File& destination)
    {
        if (busy.load() || (result != 1 && result != 2 && result != -2) || destination == file)
            return;
        if (writer.joinable()) writer.join();
        auto source = file;
        busy = true;
        writer = std::thread([this, source, destination] {
            result = source.copyFileTo(destination) ? 2 : -2;
            busy = false;
        });
    }

private:
    static double now() { return ju::Time::getMillisecondCounterHiRes(); }
    struct Event
    {
        ju::String text;
        const char* category;
        double elapsed, duration;
        ju::int64 timestamp;
        std::thread::id thread;
    };

    void enqueue(const ju::String& text, const char* category, double duration)
    {
        std::lock_guard lock(mutex);
        if (queue.size() >= 1024)
        {
            ++dropped;
            return;
        }
        if (!recording())
            return;
        queue.push_back({ text.substring(0, 2048), category, now() - epoch, duration,
                          ju::Time::currentTimeMillis(), std::this_thread::get_id() });
        ready.notify_one();
    }

    void watch()
    {
        double stalledBeat = 0, lastSample = now();
#if JUCE_WINDOWS
        auto baseline = windowsTelemetry::processSeconds();
#elif JUCE_LINUX
        rusage baseline {};
        getrusage(RUSAGE_SELF, &baseline);
#endif
        while (recording())
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            const auto beat = lastBeat.load(), time = now();
            if (stalledBeat != 0 && beat != stalledBeat)
            {
                event(gui, "Message thread recovered (heartbeat gap)", beat - stalledBeat);
                stalledBeat = 0;
            }
            if (time - beat >= 100 && stalledBeat == 0 && enabled(gui))
            {
                stalledBeat = beat;
                event(gui, "Message-thread stall detected (time since last heartbeat)", time - beat);
            }
#if JUCE_LINUX || JUCE_WINDOWS
            if (enabled(utilisation) && time - lastSample >= 1000)
            {
#if JUCE_WINDOWS
                const auto seconds = windowsTelemetry::processSeconds();
                const auto peak = windowsTelemetry::peakWorkingSetKiB();
                if (baseline >= 0 && seconds >= baseline && peak >= 0)
                {
                    const auto percent = 100000.0 * (seconds - baseline) / (time - lastSample);
                    event(utilisation, "Process CPU % of one core=" + ju::String(percent, 2)
                                      + " peak RSS KiB=" + ju::String(static_cast<ju::int64>(peak)));
                }
                baseline = seconds;
#else
                rusage usage {};
                if (getrusage(RUSAGE_SELF, &usage) == 0)
                {
                    const auto cpuMs = [](const rusage& value) {
                        return (value.ru_utime.tv_sec + value.ru_stime.tv_sec) * 1000.0
                             + (value.ru_utime.tv_usec + value.ru_stime.tv_usec) / 1000.0;
                    };
                    const auto percent = 100 * (cpuMs(usage) - cpuMs(baseline)) / (time - lastSample);
                    event(utilisation, "Process CPU % of one core=" + ju::String(percent, 2)
                                      + " peak RSS KiB=" + ju::String(static_cast<ju::int64>(usage.ru_maxrss)));
                    baseline = usage;
                }
#endif
                lastSample = time;
            }
#endif
        }
    }

    void write(const ju::String& metadata)
    {
        file.getParentDirectory().createDirectory();
        std::ofstream output(file.getFullPathName().toStdString());
        output << "Log started (unix-ms): " << ju::Time::currentTimeMillis() << '\n'
               << metadata.toStdString() << '\n' << std::flush;
        while (output)
        {
            std::deque<Event> batch;
            bool finishing;
            {
                std::unique_lock lock(mutex);
                ready.wait_for(lock, std::chrono::milliseconds(100), [&] { return !queue.empty() || !recording(); });
                queue.swap(batch);
                finishing = !recording();
            }
            for (const auto& entry : batch)
                output << entry.timestamp << " unix-ms +" << entry.elapsed << " ms [" << entry.thread
                       << "] [" << entry.category << "] "
                       << entry.text.replaceCharacters("\r\n", "  ").toStdString()
                       << " duration-ms=" << entry.duration << '\n';
            if (const auto missed = dropped.exchange(0))
                output << "Dropped diagnostic events: " << missed << '\n';
            output.flush();
            if (finishing && batch.empty())
                break;
        }
        output.close();
        if (!output)
        {
            active = false;
            std::lock_guard lock(mutex);
            queue.clear();
        }
        result = output ? 1 : -1;
        busy = false;
    }

    std::atomic<bool> active { false }, busy { false };
    std::atomic<unsigned> mask { 255 }, dropped { 0 };
    std::atomic<int> result { 0 };
    std::atomic<double> lastBeat { 0 };
    double epoch = 0;
    ju::File file;
    std::mutex mutex;
    std::condition_variable ready;
    std::deque<Event> queue;
    std::thread writer, watcher;
};
