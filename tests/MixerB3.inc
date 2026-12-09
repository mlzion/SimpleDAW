// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

    static bool testMixerB3(te::Engine& engine)
    {
        const auto check = [](bool passed, const char* step) {
            if (!passed)
                std::fprintf(stderr, "Mixer B3: %s\n", step);
            return passed;
        };
        {
            te::LevelMeasurer source;
            Meter meter(source);
            ju::AudioBuffer<float> signal(2, 128);
            std::fill_n(signal.getWritePointer(0), signal.getNumSamples(), 1.25f);
            std::fill_n(signal.getWritePointer(1), signal.getNumSamples(), 0.125f);
            source.processBuffer(signal, 0, signal.getNumSamples());
            meter.poll(1.0f / 30.0f, true);
            if (!check(meter.stereo[0].level > 0 && meter.stereo[0].overload
                       && meter.stereo[1].level < -12 && !meter.stereo[1].overload,
                       "R23/R26 independent channel level and overload"))
                return false;
            meter.poll(1.2f, true);
            if (!check(meter.stereo[0].level == -60 && meter.stereo[1].level == -60 && meter.stereo[0].peak > 0
                       && meter.stereo[0].overload, "R29 idle bars keep the peak and overload latch"))
                return false;
            meter.resetPeak();
            if (!check(meter.stereo[0] == MeterReading{} && meter.stereo[1] == MeterReading{},
                       "R26 reset clears both peak and overload"))
                return false;
        }

        auto& manager = engine.getDeviceManager();
        auto& host = manager.getHostedAudioDeviceInterface();
        te::HostedAudioDeviceInterface::Parameters parameters;
        parameters.sampleRate = 48000;
        parameters.blockSize = 512;
        host.initialise(parameters);
        host.prepareToPlay(parameters.sampleRate, parameters.blockSize);
        manager.dispatchPendingUpdates();
        for (int i = 0; i < manager.getNumWaveInDevices(); ++i)
            if (auto* wave = manager.getWaveInDevice(i))
                wave->setEnabled(true);
        manager.deviceManager.dispatchPendingMessages();
        manager.dispatchPendingUpdates();

        // Mirror testPlaybackOutput's device restart so the hosted callback is
        // reopened and its message-thread preparation completes before playback.
        auto& audioDevices = manager.deviceManager;
        const auto setup = audioDevices.createStateXml();
        if (!check(setup != nullptr, "stage 1: capture hosted audio device setup"))
            return false;
        audioDevices.closeAudioDevice();
        const auto reopenError = audioDevices.initialise(parameters.inputChannels, parameters.outputChannels,
                                                        setup.get(), false);
        if (!reopenError.isEmpty())
        {
            std::fprintf(stderr, "Mixer B3: stage 1: reopen hosted device: %s\n", reopenError.toRawUTF8());
            return false;
        }
        ju::MessageManager::getInstance()->runDispatchLoopUntil(100);
        manager.dispatchPendingUpdates();
        auto* device = audioDevices.getCurrentAudioDevice();
        if (!check(device && audioDevices.getCurrentAudioDeviceType() == "Hosted Device"
                   && device->getActiveOutputChannels().countNumberOfSetBits() == 2
                   && device->getCurrentBufferSizeSamples() == parameters.blockSize,
                   "stage 1: confirm the active hosted stereo device and block size"))
            return false;

        const auto directory = ju::File::getSpecialLocation(ju::File::tempDirectory)
            .getNonexistentChildFile("SimpleDAW-mixer-b3", {});
        if (directory.createDirectory().failed())
            return false;
        const ju::ScopeGuard cleanup { [&] { directory.deleteRecursively(); } };
        const auto writeSignal = [&](const ju::File& file, int channels, int frames) {
            auto stream = file.createOutputStream();
            if (!stream)
                return false;
            ju::WavAudioFormat format;
            std::unique_ptr<ju::AudioFormatWriter> writer(format.createWriterFor(
                stream.get(), parameters.sampleRate, static_cast<unsigned int>(channels), 16, {}, 0));
            if (!writer)
                return false;
            stream.release();
            ju::AudioBuffer<float> signal(channels, frames);
            for (int ch = 0; ch < channels; ++ch)
                for (int n = 0; n < frames; ++n)
                    signal.setSample(ch, n, (n % 32 < 16 ? 1.0f : -1.0f) * (ch == 0 ? 0.5f : 0.125f));
            return writer->writeFromAudioSampleBuffer(signal, 0, frames);
        };
        const auto wave = directory.getChildFile("asymmetric.wav");
        const auto kick = directory.getChildFile("kick.wav");
        if (!check(writeSignal(wave, 2, 12 * 48000) && writeSignal(kick, 1, 12000), "write deterministic fixtures"))
            return false;

        MainGui gui(engine, directory.getChildFile("mixer.settings"));
        gui.settings.setValue("metronomeEnabled", false);
        gui.settings.setValue("countInEnabled", false);
        const auto file = directory.getChildFile("mixer.tracktionedit");
        auto project = te::createEmptyEdit(engine, file);
        project->ensureNumberOfAudioTracks(2);
        const auto ordinary = te::getAudioTracks(*project);
        auto* audio = ordinary[0];
        auto* live = ordinary[1];
        auto* drum = drumMaster::provision(*project, true);
        if (!check(audio && live && drum && insertAudio(*audio, wave), "create audio and drum fixtures"))
            return false;
        auto* sampler = drumMaster::sampler(*drumMaster::lanes(*drum).getFirst());
        if (!check(sampler != nullptr, "find the fixture kick sampler"))
            return false;
        sampler->state.getChildWithName(drumMaster::laneType)
            .setProperty(drumMaster::sampleProperty, kick.getFullPathName(), nullptr);
        const auto seconds = [](double value) { return te::TimePosition::fromSeconds(value); };
        auto pattern = te::insertMIDIClip(*drum, "Meter kick", { seconds(14.0), seconds(16.0) });
        if (!check(pattern != nullptr, "create a drum pattern outside the stereo clip"))
            return false;
        setDrumClipChannel(*pattern);
        pattern->getSequence().addNote(36, te::BeatPosition::fromBeats(0.25), te::BeatDuration::fromBeats(0.1),
                                       127, 0, nullptr);
        gui.setProject(std::move(project), file);
        auto& transport = gui.edit->getTransport();
        transport.looping = false;

        gui.mixerButton->onClick();
        const auto stripFor = [&gui](te::EditItemID id) -> MixerStrip* {
            for (const auto& strip : gui.mixerStrips)
                if (strip->id == id)
                    return strip.get();
            return nullptr;
        };
        auto* strip = stripFor(audio->itemID);
        auto* drumStrip = stripFor(drum->itemID);
        auto* liveStrip = stripFor(live->itemID);
        if (!check(strip && drumStrip && liveStrip, "find Mixer strips for all fixtures"))
            return false;

        gui.setSize(1060, 580);
        const auto separateControls = [](const MixerStrip& channel) {
            const auto meter = channel.level.getBounds();
            const auto fader = channel.volume.getBounds();
            const auto pan = channel.pan.getBounds();
            return meter.getHeight() > 24 && fader.getHeight() > 0 && pan.getHeight() > 0
                && !meter.intersects(fader) && !meter.intersects(pan) && !pan.intersects(fader)
                && std::none_of(channel.controls.begin(), channel.controls.end(), [&](const auto& control) {
                    const auto bounds = control.getBounds();
                    return bounds.intersects(meter) || bounds.intersects(pan) || bounds.intersects(fader);
                });
        };
        const auto separateMasterControls = [&] {
            const auto meter = gui.inspectorMeter.getBounds();
            const auto volume = gui.inspectorVolume.getBounds();
            const auto pan = gui.inspectorPan.getBounds();
            return meter.getHeight() == LevelMeter::horizontalStereoHeight
                && volume.getHeight() > 0 && pan.getHeight() > 0
                && !meter.intersects(volume) && !meter.intersects(pan) && !volume.intersects(pan);
        };
        const auto minimumWindowMeterHeight = strip->level.getHeight();
        if (!check(separateControls(*strip) && separateMasterControls(),
                   "R30 Mixer keeps controls and meters separate at minimum window size"))
            return false;
        gui.setSize(1920, 1080);
        if (!check(separateControls(*strip) && separateMasterControls()
                   && strip->level.getHeight() > minimumWindowMeterHeight
                   && strip->getWidth() == MixerStrip::width && gui.inspectorDivider.getX() == gui.mixerPanel.getRight(),
                   "R30 Mixer uses the extra workspace height and keeps the Bus Inspector fixed"))
            return false;

        ju::AudioBuffer<float> block(2, parameters.blockSize);
        ju::MidiBuffer midi;
        struct StartupSample
        {
            const char* stage;
            double streamTime, transportTime, graphTime;
            int64_t referenceEnd;
            float cpuUsage, left, right;
            bool transportPlaying, context, graphAllocated, graphPlaying, playPending, preparing;
        };
        std::array<StartupSample, 8> startup {};
        size_t startupSize = 0;
        bool traceStartup = false;
        int startupBlocks = 0, advancingBlocks = 0;
        std::array<float, 2> startupPeaks {};
        const auto sampleStartup = [&](const char* stage) {
            auto* context = gui.edit->getCurrentPlaybackContext();
            auto* head = context ? context->getNodePlayHead() : nullptr;
            startup[startupSize++] = {
                stage, manager.getCurrentStreamTime(), transport.getPosition().inSeconds(),
                head ? context->getPosition().inSeconds() : 0.0,
                head ? head->getReferenceSampleRange().getEnd() : 0,
                manager.getCpuUsage(), block.getMagnitude(0, 0, block.getNumSamples()),
                block.getMagnitude(1, 0, block.getNumSamples()),
                transport.isPlaying(), context != nullptr, context && context->isPlaybackGraphAllocated(),
                head && head->isPlaying(), context && context->isPlayPending(),
                gui.edit->simpleDawTransportStart.preparing.load(std::memory_order_acquire)
            };
        };
        block.clear();
        const auto step = [&](bool inputSignal) {
            block.clear();
            if (inputSignal)
                for (int n = 0; n < block.getNumSamples(); ++n)
                {
                    const auto sign = n % 32 < 16 ? 1.0f : -1.0f;
                    block.setSample(0, n, sign * 0.125f);
                    block.setSample(1, n, sign * 0.5f);
                }
            midi.clear();
            const auto before = traceStartup ? manager.getCurrentStreamTime() : 0.0;
            host.processBlock(block, midi);
            if (traceStartup)
            {
                ++startupBlocks;
                advancingBlocks += manager.getCurrentStreamTime() > before;
                for (int channel = 0; channel < block.getNumChannels(); ++channel)
                {
                    auto& peak = startupPeaks[static_cast<size_t>(channel)];
                    peak = std::max(peak, block.getMagnitude(channel, 0, block.getNumSamples()));
                }
                if (startupBlocks <= 2)
                    sampleStartup(startupBlocks == 1 ? "block 1 before dispatch" : "block 2 before dispatch");
            }
            ju::MessageManager::getInstance()->runDispatchLoopUntil(12);
            gui.pollMeters();
            gui.updateControls();
            if (traceStartup && startupBlocks <= 2)
                sampleStartup(startupBlocks == 1 ? "block 1 after dispatch" : "block 2 after dispatch");
        };
        const auto waitFor = [&](auto&& predicate, bool inputSignal = false) {
            for (int i = 0; i < 100; ++i)
            {
                step(inputSignal);
                if (predicate())
                    return true;
            }
            return false;
        };
        const auto leftDominant = [](const std::array<MeterReading, 2>& lr) {
            return lr[0].level > -24 && lr[1].level > -36 && lr[0].level - lr[1].level > 8;
        };
        const auto silent = [](const std::array<MeterReading, 2>& lr) {
            return lr[0].level <= -59 && lr[1].level <= -59;
        };

        // Settle the fixture's deferred graph edits before posting the transport start.
        gui.edit->dispatchPendingUpdatesSynchronously();
        transport.ensureContextAllocated();
        gui.pollMeters();
        gui.seek(0.0, false);
        // Tracktion emits stopVideo synchronously when the transport's playing
        // state changes. Keep the caller's stack before the message loop unwinds.
        struct StartupStopListener final : te::TransportControl::Listener
        {
            void stopVideo() override
            {
                if (stack.isEmpty())
                    stack = ju::SystemStats::getStackBacktrace();
            }

            ju::String stack;
        } stopListener;
        transport.addListener(&stopListener);
        const auto start = transport.getPosition();
        sampleStartup("before play");
        gui.play();
        sampleStartup("after play");
        traceStartup = true;
        const bool startedWithAudio = transport.isPlaying() && waitFor([&] {
            return transport.isPlaying() && transport.getPosition() > start
                && block.getMagnitude(0, 0, block.getNumSamples()) > 0.01f
                && block.getMagnitude(1, 0, block.getNumSamples()) > 0.01f;
        });
        traceStartup = false;
        transport.removeListener(&stopListener);
        if (!check(startedWithAudio, "stage 1: hosted transport advances and both output channels carry audio"))
        {
            if (stopListener.stack.isNotEmpty())
                std::fprintf(stderr, "Mixer B3 startup stop caller:\n%s\n", stopListener.stack.toRawUTF8());
            else
                std::fprintf(stderr, "Mixer B3 startup: no transport stop notification captured\n");
            sampleStartup("failure");
            const auto deviceSetup = audioDevices.getAudioDeviceSetup();
            auto* routedOutput = audio->getOutput().getOutputDevice(true);
            std::fprintf(stderr, "Mixer B3 startup: type=%s JUCE output=%s mask=%s "
                         "engine rate=%.0f block=%d wave outputs=%d default=%s route=%s route enabled=%d "
                         "callbacks driven=%d stream advances=%d max output=%.4f/%.4f\n",
                         audioDevices.getCurrentAudioDeviceType().toRawUTF8(),
                         deviceSetup.outputDeviceName.toRawUTF8(), deviceSetup.outputChannels.toString(16).toRawUTF8(),
                         manager.getSampleRate(), manager.getBlockSize(), manager.getNumWaveOutDevices(),
                         manager.getDefaultWaveOutDeviceID().toRawUTF8(),
                         routedOutput ? routedOutput->getDeviceID().toRawUTF8() : "(none)",
                         static_cast<int>(routedOutput && routedOutput->isEnabled()),
                         startupBlocks, advancingBlocks, startupPeaks[0], startupPeaks[1]);
            for (size_t i = 0; i < startupSize; ++i)
            {
                const auto& sample = startup[i];
                std::fprintf(stderr, "Mixer B3 startup %s: stream=%.6f transport=%.6f graph=%.6f ref end=%lld "
                             "cpu=%.3f output=%.4f/%.4f playing=%d context=%d allocated=%d "
                             "graph playing=%d play pending=%d preparing=%d\n",
                             sample.stage, sample.streamTime, sample.transportTime, sample.graphTime,
                             static_cast<long long>(sample.referenceEnd), sample.cpuUsage, sample.left, sample.right,
                             static_cast<int>(sample.transportPlaying), static_cast<int>(sample.context),
                             static_cast<int>(sample.graphAllocated), static_cast<int>(sample.graphPlaying),
                             static_cast<int>(sample.playPending), static_cast<int>(sample.preparing));
            }
            const auto* context = gui.edit->getCurrentPlaybackContext();
            const auto* head = context ? context->getNodePlayHead() : nullptr;
            std::fprintf(stderr, "Mixer B3: position %.3f s, output %.4f/%.4f, transport playing=%d, graph playing=%d, "
                         "count-in pending=%d, status=%s\n", transport.getPosition().inSeconds(),
                         block.getMagnitude(0, 0, block.getNumSamples()), block.getMagnitude(1, 0, block.getNumSamples()),
                         static_cast<int>(transport.isPlaying()), static_cast<int>(head && head->isPlaying()),
                         static_cast<int>(gui.countInPending()), gui.status.getText().toRawUTF8());
            return false;
        }
        const auto checkStereo = [&](const std::array<MeterReading, 2>& reading, const char* message) {
            const bool passed = waitFor([&] { return leftDominant(reading); });
            if (!passed)
                std::fprintf(stderr, "Mixer B3: level %.1f/%.1f dBFS\n", reading[0].level, reading[1].level);
            return check(passed, message);
        };
        if (!checkStereo(strip->level.reading, "stage 2: R23/R28 track tap shows asymmetric stereo playback")
            || !checkStereo(gui.inspectorMeter.reading, "stage 3: R24/R28 Master tap shows asymmetric stereo playback"))
            return false;
        auto* context = gui.edit->getCurrentPlaybackContext();
        auto* shared = gui.meters.at(audio->itemID).get();
        if (!check(context && gui.masterMixerMeter && gui.masterMixerMeter->source.get() == &context->masterLevels,
                   "R24 Master binds to the current output tap"))
            return false;
        const auto before = transport.getPosition();
        gui.mixerButton->onClick();
        step(false);
        gui.mixerButton->onClick();
        if (!check(transport.isPlaying() && transport.getPosition() > before
                   && gui.edit->getCurrentPlaybackContext() == context && gui.meters.at(audio->itemID).get() == shared,
                   "R31/R35 workspace switching keeps transport, graph context and track meter client"))
            return false;
        if (!check(waitFor([&] { return leftDominant(strip->level.reading) && leftDominant(gui.inspectorMeter.reading); }),
                   "R24 re-opened mixer resumes output metering"))
            return false;

        gui.inspectorPan.setValue(100, ju::sendNotificationSync);
        if (!check(waitFor([&] {
                return gui.inspectorMeter.reading[0].level <= -59 && gui.inspectorMeter.reading[1].level > -36
                    && leftDominant(strip->level.reading);
            }), "stage 4: R24/R27 Master pan affects the output tap only"))
            return false;
        gui.inspectorPan.setValue(0, ju::sendNotificationSync);

        const auto trackLeft = strip->level.reading[0].level;
        strip->volume.setValue(-12, ju::sendNotificationSync);
        strip->pan.setValue(-100, ju::sendNotificationSync);
        if (!check(waitFor([&] {
                const auto& lr = strip->level.reading;
                return lr[0].level < trackLeft - 8 && lr[0].level > -40 && lr[1].level <= -59;
            }), "stage 4: R27 track fader and pan affect the stereo tap"))
            return false;
        const auto masterLeft = gui.inspectorMeter.reading[0].level;
        gui.inspectorVolume.setValue(-12, ju::sendNotificationSync);
        if (!check(waitFor([&] {
                return gui.inspectorMeter.reading[0].level < masterLeft - 8 && gui.inspectorMeter.reading[0].level > -50
                    && strip->level.reading[0].level > gui.inspectorMeter.reading[0].level + 8;
            }), "stage 4: R24/R27 Master fader attenuates the output tap only"))
            return false;

        strip->controls[MixerStrip::mute].onClick();
        if (!check(waitFor([&] { return silent(strip->level.reading) && silent(gui.inspectorMeter.reading); }), "stage 4: R27 track mute settles to silence"))
            return false;
        strip->controls[MixerStrip::mute].onClick();
        if (!check(waitFor([&] { return strip->level.reading[0].level > -40 && gui.inspectorMeter.reading[0].level > -50; }),
                   "stage 4: R27 unmuting restores both taps before the solo check"))
            return false;
        liveStrip->controls[MixerStrip::solo].onClick();
        if (!check(waitFor([&] { return silent(strip->level.reading) && silent(gui.inspectorMeter.reading); }), "stage 4: R27 another track's solo suppresses the channel"))
            return false;
        liveStrip->controls[MixerStrip::solo].onClick();

        gui.stop();
        transport.ensureContextAllocated();
        te::InputDeviceInstance* stereoInput = nullptr;
        for (auto* input : gui.edit->getAllInputDevices())
            if (const auto* device = dynamic_cast<const te::WaveInputDevice*>(&input->getInputDevice());
                device && device->isEnabled() && device->getChannels().size() == 2)
            {
                stereoInput = input;
                break;
            }
        if (!check(stereoInput && stereoInput->setTarget(live->itemID, false, nullptr, 0),
                   "stage 5: assign the hosted stereo input"))
            return false;
        gui.armTrackInput(*live);
        gui.edit->dispatchPendingUpdatesSynchronously();
        if (!check(waitFor([&] {
                const auto& lr = liveStrip->level.reading;
                return lr[0].level > -36 && lr[1].level > -24 && lr[1].level - lr[0].level > 8;
            }, true), "stage 5: R28 native Automatic monitoring meters stereo input in stop"))
            return false;
        gui.seek(17.0, false);
        gui.record();
        if (!check(transport.isRecording(), "stage 5: start hosted recording"))
            return false;
        const auto recordContext = gui.edit->getCurrentPlaybackContext();
        gui.mixerButton->onClick();
        step(true);
        gui.mixerButton->onClick();
        step(true);
        if (!check(transport.isRecording() && gui.edit->getCurrentPlaybackContext() == recordContext,
                   "stage 5: R31 workspace switching keeps recording and context"))
            return false;
        transport.stop(true, false);
        if (!check(waitFor([&] { return silent(liveStrip->level.reading) && silent(gui.inspectorMeter.reading); }), "stage 5: R29 silent input returns to idle"))
            return false;

        gui.inspectorVolume.setValue(0, ju::sendNotificationSync);
        drumStrip->pan.setValue(100, ju::sendNotificationSync);
        gui.seek(14.0, false);
        gui.play();
        if (!check(waitFor([&] {
                const auto& lr = drumStrip->level.reading;
                return lr[0].level <= -59 && lr[1].level > -36 && gui.inspectorMeter.reading[1].level > -36;
            }), "stage 6: R25/R34 panned Drum Master playback reaches track and output taps"))
            return false;

        gui.stop();
        gui.mixerButton->onClick();
        gui.openDrumEditor(*pattern);
        gui.mixerButton->onClick();
        if (!check(!gui.editingPanelArea.isVisible() && gui.selectedDrumPattern() == pattern.get(),
                   "stage 6: R34 Mixer hides the Drum Pattern Editor without losing its target"))
            return false;
        gui.mixerButton->onClick();
        if (!check(gui.editingPanelArea.isVisible() && gui.drumEditor.isVisible()
                   && gui.selectedDrumPattern() == pattern.get(), "stage 6: R34 closing Mixer restores the Drum Pattern Editor"))
            return false;
#if SIMPLEDAW_ENABLE_SOUNDFONT
        gui.addTrack(true);
        auto* soundFont = gui.actionTrack();
        if (!check(soundFont != nullptr, "create a MIDI track for the SoundFont editor"))
            return false;
        gui.selectTrackInstrument(*soundFont, InstrumentKind::soundFont);
        soundFont->state.setProperty("simpleDawSoundFontGain", -7.0, nullptr);
        gui.openSoundFontEditor(*soundFont);
        if (!check(gui.soundFontPanel && gui.soundFontPanel->getViewedComponent(), "open the SoundFont workspace"))
            return false;
        const auto* editor = gui.soundFontPanel->getViewedComponent();
        gui.mixerButton->onClick();
        auto* soundFontStrip = stripFor(soundFont->itemID);
        if (!check(soundFontStrip && !gui.editingPanelArea.isVisible(), "stage 6: R32/R33 SoundFont track has a Mixer strip"))
            return false;
        soundFontStrip->volume.setValue(-10, ju::sendNotificationSync);
        gui.mixerButton->onClick();
        if (!check(gui.editingPanelArea.isVisible() && gui.soundFontPanel
                   && gui.soundFontPanel->getViewedComponent() == editor
                   && double(soundFont->state["simpleDawSoundFontGain"]) == -7.0
                   && std::abs(audioRouting::fader(*soundFont)->getVolumeDb() + 10.0f) < 0.1f,
                   "stage 6: R32/R33 Mixer restores the SoundFont editor and preserves instrument settings"))
            return false;
#endif
        return true;
    }
