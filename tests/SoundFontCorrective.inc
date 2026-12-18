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
        gui.addTrack(true);
        auto* track = gui.actionTrack();
        if (!track)
            return false;
        gui.addTrack(true);
        auto* other = gui.actionTrack();
        if (!other || other == track)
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
        gui.instrumentEdit.triggerClick();
        pump();
        auto* editor = gui.soundFontPanel ? gui.soundFontPanel->getViewedComponent() : nullptr;
        if (!check(editor && !trackSynth(*track), "R01 SoundFont editor from Instrument section"))
            return false;
        const auto control = [&](const char* id) { return editor->findChildWithID(id); };
        const auto column = [&](std::initializer_list<const char*> ids) {
            const ju::Component* previous = nullptr;
            for (const auto* id : ids)
            {
                const auto* box = control(id);
                if (!box || box->getWidth() <= 0 || !editor->getLocalBounds().contains(box->getBounds())
                    || (previous && (box->getX() != previous->getX() || box->getWidth() != previous->getWidth()
                                     || box->getY() < previous->getBottom())))
                    return false;
                previous = box;
            }
            return true;
        };
        if (!check(gui.getWidth() == 1920 && gui.getHeight() == 1080
                   && editor->getHeight() == simpleDaw::SoundFontEditor::dockHeight
                   && column({"sf-library", "sf-category", "sf-program"})
                   && column({"sf-presets", "sf-favorites"})
                   && control("sf-library")->getRight() < control("sf-presets")->getX(),
                   "R06 1920x1080 dock height and two aligned selector columns"))
            return false;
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
        const auto selectProgram = [&](int number) {
            const auto suffix = "(0/" + ju::String(number) + ")";
            for (int i = 0; i < programs->getNumItems(); ++i)
                if (programs->getItemText(i).endsWith(suffix))
                {
                    programs->setSelectedItemIndex(i, ju::sendNotificationSync);
                    return int(track->state.getProperty("simpleDawSoundFontProgram", -1)) == number;
                }
            return false;
        };
        if (!check(selectProgram(81), "R04 combo selection applies"))
            return false;
        click("sf-next");
        const bool next = int(track->state.getProperty("simpleDawSoundFontProgram")) != 81;
        click("sf-previous");
        if (!check(next && int(track->state.getProperty("simpleDawSoundFontProgram")) == 81,
                   "R04 next and previous apply"))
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
        const auto waitForPatch = [&] {
            const auto& display = *track->soundFontDisplay;
            uint32_t observed = 0;
            for (int retry = 0; retry < 1000; ++retry)
            {
                // The worker prepares the patch and the graph activates it on an
                // audio block. Dispatch pending device and graph work between blocks.
                render(1);
                const auto request = display.request.load(std::memory_order_acquire);
                if (request != observed)
                {
                    observed = request;
                    const auto editorGeneration = [&] {
                        const ju::ScopedLock lock(display.requestLock);
                        return display.editorRequest;
                    }();
                    std::fprintf(stderr, "WF3B display=%p request=%u editor=%u preparations=%u reuses=%u\n",
                                 static_cast<const void*>(&display), request, editorGeneration,
                                 display.patchPreparations.load(), display.runtimeReuses.load());
                }
                if (request != 0 && display.active.load(std::memory_order_acquire) == request)
                {
                    std::fprintf(stderr, "WF3B display=%p activated=%u block=%d\n",
                                 static_cast<const void*>(&display), request, retry + 1);
                    return true;
                }
                if (request != 0 && display.failed.load(std::memory_order_acquire) == request)
                    break;
                pump(2);
            }

            const auto* context = gui.edit->getCurrentPlaybackContext();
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
        if (!waitForPatch())
            return false;
        const auto key = ju::Point<float>{static_cast<float>(keyboard->getWidth()) / 2,
                                          static_cast<float>(keyboard->getHeight() - 8)};
        if (!check(keyboard->reallyContains(key, true), "R06 audition keyboard receives pointer input"))
            return false;
        velocity->setValue(120, ju::sendNotificationSync);
        render(8);
        press(*keyboard, key, true);
        render(28);
        pump();
        if (!check(meter->reading[0].peak > -60 && meter->reading[1].peak > -60,
                   "R03 virtual keyboard drives both displayed meters"))
            return false;
        press(*keyboard, key, false);
        click("sf-adjustments");
        auto* first = dynamic_cast<ju::Slider*>(control("sf-adjustment-0"));
        if (!check(first && first->isVisible() && !keyboard->isVisible() && bend->isVisible()
                   && meter->isVisible(), "R06 interchangeable views with persistent performance controls"))
            return false;

        const auto energy = [](const std::vector<float>& samples) {
            double sum = 0.0;
            for (const auto sample : samples)
                sum += sample * sample;
            return sum;
        };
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

        if (!selectProgram(36) || !waitForPatch())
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
        if (!selectProgram(81) || !selectProgram(82) || !selectProgram(80) || !waitForPatch())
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

