// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <numbers>

namespace chromaticTuner
{
struct Frame
{
    float left = 0, right = 0;
};

// One audio producer and one analysis consumer. A capture owns its queue for
// the entire attachment, so a new source or rate starts with an empty queue.
class InputQueue
{
public:
    static constexpr unsigned capacity = 32768;

    bool push(const float* left, const float* right, unsigned count) noexcept
    {
        const auto position = write.load(std::memory_order_relaxed);
        if (count > capacity - (position - read.load(std::memory_order_acquire)))
        {
            dropped.fetch_add(1, std::memory_order_release);
            return false;
        }
        for (unsigned i = 0; i < count; ++i)
            data[(position + i) % capacity] = { left[i], right ? right[i] : 0.0f };
        write.store(position + count, std::memory_order_release);
        return true;
    }

    bool pop(Frame& frame) noexcept
    {
        const auto position = read.load(std::memory_order_relaxed);
        if (position == write.load(std::memory_order_acquire))
            return false;
        frame = data[position % capacity];
        read.store(position + 1, std::memory_order_release);
        return true;
    }

    unsigned discontinuities() const noexcept { return dropped.load(std::memory_order_acquire); }

    void discard() noexcept
    {
        read.store(write.load(std::memory_order_acquire), std::memory_order_release);
    }

private:
    static_assert(std::atomic<unsigned>::is_always_lock_free);
    std::array<Frame, capacity> data {};
    std::atomic<unsigned> read { 0 }, write { 0 }, dropped { 0 };
};

struct Reading
{
    double frequency = 0;
    double level = 0;
};

struct Note
{
    int midi;
    double cents;
};

inline Note noteFor(double frequency, double reference)
{
    const double midi = 69.0 + 12.0 * std::log2(frequency / reference);
    const int nearest = static_cast<int>(std::round(midi));
    return { nearest, 100.0 * (midi - nearest) };
}

class Analyzer
{
public:
    explicit Analyzer(double sampleRate)
        : stride(std::max(1, static_cast<int>(sampleRate / 12000.0))),
          rate(sampleRate / stride),
          windowSize(static_cast<int>(std::ceil(rate * 0.12))),
          hop(static_cast<int>(rate / 25.0))
    {
    }

    void reset()
    {
        position = filled = sinceReading = averaged = 0;
        sum = {};
    }

    bool push(Frame frame, Reading& reading)
    {
        sum.left += frame.left;
        sum.right += frame.right;
        if (++averaged < stride)
            return false;
        window[static_cast<std::size_t>(position)] = { sum.left / stride, sum.right / stride };
        position = (position + 1) % windowSize;
        averaged = 0;
        sum = {};
        filled = std::min(filled + 1, windowSize);
        ++sinceReading;
        if (filled < windowSize || sinceReading < hop)
            return false;
        sinceReading = 0;
        reading = analyze();
        return true;
    }

private:
    Reading analyze()
    {
        double leftPower = 0, rightPower = 0;
        for (int i = 0; i < windowSize; ++i)
        {
            const auto sample = window[static_cast<std::size_t>(i)];
            leftPower += sample.left * sample.left;
            rightPower += sample.right * sample.right;
        }
        const double level = std::sqrt(std::max(leftPower, rightPower) / windowSize);
        if (!std::isfinite(level) || level < 0.001)
            return {};

        const bool useRight = rightPower > leftPower;
        for (int i = 0; i < windowSize; ++i)
        {
            const auto sample = window[static_cast<std::size_t>((position + i) % windowSize)];
            mono[static_cast<std::size_t>(i)] = useRight ? sample.right : sample.left;
        }

        // YIN cumulative-mean normalized difference, using a fixed comparison
        // length at every lag. Use the first strong trough to avoid suboctaves.
        const int last = static_cast<int>(std::ceil(rate / 25.0)) + 2;
        const int first = std::max(2, static_cast<int>(rate / 1400.0) - 1);
        const int length = windowSize - last;
        double cumulative = 0;
        difference[0] = 1;
        for (int lag = 1; lag <= last; ++lag)
        {
            double distance = 0;
            for (int i = 0; i < length; ++i)
            {
                const double delta = mono[static_cast<std::size_t>(i)] - mono[static_cast<std::size_t>(i + lag)];
                distance += delta * delta;
            }
            cumulative += distance;
            difference[lag] = cumulative > 0 ? distance * lag / cumulative : 1.0;
            const int candidate = lag - 1;
            if (candidate < first || difference[candidate] >= 0.12
                || difference[candidate] > difference[candidate - 1] || difference[candidate] > difference[lag])
                continue;

            const auto period = refinePeriod(candidate, length);
            const double frequency = rate / period;
            if (frequency >= 24.9 && frequency <= 1410.0
                && fractionalDifference(period, length) < 0.02 * level * level)
                return { frequency, level };
        }
        return { 0, level };
    }

    // Refine the unnormalized difference at fractional lags using a short
    // windowed-sinc interpolator. The YIN trough alone is biased at high notes.
    double fractionalDifference(double period, int length) const
    {
        constexpr int radius = 12;
        const auto sinc = [](double x) {
            const double angle = std::numbers::pi * x;
            return std::abs(x) < 1e-9 ? 1.0 : std::sin(angle) / angle;
        };
        const int lag = static_cast<int>(period);
        const double fraction = period - lag;
        std::array<double, 2 * radius> weights {};
        double weightSum = 0;
        for (int j = 0; j < 2 * radius; ++j)
        {
            const double offset = j - radius + 1 - fraction;
            const double angle = std::numbers::pi * offset / radius;
            const double windowWeight = 0.42 + 0.5 * std::cos(angle) + 0.08 * std::cos(2 * angle);
            weights[j] = sinc(offset) * windowWeight;
            weightSum += weights[j];
        }

        double distance = 0;
        for (int i = radius; i < length - radius; ++i)
        {
            double interpolated = 0;
            for (int j = 0; j < 2 * radius; ++j)
                interpolated += weights[j] * mono[static_cast<std::size_t>(i + lag - radius + 1 + j)];
            const double delta = mono[static_cast<std::size_t>(i)] - interpolated / weightSum;
            distance += delta * delta;
        }
        return distance / (length - 2 * radius);
    }

    double refinePeriod(int candidate, int length) const
    {
        double lower = candidate - 1.0, upper = candidate + 1.0;
        for (int i = 0; i < 18; ++i)
        {
            const double left = (2 * lower + upper) / 3;
            const double right = (lower + 2 * upper) / 3;
            if (fractionalDifference(left, length) < fractionalDifference(right, length))
                upper = right;
            else
                lower = left;
        }
        return (lower + upper) / 2;
    }

    // At supported device rates the averaged analysis rate stays below 24 kHz.
    const int stride;
    const double rate;
    const int windowSize, hop;
    int position = 0, filled = 0, sinceReading = 0, averaged = 0;
    Frame sum;
    std::array<Frame, 2880> window {};
    std::array<float, 2880> mono {};
    std::array<double, 963> difference {};
};
}
