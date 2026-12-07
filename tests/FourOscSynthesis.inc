// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

bool runFourOscSynthesisTest(te::Engine& engine)
{
    using Synth = te::FourOscPlugin;
    using Midi = ju::MidiMessage;
    using simpledaw::fourOsc::Destination;
    using simpledaw::fourOsc::Waveform;
    using simpledaw::fourOsc::WheelAssignment;
    constexpr int rate = 48000;
    const ju::TemporaryFile project(".tracktionedit");
    auto edit = te::createEmptyEdit(engine, project.getFile());
    auto& cache = edit->getPluginCache();
    const auto auditionDirectory = ju::SystemStats::getEnvironmentVariable("SIMPLEDAW_4OSC_AUDITION_DIR", {});
    bool passed = true;
    const auto check = [&passed](bool result, const char* description) {
        if (!result)
            std::fprintf(stderr, "4OSC: %s\n", description);
        passed &= result;
    };
    const auto create = [&cache](const ju::ValueTree& state) {
        return cache.createNewPlugin(state);
    };
    const auto set = [](const te::AutomatableParameter::Ptr& parameter, float value) {
        parameter->setParameter(value, ju::sendNotificationSync);
    };

    struct Event { int sample; Midi message; };
    using Events = std::vector<Event>;
    const Events oneNote { {0, Midi::noteOn(1, 57, 0.85f)}, {rate, Midi::noteOff(1, 57)} };
    const auto render = [&](Synth& synth, const Events& events, int length = 72000, int block = 256,
                            int sampleRate = 48000, const std::function<void(int)>& beforeBlock = {}) {
        synth.baseClassInitialise({{}, double(sampleRate), block});
        ju::AudioBuffer<float> audio(2, length);
        te::MidiMessageArray midi;
        size_t event = 0;
        for (int offset = 0; offset < length; offset += block)
        {
            const int count = std::min(block, length - offset);
            if (beforeBlock)
                beforeBlock(offset);
            midi.clear();
            while (event < events.size() && events[event].sample < offset + count)
            {
                const auto& next = events[event++];
                const double timestamp = synth.usesVersionedState ? double(next.sample - offset) / sampleRate
                                                                  : double(next.sample);
                midi.addMidiMessage(next.message, timestamp, {});
            }
            const auto start = te::TimePosition::fromSeconds(double(offset) / sampleRate);
            const auto end = start + te::TimeDuration::fromSeconds(double(count) / sampleRate);
            const te::PluginRenderContext context(&audio, ju::AudioChannelSet::stereo(), offset, count, &midi,
                                                0.0, {start, end}, true, false, true, false);
            synth.applyToBuffer(context);
        }
        synth.baseClassDeinitialise();
        return audio;
    };
    const auto audition = [&](ju::String name, const ju::AudioBuffer<float>& audio) {
        bool finite = true;
        for (int ch = 0; ch < audio.getNumChannels(); ++ch)
            finite &= std::all_of(audio.getReadPointer(ch), audio.getReadPointer(ch) + audio.getNumSamples(),
                                  [](float x) { return std::isfinite(x); });
        check(finite && audio.getMagnitude(0, audio.getNumSamples()) > 0.001f, "finite audible dry output");
        if (auditionDirectory.isEmpty())
            return;

        const ju::File folder(auditionDirectory);
        check(folder.createDirectory().wasOk(), "create audition directory");
        ju::TemporaryFile temporary(folder.getChildFile(name + ".wav"));
        ju::WavAudioFormat wave;
        auto stream = temporary.getFile().createOutputStream();
        if (!stream)
        {
            check(false, "create WAV stream");
            return;
        }
        std::unique_ptr<ju::AudioFormatWriter> writer(wave.createWriterFor(stream.get(), rate, 2, 24, {}, 0));
        if (!writer)
        {
            check(false, "create WAV writer");
            return;
        }
        stream.release();
        check(writer->writeFromAudioSampleBuffer(audio, 0, audio.getNumSamples()), "write dry WAV");
        writer.reset();
        check(temporary.overwriteTargetFileWithTemporary(), "publish dry WAV");
    };
    const auto initialisePatch = [&](Synth& synth) {
        set(synth.ampAttack, 0.006f);
        set(synth.ampDecay, 0.12f);
        set(synth.ampSustain, 85.0f);
        set(synth.ampRelease, 0.18f);
        set(synth.masterLevel, -16.0f);
        synth.oscParams[0]->waveShapeValue = 1;
        for (int i = 1; i < 4; ++i)
            synth.oscParams[i]->waveShapeValue = 0;
        synth.filterTypeValue = 0;
        synth.filterSlopeValue = 12;
        synth.voiceModeValue = 2;
        synth.setWheelAssignment(WheelAssignment::neither);
        for (int i = 0; i < 4; ++i)
            synth.setFreeRunningPhase(i, false);
        synth.setRoutes({});
    };
    const auto frequency = [](const ju::AudioBuffer<float>& audio, int first, int count) {
        int positiveCrossings = 0;
        const auto* channel = audio.getReadPointer(0);
        for (int i = first + 1; i < first + count; ++i)
            positiveCrossings += channel[i - 1] < 0 && channel[i] >= 0;
        return double(positiveCrossings) * rate / count;
    };
    auto plugin = create(Synth::createVersionedState());
    auto* synth = dynamic_cast<Synth*>(plugin.get());
    if (synth == nullptr)
        return false;
    check(synth->usesVersionedState && synth->voicesValue.get() == 16, "versioned state defaults to 16 voices");
    auto legacy = cache.createNewPlugin(Synth::xmlTypeName, te::PluginManager::createBuiltInPluginDescription<Synth>(true));
    check(legacy && !static_cast<Synth*>(legacy.get())->usesVersionedState, "unversioned state retains legacy behavior");
    initialisePatch(*synth);

    const char* waveNames[] { "sine", "pulse", "saw", "triangle", "noise" };
    for (int i = 0; i < 5; ++i)
    {
        synth->oscParams[0]->waveShapeValue = i + 1;
        const auto audio = render(*synth, oneNote);
        audition("wave-" + ju::String(waveNames[i]), audio);
        check(audio.getMagnitude(0, rate + rate / 3, rate / 12) < 0.005f,
              "amplitude release decays to silence");
        if (i == 0)
            check(std::abs(frequency(audio, 12000, 24000) - 220.0) < 3.0, "sine note pitch");
    }

    initialisePatch(*synth);
    set(synth->oscParams[0]->pan, -1.0f);
    const auto panned = render(*synth, oneNote);
    const float leftPanPeak = panned.getMagnitude(0, 0, panned.getNumSamples());
    const float rightPanPeak = panned.getMagnitude(1, 0, panned.getNumSamples());
    std::printf("4OSC hard-left pan %.6f / %.6f, parameter %.3f\n",
        leftPanPeak, rightPanPeak, synth->oscParams[0]->pan->getCurrentValue());
    check(leftPanPeak > 0.02f && rightPanPeak < 0.0001f, "hard-left oscillator pan");
    set(synth->oscParams[0]->pan, -0.3f);
    synth->oscParams[1]->waveShapeValue = 3;
    synth->oscParams[2]->waveShapeValue = 4;
    synth->oscParams[3]->waveShapeValue = 2;
    for (int i = 0; i < 4; ++i)
    {
        set(synth->oscParams[i]->level, -12.0f);
        set(synth->oscParams[i]->fineTune, float(7 * i - 12));
        set(synth->oscParams[i]->pan, float(i) * 0.4f - 0.6f);
    }
    set(synth->oscParams[2]->octave, 1.0f);
    audition("layering-and-detuning", render(*synth, oneNote));
    const Events chord { {0, Midi::noteOn(1, 48, 0.78f)}, {0, Midi::noteOn(1, 55, 0.84f)},
        {2000, Midi::noteOn(1, 59, 0.76f)}, {4000, Midi::noteOn(1, 64, 0.79f)},
        {rate, Midi::noteOff(1, 48)}, {rate, Midi::noteOff(1, 55)},
        {rate, Midi::noteOff(1, 59)}, {rate, Midi::noteOff(1, 64)} };
    audition("polyphonic-chord", render(*synth, chord));

    initialisePatch(*synth);
    set(synth->oscParams[0]->level, -3.0f);
    set(synth->oscParams[0]->fineTune, 0.0f);
    set(synth->oscParams[0]->pan, 0.0f);
    synth->oscParams[0]->waveShapeValue = 2;
    set(synth->lfoParams[0]->rate, 2.0f);
    set(synth->lfoParams[0]->depth, 0.55f);
    set(synth->lfoParams[1]->rate, 4.0f);
    set(synth->lfoParams[1]->depth, 0.35f);
    synth->setRoutes({{{true, Waveform::sine, Destination::pulseWidth, 1}, {}}});
    audition("pulse-width-modulation", render(*synth, oneNote));
    synth->setRoutes({});
    synth->oscParams[0]->waveShapeValue = 3;
    set(synth->filterFreq, 76.0f);
    set(synth->filterAmount, 0.30f);
    set(synth->filterResonance, 42.0f);
    set(synth->filterAttack, 0.025f);
    set(synth->filterDecay, 0.32f);
    set(synth->filterSustain, 0.0f);
    const char* filterNames[] {"bypass", "low-pass", "high-pass", "band-pass", "notch"};
    for (int filter = 0; filter < 5; ++filter)
    {
        synth->filterTypeValue = filter;
        synth->filterSlopeValue = filter % 2 == 0 ? 12 : 24;
        audition("filter-" + ju::String(filterNames[filter]), render(*synth, oneNote));
    }

    initialisePatch(*synth);
    set(synth->lfoParams[0]->depth, 0.05f);
    synth->setRoutes({{{true, Waveform::sine, Destination::pitch, 1}, {}}});
    audition("vibrato", render(*synth, oneNote));
    synth->setRoutes({{{}, {true, Waveform::sine, Destination::amplitude, 1}}});
    audition("tremolo", render(*synth, oneNote));
    synth->setRoutes({{{true, Waveform::sine, Destination::pitch, 1},
                       {true, Waveform::triangle, Destination::amplitude, 1}}});
    audition("combined-lfo", render(*synth, oneNote));

    initialisePatch(*synth);
    synth->voiceModeValue = 1;
    set(synth->legato, 160.0f);
    const Events glide {{0, Midi::noteOn(1, 57, 0.85f)}, {12000, Midi::noteOn(1, 69, 0.85f)},
        {30000, Midi::noteOff(1, 69)}, {rate, Midi::noteOff(1, 57)}};
    const auto mono = render(*synth, glide);
    audition("mono-legato-glide", mono);
    check(std::abs(frequency(mono, 22000, 6000) - 440.0) < 12.0
          && std::abs(frequency(mono, 39800, 7200) - 220.0) < 10.0,
          "mono last note takes priority and falls back to held note");

    initialisePatch(*synth);
    const Events performance {{0, Midi::noteOn(1, 57, 0.40f)}, {10000, Midi::noteOff(1, 57)},
        {15000, Midi::noteOn(1, 57, 0.95f)}, {22000, Midi::pitchWheel(1, 16383)},
        {31000, Midi::controllerEvent(1, 11, 32)}, {35000, Midi::controllerEvent(1, 64, 127)},
        {38000, Midi::noteOff(1, 57)}, {rate, Midi::controllerEvent(1, 64, 0)}};
    const auto performed = render(*synth, performance);
    audition("velocity-bend-expression-and-sustain", performed);
    check(performed.getRMSLevel(0, 17000, 3000) > 2.0f * performed.getRMSLevel(0, 4000, 3000),
          "note velocity affects amplitude");
    check(std::abs(frequency(performed, 24000, 6000) - 246.94) < 10.0, "default two-semitone pitch bend");
    check(performed.getRMSLevel(0, 40000, 5000) < 0.4f * performed.getRMSLevel(0, 17000, 3000)
          && performed.getRMSLevel(0, 40000, 5000) > 0.001f, "CC11 attenuates a note held by CC64");
    check(performed.getRMSLevel(0, 65000, 4000) < 0.0001f, "pedal release ends sustained note");

    initialisePatch(*synth);
    set(synth->oscParams[0]->level, 0.0f);
    set(synth->ampAttack, 0.006f);
    set(synth->ampSustain, 100.0f);
    set(synth->lfoParams[0]->rate, 1.0f);
    set(synth->lfoParams[0]->depth, 0.5f);
    synth->setWheelAssignment(WheelAssignment::first);
    synth->setRoutes({{{true, Waveform::square, Destination::pitch, 1}, {}}});
    const Events wheel {{0, Midi::noteOn(1, 57, 0.85f)}, {6000, Midi::controllerEvent(1, 1, 127)},
        {rate, Midi::noteOff(1, 57)}};
    const auto wheelAudio = render(*synth, wheel);
    check(std::abs(frequency(wheelAudio, 1000, 4800) - 220.0) < 11.0
          && std::abs(frequency(wheelAudio, 10000, 12000) - 311.13) < 5.0,
          "assigned LFO is silent at CC1 zero and reaches its programmed depth at 127");

    initialisePatch(*synth);
    const Events delayed {{6400, Midi::noteOn(1, 57, 0.85f)}, {rate, Midi::noteOff(1, 57)}};
    const auto retriggered = render(*synth, delayed);
    const auto partitioned = render(*synth, delayed, rate * 3 / 2, 128);
    float partitionDelta = 0.0f;
    for (int i = 0; i < retriggered.getNumSamples(); ++i)
        partitionDelta = std::max(partitionDelta, std::abs(retriggered.getSample(0, i) - partitioned.getSample(0, i)));
    check(partitionDelta < 1.0e-5f, "retriggered periodic waveform at two aligned block sizes");
    synth->setFreeRunningPhase(0, true);
    const auto freeRunning = render(*synth, delayed);
    check(std::abs(retriggered.getSample(0, 6500) - freeRunning.getSample(0, 6500)) > 0.002f,
          "free-running phase uses the elapsed render clock at note onset");

    initialisePatch(*synth);
    set(synth->masterLevel, 0.0f);
    set(synth->ampAttack, 0.0f);
    set(synth->ampSustain, 100.0f);
    for (int i = 0; i < 4; ++i)
    {
        set(synth->oscParams[i]->level, 0.0f);
        set(synth->oscParams[i]->fineTune, 0.0f);
        set(synth->oscParams[i]->octave, 0.0f);
        set(synth->oscParams[i]->pan, 0.0f);
        synth->oscParams[i]->waveShapeValue = 1;
    }
    Events overload;
    for (int i = 0; i < 20; ++i)
        overload.push_back({0, Midi::noteOn(1, 48 + i, 1.0f)});
    for (int i = 0; i < 20; ++i)
        overload.push_back({rate, Midi::noteOff(1, 48 + i)});
    const auto stolen = render(*synth, overload);
    check(stolen.getMagnitude(0, stolen.getNumSamples()) > 1.0f
          && synth->getStereoMeter().clippedChannels == 3
          && stolen.getRMSLevel(0, 65000, 4000) < 0.0001f,
          "over-capacity notes release, raw peaks can exceed unity, and clipping remains latched");
    synth->resetClipping();
    check(synth->getStereoMeter().clippedChannels == 0, "explicit clip reset");

    initialisePatch(*synth);
    constexpr int fftOrder = 12;
    constexpr int window = 1 << fftOrder;
    constexpr int fundamental = 674;
    constexpr double highFrequency = double(fundamental * rate) / window;
    const float fine = float(100.0 * (69.0 + 12.0 * std::log2(highFrequency / 440.0) - 119.0));
    const Events highNote {{0, Midi::noteOn(1, 119, 0.9f)}, {rate, Midi::noteOff(1, 119)}};
    ju::dsp::FFT fft(fftOrder);
    for (auto* variant : {static_cast<Synth*>(legacy.get()), synth})
    {
        if (variant == nullptr)
            continue;
        initialisePatch(*variant);
        set(variant->oscParams[0]->fineTune, fine);
        set(variant->oscParams[0]->level, 0.0f);
        for (const int wave : {1, 2, 3, 4})
        {
            variant->oscParams[0]->waveShapeValue = wave;
            const auto audio = render(*variant, highNote);
            std::array<float, window * 2> bins {};
            std::copy_n(audio.getReadPointer(0, 18000), window, bins.begin());
            fft.performFrequencyOnlyForwardTransform(bins.data(), true);
            double inBand = 0.0, other = 0.0;
            for (int i = 1; i < window / 2; ++i)
            {
                const int offset = i % fundamental;
                const double energy = double(bins[i]) * bins[i];
                if (offset <= 1 || fundamental - offset <= 1)
                    inBand += energy;
                else
                    other += energy;
            }
            check(std::isfinite(inBand) && std::isfinite(other) && inBand > 1.0, "finite high-note harmonic energy");
            std::printf("4OSC spectrum %s %s %.2f Hz off-harmonic %.2f dBc\n",
                variant->usesVersionedState ? "versioned" : "legacy", waveNames[wave - 1], highFrequency,
                10.0 * std::log10(other / inBand));
        }
    }

    for (const int sampleRate : {44100, 48000, 96000})
    {
        initialisePatch(*synth);
        synth->oscParams[0]->waveShapeValue = 2;
        set(synth->oscParams[0]->fineTune, 0.0f);
        set(synth->filterAmount, 0.25f);
        set(synth->filterResonance, 100.0f);
        set(synth->lfoParams[0]->rate, 20.0f);
        set(synth->lfoParams[0]->depth, 1.0f);
        set(synth->lfoParams[1]->rate, 9.0f);
        set(synth->lfoParams[1]->depth, 0.5f);
        synth->setRoutes({{{true, Waveform::triangle, Destination::pulseWidth, 1},
                           {true, Waveform::sine, Destination::cutoff, 0}}});
        const Events sweepNotes {{0, Midi::noteOn(1, 72, 0.95f)}, {sampleRate, Midi::noteOff(1, 72)}};
        const auto sweep = render(*synth, sweepNotes, 3 * sampleRate / 2, 256, sampleRate, [&](int offset) {
            const float progress = std::min(1.0f, float(offset) / float(sampleRate));
            set(synth->filterFreq, 15.486821f + progress * 119.589411f);
            set(synth->oscParams[0]->pan, 2.0f * progress - 1.0f);
            synth->filterTypeValue = std::min(4, int(progress * 5.0f));
            synth->filterSlopeValue = int(progress * 10.0f) % 2 == 0 ? 12 : 24;
            synth->oscParams[0]->waveShapeValue = progress < 0.7f ? 2 : 3;
        });
        bool finite = true;
        float maxStep = 0.0f;
        for (int channel = 0; channel < 2; ++channel)
        {
            const auto* data = sweep.getReadPointer(channel);
            for (int i = 1; i < sweep.getNumSamples(); ++i)
            {
                finite &= std::isfinite(data[i]);
                maxStep = std::max(maxStep, std::abs(data[i] - data[i - 1]));
            }
        }
        const float peak = sweep.getMagnitude(0, sweep.getNumSamples());
        check(finite && std::isfinite(peak) && peak > 0.01f && peak < 8.0f,
              "finite resonance, PWM and filter transition sweep at three sample rates");
        std::printf("4OSC filter/PWM sweep %d Hz peak %.6f max sample step %.6f\n", sampleRate, peak, maxStep);
    }

    initialisePatch(*synth);
    const Synth::Routes persistedRoutes {{{true, Waveform::saw, Destination::pan, 5}, {}}};
    auto* undo = synth->getUndoManager();
    if (undo != nullptr)
        undo->beginNewTransaction();
    synth->setRoutes(persistedRoutes);
    if (undo != nullptr)
    {
        check(undo->undo() && !synth->getRoutes()[0].enabled, "routing edit is undoable");
        check(undo->redo() && synth->getRoutes()[0].enabled, "routing edit is redoable");
    }
    const auto persisted = ju::ValueTree::fromXml(synth->state.toXmlString());
    auto duplicate = create(persisted);
    check(duplicate && static_cast<Synth*>(duplicate.get())->usesVersionedState
          && static_cast<Synth*>(duplicate.get())->oscParams[0]->waveShapeValue.get() == 1
          && static_cast<Synth*>(duplicate.get())->getRoutes()[0].oscillatorMask == 5,
          "duplicated state keeps version and oscillator waveform");
    const ju::TemporaryFile roundTrip(".tracktionedit");
    const ju::TemporaryFile exported(".wav");
    {
        auto session = te::createEmptyEdit(engine, roundTrip.getFile());
        session->ensureNumberOfAudioTracks(2);
        const auto tracks = te::getAudioTracks(*session);
        if (tracks.size() != 2 || !insertBuiltIn<Synth>(*tracks[0], true))
            return false;
        auto* versioned = dynamic_cast<Synth*>(tracks[0]->pluginList[0]);
        auto clip = te::insertMIDIClip(*tracks[0], "4OSC export", {{}, te::TimePosition::fromSeconds(1.0)});
        if (!versioned || !clip)
            return false;
        clip->getSequence().addNote(57, te::BeatPosition::fromBeats(0.25),
            te::BeatDuration::fromBeats(1.0), 100, 0, nullptr);
        versioned->setRoutes(persistedRoutes);
        versioned->setPitchBendRange(7);
        auto old = session->getPluginCache().createNewPlugin(Synth::xmlTypeName,
            te::PluginManager::createBuiltInPluginDescription<Synth>(true));
        if (auto* oldSynth = dynamic_cast<Synth*>(old.get()))
        {
            oldSynth->oscParams[0]->voicesValue = 3;
            oldSynth->chorusOnValue = true;
            oldSynth->setModulationDepth(Synth::lfo1, oldSynth->oscParams[0]->pulseWidth, 0.25f);
            tracks[1]->pluginList.insertPlugin(old, 0, nullptr);
        }
        else
        {
            return false;
        }
        check(te::EditFileOperations(*session).save(false, true, false), "save mixed legacy and versioned project");
    }
    const auto reopened = te::loadEditFromFile(engine, roundTrip.getFile());
    const auto reopenedTracks = te::getAudioTracks(*reopened);
    if (reopenedTracks.size() != 2)
        return false;
    const auto* versioned = dynamic_cast<Synth*>(reopenedTracks[0]->pluginList[0]);
    const auto* old = dynamic_cast<Synth*>(reopenedTracks[1]->pluginList[0]);
    check(versioned && versioned->usesVersionedState && versioned->getRoutes()[0].oscillatorMask == 5
          && int(versioned->state["simpleDawFourOscBendRange"]) == 7, "versioned state survives project reopen");
    check(old && !old->usesVersionedState && old->oscParams[0]->voicesValue.get() == 3
          && old->chorusOnValue.get()
          && old->state.getChildWithName(te::IDs::MODMATRIX).getNumChildren() == 1,
          "legacy unison, effect and modulation persist across save and reopen");
    check(exportWave(*reopened, exported.getFile()), "reopened versioned instrument exports through the track graph");
    ju::WavAudioFormat wave;
    std::unique_ptr<ju::AudioFormatReader> reader(wave.createReaderFor(exported.getFile().createInputStream().release(), true));
    ju::AudioBuffer<float> exportAudio(2, 22050);
    check(reader && reader->numChannels == 2 && reader->bitsPerSample == 24
          && reader->read(&exportAudio, 0, exportAudio.getNumSamples(), 0, true, true)
          && exportAudio.getMagnitude(0, exportAudio.getNumSamples()) > 0.01f, "audible stereo project export");

    return passed;
}
