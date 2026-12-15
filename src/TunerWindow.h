// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include "ChromaticTuner.h"
#include <chrono>
#include <functional>
#include <mutex>
#include <optional>
#include <thread>

namespace chromaticTuner
{
class Capture final : public te::InputDeviceInstance::Consumer
{
public:
    explicit Capture(double rate) : analyzer(rate), worker([this] { analyze(); }) {}

    ~Capture() override
    {
        stopping.store(true, std::memory_order_relaxed);
        worker.join();
    }

    void acceptInputBuffer(choc::buffer::ChannelArrayView<float> block) override
    {
        if (block.getNumChannels() != 0 && block.getNumFrames() != 0)
            queue.push(block.getIterator(0).sample,
                       block.getNumChannels() > 1 ? block.getIterator(1).sample : nullptr,
                       block.getNumFrames());
    }

    static constexpr auto signalTimeout = std::chrono::milliseconds(200);

    std::optional<Reading> latest()
    {
        const std::lock_guard guard(resultMutex);
        if (std::chrono::steady_clock::now() - resultTime < signalTimeout)
            return result;
        return {};
    }

private:
    void analyze()
    {
        auto generation = queue.discontinuities();
        auto lastFrame = std::chrono::steady_clock::now();
        while (!stopping.load(std::memory_order_relaxed))
        {
            const auto now = std::chrono::steady_clock::now();
            if (auto current = queue.discontinuities(); current != generation)
            {
                generation = current;
                queue.discard();
                analyzer.reset();
            }
            if (now - lastFrame >= signalTimeout)
                analyzer.reset();

            Frame frame;
            // Bound each drain so the worker checks for breaks and shutdown
            // even if input arrives faster than analysis.
            for (unsigned i = 0; i < InputQueue::capacity && queue.pop(frame); ++i)
            {
                lastFrame = now;
                Reading reading;
                if (analyzer.push(frame, reading) && generation == queue.discontinuities())
                {
                    const std::lock_guard guard(resultMutex);
                    result = reading;
                    resultTime = std::chrono::steady_clock::now();
                }
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(3));
        }
    }

    InputQueue queue;
    Analyzer analyzer;
    std::mutex resultMutex;
    Reading result;
    std::chrono::steady_clock::time_point resultTime = std::chrono::steady_clock::now() - signalTimeout;
    std::atomic<bool> stopping { false };
    std::thread worker;
};

class Display final : public ju::Component
{
public:
    Display()
    {
        addAndMakeVisible(source);
        source.setTitle("Armed audio source");
        source.setTextWhenNothingSelected("No armed audio input");
        source.setTextWhenNoChoicesAvailable("No armed audio input");
        addAndMakeVisible(reference);
        reference.setScrollWheelEnabled(false);
        reference.setRange(415.0, 466.0, 0.1);
        reference.setValue(440.0);
        reference.setTextValueSuffix(" Hz");
        reference.setSliderStyle(ju::Slider::IncDecButtons);
        reference.setTextBoxStyle(ju::Slider::TextBoxLeft, false, 72, 24);
        reference.setTitle("A4 reference frequency");
        reference.onValueChange = [this] { repaint(); };
    }

    void resized() override
    {
        source.setBounds(16, 12, 250, 26);
        reference.setBounds(getWidth() - 144, 12, 128, 26);
    }

    void showReading(Reading next)
    {
        reading = next;
        repaint();
    }

    void paint(ju::Graphics& g) override
    {
        g.fillAll(ju::Colour(0xff171b20));
        const bool pitched = reading.frequency > 0;
        const auto note = pitched ? noteFor(reading.frequency, reference.getValue()) : Note { 0, 0 };
        static constexpr const char* notes[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        const auto colour = std::abs(note.cents) <= 2.0 ? ju::Colour(0xff63ff73)
            : std::abs(note.cents) <= 20.0 ? ju::Colour(0xffffd44d) : ju::Colour(0xffff655c);

        g.setColour(ju::Colours::white);
        g.setFont(ju::FontOptions(13.0f));
        g.drawText("A4", 274, 12, 26, 26, ju::Justification::centred);
        g.setFont(ju::FontOptions(47.0f, ju::Font::bold));
        g.drawText(pitched ? ju::String(notes[note.midi % 12]) + ju::String(note.midi / 12 - 1)
                           : ju::String(ju::CharPointer_UTF8("\xe2\x80\x94")),
                   0, 48, getWidth(), 60, ju::Justification::centred);
        g.setFont(ju::FontOptions(15.0f));
        if (pitched)
            g.drawText(ju::String(reading.frequency, 2) + " Hz   "
                           + (note.cents >= 0 ? "+" : "") + ju::String(note.cents, 1) + " cents",
                       0, 109, getWidth(), 21, ju::Justification::centred);

        constexpr float x = 38.0f, y = 153.0f, width = 374.0f;
        g.setColour(ju::Colour(0xff69737d));
        g.drawHorizontalLine(static_cast<int>(y), x, x + width);
        for (int tick = 0; tick <= 10; ++tick)
        {
            const float at = x + width * tick / 10.0f;
            g.setColour(tick == 5 && pitched && std::abs(note.cents) <= 2.0 ? colour : ju::Colour(0xffb4bcc3));
            g.drawVerticalLine(static_cast<int>(at), y - 6.0f, y + (tick == 5 ? 14.0f : 6.0f));
        }
        g.drawText("-50", 18, 168, 40, 20, ju::Justification::centred);
        g.drawText("0", 205, 168, 40, 20, ju::Justification::centred);
        g.drawText("+50", 392, 168, 40, 20, ju::Justification::centred);
        if (pitched)
        {
            const float needle = x + width * static_cast<float>((note.cents + 50.0) / 100.0);
            g.setColour(colour);
            g.fillRoundedRectangle(needle - 2, y - 13, 4, 24, 2);
        }

        g.setColour(ju::Colours::white);
        g.drawText("Signal", 16, 205, 48, 22, ju::Justification::centredLeft);
        const float level = reading.level > 0
            ? static_cast<float>(std::clamp(1.0 + std::log10(reading.level) / 3.0, 0.0, 1.0)) : 0.0f;
        g.setColour(ju::Colour(0xff343e48));
        g.fillRoundedRectangle(66, 213, 368, 7, 3);
        g.setColour(ju::Colour(0xff80c4f3));
        g.fillRoundedRectangle(66, 213, 368 * level, 7, 3);
    }

    ju::ComboBox source;
    ju::Slider reference;

private:
    Reading reading;
};

class Window final : public ju::DocumentWindow
{
public:
    explicit Window(std::function<void()> closeIn)
        : DocumentWindow("Chromatic Tuner", ju::Colour(0xff171b20), closeButton, false),
          close(std::move(closeIn))
    {
        setUsingNativeTitleBar(false);
        setTitleBarButtonsRequired(closeButton, false);
        setResizable(false, false);
        setDraggable(true);
        setContentNonOwned(&display, false);
        setContentComponentSize(450, 245);
    }

    ~Window() override { clearContentComponent(); }

    void closeButtonPressed() override
    {
        const auto callback = close;
        callback();
    }

    Display display;

private:
    std::function<void()> close;
};
}
