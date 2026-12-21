// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

    static bool testHostedTransport(te::Engine& engine)
    {
        const auto check = [](bool passed, const char* step) {
            if (!passed)
                std::fprintf(stderr, "Hosted transport: %s\n", step);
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

        // Restart the hosted device so the hosted callback is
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
            std::fprintf(stderr, "Hosted transport: stage 1: reopen hosted device: %s\n", reopenError.toRawUTF8());
            return false;
        }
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
        for (auto* track : te::getAudioTracks(*project))
            track->state.setProperty(trackTypeProperty, "Audio", nullptr);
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
        // AudioTrack construction changes virtual MIDI input enablement.
        // Drain its deferred device scan before starting the measured graph.
        ju::MessageManager::getInstance()->runDispatchLoopUntil(100);
        manager.dispatchPendingUpdates();
        auto* device = audioDevices.getCurrentAudioDevice();
        if (!check(device && audioDevices.getCurrentAudioDeviceType() == "Hosted Device"
                   && device->getActiveOutputChannels().countNumberOfSetBits() == 2
                   && device->getCurrentBufferSizeSamples() == parameters.blockSize,
                   "stage 1: confirm the active hosted stereo device and block size"))
            return false;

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
        gui.setSize(1920, 1080);
        ju::AudioBuffer<float> block(2, parameters.blockSize);
        ju::MidiBuffer midi;
        const auto step = [&] {
            block.clear();
            midi.clear();
            host.processBlock(block, midi);
            ju::MessageManager::getInstance()->runDispatchLoopUntil(12);
            gui.pollMeters();
            gui.updateControls();
        };
        const auto waitFor = [&](auto&& predicate) {
            for (int i = 0; i < 100; ++i)
            {
                step();
                if (predicate())
                    return true;
            }
            return false;
        };
        const auto leftDominant = [](const std::array<MeterReading, 2>& lr) {
            return lr[0].level > -24 && lr[1].level > -36 && lr[0].level - lr[1].level > 8;
        };
        // Settle the fixture's deferred graph edits before posting the transport start.
        gui.edit->dispatchPendingUpdatesSynchronously();
        transport.ensureContextAllocated();
        gui.pollMeters();
        gui.seek(0.0, false);
        const auto start = transport.getPosition();
        const int midiInputsAtStart = manager.getNumMidiInDevices();
        gui.play();
        const bool startedWithAudio = transport.isPlaying() && waitFor([&] {
            return transport.isPlaying() && transport.getPosition() > start
                && block.getMagnitude(0, 0, block.getNumSamples()) > 0.01f
                && block.getMagnitude(1, 0, block.getNumSamples()) > 0.01f;
        });
        if (!check(startedWithAudio, "stage 1: hosted transport advances and both output channels carry audio"))
        {
            const auto* context = gui.edit->getCurrentPlaybackContext();
            const auto* head = context ? context->getNodePlayHead() : nullptr;
            std::fprintf(stderr, "Hosted transport: MIDI inputs at start=%d now=%d, graph allocated=%d, pending play=%d\n",
                         midiInputsAtStart, manager.getNumMidiInDevices(),
                         int(context && context->isPlaybackGraphAllocated()), int(context && context->isPlayPending()));
            std::fprintf(stderr, "Hosted transport: position %.3f s, output %.4f/%.4f, transport playing=%d, graph playing=%d, "
                         "count-in pending=%d, status=%s\n", transport.getPosition().inSeconds(),
                         block.getMagnitude(0, 0, block.getNumSamples()), block.getMagnitude(1, 0, block.getNumSamples()),
                         static_cast<int>(transport.isPlaying()), static_cast<int>(head && head->isPlaying()),
                         static_cast<int>(gui.countInPending()), gui.status.getText().toRawUTF8());
            return false;
        }
        const auto checkStereo = [&](const std::array<MeterReading, 2>& reading, const char* message) {
            const bool passed = waitFor([&] { return leftDominant(reading); });
            if (!passed)
                std::fprintf(stderr, "Hosted transport: level %.1f/%.1f dBFS\n", reading[0].level, reading[1].level);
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
        // The transport's UI position updates at 50 Hz. Read the audio
        // head directly before and after the single hosted callback.
        const auto* playbackHead = context->getNodePlayHead();
        if (!check(playbackHead != nullptr, "R31/R35 missing playback head"))
            return false;
        const auto before = playbackHead->getPosition();
        const auto workspaceIntact = [&](const char* stage) {
            auto* current = gui.edit->getCurrentPlaybackContext();
            const auto meter = gui.meters.find(audio->itemID);
            auto* client = meter == gui.meters.end() ? nullptr : meter->second.get();
            const bool running = transport.isPlaying() && current && current->isPlaying();
            if (!running)
                std::fprintf(stderr, "R31/R35 %s transport=%d contextPlaying=%d\n",
                             stage, transport.isPlaying(), current && current->isPlaying());
            if (current != context)
                std::fprintf(stderr, "R31/R35 %s context expected=%p actual=%p\n", stage,
                             static_cast<void*>(context), static_cast<void*>(current));
            if (client != shared)
                std::fprintf(stderr, "R31/R35 %s meter expected=%p actual=%p\n", stage,
                             static_cast<void*>(shared), static_cast<void*>(client));
            return running && current == context && client == shared;
        };
        gui.mixerButton->onClick();
        if (!workspaceIntact("close"))
            return false;
        step();
        if (!workspaceIntact("process"))
            return false;
        gui.mixerButton->onClick();
        if (!workspaceIntact("reopen"))
            return false;
        const auto* afterHead = context->getNodePlayHead();
        const auto after = afterHead ? afterHead->getPosition() : -1;
        if (!afterHead || after <= before)
        {
            std::fprintf(stderr, "R31/R35 head did not advance before=%lld after=%lld\n",
                         static_cast<long long>(before), static_cast<long long>(after));
            return false;
        }
        if (!check(waitFor([&] { return leftDominant(strip->level.reading) && leftDominant(gui.inspectorMeter.reading); }),
                   "R24 re-opened mixer resumes output metering"))
            return false;
        gui.setMixerOpen(false);
        gui.actionSelection.setClips({ pattern->itemID });
        gui.actionSelection.requestedArea = EditingArea::timeline;
        gui.updateControls();
        using Action = UniversalAction;
        ju::ApplicationCommandInfo copyInfo(copy);
        gui.getCommandInfo(copy, copyInfo);
        if (!check(gui.transportPhase() == TransportPhase::playback && gui.canDispatch(Action::copy)
                   && !(copyInfo.flags & ju::ApplicationCommandInfo::isDisabled)
                   && gui.canDispatch(Action::cut) && gui.canDispatch(Action::remove)
                   && !gui.canDispatch(Action::copy, EditingArea::tracks) && !gui.canUseHistory(false),
                   "B2 playback permits clip edits but protects tracks and history"))
            return false;
        gui.selection = gui.visibleTracks().indexOf(drum);
        gui.dispatchAction(Action::copy);
        gui.setTimeSelection({ seconds(1), seconds(3) });
        const auto marker = gui.addSongMarker(seconds(2), "B1", ju::Colours::gold, 1);
        if (!check(gui.clipClipboard && gui.clipClipboard->clips.size() == 1 && marker.isValid()
                   && transport.getLoopRange().getStart() == seconds(1) && transport.isPlaying()
                   && gui.canDispatch(Action::paste), "B2 playback copy, compatible paste, marker and range execution"))
            return false;
        // Exercise the Piano Roll model with the fixture's existing MIDI notes.
        auto& roll = gui.pianoRoll;
        gui.pianoRollClip = pattern->itemID;
        roll.setVisible(true);
        gui.focusPianoRoll();
        const auto originalNotes = MidiNoteEditor(*pattern).notes();
        if (originalNotes.empty())
            return false;
        roll.selected = { originalNotes.front().id };
        roll.gesture = PianoRoll::Gesture::box;
        gui.updateControls();
        if (!check(roll.editable && roll.gesture == PianoRoll::Gesture::box
                   && gui.canDispatch(Action::copy) && gui.canDispatch(Action::cut)
                   && gui.canDispatch(Action::remove), "B2 editable note selection survives refresh"))
            return false;
        roll.cancelGesture();
        gui.dispatchAction(Action::copy);
        if (!check(roll.clipboard.size() == 1 && MidiNoteEditor(*pattern).notes() == originalNotes,
                   "B1 note copy leaves the sequence unchanged"))
            return false;
        {
            // A command enabled at mouse-down must not join recording's transaction.
            const auto before = gui.edit->getUndoManager().getUndoDescription();
            const ju::ScopedValueSetter<bool> transition(gui.recordingTransition, true);
            roll.apply(PianoRoll::Action::remove);
            if (!check(!gui.canDispatch(Action::cut) && !gui.canDispatch(Action::remove, EditingArea::timeline)
                       && gui.edit->getUndoManager().getUndoDescription() == before
                       && MidiNoteEditor(*pattern).notes() == originalNotes, "B2 transition rejects stale note actions"))
                return false;
        }
        gui.dispatchAction(Action::remove);
        step();
        if (!check(MidiNoteEditor(*pattern).notes().empty() && transport.isPlaying()
                   && gui.edit->getUndoManager().getUndoDescription() == "Delete MIDI notes",
                   "B2 playback deletion keeps transport running in one named transaction"))
            return false;
        gui.hidePianoRoll();
        if (!check(!gui.canUseHistory(false), "B4 MIDI history stays stopped-only"))
            return false;
        gui.moveSongMarker(marker, seconds(2.5));
        gui.useHistory(false);
        if (!check(markerPosition(marker) == seconds(2) && gui.canUseHistory(true), "B4 live marker Undo"))
            return false;
        gui.useHistory(true);
        if (!check(markerPosition(marker) == seconds(2.5) && transport.isPlaying(), "B4 live marker Redo"))
            return false;

        auto& history = gui.edit->getUndoManager();
        history.beginNewTransaction("Move song marker");
        auto mixedMarker = marker;
        mixedMarker.setProperty("designation", "Mixed", &history);
        live->setName("Mixed history");
        history.beginNewTransaction();
        if (!check(!gui.canUseHistory(false), "B4 mixed actions rejected even with a familiar name"))
            return false;

        gui.selectTrack(gui.visibleTracks().indexOf(live));
        const int trackTotal = gui.visibleTracks().size();
        {
            const ju::ScopedValueSetter<bool> transition(gui.recordingTransition, true);
            gui.addTrack(true);
            if (!check(gui.visibleTracks().size() == trackTotal && !gui.canSaveProject()
                       && !gui.canChangeInput(*live) && !gui.canDispatch(Action::copy, EditingArea::tracks),
                       "B4 recording transition rejects stale structural and Save commands"))
                return false;
        }
        const auto graphStart = transport.getPosition();
        gui.addTrack(true);
        auto* added = gui.actionTrack();
        if (!check(added && gui.visibleTracks().size() == trackTotal + 1 && !gui.canUseHistory(false),
                   "B4 live track insertion keeps structural history protected"))
            return false;
#if SIMPLEDAW_ENABLE_SOUNDFONT
        gui.selectTrackInstrument(*added, InstrumentKind::soundFont);
        gui.edit->dispatchPendingUpdatesSynchronously();
        step();
        const auto generation = added->soundFontDisplay->stopGeneration.load();
        {
            const ju::ScopedValueSetter<bool> transition(gui.recordingTransition, true);
            gui.selectTrackInstrument(*added, InstrumentKind::none);
            if (!check(instrumentKind(*added) == InstrumentKind::soundFont, "B4 protected instrument replacement"))
                return false;
        }
        gui.selectTrackInstrument(*added, InstrumentKind::none);
        if (!check(instrumentKind(*added) == InstrumentKind::none
                   && added->soundFontDisplay->stopGeneration.load() != generation,
                   "B4 replacement requests local voice termination"))
            return false;
#endif
        gui.edit->dispatchPendingUpdatesSynchronously();
        if (!check(waitFor([&] {
                return transport.isPlaying() && transport.getPosition() > graphStart
                    && gui.edit->getCurrentPlaybackContext() == context
                    && block.getMagnitude(0, 0, block.getNumSamples()) > 0.01f;
            }), "B4 unrelated audio continues after graph replacement"))
            return false;

        const MixerStrip::Destination pan { live->itemID, MixerStrip::balance };
        gui.setMixerParameter(gui.resolveMixerChannel(live->itemID), MixerStrip::balance, 25);
        history.beginNewTransaction("B4 automation");
        if (!gui.editMixerCurve(pan, [&](auto& curve) { curve.addPoint(seconds(1), -0.5f, 0); }))
            return false;
        history.beginNewTransaction();
        mixerAutomation::followTransport(*gui.edit, true, transport.getPosition());
        gui.moveSongMarker(marker, seconds(3));
        gui.useHistory(false);
        const auto undoBeforeSave = history.getUndoDescriptions();
        if (!check(gui.effectiveMixerValue(pan) == -50.0 && gui.save() && transport.isPlaying()
                   && history.getUndoDescriptions() == undoBeforeSave && gui.canUseHistory(true)
                   && !gui.differsFromCheckpoint()
                   && gui.effectiveMixerValue(pan) == -50.0, "B4 Save preserves active automation"))
            return false;
        const auto xml = ju::XmlDocument::parse(file);
        const auto* fader = audioRouting::fader(*live);
        if (!xml || !fader)
            return false;
        const auto findSaved = [&](auto&& self, ju::ValueTree node) -> ju::ValueTree {
            if (node.hasType(te::IDs::PLUGIN) && te::EditItemID::fromID(node) == fader->itemID)
                return node;
            for (auto child : node)
                if (auto found = self(self, child); found.isValid())
                    return found;
            return {};
        };
        const auto saved = findSaved(findSaved, ju::ValueTree::fromXml(*xml));
        if (!check(std::abs(static_cast<double>(saved[te::IDs::pan]) - 0.25) < 0.001
                   && saved.getChildWithName(te::IDs::AUTOMATIONCURVE).getNumChildren() > 0,
                   "B4 saved explicit pan and envelope survive effective playback value"))
            return false;
        history.beginNewTransaction("Multi-node automation");
        if (!gui.editMixerCurve(pan, [&](auto& curve) {
                for (int i = 1; i <= 32; ++i)
                    curve.addPoint(seconds(1.0 + i * 0.125), i / 64.0f, 0);
            }))
            return false;
        history.beginNewTransaction();
        const auto pointCount = [&] { return gui.mixerAutomationParameter(pan)->getCurve().getNumPoints(); };
        if (!check(pointCount() == 33 && gui.canUseHistory(false), "C02 qualify all 32 point insertions"))
            return false;
        gui.useHistory(false);
        if (!check(pointCount() == 1 && gui.canUseHistory(true), "C02 Undo all nodes and qualify Redo"))
            return false;
        gui.useHistory(true);
        if (!check(pointCount() == 33 && transport.isPlaying(), "C02 restore entire envelope in playback"))
            return false;
        gui.pause();
        if (!check(gui.transportPhase() == TransportPhase::paused && gui.editingStopped()
                   && gui.canEditMetadata() && gui.canNavigateTimeline(), "B1 paused editing"))
            return false;
        gui.stop();
        return true;
    }
