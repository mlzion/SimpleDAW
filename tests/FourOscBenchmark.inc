// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

bool runFourOscBenchmark(te::Engine& engine, bool versioned = false)
{
    constexpr double sampleRate = 48000.0;
    constexpr int blockSize = 256;
    constexpr int warmupBlocks = 256;
    constexpr int measuredBlocks = 2048;

    struct Scenario { int oscillators, notes, lfos, tracks; };
    constexpr Scenario scenarios[] {
        {1, 1, 0, 1}, {4, 1, 0, 1}, {4, 4, 0, 1}, {4, 8, 0, 1},
        {4, 16, 0, 1}, {4, 16, 1, 1}, {4, 16, 2, 1},
        {4, 16, 0, 4}, {4, 16, 1, 4}, {4, 16, 2, 4}
    };

#if JUCE_LINUX
    const auto beginAudit = reinterpret_cast<void(*)()>(dlsym(RTLD_DEFAULT, "wf5c_begin"));
    const auto endAudit = reinterpret_cast<void(*)(uint64_t*)>(dlsym(RTLD_DEFAULT, "wf5c_end"));
    const bool auditing = beginAudit && endAudit;
#endif

    std::puts("sample_rate,block_size,oscillators,notes,lfos,tracks,p50_us,p95_us,p99_us,max_us,over_budget,left_peak,right_peak,process_peak_rss_kib");
    for (const auto scenario : scenarios)
    {
        const ju::TemporaryFile project(".tracktionedit");
        auto edit = te::createEmptyEdit(engine, project.getFile());
        std::vector<te::Plugin::Ptr> plugins;
        for (int track = 0; track < scenario.tracks; ++track)
        {
            auto& cache = edit->getPluginCache();
            auto instance = versioned ? cache.createNewPlugin(te::FourOscPlugin::createVersionedState())
                : cache.createNewPlugin(te::FourOscPlugin::xmlTypeName,
                    te::PluginManager::createBuiltInPluginDescription<te::FourOscPlugin>(true));
            auto* synth = dynamic_cast<te::FourOscPlugin*>(instance.get());
            if (synth == nullptr)
                return false;

            for (int oscillator = 0; oscillator < 4; ++oscillator)
            {
                auto& settings = *synth->oscParams[oscillator];
                settings.waveShapeValue = oscillator < scenario.oscillators ? 2 : 0;
                settings.level->setParameter(-18.0f, ju::sendNotificationSync);
                settings.fineTune->setParameter(float(oscillator) * 5.0f, ju::sendNotificationSync);
                settings.pulseWidth->setParameter(0.35f, ju::sendNotificationSync);
            }
            synth->filterTypeValue = 1;
            synth->filterFreq->setParameter(96.0f, ju::sendNotificationSync);
            synth->filterAmount->setParameter(0.12f, ju::sendNotificationSync);
            synth->filterResonance->setParameter(30.0f, ju::sendNotificationSync);
            synth->masterLevel->setParameter(0.0f, ju::sendNotificationSync);
            te::FourOscPlugin::Routes routes;
            for (int lfo = 0; lfo < 2; ++lfo)
            {
                auto& settings = *synth->lfoParams[lfo];
                settings.waveShapeValue = lfo < scenario.lfos ? 1 : 0;
                settings.rate->setParameter(lfo == 0 ? 2.0f : 4.0f, ju::sendNotificationSync);
                if (versioned)
                {
                    routes[lfo] = { lfo < scenario.lfos, simpledaw::fourOsc::Waveform::sine,
                        simpledaw::fourOsc::Destination::pulseWidth, (1u << scenario.oscillators) - 1 };
                    settings.depth->setParameter(lfo == 0 ? 0.196f : 0.098f, ju::sendNotificationSync);
                    continue;
                }
                for (int oscillator = 0; oscillator < scenario.oscillators && lfo < scenario.lfos; ++oscillator)
                    synth->setModulationDepth(lfo == 0 ? te::FourOscPlugin::lfo1 : te::FourOscPlugin::lfo2,
                                              synth->oscParams[oscillator]->pulseWidth, 0.1f);
            }
            if (versioned)
                synth->setRoutes(routes);
            synth->baseClassInitialise({{}, sampleRate, blockSize});
            plugins.push_back(std::move(instance));
        }

        std::vector<ju::AudioBuffer<float>> outputs;
        for (int track = 0; track < scenario.tracks; ++track)
            outputs.emplace_back(2, blockSize);
        te::MidiMessageArray midi;
        for (int note = 0; note < scenario.notes; ++note)
            midi.addMidiMessage(ju::MidiMessage::noteOn(1, 48 + note, 0.75f), 0.0, {});

        std::array<double, measuredBlocks> times {};
        std::array<float, 2> peaks {};
#if JUCE_LINUX
        std::array<uint64_t, 3> auditTotals {};
#endif
        const ju::ScopedNoDenormals noDenormals;
        for (int block = 0; block < warmupBlocks + measuredBlocks; ++block)
        {
            const auto startTime = te::TimePosition::fromSeconds(block * blockSize / sampleRate);
            const auto endTime = startTime + te::TimeDuration::fromSeconds(blockSize / sampleRate);
            std::array<std::optional<te::PluginRenderContext>, 4> contexts {};
            for (int track = 0; track < scenario.tracks; ++track)
                contexts[track].emplace(&outputs[track], ju::AudioChannelSet::stereo(),
                    0, blockSize, &midi, 0.0, te::TimeRange{startTime, endTime}, true, false, false, false);
            using Clock = std::chrono::steady_clock;
#if JUCE_LINUX
            if (auditing)
                beginAudit();
#endif
            const auto started = Clock::now();
            for (int track = 0; track < scenario.tracks; ++track)
                plugins[track]->applyToBuffer(*contexts[track]);
            const auto elapsed = std::chrono::duration<double, std::micro>(Clock::now() - started).count();
#if JUCE_LINUX
            if (auditing)
            {
                std::array<uint64_t, 3> counts {};
                endAudit(counts.data());
                for (size_t i = 0; i < counts.size(); ++i)
                    auditTotals[i] += counts[i];
            }
#endif
            if (block >= warmupBlocks)
                times[block - warmupBlocks] = elapsed;
            for (const auto& output : outputs)
                for (int channel = 0; channel < 2; ++channel)
                    peaks[channel] = std::max(peaks[channel], output.getMagnitude(channel, 0, blockSize));
            midi.clear();
        }

        std::sort(times.begin(), times.end());
        const auto countOverBudget = std::count_if(times.begin(), times.end(), [=](double elapsed) {
            return elapsed > 1e6 * blockSize / sampleRate;
        });
        long peakRss = -1;
#if JUCE_LINUX
        rusage usage {};
        if (getrusage(RUSAGE_SELF, &usage) == 0)
            peakRss = usage.ru_maxrss;
        if (auditing)
            std::fprintf(stderr, "4OSC RT %d osc / %d note / %d LFO / %d track: %llu alloc / %llu free / %llu lock calls\n",
                scenario.oscillators, scenario.notes, scenario.lfos, scenario.tracks,
                static_cast<unsigned long long>(auditTotals[0]), static_cast<unsigned long long>(auditTotals[1]),
                static_cast<unsigned long long>(auditTotals[2]));
#endif
        std::printf("%.0f,%d,%d,%d,%d,%d,%.3f,%.3f,%.3f,%.3f,%td,%.6f,%.6f,%ld\n",
                    sampleRate, blockSize, scenario.oscillators, scenario.notes, scenario.lfos, scenario.tracks,
                    times[measuredBlocks / 2], times[measuredBlocks * 95 / 100],
                    times[measuredBlocks * 99 / 100], times.back(), countOverBudget, peaks[0], peaks[1], peakRss);
        if (!std::isfinite(peaks[0]) || !std::isfinite(peaks[1]) || peaks[0] < 1.0e-5f || peaks[1] < 1.0e-5f)
            return false;
        for (auto& plugin : plugins)
            plugin->baseClassDeinitialise();
    }
    return true;
}
