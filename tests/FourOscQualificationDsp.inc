// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

bool runFourOscQualificationDsp(te::Engine& engine)
{
    using Synth = te::FourOscPlugin;
    using Midi = ju::MidiMessage;
    using Events = std::vector<std::pair<int, Midi>>;
    const ju::TemporaryFile project(".tracktionedit");
    auto edit = te::createEmptyEdit(engine, project.getFile());
    auto& cache = edit->getPluginCache();
    const auto folderName = ju::SystemStats::getEnvironmentVariable("SIMPLEDAW_B1Q_WAV_DIR", {});
    const bool legacy = ju::SystemStats::getEnvironmentVariable("SIMPLEDAW_B1Q_LEGACY", {}) == "1";
    const auto create = [&] {
#if !defined(SIMPLEDAW_B1Q_ACCEPTED)
        if (!legacy)
            return cache.createNewPlugin(Synth::createVersionedState());
#endif
        return cache.createNewPlugin(Synth::xmlTypeName, te::PluginManager::createBuiltInPluginDescription<Synth>(true));
    };
    const auto set = [](const te::AutomatableParameter::Ptr& parameter, float value) {
        parameter->setParameter(value, ju::sendNotificationSync);
    };
    const auto patch = [&](Synth& synth, int wave, float master = -18) {
        synth.oscParams[0]->waveShapeValue = wave;
        set(synth.ampAttack, 0.008f);
        set(synth.ampDecay, 0.10f);
        set(synth.ampSustain, 85);
        set(synth.ampRelease, 0.16f);
        set(synth.masterLevel, master);
    };
    const auto note = [](int pitch, int release) {
        return Events{{0, Midi::noteOn(1, pitch, 0.86f)}, {release, Midi::noteOff(1, pitch)}};
    };
    const auto render = [](Synth& synth, const Events& events, int rate, int frames, int block = 256,
                           bool offline = true, const std::function<void(int)>& change = {}) {
        synth.baseClassInitialise({{}, double(rate), block});
        ju::AudioBuffer<float> audio(2, frames);
        te::MidiMessageArray midi;
        size_t next = 0;
        for (int at = 0; at < frames; at += block)
        {
            const int length = std::min(block, frames - at);
            if (change)
                change(at);
            while (next < events.size() && events[next].first < at + length)
            {
                double timestamp = events[next].first;
#if !defined(SIMPLEDAW_B1Q_ACCEPTED)
                if (synth.usesVersionedState)
                    timestamp = double(events[next].first - at) / rate;
#endif
                midi.addMidiMessage(events[next].second, timestamp, {});
                ++next;
            }
            const auto start = te::TimePosition::fromSeconds(double(at) / rate);
            const auto end = start + te::TimeDuration::fromSeconds(double(length) / rate);
            const te::PluginRenderContext context(&audio, ju::AudioChannelSet::stereo(),
                at, length, &midi, 0, {start, end}, true, false, offline, false);
            synth.applyToBuffer(context);
            midi.clear();
        }
        synth.baseClassDeinitialise();
        return audio;
    };

    bool passed = true;
    const auto inspect = [&](const ju::String& name, int rate, const ju::AudioBuffer<float>& audio,
                             int first, int length, int bin = 0, bool save = false) {
        double dc = 0, squares = 0;
        float peak = 0, step = 0;
        bool finite = true;
        const auto* samples = audio.getReadPointer(0);
        for (int i = first; i < first + length; ++i)
        {
            dc += samples[i];
            squares += double(samples[i]) * samples[i];
            peak = std::max(peak, std::abs(samples[i]));
            if (i > first)
                step = std::max(step, std::abs(samples[i] - samples[i - 1]));
            finite &= std::isfinite(samples[i]) && std::isfinite(audio.getSample(1, i));
        }
        double offHarmonic = 0;
        if (bin > 0)
        {
            std::array<float, 16384> spectrum {};
            std::copy_n(samples + first, 8192, spectrum.begin());
            ju::dsp::FFT(13).performFrequencyOnlyForwardTransform(spectrum.data(), true);
            double harmonics = 0, residual = 0;
            for (int i = 1; i < 4096; ++i)
            {
                const double energy = double(spectrum[i]) * spectrum[i];
                if (i % bin <= 1 || bin - i % bin <= 1)
                    harmonics += energy;
                else
                    residual += energy;
            }
            offHarmonic = 10 * std::log10(std::max(residual, 1e-30) / std::max(harmonics, 1e-30));
        }
        std::printf("%s,%d,%d,%.8f,%.8f,%.8f,%.8f,%.3f,%d\n", name.toRawUTF8(), rate, bin,
            peak, std::sqrt(squares / length), dc / length, step, offHarmonic, finite);
        passed &= finite;
        if (!save || folderName.isEmpty())
            return offHarmonic;
        const ju::File folder(folderName);
        if (!folder.createDirectory().wasOk())
        {
            passed = false;
            return offHarmonic;
        }
        ju::TemporaryFile file(folder.getChildFile("b1q-" + name + ".wav"));
        auto stream = file.getFile().createOutputStream();
        ju::WavAudioFormat format;
        auto writer = std::unique_ptr<ju::AudioFormatWriter>(stream
            ? format.createWriterFor(stream.get(), rate, 2, 24, {}, 0) : nullptr);
        if (!writer)
        {
            passed = false;
            return offHarmonic;
        }
        stream.release();
        passed &= audio.getMagnitude(0, audio.getNumSamples()) < 1.0f;
        passed &= writer->writeFromAudioSampleBuffer(audio, 0, audio.getNumSamples());
        writer.reset();
        passed &= file.overwriteTargetFileWithTemporary();
        return offHarmonic;
    };

    std::puts("case,rate,fft_bin,peak,rms,dc,max_step,off_harmonic_dbc,finite");
    for (int rate : {44100, 48000, 96000})
    {
        for (int pitch : {36, 69, 108, 131, 142})
            for (int wave : {1, 2, 3, 4})
                for (int duty : (wave == 2 ? std::vector<int>{5, 50, 95} : std::vector<int>{50}))
                {
                    auto instance = create();
                    auto& synth = *static_cast<Synth*>(instance.get());
                    patch(synth, wave);
                    const auto target = std::min(0.45 * rate, 440 * std::exp2((pitch - 69) / 12.0));
                    const int bin = int(std::floor(8192 * target / rate));
                    const auto tuned = 69 + 12 * std::log2(double(bin) * rate / (8192 * 440));
                    const int centre = ju::roundToInt(tuned);
                    const int played = std::min(centre, 119);
                    auto& osc = *synth.oscParams[0];
#if !defined(SIMPLEDAW_B1Q_ACCEPTED)
                    if (!legacy)
                    {
                        const int octave = (centre - played) / 12;
                        set(osc.octave, float(octave));
                        set(osc.tune, float(centre - played - octave * 12));
                    }
                    else
#endif
                        set(osc.tune, float(centre - played));
                    set(osc.fineTune, float((tuned - centre) * 100));
                    set(osc.pulseWidth, duty / 100.0f);
                    const auto audio = render(synth, note(played, rate * 3 / 4), rate, rate);
                    const auto label = "periodic-" + ju::String(wave) + "-note-" + ju::String(pitch)
                        + "-duty-" + ju::String(duty);
                    const auto offHarmonic = inspect(label, rate, audio, rate / 3, 8192, bin,
                                                     rate == 48000 && pitch == 108 && duty == 50);
#if !defined(SIMPLEDAW_B1Q_ACCEPTED)
                    if (!legacy && rate == 96000 && pitch == 142 && offHarmonic > -45.0)
                    {
                        std::fflush(stdout);
                        std::fprintf(stderr, "B1Q upper-band spectral regression: %s\n", label.toRawUTF8());
                        passed = false;
                    }
#endif
                }

        for (int mode : {0, 1, 2, 3, 4})
            for (int slope : {12, 24})
            {
                auto instance = create();
                auto& synth = *static_cast<Synth*>(instance.get());
                patch(synth, 3, -26);
                synth.filterTypeValue = mode;
                synth.filterSlopeValue = slope;
                set(synth.filterResonance, 90.0f);
                const auto audio = render(synth, note(57, rate), rate, 3 * rate / 2, 128, false, [&](int frame) {
                    const float phase = float(frame % (rate / 4)) / float(rate / 4);
                    set(synth.filterFreq, 16 + 119 * (1 - std::abs(2 * phase - 1)));
                });
                inspect("filter-" + ju::String(mode) + "-" + ju::String(slope), rate, audio, 0,
                        audio.getNumSamples(), 0, rate == 48000 && mode == 1 && slope == 24);
            }
    }

    {
        auto instance = create();
        auto& synth = *static_cast<Synth*>(instance.get());
        patch(synth, 2);
        synth.oscParams[0]->voicesValue = 3;
        set(synth.oscParams[0]->detune, 0.23f);
        set(synth.oscParams[0]->spread, 60);
        synth.chorusOnValue = true;
        synth.reverbOnValue = true;
        set(synth.chorusMix, 0.35f);
        set(synth.reverbMix, 0.20f);
        synth.setModulationDepth(Synth::lfo1, synth.oscParams[0]->pulseWidth, 0.25f);
        const auto audio = render(synth, note(57, 36000), 48000, 96000);
        inspect("legacy-unison-fx-matrix", 48000, audio, 16000, 18000);
        inspect("legacy-unison-fx-tail", 48000, audio, 60000, 18000);
    }

#if !defined(SIMPLEDAW_B1Q_ACCEPTED)
    if (!legacy)
    {
        using simpledaw::fourOsc::Destination;
        using simpledaw::fourOsc::Waveform;
        for (int rate : {44100, 48000, 96000})
            for (float hz : {0.01f, 0.8f, 20.0f})
                for (float depth : {0.0f, 1.0f})
                {
                    auto instance = create();
                    auto& synth = *static_cast<Synth*>(instance.get());
                    patch(synth, 2, -22);
                    set(synth.lfoParams[0]->rate, hz);
                    set(synth.lfoParams[0]->depth, depth);
                    set(synth.lfoParams[1]->rate, hz);
                    set(synth.lfoParams[1]->depth, depth);
                    synth.setRoutes({{{true, Waveform::sine, Destination::pulseWidth, 1},
                                      {true, Waveform::triangle, Destination::pitch, 1}}});
                    const auto audio = render(synth, note(84, 2 * rate), rate, 5 * rate / 2);
                    inspect("pwm-pitch-" + ju::String(hz, 2) + "-depth-" + ju::String(int(depth)),
                        rate, audio, rate / 4, rate, 0, rate == 48000 && depth == 1 && hz != 0.01f);
                }

        const char* names[] {"analog-strings", "synth-brass", "bass", "lead", "atmospheric-pad"};
        for (int i = 0; i < 5; ++i)
        {
            auto instance = create();
            auto& synth = *static_cast<Synth*>(instance.get());
            patch(synth, i == 2 ? 2 : 3, -23);
            synth.filterTypeValue = 1;
            set(synth.filterFreq, i == 2 ? 58 : (i == 1 ? 70 : 87));
            set(synth.filterAmount, i == 1 ? 0.34f : 0.13f);
            set(synth.filterResonance, i == 2 ? 57 : 28);
            set(synth.filterAttack, i == 4 ? 0.4f : 0.06f);
            set(synth.filterDecay, 0.35f);
            set(synth.filterSustain, 24);
            set(synth.ampAttack, i == 4 ? 0.50f : (i == 0 ? 0.19f : 0.012f));
            set(synth.ampRelease, i == 4 ? 0.85f : (i == 0 ? 0.45f : 0.16f));
            for (int j = 0; j < (i == 0 || i == 4 ? 4 : 2); ++j)
            {
                auto& osc = *synth.oscParams[j];
                if (j > 0)
                    osc.waveShapeValue = i == 4 || i == 2 ? 4 : (i == 0 ? 3 : 2);
                set(osc.level, j > 0 ? -8.0f : -3.0f);
                set(osc.fineTune, 8.0f * float(j) - 7.0f);
                set(osc.pan, j % 2 ? 0.36f : -0.25f);
                if (j == 3)
                    set(osc.octave, 1);
            }
            set(synth.lfoParams[0]->rate, i == 3 ? 5.0f : 0.6f);
            set(synth.lfoParams[0]->depth, i == 3 ? 0.02f : 0.12f);
            synth.setRoutes({{{true, Waveform::sine, i == 3 ? Destination::pitch : Destination::pulseWidth, 15}, {}}});
            Events events;
            if (i == 2 || i == 3)
            {
                synth.voiceModeValue = 1;
                set(synth.legato, i == 3 ? 105.0f : 55.0f);
                const int start = i == 2 ? 36 : 67;
                events = {{0, Midi::noteOn(1, start, 0.93f)}, {24000, Midi::noteOn(1, start + 7, 0.82f)},
                    {28000, Midi::noteOff(1, start)}, {48000, Midi::noteOn(1, start + 12, 0.9f)},
                    {52000, Midi::noteOff(1, start + 7)}, {72000, Midi::noteOff(1, start + 12)}};
            }
            else
            {
                for (int pitch : {48, 55, 60, 64})
                    events.push_back({(pitch - 48) * 140, Midi::noteOn(1, pitch, 0.76f)});
                for (int pitch : {48, 55, 60, 64})
                    events.push_back({72000 + (pitch - 48) * 240, Midi::noteOff(1, pitch)});
            }
            const auto audio = render(synth, events, 48000, 144000);
            inspect(names[i], 48000, audio, 0, audio.getNumSamples(), 0, true);
        }

        auto instance = create();
        auto& synth = *static_cast<Synth*>(instance.get());
        patch(synth, 1, -26);
        set(synth.ampRelease, 0.4f);
        Events stacked;
        for (int i = 0; i < 20; ++i)
            stacked.emplace_back(i * 1400, Midi::noteOn(1, 45 + i, 0.75f));
        stacked.emplace_back(32000, Midi::noteOn(1, 55, 0.9f));
        for (int i = 0; i < 20; ++i)
            stacked.emplace_back(44000 + i * 280, Midi::noteOff(1, 45 + i));
        const auto tails = render(synth, stacked, 48000, 96000, 256, true, [&](int frame) {
            synth.oscParams[0]->waveShapeValue = frame < 8192 ? 1 : (frame < 16384 ? 3 : (frame < 20480 ? 0 : 4));
            synth.filterTypeValue = frame < 12288 ? 0 : (frame < 22528 ? 1 : 3);
            set(synth.filterFreq, 83);
        });
        inspect("steals-repeats-transitions", 48000, tails, 0, tails.getNumSamples(), 0, true);
        passed &= tails.getMagnitude(0, 85000, 11000) < 0.001f;

        const auto performance = [&](int block, bool offline) {
            auto fresh = create();
            auto& instrument = *static_cast<Synth*>(fresh.get());
            patch(instrument, 1);
            instrument.voiceModeValue = 1;
            set(instrument.legato, 75);
            const Events events {{32, Midi::noteOn(1, 57, 0.9f)}, {1024, Midi::controllerEvent(1, 64, 127)},
                {8192, Midi::noteOn(1, 64, 0.86f)}, {12800, Midi::noteOff(1, 64)},
                {20480, Midi::noteOff(1, 57)}, {25088, Midi::controllerEvent(1, 11, 8)},
                {28672, Midi::controllerEvent(1, 121, 0)}, {36864, Midi::noteOn(1, 57, 0.9f)},
                {61440, Midi::noteOff(1, 57)}};
            return render(instrument, events, 48000, 90000, block, offline);
        };
        const auto a = performance(128, false);
        for (int block : {256, 512})
        {
            const auto b = performance(block, true);
            float difference = 0;
            for (int i = 0; i < a.getNumSamples(); ++i)
                difference = std::max(difference, std::abs(a.getSample(0, i) - b.getSample(0, i)));
            std::fflush(stdout);
            std::fprintf(stderr, "B1Q offline/direct block %d max difference %.8f\n", block, difference);
            passed &= difference < 1e-5f;
        }
        passed &= a.getRMSLevel(0, 45000, 10000) > 0.04f && a.getMagnitude(0, 83000, 7000) < 0.001f;
        inspect("mono-sustain-and-reset", 48000, a, 0, a.getNumSamples(), 0, true);
    }
#endif
    const auto graphRender = [](te::Edit& session, int block, bool offline) {
        constexpr int rate = 48000;
        constexpr int frames = 96000;
        te::graph::PlayHead playhead;
        te::graph::PlayHeadState playheadState {playhead};
        te::ProcessState processState {playheadState, session.tempoSequence};
        te::CreateNodeParams params {processState, double(rate), block};
        params.forRendering = offline;
        te::TracktionNodePlayer player(te::createNodeForEdit(session, params), processState, rate, block,
            te::getPoolCreatorFunction(te::ThreadPoolStrategy::realTime));
        player.setNumThreads(0);
        playhead.playSyncedToRange({});
        ju::AudioBuffer<float> audio(2, frames);
        choc::buffer::ChannelArrayBuffer<float> buffer(2, unsigned(block));
        te::MidiMessageArray midi;
        for (int offset = 0; offset < frames; offset += block)
        {
            const int length = std::min(block, frames - offset);
            auto output = buffer.getStart(unsigned(length));
            output.clear();
            player.process({unsigned(length), {offset, offset + length}, {output, midi}});
            for (int channel = 0; channel < 2; ++channel)
                for (int frame = 0; frame < length; ++frame)
                    audio.setSample(channel, offset + frame, output.getSample(unsigned(channel), unsigned(frame)));
            midi.clear();
        }
        return audio;
    };
    const auto install = [&](te::Edit& session, te::Plugin& plugin) {
        session.ensureNumberOfAudioTracks(1);
        auto& track = *te::getAudioTracks(session)[0];
        track.pluginList.insertPlugin(&plugin, 0, nullptr);
        auto clip = te::insertMIDIClip(track, "B1Q graph chord", {{}, te::TimePosition::fromSeconds(2)});
        for (int key : {48, 55, 60, 64})
            clip->getSequence().addNote(key, te::BeatPosition::fromBeats(0.125),
                te::BeatDuration::fromBeats(1.5), 95, 0, nullptr);
    };

    const auto goldenPath = ju::SystemStats::getEnvironmentVariable("SIMPLEDAW_B1Q_GOLDEN", {});
    if (goldenPath.isNotEmpty())
    {
        const ju::File file(goldenPath);
#if defined(SIMPLEDAW_B1Q_ACCEPTED)
        {
            auto session = te::createEmptyEdit(engine, file);
            auto instance = session->getPluginCache().createNewPlugin(Synth::xmlTypeName,
                te::PluginManager::createBuiltInPluginDescription<Synth>(true));
            auto& synth = *static_cast<Synth*>(instance.get());
            patch(synth, 2, -24);
            synth.oscParams[0]->voicesValue = 3;
            set(synth.oscParams[0]->detune, 0.23f);
            set(synth.oscParams[0]->spread, 60);
            synth.chorusOnValue = true;
            synth.reverbOnValue = true;
            set(synth.chorusMix, 0.35f);
            set(synth.reverbMix, 0.2f);
            synth.setModulationDepth(Synth::lfo1, synth.oscParams[0]->pulseWidth, 0.25f);
            install(*session, synth);
            passed &= te::EditFileOperations(*session).save(false, true, false);
        }
#endif
        if (!file.existsAsFile())
            return false;
        auto session = te::loadEditFromFile(engine, file);
        const auto audio = graphRender(*session, 256, true);
        inspect("legacy-golden-project", 48000, audio, 10000, 20000);
        inspect("legacy-golden-project-tail", 48000, audio, 48000, 40000);
        passed &= audio.getMagnitude(0, audio.getNumSamples()) > 0.005f;
    }
#if !defined(SIMPLEDAW_B1Q_ACCEPTED)
    if (!legacy)
    {
        const ju::TemporaryFile projectFile(".tracktionedit");
        {
            auto session = te::createEmptyEdit(engine, projectFile.getFile());
            auto instance = session->getPluginCache().createNewPlugin(Synth::createVersionedState());
            auto& synth = *static_cast<Synth*>(instance.get());
            patch(synth, 1);
            install(*session, synth);
            passed &= te::EditFileOperations(*session).save(false, true, false);
        }
        auto playback = te::loadEditFromFile(engine, projectFile.getFile());
        const auto reference = graphRender(*playback, 128, false);
        passed &= reference.getMagnitude(0, reference.getNumSamples()) > 0.005f;
        for (int block : {256, 512})
        {
            auto offline = te::loadEditFromFile(engine, projectFile.getFile());
            const auto audio = graphRender(*offline, block, true);
            float difference = 0;
            double error = 0, signal = 0;
            for (int i = 0; i < audio.getNumSamples(); ++i)
            {
                const float sample = reference.getSample(0, i);
                const float delta = sample - audio.getSample(0, i);
                difference = std::max(difference, std::abs(delta));
                error += double(delta) * delta;
                signal += double(sample) * sample;
            }
            std::fflush(stdout);
            std::fprintf(stderr, "B1Q project graph block %d max difference %.8f residual %.3f dBc\n",
                block, difference, 10.0 * std::log10(std::max(error, 1e-30) / signal));
            passed &= std::isfinite(difference) && difference < 1.0e-5f;
        }
    }
#endif
    return passed;
}
