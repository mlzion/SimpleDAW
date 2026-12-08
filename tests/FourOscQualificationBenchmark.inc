// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

bool runFourOscQualificationBenchmark(te::Engine& engine)
{
    using Synth = te::FourOscPlugin;
    using Clock = std::chrono::steady_clock;
    constexpr double rate = 48000;
    // Keep the shared cache warm across independent edit setups in this run.
    const auto tables = te::BandlimitedWaveLookupTables::getLookupTables(rate);
    const bool graphMode = ju::SystemStats::getEnvironmentVariable("SIMPLEDAW_B1Q_GRAPH", {}) == "1";
    const bool editing = ju::SystemStats::getEnvironmentVariable("SIMPLEDAW_B1Q_EDIT", {}) == "1";
    const bool focused = ju::SystemStats::getEnvironmentVariable("SIMPLEDAW_B1Q_FOCUSED", {}) == "1";
    std::puts("path,editing,block,instances,lfos,callbacks,p50_us,p95_us,p99_us,max_us,misses,cpu_p99_us,cpu_max_us,edit_batches,peak");

    for (int block : {128, 256, 512})
        for (int count : {1, 2, 4})
            for (int lfos : {0, 1, 2})
            {
                if ((editing || focused) && (count != 4 || lfos != 2))
                    continue;

                const int measured = count == 4 && lfos == 2 && block == 256 ? 2048 : 768;
                constexpr int warmup = 96;
                const ju::TemporaryFile project(".tracktionedit");
                auto edit = te::createEmptyEdit(engine, project.getFile());
                auto& cache = edit->getPluginCache();
                edit->ensureNumberOfAudioTracks(count);
                const auto tracks = te::getAudioTracks(*edit);
                std::vector<te::Plugin::Ptr> instances;
                std::vector<Synth*> synths;
                std::vector<ju::AudioBuffer<float>> buffers;
                const auto set = [](const te::AutomatableParameter::Ptr& param, float value) {
                    param->setParameter(value, ju::sendNotificationSync);
                };
#if !defined(SIMPLEDAW_B1Q_ACCEPTED)
                Synth::Routes routes;
                for (int i = 0; i < 2; ++i)
                    routes[i] = { i < lfos, simpledaw::fourOsc::Waveform::sine,
                                  simpledaw::fourOsc::Destination::pulseWidth, 15 };
#endif
                for (int index = 0; index < count; ++index)
                {
#if defined(SIMPLEDAW_B1Q_ACCEPTED)
                    auto instance = cache.createNewPlugin(Synth::xmlTypeName,
                        te::PluginManager::createBuiltInPluginDescription<Synth>(true));
#else
                    auto instance = cache.createNewPlugin(Synth::createVersionedState());
#endif
                    auto* synth = dynamic_cast<Synth*>(instance.get());
                    if (!synth)
                        return false;
                    for (int i = 0; i < 4; ++i)
                    {
                        auto& osc = *synth->oscParams[i];
                        osc.waveShapeValue = 2;
                        set(osc.level, -18.0f);
                        set(osc.fineTune, float(i) * 5.0f);
                        set(osc.pulseWidth, 0.35f);
                    }
                    synth->filterTypeValue = 1;
                    set(synth->filterFreq, 96);
                    set(synth->filterAmount, 0.12f);
                    set(synth->filterResonance, 30);
                    set(synth->masterLevel, 0);
                    for (int i = 0; i < 2; ++i)
                    {
                        auto& setting = *synth->lfoParams[i];
                        setting.waveShapeValue = i < lfos ? 1 : 0;
                        set(setting.rate, i == 0 ? 2.0f : 4.0f);
#if defined(SIMPLEDAW_B1Q_ACCEPTED)
                        for (int oscillator = 0; oscillator < 4 && i < lfos; ++oscillator)
                            synth->setModulationDepth(i == 0 ? Synth::lfo1 : Synth::lfo2,
                                synth->oscParams[oscillator]->pulseWidth, 0.1f);
#else
                        set(setting.depth, i == 0 ? 0.196f : 0.098f);
#endif
                    }
#if !defined(SIMPLEDAW_B1Q_ACCEPTED)
                    synth->setRoutes(routes);
#endif
                    if (graphMode)
                    {
                        auto& track = *tracks[index];
                        track.pluginList.insertPlugin(instance, 0, nullptr);
                        const auto length = te::TimePosition::fromSeconds(2.0 + (measured + warmup) * block / rate);
                        auto clip = te::insertMIDIClip(track, "B1Q held chord", {{}, length});
                        if (!clip)
                            return false;
                        for (int note = 48; note < 64; ++note)
                            clip->getSequence().addNote(note, te::BeatPosition::fromBeats(0.01),
                                te::BeatDuration::fromBeats(2 * length.inSeconds() - 0.1), 95, 0, nullptr);
                    }
                    else
                    {
                        synth->baseClassInitialise({{}, rate, block});
                    }
                    instances.push_back(std::move(instance));
                    synths.push_back(synth);
                    buffers.emplace_back(2, block);
                }

                te::graph::PlayHead playhead;
                te::graph::PlayHeadState playheadState {playhead};
                te::ProcessState processState {playheadState, edit->tempoSequence};
                std::optional<te::TracktionNodePlayer> player;
                if (graphMode)
                {
                    te::CreateNodeParams params {processState, rate, block};
                    player.emplace(te::createNodeForEdit(*edit, params), processState, rate, block,
                        te::getPoolCreatorFunction(te::ThreadPoolStrategy::realTime));
                    player->setNumThreads(0);
                    playhead.playSyncedToRange({});
                }

                te::MidiMessageArray midi;
                if (!graphMode)
                    for (int note = 48; note < 64; ++note)
                        midi.addMidiMessage(ju::MidiMessage::noteOn(1, note, ju::uint8(95)), 0.0, {});
                choc::buffer::ChannelArrayBuffer<float> graphBuffer(2, unsigned(block));
                std::vector<double> wall, cpu;
                wall.reserve(size_t(measured));
                cpu.reserve(size_t(measured));
                float peak = 0;
                std::atomic<bool> done = false;
#if JUCE_LINUX
                std::array<uint64_t, 3> auditTotals {};
                const auto beginAudit = reinterpret_cast<void(*)()>(dlsym(RTLD_DEFAULT, "wf5c_begin"));
                const auto endAudit = reinterpret_cast<void(*)(uint64_t*)>(dlsym(RTLD_DEFAULT, "wf5c_end"));
#endif
                const auto process = [&] {
                    const ju::ScopedNoDenormals disableDenormals;
                    for (int i = 0; i < warmup + measured; ++i)
                    {
                        const int64_t sample = int64_t(i) * block;
                        const auto start = te::TimePosition::fromSeconds(double(sample) / rate);
                        const auto end = start + te::TimeDuration::fromSeconds(block / rate);
                        std::array<std::optional<te::PluginRenderContext>, 4> contexts;
                        for (int j = 0; j < count && !graphMode; ++j)
                            contexts[j].emplace(&buffers[j], ju::AudioChannelSet::stereo(),
                                0, block, &midi, 0.0, te::TimeRange{start, end}, true, false, false, false);
                        if (graphMode)
                            graphBuffer.getView().clear();

#if JUCE_LINUX
                        timespec before {}, after {};
                        clock_gettime(CLOCK_THREAD_CPUTIME_ID, &before);
                        if (beginAudit && endAudit)
                            beginAudit();
#endif
                        const auto started = Clock::now();
                        if (player)
                            player->process({unsigned(block), {sample, sample + block}, {graphBuffer.getView(), midi}});
                        else
                            for (int j = 0; j < count; ++j)
                                synths[j]->applyToBuffer(*contexts[j]);
                        const double elapsed = std::chrono::duration<double, std::micro>(Clock::now() - started).count();
#if JUCE_LINUX
                        if (beginAudit && endAudit)
                        {
                            std::array<uint64_t, 3> events {};
                            endAudit(events.data());
                            for (unsigned n = 0; n < events.size(); ++n)
                                auditTotals[n] += events[n];
                        }
                        clock_gettime(CLOCK_THREAD_CPUTIME_ID, &after);
                        if (i >= warmup)
                            cpu.push_back(double(after.tv_sec - before.tv_sec) * 1e6 + double(after.tv_nsec - before.tv_nsec) / 1000.0);
#endif
                        if (i >= warmup)
                            wall.push_back(elapsed);
                        if (graphMode)
                        {
                            for (unsigned channel = 0; channel < 2; ++channel)
                                for (int frame = 0; frame < block; ++frame)
                                    peak = std::max(peak, std::abs(graphBuffer.getSample(channel, unsigned(frame))));
                        }
                        else
                        {
                            for (const auto& buffer : buffers)
                                peak = std::max(peak, buffer.getMagnitude(0, block));
                        }
                        midi.clear();
                    }
                    done.store(true, std::memory_order_release);
                };

                unsigned edits = 0;
                if (editing)
                {
                    std::thread renderer(process);
                    while (!done.load(std::memory_order_acquire))
                    {
                        for (auto* synth : synths)
                        {
                            set(synth->filterFreq, edits % 2 ? 89.0f : 96.0f);
                            set(synth->oscParams[0]->pulseWidth, edits % 2 ? 0.52f : 0.35f);
#if !defined(SIMPLEDAW_B1Q_ACCEPTED)
                            routes[0].oscillatorMask = edits % 2 ? 5 : 15;
                            synth->setRoutes(routes);
#endif
                        }
                        ++edits;
                        std::this_thread::sleep_for(std::chrono::milliseconds(4));
                    }
                    renderer.join();
                }
                else
                {
                    process();
                }

                if (block == 256 && count == 4 && lfos == 2)
                {
                    const auto path = ju::SystemStats::getEnvironmentVariable("SIMPLEDAW_B1Q_TRACE", {});
                    if (path.isNotEmpty())
                    {
                        const auto close = [](std::FILE* stream) { std::fclose(stream); };
                        std::unique_ptr<std::FILE, decltype(close)> trace(std::fopen(path.toRawUTF8(), "w"), close);
                        if (!trace)
                            return false;
                        std::fputs("callback,wall_us,thread_cpu_us\n", trace.get());
                        for (size_t i = 0; i < wall.size(); ++i)
                            std::fprintf(trace.get(), "%zu,%.3f,%.3f\n", i, wall[i],
                                         i < cpu.size() ? cpu[i] : -1.0);
                    }
                }
                std::sort(wall.begin(), wall.end());
                std::sort(cpu.begin(), cpu.end());
                const auto misses = std::count_if(wall.begin(), wall.end(), [=](double us) { return us > block * 1e6 / rate; });
                const auto percentile = [](const std::vector<double>& times, unsigned percent) {
                    return times.empty() ? -1.0 : times[(times.size() - 1) * percent / 100];
                };
                std::printf("%s,%d,%d,%d,%d,%d,%.3f,%.3f,%.3f,%.3f,%td,%.3f,%.3f,%u,%.6f\n",
                    graphMode ? "graph" : "direct", editing, block, count, lfos, measured,
                    percentile(wall, 50), percentile(wall, 95), percentile(wall, 99), wall.back(), misses,
                    percentile(cpu, 99), percentile(cpu, 100), edits, peak);
#if JUCE_LINUX
                if (beginAudit && endAudit)
                    std::fprintf(stderr, "B1Q audit %s %d %d %d %d %llu %llu %llu\n",
                        graphMode ? "graph" : "direct", editing, block, count, lfos,
                        static_cast<unsigned long long>(auditTotals[0]), static_cast<unsigned long long>(auditTotals[1]),
                        static_cast<unsigned long long>(auditTotals[2]));
#endif
                if (peak < 1.0e-5f || !std::isfinite(peak))
                    return false;
                if (!graphMode)
                    for (auto* synth : synths)
                        synth->baseClassDeinitialise();
            }
    return true;
}
