// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include <cmath>
#if JUCE_WINDOWS
#include "WindowsTelemetry.h"
#elif JUCE_LINUX
#include <sched.h>
#include <time.h>
#endif

// Message-thread only. Foreground scopes temporarily cover background work.
class WorkMonitor final : public ju::Component
{
public:
    static constexpr int stripWidth = 420;
    static double utilisation(double processSeconds, double elapsedSeconds, int processors)
    {
        if (elapsedSeconds <= 0 || processors <= 0)
            return 0;
        return ju::jlimit(0.0, 100.0, 100.0 * processSeconds / (elapsedSeconds * processors));
    }

    struct Operation
    {
        Operation(WorkMonitor& owner, ju::String text)
            : monitor(owner), previous(owner.foreground), previousPercent(owner.percent)
        {
            if (text.isNotEmpty())
            {
                monitor.foreground = text;
                monitor.percent = -1;
                monitor.present();
            }
        }

        ~Operation()
        {
            monitor.foreground = previous;
            monitor.percent = previousPercent;
            monitor.repaint();
        }

        WorkMonitor& monitor;
        ju::String previous;
        int previousPercent;
        Operation(const Operation&) = delete;
        Operation& operator=(const Operation&) = delete;
    };

    void renderProgress(float value)
    {
        const auto now = ju::Time::getMillisecondCounterHiRes();
        if (now - lastRenderPaint < 100 || !std::isfinite(value) || value < 0 || value > 1)
            return;
        lastRenderPaint = now;
        percent = static_cast<int>(100 * value);
        sample(now);
        present();
    }

    void scanning(const ju::String& text)
    {
        const bool starting = scan.isEmpty() && text.isNotEmpty();
        scan = text;
        if (starting)
            present();
        else
            repaint();
    }

    void tick()
    {
        const auto now = ju::Time::getMillisecondCounterHiRes();
        sample(now);
        if (now - lastFrame < 125)
            return;
        lastFrame = now;
        if (soundFontPending)
        {
            const auto pending = soundFontPending();
            if (loadingFont != pending)
            {
                loadingFont = pending;
                repaint();
            }
        }
        if (description().isNotEmpty())
            repaint();
    }

    std::function<bool()> soundFontPending;
    bool diagnosticRecording = false;
    void setDiagnosticRecording(bool value)
    {
        if (diagnosticRecording != value)
        {
            diagnosticRecording = value;
            repaint();
        }
    }

    void paint(ju::Graphics& g) override
    {
        auto area = getLocalBounds().reduced(4, 0);
        auto cpu = area.removeFromRight(162);
        g.setFont(ju::FontOptions(14.0f, ju::Font::bold));
        const auto colour = load >= 90 ? ju::Colours::red : load >= 70 ? ju::Colours::yellow : ju::Colours::limegreen;
        g.setColour(load < 0 ? ju::Colours::white : colour);
        g.drawText(load < 0 ? ju::String::fromUTF8("CPU —") : "CPU " + ju::String(load, 1) + "%",
                   cpu.removeFromLeft(90), ju::Justification::centredLeft);
        if (diagnosticRecording)
        {
            g.setColour(ju::Colours::red);
            g.drawText("REC", area.removeFromRight(32), ju::Justification::centred);
        }
        auto bar = cpu.reduced(1, 8).toFloat();
        g.setColour(ju::Colour(0xff383838));
        g.fillRect(bar);
        g.setColour(colour);
        if (load > 0)
            g.fillRect(bar.withWidth(bar.getWidth() * static_cast<float>(load / 100.0)));
        const auto text = description();
        if (text.isEmpty())
            return;
        area.removeFromRight(14);
        g.setColour(ju::Colour(0xff44bddb));
        if (percent >= 0)
            g.drawText(ju::String(percent) + "%", area.removeFromRight(48), ju::Justification::centredRight);
        else
            getLookAndFeel().drawSpinningWaitAnimation(g, ju::Colour(0xff44bddb),
                area.getX(), area.getY(), 24, area.getHeight());
        area.removeFromLeft(26);
        g.setColour(ju::Colours::white);
        g.drawText(text, area, ju::Justification::centredLeft);
    }

private:
    ju::String description() const
    {
        if (foreground.isNotEmpty())
            return foreground;
        if (scan.isNotEmpty())
            return scan;
        return loadingFont ? "Loading SoundFont" : "";
    }

    void present()
    {
        repaint();
        // Flush paint only. Pumping input here could re-enter an edit transaction.
        if (isShowing())
            if (auto* peer = getPeer())
                peer->performAnyPendingRepaintsNow();
    }

    void sample(double now)
    {
#if JUCE_LINUX || JUCE_WINDOWS
        if (now - lastSample < 500)
            return;
#if JUCE_WINDOWS
        const auto seconds = windowsTelemetry::processSeconds();
        if (seconds < 0)
            return;
#else
        timespec t {};
        if (clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &t) != 0)
            return;
        const double seconds = static_cast<double>(t.tv_sec) + t.tv_nsec * 1.0e-9;
#endif
        if (lastSample > 0)
        {
#if JUCE_WINDOWS
            const auto cores = windowsTelemetry::processorCount();
#else
            cpu_set_t mask;
            const auto cores = sched_getaffinity(0, sizeof(mask), &mask) == 0
                ? CPU_COUNT(&mask) : ju::SystemStats::getNumCpus();
#endif
            load = utilisation(seconds - lastSeconds, (now - lastSample) / 1000.0, cores);
            repaint();
        }
        lastSample = now;
        lastSeconds = seconds;
#else
        ju::ignoreUnused(now);
#endif
    }

    ju::String foreground, scan;
    int percent = -1;
    bool loadingFont = false;
    double lastFrame = 0, lastRenderPaint = 0, lastSample = 0, lastSeconds = 0, load = -1;
};
