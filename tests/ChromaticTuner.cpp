// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

#include "ChromaticTuner.h"
#include <cstdio>

using namespace chromaticTuner;

namespace
{
bool tone(double rate, double frequency, bool harmonics = false)
{
    Analyzer analyzer(rate);
    Reading reading;
    for (int i = 0; i < static_cast<int>(rate * 0.18); ++i)
    {
        const auto phase = 2 * std::numbers::pi * frequency * i / rate + 0.38;
        const auto sample = harmonics ? 0.22 * std::sin(phase) + 0.65 * std::sin(2 * phase)
                                           + 0.09 * std::sin(3 * phase) : 0.5 * std::sin(phase);
        analyzer.push({ 0, static_cast<float>(sample) }, reading);
    }
    const double cents = 1200 * std::log2(reading.frequency / frequency);
    if (std::abs(cents) <= 1.0 && reading.level > 0.1)
        return true;
    std::fprintf(stderr, "%.0f Hz sample rate, expected %.2f Hz, got %.4f Hz (%.2f cents)\n",
                 rate, frequency, reading.frequency, cents);
    return false;
}

bool silenceAfterPitch()
{
    constexpr double rate = 48000;
    Analyzer analyzer(rate);
    Reading reading;
    for (int i = 0; i < 8000; ++i)
        analyzer.push({ static_cast<float>(0.2 * std::sin(2 * std::numbers::pi * 440 * i / rate)), 0 }, reading);
    if (reading.frequency <= 0)
        return false;
    for (int i = 0; i < 8000; ++i)
        analyzer.push({}, reading);
    return reading.frequency == 0 && reading.level == 0;
}

bool queueLifecycle()
{
    InputQueue queue;
    Frame out;
    const float left[] = { 1, 2 }, right[] = { 3, 4 };
    if (queue.pop(out) || !queue.push(left, right, 2)
        || !queue.pop(out) || out.left != 1 || out.right != 3
        || queue.push(left, right, InputQueue::capacity) || queue.discontinuities() != 1)
        return false;
    queue.discard();
    return !queue.pop(out) && queue.push(left, nullptr, 2)
        && queue.pop(out) && out.left == 1 && out.right == 0;
}
}

int main()
{
    for (const auto rate : { 44100.0, 48000.0, 96000.0 })
        if (!tone(rate, 25.0) || !tone(rate, 41.2034) || !tone(rate, 110.0, true)
            || !tone(rate, 442.0) || !tone(rate, 1400.0))
            return 1;
    const auto note = noteFor(442, 442);
    const auto standardNote = noteFor(442, 440);
    if (!silenceAfterPitch() || !queueLifecycle() || note.midi != 69 || note.cents != 0
        || standardNote.midi != 69 || std::abs(standardNote.cents - 7.85) > 0.02)
    {
        std::fputs("Tuner silence, queue lifecycle, or reference conversion failed\n", stderr);
        return 1;
    }
    return 0;
}
