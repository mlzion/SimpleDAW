// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

    static bool testRoutingExport(te::Engine& engine)
    {
        using namespace audioRouting;
        const auto check = [](bool passed, const char* scenario) {
            if (!passed)
                std::fprintf(stderr, "Routing export: %s\n", scenario);
            return passed;
        };
        const auto near = [](double actual, double expected) { return std::abs(actual - expected) < 0.01; };
        const ju::TemporaryFile wave(".wav"), exportFile(".wav"), settingsFile(".settings");
        const auto render = [&](te::Edit& edit, ju::AudioBuffer<float>& audio) {
            if (!exportFile.getFile().deleteFile() || !renderFixtureWave(edit, exportFile.getFile()))
                return false;
            ju::WavAudioFormat format;
            std::unique_ptr<ju::AudioFormatReader> reader(
                format.createReaderFor(exportFile.getFile().createInputStream().release(), true));
            if (!reader || reader->numChannels != 2 || reader->bitsPerSample != 24
                || reader->lengthInSamples < 4096 || reader->lengthInSamples > 100000)
                return false;
            audio.setSize(2, static_cast<int>(reader->lengthInSamples));
            return reader->read(&audio, 0, audio.getNumSamples(), 0, true, true);
        };
        const auto equalsMix = [](const ju::AudioBuffer<float>& actual,
                                  std::initializer_list<const ju::AudioBuffer<float>*> components) {
            if (std::any_of(components.begin(), components.end(), [&](const auto* component) {
                    return component->getNumSamples() != actual.getNumSamples();
                }))
                return false;
            // Allow independent render dither and 24-bit quantization.
            constexpr float tolerance = 0.00002f;
            for (int channel = 0; channel < 2; ++channel)
                for (int sample = 0; sample < actual.getNumSamples(); ++sample)
                {
                    float sum = 0;
                    for (const auto* component : components)
                        sum += component->getSample(channel, sample);
                    if (std::abs(actual.getSample(channel, sample) - sum) > tolerance)
                        return false;
                }
            return true;
        };

        const auto root = ju::File::getSpecialLocation(ju::File::tempDirectory)
            .getNonexistentChildFile("SimpleDAW-routing-export", {});
        if (root.createDirectory().failed())
            return false;
        const ju::ScopeGuard cleanup { [&] { root.deleteRecursively(); } };
        MainGui gui(engine, settingsFile.getFile());
        auto* source = gui.createManagedFixture(root.getChildFile("Routing.tracktionedit"));
        if (!check(source != nullptr, "managed project with one audio source"))
            return false;
        const auto projectFile = gui.projectFile;
        if (!fader(*source) || !writeTestWave(wave.getFile(), 22050))
            return false;
        const auto media = gui.adoptProjectMedia(wave.getFile(), "Audio");
        if (!media.existsAsFile() || !insertAudio(*source, media))
            return false;
        const auto sourceID = source->itemID;
        const auto clipID = source->getClips().getFirst()->itemID;
        fader(*source)->setVolumeDb(-6.0f);
        fader(*source)->setPan(-0.25f);
        ju::AudioBuffer<float> original, direct, fx1Only, fx2Only, parallel, drums;
        const auto renderPath = [&](const char* stage, te::AudioTrack& input, ju::AudioBuffer<float>& audio) {
            auto& project = *gui.edit;
            auto* left = returnTrack(project, Bus::fx1);
            auto* right = returnTrack(project, Bus::fx2);
            if (!check(left && right && fader(*left) && fader(*right), "both return faders available"))
                return false;
            const bool ok = render(project, audio);
            const auto gate = masterSend(input);
            std::fprintf(stderr, "Routing export %s render=%d peaks=(%.9g,%.9g) direct=%d sendsDb=(%g,%g) "
                         "returnPan=(%g,%g) (-1 peak unavailable)\n", stage, int(ok),
                         ok ? audio.getMagnitude(0, 0, audio.getNumSamples()) : -1.0f,
                         ok ? audio.getMagnitude(1, 0, audio.getNumSamples()) : -1.0f,
                         gate ? int(*gate) : -1, sendLevel(input, Bus::fx1).value_or(-999),
                         sendLevel(input, Bus::fx2).value_or(-999), fader(*left)->getPan(), fader(*right)->getPan());
            return ok;
        };
        if (!check(renderPath("fresh", *source, original) && original.getMagnitude(0, 0, original.getNumSamples()) > 0.02f
                   && gui.save(), "export and save fresh project"))
            return false;
        auto saved = te::loadEditFromFile(engine, projectFile);
        if (!saved)
            return false;
        gui.setProject(std::move(saved), projectFile);
        auto& edit = *gui.edit;
        source = gui.trackForID(sourceID);
        auto* fx1 = returnTrack(edit, Bus::fx1);
        auto* fx2 = returnTrack(edit, Bus::fx2);
        if (!check(source && te::findClipForID(edit, clipID) && fx1 && fx2
                   && renderPath("direct", *source, direct)
                   && masterSend(*source) == true
                   && near(sendLevel(*source, Bus::fx1).value_or(-999), silentSendDb)
                   && near(sendLevel(*source, Bus::fx2).value_or(-999), silentSendDb)
                   && equalsMix(direct, { &original }), "reopen retains IDs, send defaults and dry mix"))
            return false;

        fader(*fx1)->setPan(-1.0f);
        fader(*fx2)->setPan(1.0f);
        setMasterSend(*source, false);
        setSendLevel(*source, Bus::fx1, -3.0f);
        if (!check(renderPath("fx1Only", *source, fx1Only) && fx1Only.getMagnitude(0, 0, fx1Only.getNumSamples()) > 0.01f
                   && fx1Only.getMagnitude(1, 0, fx1Only.getNumSamples()) < 0.00002f,
                   "FX1-only export carries the left-panned return and suppresses direct audio"))
            return false;
        setSendLevel(*source, Bus::fx1, silentSendDb);
        setSendLevel(*source, Bus::fx2, -9.0f);
        if (!check(renderPath("fx2Only", *source, fx2Only) && fx2Only.getMagnitude(1, 0, fx2Only.getNumSamples()) > 0.01f
                   && fx2Only.getMagnitude(0, 0, fx2Only.getNumSamples()) < 0.00002f,
                   "FX2-only export carries the right-panned return and suppresses direct audio"))
            return false;
        setMasterSend(*source, true);
        setSendLevel(*source, Bus::fx1, -3.0f);
        if (!check(setBusSolo(edit, Bus::fx2, true) && renderPath("parallel", *source, parallel)
                   && equalsMix(parallel, { &direct, &fx1Only, &fx2Only })
                   && isBusSoloed(edit, Bus::fx2) && setBusSolo(edit, Bus::fx2, false)
                   && !isBusSoloed(edit, Bus::fx2), "parallel export sums all paths during temporary FX audition"))
            return false;

        auto& history = edit.getUndoManager();
        history.clearUndoHistory();
        const auto routingMatches = [&](bool master, double level1, double level2) {
            return masterSend(*source) == master && near(sendLevel(*source, Bus::fx1).value_or(-999), level1)
                && near(sendLevel(*source, Bus::fx2).value_or(-999), level2);
        };
        history.beginNewTransaction("Routing fixture");
        setMasterSend(*source, false);
        setSendLevel(*source, Bus::fx1, -6.0f);
        setSendLevel(*source, Bus::fx2, -12.0f);
        history.beginNewTransaction();
        gui.useHistory(false);
        if (!check(routingMatches(true, -3, -9), "undo restores Master Send and both native FX levels"))
            return false;
        gui.useHistory(true);
        if (!check(routingMatches(false, -6, -12), "redo restores all three routing edits"))
            return false;

        auto* drum = drumMaster::find(edit);
        auto* lane = drum ? drumMaster::lanes(*drum).getFirst() : nullptr;
        auto* sampler = lane ? drumMaster::sampler(*lane) : nullptr;
        if (!check(sampler && drum->isProcessing(false) && lane->getOutput().getDestinationTrack() == drum
                   && !masterSend(*lane),
                   "new Drum Master lanes retain their native routing"))
            return false;
        for (auto* child : drumMaster::lanes(*drum))
            if (auto* instrument = drumMaster::sampler(*child))
                instrument->state.getChildWithName(drumMaster::laneType).setProperty(
                    drumMaster::sampleProperty, media.getFullPathName(), nullptr);
        auto pattern = te::insertMIDIClip(*drum, "Export kick", { {}, te::TimePosition::fromSeconds(1.0) });
        if (!pattern)
            return false;
        pattern->setMidiChannel(te::MidiChannel(drumMaster::midiChannel));
        pattern->getSequence().addNote(36, te::BeatPosition::fromBeats(0.25), te::BeatDuration::fromBeats(0.1),
                                       100, 0, nullptr);
        pattern = nullptr;
        source->setMute(true);
        setMasterSend(*drum, false);
        setSendLevel(*drum, Bus::fx2, 0.0f);
        if (!check(renderPath("drums", *drum, drums) && drums.getMagnitude(1, 0, drums.getNumSamples()) > 0.01f
                   && drums.getMagnitude(0, 0, drums.getNumSamples()) < 0.00002f,
                   "Drum Master exports its lanes through FX2 with direct Master disabled"))
            return false;
        source->setMute(false);

        // Two simultaneous sources, one routed exclusively to FX2. Exercise
        // actual stem output with the other source still audible in the Edit.
        {
            using namespace audioExport;
            Options options;
            options.mode = Mode::tracks;
            options.rate = 48000;
            options.depth = 32;
            options.silenceTenths = 1;
            options.window = true;
            options.selectedTracks = options.selectedClips = true;
            const auto at = [](double seconds) { return te::TimePosition::fromSeconds(seconds); };
            Selection scope { { sourceID, drum->itemID }, { clipID, drum->getClips().getFirst()->itemID },
                              te::TimeRange(at(0.05), at(0.45)) };
            const auto target = root.getChildFile("Stems.wav");
            const auto jobs = plan(edit, scope, options, target);
            bool clipped = false;
            if (!check(jobs.size() == 2 && jobs[0].time == *scope.window && jobs[1].time == *scope.window
                       && jobs[0].file != jobs[1].file && audioExport::render(edit, jobs, options, false, 1, clipped).wasOk(),
                       "aligned windowed stems"))
                return false;
            ju::WavAudioFormat format;
            for (const auto& job : jobs)
            {
                std::unique_ptr<ju::AudioFormatReader> reader(format.createReaderFor(job.file.createInputStream().release(), true));
                ju::AudioBuffer<float> data(2, 24000);
                if (!check(reader && reader->usesFloatingPointData && reader->sampleRate == 48000
                           && reader->lengthInSamples == 24000 && reader->read(&data, 0, 24000, 0, true, true)
                           && data.getMagnitude(19200, 4800) == 0.0f && data.getMagnitude(0, 19200) > 0.001f
                           && (job.tracks.contains(drum) ? data.getMagnitude(0, 0, 19200) < 0.00002f
                                                         : data.getMagnitude(0, 0, 19200) > 0.001f),
                           "float stems preserve filtered FX returns, exact cutoff and zero padding"))
                    return false;
            }
            if (!check(audioExport::render(edit, jobs, options, false, 1, clipped).failed(), "refuse existing outputs"))
                return false;
            scope.tracks = { drum->itemID };
            scope.clips = { clipID };
            if (!check(plan(edit, scope, options, target).empty(), "reject disjoint track and clip filters"))
                return false;
            scope.tracks = { sourceID };
            options.mode = Mode::clips;
            options.depth = 16;
            options.mono = true;
            options.countIn = true;
            options.metronome = true;
            scope.window = te::TimeRange(at(0), at(0.25));
            source->setMute(true);
            const auto one = plan(edit, scope, options, target);
            std::vector<Click> events;
            const auto prefix = schedule(edit, *scope.window, 48000, options, 1, events);
            const auto meter = edit.tempoSequence.getTimeSigAt(at(0)).numerator.get();
            const auto expected = std::llround(48000.0 * meter / edit.tempoSequence.getBeatsPerSecondAt(at(0), true));
            if (!check(one.size() == 1 && prefix == expected && events.size() > static_cast<size_t>(meter)
                       && events[meter].frame == prefix && audioExport::render(edit, one, options, false, 1, clipped).wasOk(),
                       "count-in precedes metronome on muted source"))
                return false;
            std::unique_ptr<ju::AudioFormatReader> reader(format.createReaderFor(one.front().file.createInputStream().release(), true));
            ju::AudioBuffer<float> click(1, 2400);
            const auto audible = [&](ju::int64 frame) {
                return reader->read(&click, 0, 2400, frame, true, true) && click.getMagnitude(0, 2400) > 0.001f;
            };
            if (!check(reader && reader->numChannels == 1 && reader->bitsPerSample == 16
                       && reader->lengthInSamples == prefix + 16800 && audible(0) && audible(prefix)
                       && !audible(prefix + 12000) && source->isMuted(false),
                       "mono count-in, musical click, silent padding and unchanged mute"))
                return false;
            source->setMute(false);

#if JUCE_LINUX || JUCE_WINDOWS
            options.mp3 = true;
            options.metronome = options.countIn = false;
            options.mode = Mode::mix;
            const auto unicodeRoot = root.getChildFile(ju::String::fromUTF8("MP3 \xe6\xbc\x94\xe5\xa5\x8f"));
            if (!check(unicodeRoot.createDirectory().wasOk() && encoder().existsAsFile(),
                       "bundled LAME and Unicode destination available"))
                return false;
            const auto verifyMp3 = [&](const ju::File& file, int rate, int bitrate, bool mono) {
                ju::FileInputStream stream(file);
                unsigned char header[10] {};
                if (stream.read(header, 10) != 10)
                    return false;
                ju::int64 offset = 0;
                if (header[0] == 'I' && header[1] == 'D' && header[2] == '3')
                {
                    for (int i = 6; i < 10; ++i)
                        if (header[i] & 0x80) return false;
                    offset = 10 + (header[6] << 21) + (header[7] << 14)
                                + (header[8] << 7) + header[9];
                    if (header[3] == 4 && (header[5] & 0x10)) offset += 10;
                }
                constexpr int rates[] { 44100, 48000, 32000 };
                constexpr int kbps[] { 0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 0 };
                if (!stream.setPosition(offset) || stream.read(header, 4) != 4
                    || header[0] != 0xff || (header[1] & 0xfe) != 0xfa
                    || ((header[2] >> 2) & 3) == 3
                    || rates[(header[2] >> 2) & 3] != rate
                    || kbps[header[2] >> 4] != bitrate
                    || ((header[3] & 0xc0) == 0xc0) != mono)
                    return false;
                const auto decoded = file.getSiblingFile(file.getFileNameWithoutExtension() + "-decoded.wav");
                ju::ChildProcess decoder;
                if (!decoder.start(ju::StringArray { encoder().getFullPathName(), "--silent", "--decode",
                                                     file.getFullPathName(), decoded.getFullPathName() }))
                    return false;
                if (!decoder.waitForProcessToFinish(15000))
                {
                    decoder.kill();
                    decoder.waitForProcessToFinish(5000);
                    return false;
                }
                if (decoder.getExitCode() != 0)
                    return false;
                std::unique_ptr<ju::AudioFormatReader> decodedReader(
                    format.createReaderFor(decoded.createInputStream().release(), true));
                // 250 ms selected window plus 100 ms padding; allow two MPEG frames
                // for encoder/decoder delay and padding differences.
                if (!decodedReader || decodedReader->sampleRate != rate
                    || decodedReader->numChannels != (mono ? 1u : 2u)
                    || std::abs(decodedReader->lengthInSamples - std::llround(rate * 0.35)) > 2304)
                    return false;
                ju::AudioBuffer<float> data(static_cast<int>(decodedReader->numChannels),
                                            static_cast<int>(decodedReader->lengthInSamples));
                if (!decodedReader->read(&data, 0, data.getNumSamples(), 0, true, true))
                    return false;
                float peak = 0;
                for (int c = 0; c < data.getNumChannels(); ++c)
                    for (int n = 0; n < data.getNumSamples(); ++n)
                    {
                        const auto value = data.getSample(c, n);
                        if (!std::isfinite(value)) return false;
                        peak = std::max(peak, std::abs(value));
                    }
                return peak > 0.001f;
            };
            const auto mp3 = unicodeRoot.getChildFile("Filtered mix.mp3");
            const auto mix = plan(edit, scope, options, mp3);
            if (!check(mix.size() == 1 && audioExport::render(edit, mix, options, false, 1, clipped).wasOk()
                       && verifyMp3(mp3, 48000, 320, true), "48 kHz 320 kbps mono MP3 encode and decode"))
                return false;
            options.rate = 32000;
            options.bitrate = 96;
            options.mono = false;
            const auto low = unicodeRoot.getChildFile("Low rate stereo.mp3");
            const auto lowMix = plan(edit, scope, options, low);
            if (!check(lowMix.size() == 1 && audioExport::render(edit, lowMix, options, false, 1, clipped).wasOk()
                       && verifyMp3(low, 32000, 96, false), "32 kHz 96 kbps stereo MP3 encode and decode"))
                return false;
            options.rate = 48000;
            options.bitrate = 320;
            options.mono = true;
            const auto pending = root.getChildFile("Pending.mp3");
            auto batch = mix;
            batch.front().file = pending;
            const auto filesBefore = root.getNumberOfChildFiles(ju::File::findFiles);
            for (auto stopAt : { ExportProgress::rendering, ExportProgress::finishing, ExportProgress::encoding })
            {
                ExportProgress control;
                control.proceed = [stopAt](auto stage, float, int, int) { return stage != stopAt; };
                const auto result = audioExport::render(edit, batch, options, false, 1, clipped, control);
                if (!check(result.getErrorMessage() == "Export cancelled" && !pending.exists()
                           && root.getNumberOfChildFiles(ju::File::findFiles) == filesBefore,
                           "cancel without publishing or leaking partial output"))
                    return false;
            }
            ExportProgress race;
            race.proceed = [&](auto stage, float, int, int) {
                if (stage == ExportProgress::publishing)
                    pending.replaceWithText("existing");
                return true;
            };
            if (!check(audioExport::render(edit, batch, options, false, 1, clipped, race).failed()
                       && pending.loadFileAsString() == "existing", "protect file created during encoding"))
                return false;
            options.mode = Mode::tracks;
            options.bitrate = 192;
            options.rate = 44100;
            options.mono = false;
            scope.tracks.insert(drum->itemID);
            scope.clips.insert(drum->getClips().getFirst()->itemID);
            batch = plan(edit, scope, options, root.getChildFile("Batch.mp3"));
            ExportProgress between;
            between.proceed = [](auto, float, int index, int) { return index < 2; };
            if (!check(batch.size() == 2 && audioExport::render(edit, batch, options, false, 1, clipped, between)
                       .getErrorMessage() == "Export cancelled" && batch.front().file.getSize() > 0
                       && verifyMp3(batch.front().file, 44100, 192, false) && !batch.back().file.exists(),
                       "batch cancellation retains only completed files"))
                return false;
            std::fprintf(stderr, "Bundled MP3 encode, decode, cancellation and file protection passed\n");
#endif
        }

        gui.setMixerOpen(true);
        const auto chooseBus = [&gui](size_t index) { gui.busSelectors[index].onClick(); };
        std::array<te::EditItemID, 3> effectIDs;
        const auto fx1ID = fx1->itemID;
        const auto fx2ID = fx2->itemID;
        for (size_t i = 0; i < effectIDs.size(); ++i)
        {
            chooseBus(i);
            gui.inspectorVolume.setValue(-4.0 - i, ju::sendNotificationSync);
            gui.inspectorPan.setValue(10.0 + i * 10.0, ju::sendNotificationSync);
            gui.inspectorEQ[0].setValue(2.0 + i, ju::sendNotificationSync);
            gui.addInspectorEffect(gui.resolveInspectorChannel(), 1);
            const auto effects = gui.inspectorEffectsList();
            auto* reverb = effects.size() == 1 ? dynamic_cast<te::ReverbPlugin*>(effects.front()) : nullptr;
            if (!reverb)
                return false;
            reverb->setWet(0.2f + static_cast<float>(i) * 0.1f);
            effectIDs[i] = reverb->itemID;
        }
        setBusSolo(edit, Bus::fx1, true);
        if (!check(gui.save(), "save full routing and bus processing during FX audition"))
            return false;
        auto reopened = te::loadEditFromFile(engine, projectFile);
        if (!reopened)
            return false;
        gui.setProject(std::move(reopened), projectFile);
        auto& restored = *gui.edit;
        auto* restoredFx1 = returnTrack(restored, Bus::fx1);
        auto* restoredFx2 = returnTrack(restored, Bus::fx2);
        source = gui.trackForID(sourceID);
        auto* restoredDrum = drumMaster::find(restored);
        if (!check(source && routingMatches(false, -6, -12) && restoredDrum && masterSend(*restoredDrum) == false
                   && near(sendLevel(*restoredDrum, Bus::fx2).value_or(-999), 0.0)
                   && restoredFx1 && restoredFx1->itemID == fx1ID && restoredFx2 && restoredFx2->itemID == fx2ID
                   && !isBusSoloed(restored, Bus::fx1) && !isBusSoloed(restored, Bus::fx2),
                   "reopening restores distinct sends, Drum Master and return identities and clears audition"))
            return false;
        for (size_t i = 0; i < effectIDs.size(); ++i)
        {
            chooseBus(i);
            const auto target = gui.resolveInspectorChannel();
            auto volume = target.fader;
            auto* eq = channelEQ(target.plugins);
            const auto effects = gui.inspectorEffectsList(target);
            auto* reverb = effects.size() == 1 ? dynamic_cast<te::ReverbPlugin*>(effects.front()) : nullptr;
            if (!check(volume && near(volume->getVolumeDb(), -4.0 - i) && near(volume->getPan(), 0.1 + i * 0.1)
                       && eq && near(eq->loGainValue.get(), 2.0 + i)
                       && reverb && reverb->itemID == effectIDs[i] && near(reverb->getWet(), 0.2 + i * 0.1),
                       "each bus restores its own level, pan, EQ and effect state"))
                return false;
        }
        return true;
    }
