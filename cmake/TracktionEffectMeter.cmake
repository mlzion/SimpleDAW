# Playback observations at the native insert boundary. The selected editor
# enables the taps, and the render graph never contributes to the live meters.
simpledaw_patch_midi("plugins/tracktion_Plugin.h" [=[    bool isEnabled() const noexcept]=] [=[
    struct SimpleDawMeter
    {
        static_assert (std::atomic<float>::is_always_lock_free);
        static_assert (std::atomic<float>::is_always_lock_free);
        std::atomic<bool> active { false };
        std::atomic<int> inputChannels { 0 }, outputChannels { 0 };
        std::atomic<float> input[2] {}, output[2] {}, reduction { 0.0f };

        static void publish (std::atomic<float>& slot, float peak) noexcept
        {
            auto old = slot.load (std::memory_order_relaxed);
            while (old < peak && ! slot.compare_exchange_weak (old, peak, std::memory_order_relaxed)) {}
        }

        template<typename View>
        static void measure (View view, std::atomic<int>& channels, std::atomic<float> (&peaks)[2]) noexcept
        {
            const auto count = std::min (2, (int) view.getNumChannels());
            channels.store (count, std::memory_order_relaxed);
            for (int ch = 0; ch < count; ++ch)
            {
                auto peak = 0.0f;
                for (choc::buffer::FrameCount n = 0; n < view.getNumFrames(); ++n)
                    peak = std::max (peak, std::abs (view.getSample ((choc::buffer::ChannelCount) ch, n)));
                publish (peaks[ch], peak);
            }
        }
    };

    SimpleDawMeter simpleDawMeter;

    bool isEnabled() const noexcept]=])

set(graph "playback/graph/tracktion_PluginNode.cpp")
simpledaw_patch_midi("${graph}" [=[    const auto blockNumSamples = inputAudioBlock.getNumFrames();]=] [=[
    auto& simpleDawMeter = plugin->simpleDawMeter;
    const auto observe = ! isRendering && simpleDawMeter.active.load (std::memory_order_relaxed);
    if (observe)
        simpleDawMeter.measure (inputAudioBlock, simpleDawMeter.inputChannels, simpleDawMeter.input);
    const auto blockNumSamples = inputAudioBlock.getNumFrames();]=])
simpledaw_patch_midi("${graph}" [=[    sanitise (outputAudioView);]=] [=[    sanitise (outputAudioView);
    if (observe)
        simpleDawMeter.measure (outputAudioView, simpleDawMeter.outputChannels, simpleDawMeter.output);]=])

set(compressor "plugins/effects/tracktion_Compressor.cpp")
simpledaw_patch_midi("${compressor}" [=[    const float outputGain = dbToGain (outputDb.getCurrentValue());]=] [=[
    const auto observe = ! fc.isRendering && simpleDawMeter.active.load (std::memory_order_relaxed);
    float minimumGain = 1.0f;
    const float outputGain = dbToGain (outputDb.getCurrentValue());]=])
simpledaw_patch_midi("${compressor}" [=[                r *= (float)((thresh + (currentLevel - thresh) * rat)
                              / currentLevel);]=] [=[
                const auto compressionGain = (float)((thresh + (currentLevel - thresh) * rat)
                                                     / currentLevel);
                r *= compressionGain;
                if (observe)
                    minimumGain = std::min (minimumGain, compressionGain);]=])
simpledaw_patch_midi("${compressor}" [=[            if (currentLevel > thresh)
                r *= (float)((thresh + (currentLevel - thresh) * rat) / currentLevel);]=] [=[
            if (currentLevel > thresh)
            {
                const auto compressionGain = (float)((thresh + (currentLevel - thresh) * rat) / currentLevel);
                r *= compressionGain;
                if (observe)
                    minimumGain = std::min (minimumGain, compressionGain);
            }]=])
simpledaw_patch_midi("${compressor}" [=[    clearChannels (*fc.destBuffer, 2, -1, fc.bufferStartSample, fc.bufferNumSamples);]=] [=[
    if (observe && minimumGain < 1.0f)
        SimpleDawMeter::publish (simpleDawMeter.reduction,
            -juce::Decibels::gainToDecibels (minimumGain));
    clearChannels (*fc.destBuffer, 2, -1, fc.bufferStartSample, fc.bufferNumSamples);]=])
