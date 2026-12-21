    static bool waitForFontEditor(MainGui& gui)
    {
        for (int retry = 0; retry < 2000 && gui.pendingFontEditor; ++retry)
            ju::MessageManager::getInstance()->runDispatchLoopUntil(2);
        if (gui.pendingFontEditor || !gui.soundFontPanel)
        {
            std::fprintf(stderr, "WF3B editor restore FAIL: pending=%d panel=%d\n",
                         int(gui.pendingFontEditor != nullptr), int(gui.soundFontPanel != nullptr));
            return false;
        }
        return true;
    }

    static bool testSoundFontCorrectiveEditor(MainGui& gui, te::HostedAudioDeviceInterface& host,
                                              const ju::File& project)
    {
        const auto check = [](bool condition, const char* item) {
            std::fprintf(stderr, "WF3B CB1 %s — %s\n", item, condition ? "PASS" : "FAIL");
            return condition;
        };
        const auto pump = [](int ms = 45) { ju::MessageManager::getInstance()->runDispatchLoopUntil(ms); };
        gui.setBounds(0, 0, 1920, 1080);
        gui.addToDesktop(0);
        const ju::ScopeGuard removePeer { [&] { gui.removeFromDesktop(); } };
        gui.setVisible(true);
        pump();
        gui.setProject(te::createEmptyEdit(gui.engine, project), project);
        // The fixture reports to stderr independently of GUI recorder settings.
        gui.edit->simpleDawSoundFontDiagnosticsEnabled = [] { return true; };
        gui.edit->simpleDawSoundFontReporter = [](const ju::String& event, double ms) {
            std::fprintf(stderr, "WF3B %s (%.1f ms)\n", event.toRawUTF8(), ms);
        };
        gui.addTrack(true);
        auto* track = gui.actionTrack();
        if (!track || trackType(*track) != TrackType::midi)
            return false;
        gui.addTrack(true);
        auto* other = gui.actionTrack();
        if (!other || other == track || trackType(*other) != TrackType::midi)
            return false;
        gui.selectTrack(gui.visibleTracks().indexOf(track));
        const auto change = [&](InstrumentKind kind) {
            gui.selectTrackInstrument(*track, kind);
            return instrumentKind(*track) == kind;
        };
        if (!check(gui.instrumentChoice.isVisible() && change(InstrumentKind::fourOsc), "R01 select Four Oscillator"))
            return false;
        gui.instrumentEdit.triggerClick();
        pump();
        if (!check(!gui.instrumentEdit.isEnabled() && !gui.effectsEditor.isOpen()
                   && change(InstrumentKind::none) && !trackSynth(*track) && change(InstrumentKind::soundFont),
                   "R01 Four Oscillator stays playable without a generic effects editor; remove and replace instrument"))
            return false;
        // The caller has prepared the hosted device. Settle this Edit's instrument
        // change before the editor queues its first library request.
        gui.edit->dispatchPendingUpdatesSynchronously();
        gui.edit->getTransport().ensureContextAllocated();
        gui.instrumentEdit.triggerClick();
        pump();
        if (!waitForFontEditor(gui))
            return false;
        auto* editor = gui.soundFontPanel ? gui.soundFontPanel->getViewedComponent() : nullptr;
        if (!check(editor && !trackSynth(*track), "R01 SoundFont editor from Instrument section"))
            return false;
        const auto control = [&](const char* id) { return editor->findChildWithID(id); };
        const auto click = [&](const char* id) {
            if (auto* button = dynamic_cast<ju::Button*>(control(id)))
                button->triggerClick();
            pump();
        };
        auto* programs = dynamic_cast<ju::ComboBox*>(control("sf-program"));
        auto* meter = dynamic_cast<LevelMeter*>(control("sf-meter"));
        auto* keyboard = dynamic_cast<ju::MidiKeyboardComponent*>(control("sf-keyboard"));
        auto* velocity = dynamic_cast<ju::Slider*>(control("sf-audition-velocity"));
        auto* bend = dynamic_cast<ju::Slider*>(control("sf-bend"));
        if (!programs || !meter || !keyboard || !velocity || !bend)
            return false;
        const auto press = [&](ju::Component& widget, ju::Point<float> point, bool down) {
            const auto now = ju::Time::getCurrentTime();
            const ju::MouseEvent event(ju::Desktop::getInstance().getMainMouseSource(), point,
                ju::ModifierKeys(down ? ju::ModifierKeys::leftButtonModifier : 0), 0, 0, 0, 0, 0,
                &widget, &widget, now, point, now, 1, false);
            if (down)
                widget.mouseDown(event);
            else
                widget.mouseUp(event);
        };
        ju::AudioBuffer<float> block(2, 128);
        ju::MidiBuffer midi;
        std::shared_ptr<te::AudioTrack::SoundFontDisplay> unrelated;
        int unrelatedBlocks = 0, unrelatedSilent = 0;
        const auto render = [&](int blocks, std::vector<float>* samples = nullptr) {
            for (int n = 0; n < blocks; ++n)
            {
                block.clear();
                midi.clear();
                host.processBlock(block, midi);
                if (unrelated)
                {
                    const auto now = unrelated->peak[0].exchange(0.0f, std::memory_order_relaxed);
                    const auto* context = gui.edit->getCurrentPlaybackContext();
                    const auto* head = context ? context->getNodePlayHead() : nullptr;
                    // A loop can legitimately restart this patch's attack. Measure
                    // interruptions away from the pre-existing loop boundary.
                    if (head && head->getPosition() >= 512)
                    {
                        ++unrelatedBlocks;
                        if (now <= 0.000001f)
                            ++unrelatedSilent;
                    }
                }
                if (samples)
                    samples->insert(samples->end(), block.getReadPointer(0), block.getReadPointer(0) + block.getNumSamples());
            }
        };
        // Match waitForLive's cold-library budget for the new Edit. Subsequent
        // selections retain the existing 1000-block bound. Never reissue a request.
        const auto waitForPatch = [&](std::uint32_t previous, int index, bool cold = false) {
            const auto& display = *track->soundFontDisplay;
            for (int n = 0; n < (cold ? 2000 : 1000); ++n)
            {
                // The worker prepares the patch and the graph activates it on an
                // audio block. Dispatch pending device and graph work between blocks.
                render(1);
                const auto request = display.request.load(std::memory_order_acquire);
                if (request != 0 && request != previous)
                {
                    if (display.failed.load(std::memory_order_acquire) == request)
                        break;
                    if (display.active.load(std::memory_order_acquire) == request)
                    {
                        const auto bank = int(track->state.getProperty("simpleDawSoundFontBank", -1));
                        const auto program = int(track->state.getProperty("simpleDawSoundFontProgram", -1));
                        return programs->getSelectedItemIndex() == index
                            && programs->getItemText(index).endsWith("(" + ju::String(bank) + "/" + ju::String(program) + ")");
                    }
                }
                pump(2);
            }

            const auto* context = gui.edit->getCurrentPlaybackContext();
            const auto editorRequest = [&] {
                const ju::ScopedLock lock(display.requestLock);
                return display.editorRequest;
            }();
            std::fprintf(stderr, "WF3B graph allocated=%d worker jobs=%d track=%lld\n",
                         int(context && context->isPlaybackGraphAllocated()), gui.fontWorker.getNumJobs(),
                         static_cast<long long>(track->itemID.getRawID()));
            std::fprintf(stderr, "WF3B editor request=%u loads=%u preparations=%u runtime reuses=%u\n",
                         unsigned(editorRequest), display.libraryLoads.load(),
                         display.patchPreparations.load(), display.runtimeReuses.load());
            std::fprintf(stderr, "WF3B: patch activation failed for bank %d program %d (request=%llu, active=%llu, "
                         "failed=%llu, playback context=%d)\n",
                         int(track->state.getProperty("simpleDawSoundFontBank", -1)),
                         int(track->state.getProperty("simpleDawSoundFontProgram", -1)),
                         static_cast<unsigned long long>(display.request.load(std::memory_order_acquire)),
                         static_cast<unsigned long long>(display.active.load(std::memory_order_acquire)),
                         static_cast<unsigned long long>(display.failed.load(std::memory_order_acquire)),
                         static_cast<int>(context != nullptr));
            return false;
        };
        const auto selectProgram = [&](int number) {
            const auto suffix = "(0/" + ju::String(number) + ")";
            for (int i = 0; i < programs->getNumItems(); ++i)
                if (programs->getItemText(i).endsWith(suffix))
                {
                    const auto previous = track->soundFontDisplay->request.load();
                    programs->setSelectedItemIndex(i, ju::sendNotificationSync);
                    return waitForPatch(previous, i);
                }
            return false;
        };
        const auto navigate = [&](const char* id, int step) {
            auto* button = dynamic_cast<ju::Button*>(control(id));
            const int target = programs->getSelectedItemIndex() + step;
            if (!button || !ju::isPositiveAndBelow(target, programs->getNumItems()))
                return false;
            const auto previous = track->soundFontDisplay->request.load();
            button->triggerClick();
            return waitForPatch(previous, target);
        };
        if (!check(programs->getNumItems() > 0 && waitForPatch(0, 0, true), "R01 initial patch active"))
            return false;
        const auto key = ju::Point<float>{static_cast<float>(keyboard->getWidth()) / 2,
                                          static_cast<float>(keyboard->getHeight() - 8)};
        if (!check(keyboard->reallyContains(key, true), "R06 audition keyboard receives pointer input"))
            return false;
        velocity->setValue(120, ju::sendNotificationSync);
        const auto energy = [](const std::vector<float>& samples) {
            double sum = 0.0;
            for (const auto sample : samples)
                sum += sample * sample;
            return sum;
        };
        const auto verifyNote = [&](bool hold = false) {
            const auto& display = *track->soundFontDisplay;
            const auto active = display.active.load();
            // Isolate this note from previous releases. CB3 below deliberately
            // keeps voices sounding across patch changes.
            click("sf-panic");
            render(8);
            press(*meter, {8, 8}, true);
            std::vector<float> note;
            press(*keyboard, key, true);
            render(28, &note);
            if (!hold)
                press(*keyboard, key, false);
            pump(); // publish the editor's 30 Hz meter readings
            return active != 0 && display.request.load() == active && display.active.load() == active
                && energy(note) > 0.0001 && meter->reading[0].peak > -60 && meter->reading[1].peak > -60;
        };
        // Run 50555312229, job 155993304431: rapid 81/Next/Previous reached
        // request 6 with active 0. Overlapping selection remains an unresolved stress finding.
        if (!check(verifyNote(), "R03 initial keyboard note audible on output and both meters")
            || !check(selectProgram(81) && verifyNote(true), "R04 combo 0/81 active and audible"))
            return false;

        // No clip or new note-on can mask a dropped 0/81 voice during Next.
        const bool nextActive = navigate("sf-next", 1);
        std::vector<float> tail;
        render(16, &tail);
        press(*keyboard, key, false);
        if (!check(nextActive && energy(tail) > 0.0001, "R04 held note continues after Next activates")
            || !check(verifyNote(), "R04 new note audible on Next")
            || !check(navigate("sf-previous", -1) && verifyNote(), "R04 Previous 0/81 active and audible"))
            return false;
        click("sf-adjustments");
        auto* first = dynamic_cast<ju::Slider*>(control("sf-adjustment-0"));
        if (!check(first && first->isVisible() && !keyboard->isVisible() && bend->isVisible()
                   && meter->isVisible(), "R06 interchangeable views with persistent performance controls"))
            return false;

        const auto audition = [&](bool pitch) {
            click("sf-audition");
            click("sf-panic");
            bend->setValue(pitch ? 15000 : 8192, ju::sendNotificationSync);
            render(4);
            press(*keyboard, key, true);
            std::vector<float> held, released;
            render(38, &held);
            press(*keyboard, key, false);
            render(38, &released);
            click("sf-adjustments");
            held.insert(held.end(), released.begin(), released.end());
            return held;
        };
        constexpr std::array values {-24., 2400., 2400., -2400., 12., 0., 24.};
        for (std::size_t i = 0; i < values.size(); ++i)
        {
            click("sf-reset");
            const bool pitch = i == 6;
            const auto original = audition(pitch);
            auto* slider = dynamic_cast<ju::Slider*>(editor->findChildWithID("sf-adjustment-" + ju::String(static_cast<int>(i))));
            if (!slider)
                return false;
            if (i == 0)
            {
                const ju::Point<float> point{static_cast<float>(slider->getWidth() / 2),
                                             slider->getPositionOfValue(values[i])};
                if (!check(slider->reallyContains(point, true), "R02 gain slider receives pointer input"))
                    return false;
                press(*slider, point, true);
                press(*slider, point, false);
                pump();
                if (!check(slider->getValue() < -12.0, "R02 gain slider pointer changes its value"))
                    return false;
            }
            else
                slider->setValue(values[i], ju::sendNotificationSync);
            const auto changed = audition(pitch);
            double delta = 0.0;
            for (std::size_t n = 0; n < original.size(); ++n)
                delta += std::pow(original[n] - changed[n], 2);
            std::fprintf(stderr, "CB1 adjustment %zu: baseline energy %.6f adjusted %.6f delta %.6f\n",
                         i, energy(original), energy(changed), delta);
            const bool directionMatches = (i != 0 && i != 1 && i != 5) || energy(changed) < energy(original);
            if (!check(energy(original) > 0.0001 && delta > energy(original) * 0.0001 && directionMatches,
                       "R02 slider measurably changes rendered audio"))
                return false;
        }
        click("sf-reset");
        click("sf-audition");
        bend->setValue(8192, ju::sendNotificationSync);

        if (!selectProgram(36))
            return false;
        auto clip = te::insertMIDIClip(*track, "Sustained note", {te::TimePosition{},
            te::TimeDuration::fromSeconds(2)});
        if (!clip)
            return false;
        for (int note = 36; note < 84; ++note)
            clip->getSequence().addNote(note, te::BeatPosition{}, te::BeatDuration::fromBeats(3), 127, 0, nullptr);
        first->setValue(12, ju::sendNotificationSync);
        clip = nullptr;
        for (const auto* key : {"simpleDawSoundFontFile", "simpleDawSoundFontRelative",
                                "simpleDawSoundFontSHA256", "simpleDawSoundFontBank"})
            other->state.setProperty(key, track->state.getProperty(key), nullptr);
        other->state.setProperty("simpleDawSoundFontProgram", 48, nullptr);
        auto otherClip = te::insertMIDIClip(*other, "Unrelated string track", {te::TimePosition{},
            te::TimeDuration::fromSeconds(2)});
        if (!otherClip)
            return false;
        otherClip->getSequence().addNote(65, te::BeatPosition{}, te::BeatDuration::fromBeats(3), 100, 0, nullptr);
        otherClip = nullptr;
        gui.edit->restartPlayback();
        gui.edit->dispatchPendingUpdatesSynchronously();
        gui.settings.setValue("countInEnabled", false);
        auto& transport = gui.edit->getTransport();
        transport.setLoopRange({te::TimePosition{}, te::TimePosition::fromSeconds(0.5)});
        transport.looping = true;
        for (int retry = 0; retry < 2000 && gui.soundFontLoadsPending(); ++retry)
        {
            render(1);
            pump(2);
        }
        if (!check(!gui.soundFontLoadsPending(), "live patches ready for loop playback"))
            return false;
        press(*meter, {8, 8}, true);
        gui.play();
        click("sf-sustain");
        std::vector<float> playing;
        render(40, &playing);
        pump();
        if (!check(meter->reading[0].peak > -60 && meter->reading[1].peak > -60,
                   "R03 MIDI clip drives both displayed meters"))
            return false;
        const bool clipped = meter->reading[0].overload || meter->reading[1].overload;
        gui.stop();
        render(10);
        std::vector<float> stopped;
        render(20, &stopped);
        press(*meter, {8, 8}, true);
        if (!check(clipped && !meter->reading[0].overload && !meter->reading[1].overload,
                   "R03 overload latches and clears by meter click"))
            return false;
        gui.play();
        std::vector<float> replay;
        render(40, &replay);
        if (!check(energy(playing) > 0.0001 && energy(stopped) < 0.000001 && energy(replay) > 0.0001,
                   "R05 held note and sustain stop; replay is audible"))
            return false;
        render(20);
        if (!check(other->soundFontDisplay->peak[0].exchange(0.0f) > 0.000001f,
                   "CB3 unrelated track is sounding before the switch"))
            return false;
        unrelated = other->soundFontDisplay;
        if (!selectProgram(81) || !selectProgram(82) || !selectProgram(80))
            return false;
        track->soundFontDisplay->peak[0].exchange(0.0f, std::memory_order_relaxed);
        render(16);
        const bool heldVoice = track->soundFontDisplay->peak[0].load(std::memory_order_relaxed) > 0.000001f;
        if (!check(gui.edit->getTransport().isPlaying()
                   && int(track->state.getProperty("simpleDawSoundFontProgram")) == 80 && heldVoice,
                   "CB3 newest patch activates during looped playback and held notes continue"))
            return false;
        std::fprintf(stderr, "CB3 unrelated track silence: %d/%d blocks\n", unrelatedSilent, unrelatedBlocks);
        if (!check(unrelatedBlocks > 0 && unrelatedSilent == 0,
                   "CB3 unrelated track stays audible between loop boundaries during switch"))
            return false;
        unrelated.reset();
        render(220);
        pump();
        if (!check(transport.isPlaying() && transport.getPosition().inSeconds() < 0.52,
                   "CB3 loop wraps after switching"))
            return false;
        auto* categories = dynamic_cast<ju::ComboBox*>(control("sf-category"));
        const auto generation = track->soundFontDisplay->request.load();
        if (!categories)
            return false;
        categories->setSelectedId(2, ju::sendNotificationSync);
        if (!check(track->soundFontDisplay->request.load() == generation, "R08 category browse queues no sample load"))
            return false;
        gui.stop();
        click("sf-close");
        if (!check(gui.soundFontPanel == nullptr, "R07 X closes the docked editor"))
            return false;
        gui.openSoundFontEditor(*track);
        if (!waitForFontEditor(gui))
            return false;
        auto* reopened = gui.soundFontPanel->getViewedComponent();
        auto* reopenedCategories = dynamic_cast<ju::ComboBox*>(reopened->findChildWithID("sf-category"));
        auto* reopenedPrograms = dynamic_cast<ju::ComboBox*>(reopened->findChildWithID("sf-program"));
        if (!check(reopenedCategories && reopenedCategories->getSelectedId() == 2
            && reopenedPrograms && reopenedPrograms->getText().endsWith("(0/80)")
            && track->soundFontDisplay->request.load() == generation,
            "R08 reopen retains category and instrument without loading"))
            return false;
        gui.openSoundFontEditor(*other);
        if (!waitForFontEditor(gui))
            return false;
        auto* secondCategory = dynamic_cast<ju::ComboBox*>(
            gui.soundFontPanel->getViewedComponent()->findChildWithID("sf-category"));
        if (!check(secondCategory && secondCategory->getSelectedId() == 1, "R08 another track defaults to All"))
            return false;
        secondCategory->setSelectedId(130, ju::sendNotificationSync);
        // Exercise both native sequence generators and the real graph swap.
        // Observe emitted keys downstream of transpose, including retriggers.
        transport.looping = false;
        const auto lifetimeCase = [&](bool secondsBased, int shift, double start) {
            const te::TimeRange range { te::TimePosition::fromSeconds(start), te::TimeDuration::fromSeconds(6) };
            auto edited = te::insertMIDIClip(*track, "Repeated pitch", range);
            auto peer = te::insertMIDIClip(*other, "Held peer", range);
            if (!edited || !peer)
                return false;
            edited->setUsesProxy(secondsBased);
            edited->state.setProperty(midiTransposeProperty, shift, nullptr);
            const auto beat = [](double b) { return te::BeatPosition::fromBeats(b); };
            const auto length = [](double b) { return te::BeatDuration::fromBeats(b); };
            auto& list = edited->getSequence();
            auto* earlier = list.addNote(60, beat(0), length(0.0625), 100, 0, nullptr);
            auto* sounding = list.addNote(60, beat(0.125), length(4), 100, 0, nullptr);
            auto* future = list.addNote(60, beat(6), length(1), 100, 0, nullptr);
            auto* shorten = list.addNote(62, beat(0.125), length(4), 100, 0, nullptr);
            if (!earlier || !sounding || !future || !shorten
                || !list.addNote(64, beat(0.125), length(4), 100, 0, nullptr)
                || !peer->getSequence().addNote(60, beat(0.125), length(4), 100, 0, nullptr))
                return false;

            gui.edit->restartPlayback();
            gui.edit->dispatchPendingUpdatesSynchronously();
            gui.seek(start, false);
            gui.play();
            render(100);
            const auto held = [](te::AudioTrack& source, int keyNumber) {
                return (source.soundFontDisplay->pressed[keyNumber / 64].load()
                        & (uint64_t{1} << (keyNumber % 64))) != 0;
            };
            const auto verify = [&](bool primary, bool second, bool chord, const char* stage) {
                const bool ok = transport.isPlaying() && held(*other, 60)
                    && held(*track, 60 + shift) == primary && held(*track, 62 + shift) == second
                    && held(*track, 64 + shift) == chord;
                if (!ok)
                    std::fprintf(stderr, "C01 %s seconds=%d shift=%d held=%d/%d/%d peer=%d\n",
                        stage, secondsBased, shift, held(*track, 60 + shift), held(*track, 62 + shift),
                        held(*track, 64 + shift), held(*other, 60));
                return ok;
            };
            if (!verify(true, true, true, "initial"))
                return false;
            for (auto* source : {track, other})
                for (auto& bits : source->soundFontDisplay->struck)
                    bits.store(0);
            const auto swapGraph = [&] { transport.ensureContextAllocated(true); };
            const auto handoff = [&](bool primary, bool second, bool chord, const char* stage) {
                swapGraph();
                render(4);
                for (auto* source : {track, other})
                    for (auto& bits : source->soundFontDisplay->struck)
                        if (bits.load() != 0)
                            return check(false, "C01 unexpected retrigger");
                return verify(primary, second, chord, stage);
            };
            future->setStartAndLength(beat(7), length(1), nullptr);
            if (!handoff(true, true, true, "future move"))
                return false;
            future->setStartAndLength(beat(7), length(0.5), nullptr);
            if (!handoff(true, true, true, "future resize"))
                return false;
            list.removeNote(*future, nullptr);
            if (!handoff(true, true, true, "future delete"))
                return false;
            list.removeNote(*earlier, nullptr);
            if (!handoff(true, true, true, "past delete"))
                return false;
            list.removeNote(*sounding, nullptr);
            swapGraph(); // No audio callback between these two replacements.
            if (!handoff(false, true, true, "sounding delete"))
                return false;
            shorten->setStartAndLength(beat(0.125), length(0.0625), nullptr);
            if (!handoff(false, false, true, "shortened behind head"))
                return false;
            edited->removeFromParent();
            if (!handoff(false, false, false, "transposed clip removal"))
                return false;
            gui.stop();
            render(4);
            peer->removeFromParent();
            return true;
        };
        if (!lifetimeCase(true, 12, 4.0) || !lifetimeCase(false, -12, 12.0))
            return false;
        const auto firstID = track->itemID, secondID = other->itemID;
        if (!gui.save())
            return false;
        gui.setProject(te::loadEditFromFile(gui.engine, project), project);
        const auto* firstTrack = gui.trackForID(firstID);
        const auto* secondTrack = gui.trackForID(secondID);
        return check(firstTrack && secondTrack && int(firstTrack->state.getProperty("simpleDawSoundFontCategory")) == 2
            && int(secondTrack->state.getProperty("simpleDawSoundFontCategory")) == 130
            && int(firstTrack->state.getProperty("simpleDawSoundFontProgram")) == 80,
            "R08 independent categories and instrument survive project reopening");
    }

