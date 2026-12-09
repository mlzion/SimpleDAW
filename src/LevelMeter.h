// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

struct MeterReading
{
    float level = -60.0f;
    float peak = -60.0f;
    bool overload = false;

    bool operator==(const MeterReading&) const = default;

    bool update(float db, float elapsedSeconds)
    {
        const auto previous = *this;
        db = std::isfinite(db) ? db : -60.0f;
        level = std::max(db, std::max(-60.0f, level - 60.0f * elapsedSeconds));
        peak = std::max(peak, db);
        overload |= db >= 0.0f;
        return previous != *this;
    }

    void resetPeak()
    {
        peak = -60.0f;
        overload = false;
    }

    static float position(float db) { return ju::jlimit(0.0f, 1.0f, (db + 60.0f) / 66.0f); }

    void paint(ju::Graphics& g, ju::Rectangle<int> area, bool vertical) const
    {
        if (area.isEmpty())
            return;
        g.setColour(ju::Colour(0xff171717));
        g.fillRect(area);
        const auto segment = [&](float low, float high, ju::Colour colour) {
            const int length = vertical ? area.getHeight() : area.getWidth();
            const auto a = ju::roundToInt(position(low) * length);
            const auto b = ju::roundToInt(position(high) * length);
            g.setColour(colour);
            if (vertical)
                g.fillRect(area.getX(), area.getBottom() - b, area.getWidth(), b - a);
            else
                g.fillRect(area.getX() + a, area.getY(), b - a, area.getHeight());
        };
        segment(-60, std::min(level, -12.0f), ju::Colour(0xff36b86c));
        if (level > -12)
            segment(-12, std::min(level, 0.0f), ju::Colour(0xffffbe54));
        if (level > 0)
            segment(0, level, ju::Colour(0xfff45b60));
        if (overload)
            segment(3, 6, ju::Colour(0xfff45b60));
        g.setColour(ju::Colours::white);
        if (vertical)
            g.fillRect(area.getX(), area.getBottom() - ju::roundToInt(position(0) * area.getHeight()),
                       area.getWidth(), 1);
        else
            g.fillRect(area.getX() + ju::roundToInt(position(0) * area.getWidth()), area.getY(),
                       1, area.getHeight());
    }

    ju::String peakText() const
    {
        return peak <= -60.0f ? ju::String(ju::CharPointer_UTF8("−∞")) : ju::String(peak, 1);
    }
};

class LevelMeter final : public ju::Component
{
public:
    static constexpr int barThickness = 18;
    static constexpr int horizontalHeight = barThickness + 33;
    static constexpr int stereoBarThickness = 24;
    static constexpr int stereoLaneGap = 4;
    static constexpr int horizontalStereoHeight = 2 * (stereoBarThickness + 15) + stereoLaneGap + 14 + 4;

    LevelMeter(ju::String title, bool verticalIn, int channelCount = 1)
        : channels(channelCount), label(std::move(title)), vertical(verticalIn)
    {
        setTitle(label);
        setDescription("Peak level in dBFS. Click to reset peak and overload.");
    }

    void paint(ju::Graphics& g) override
    {
        auto area = getLocalBounds().reduced(2);
        g.setColour(ju::Colours::white);
        g.setFont(ju::FontOptions(12.0f));
        if (vertical)
        {
            g.drawFittedText(label, area.removeFromTop(17), ju::Justification::centred, 1);
            auto peaks = area.removeFromBottom(17);
            auto tracks = area.withTrimmedRight(24);
            peaks.removeFromRight(24);
            for (int ch = 0; ch < channels; ++ch)
            {
                auto lane = tracks.removeFromLeft(tracks.getWidth() / (channels - ch));
                const auto bar = lane.withSizeKeepingCentre(ju::jmin(barThickness, std::max(0, lane.getWidth() - 2)),
                                                           lane.getHeight());
                reading[static_cast<size_t>(ch)].paint(g, bar, true);
                const auto& channel = reading[static_cast<size_t>(ch)];
                g.setColour(channel.overload ? ju::Colours::salmon : ju::Colours::white);
                g.drawFittedText(channel.peakText(), peaks.removeFromLeft(peaks.getWidth() / (channels - ch)),
                                 ju::Justification::centred, 1);
            }
            for (const int db : { 0, -12, -24, -48 })
            {
                g.setColour(ju::Colours::white);
                const int y = area.getBottom() - ju::roundToInt(MeterReading::position(static_cast<float>(db)) * area.getHeight());
                g.drawText(ju::String(db), area.getRight() - 23, y - 7, 22, 14, ju::Justification::centredRight);
            }
        }
        else
        {
            const auto labels = area.removeFromBottom(14);
            const bool stereo = channels == 2;
            for (int ch = 0; ch < channels; ++ch)
            {
                const auto& channel = reading[static_cast<size_t>(ch)];
                const ju::String caption = stereo ? (ch == 0 ? "L" : "R") : label;
                g.setColour(channel.overload ? ju::Colours::salmon : ju::Colours::white);
                g.drawFittedText(caption + "   " + channel.peakText() + " dBFS", area.removeFromTop(15),
                                 ju::Justification::centredLeft, 1);
                channel.paint(g, area.removeFromTop(stereo ? stereoBarThickness : barThickness), false);
                if (stereo && ch == 0)
                    area.removeFromTop(stereoLaneGap);
            }
            g.setColour(ju::Colours::white);
            for (const int db : { -60, -24, -12, 0 })
            {
                const auto x = area.getX() + ju::roundToInt(MeterReading::position(static_cast<float>(db)) * area.getWidth());
                g.drawText(db == 0 ? "0 dBFS" : ju::String(db), ju::jlimit(labels.getX(), std::max(labels.getX(), labels.getRight() - 42), x - 15),
                           labels.getY(), 42, labels.getHeight(), ju::Justification::centredLeft);
            }
        }
    }

    void setReading(const std::array<MeterReading, 2>& next)
    {
        if (next != reading)
        {
            reading = next;
            repaint();
        }
    }

    void mouseDown(const ju::MouseEvent& event) override
    {
        if (!event.mods.isLeftButtonDown())
            return;
        for (auto& channel : reading)
            channel.resetPeak();
        if (onReset)
            onReset();
        repaint();
    }

    std::array<MeterReading, 2> reading;
    std::function<void()> onReset;
    int channels = 1;

private:
    ju::String label;
    bool vertical;
};
