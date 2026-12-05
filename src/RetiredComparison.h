// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

namespace retiredComparison
{
inline const ju::Identifier variant { "simpleDawComparisonB" };
inline bool usesB(const ju::ValueTree& state) { return static_cast<bool>(state.getProperty(variant, false)); }

inline void restore(ju::ValueTree& state, const ju::ValueTree& saved, ju::UndoManager* undo)
{
    if (saved.hasProperty(variant))
        state.setProperty(variant, saved.getProperty(variant), undo);
    else
        state.removeProperty(variant, undo);
}

// Old B inserts retain the graph's reported latency while passing dry signal.
class PassThrough
{
public:
    void prepare(int frames)
    {
        latency = ju::jlimit(0, static_cast<int>(history[0].size()), frames);
        reset();
    }

    void reset()
    {
        position = 0;
        history = {};
    }

    void update(const ju::ValueTree& state) { blocked.store(usesB(state), std::memory_order_relaxed); }

    bool passDry(ju::dsp::AudioBlock<float> block)
    {
        if (!blocked.load(std::memory_order_relaxed))
            return false;
        if (latency == 0)
            return true;

        for (size_t frame = 0; frame < block.getNumSamples(); ++frame)
        {
            for (size_t channel = 0; channel < block.getNumChannels(); ++channel)
                std::swap(block.getChannelPointer(channel)[frame], history[channel][static_cast<size_t>(position)]);
            if (++position == latency)
                position = 0;
        }
        return true;
    }

private:
    std::atomic<bool> blocked { false };
    std::array<std::array<float, 16>, 2> history {};
    int position = 0, latency = 0;
};
}
