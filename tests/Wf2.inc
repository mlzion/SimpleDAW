// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

    static bool testWf2Corrective(te::Engine& engine)
    {
        const auto check = [](bool result, const char* label) {
            if (!result)
                std::fprintf(stderr, "WF2 CB1: %s\n", label);
            return result;
        };
        const ju::TemporaryFile project(".tracktionedit"), settings(".settings"), output(".wav");
        MainGui gui(engine, settings.getFile());
        auto model = te::createEmptyEdit(engine, project.getFile());
        auto* master = drumMaster::provision(*model, true);
        gui.setProject(std::move(model), project.getFile());
        if (!check(master != nullptr, "Drum Master fixture"))
            return false;
        auto* lane = drumMaster::lanes(*master).getFirst();
        gui.addTrack(false);
        auto* audio = gui.actionTrack();
        gui.addTrack(true);
        auto* midi = gui.actionTrack();
        gui.addTrack(true);
        auto* second = gui.actionTrack();
        if (!check(lane && audio && midi && second, "ordinary and drum arrangement rows"))
            return false;

        auto clip = te::insertMIDIClip(*midi, "Synth note", { {}, te::TimePosition::fromSeconds(1) });
        auto secondClip = te::insertMIDIClip(*second, "Second parent", {
            te::TimePosition::fromSeconds(1), te::TimePosition::fromSeconds(2) });
        if (!check(clip && secondClip, "MIDI clip fixtures"))
            return false;
        clip->getSequence().addNote(60, te::BeatPosition::fromBeats(0.25),
            te::BeatDuration::fromBeats(1), 100, 0, nullptr);
        const auto clickHeight = [&] {
            gui.updateControls();
            gui.heightButton->onClick();
        };
        gui.selectTrack(gui.visibleTracks().indexOf(midi));
        const auto snapshot = gui.edit->state.createCopy();
        const auto historyBefore = gui.edit->getUndoManager().getNumActionsInCurrentTransaction();
        const auto position = gui.edit->getTransport().getPosition();
        clickHeight();
        if (!check(gui.heightForTrack(midi) == 76 && gui.heightForTrack(audio) == 44
                && gui.actionTrack() == midi && gui.heightButton->getButtonText() == "MAX"
                && gui.heightButton->getWidth() == gui.trackCreationButtons.back()->getWidth() / 2
                && gui.rowTop(gui.visibleTracks().indexOf(second) + 1)
                    - gui.rowTop(gui.visibleTracks().indexOf(second)) == gui.heightForTrack(second),
                   "single-track MAX, header width and row geometry"))
            return false;
        gui.actionSelection.selectTrack(audio->itemID, true);
        clickHeight();
        if (!check(gui.heightForTrack(midi) == 76 && gui.heightForTrack(audio) == 76
                && gui.heightForTrack(second) == 44 && gui.actionSelection.tracks.size() == 2,
                   "mixed-height track selection normalizes to MAX"))
            return false;
        clickHeight();
        if (!check(gui.heightForTrack(midi) == 44 && gui.heightForTrack(audio) == 44,
                   "all-MAX track selection toggles to MIN"))
            return false;
        gui.actionSelection.setClips({ clip->itemID, secondClip->itemID });
        clickHeight();
        if (!check(gui.heightForTrack(midi) == 76 && gui.heightForTrack(second) == 76
                && gui.heightForTrack(audio) == 44 && gui.actionSelection.clips.size() == 2
                && gui.actionSelection.tracks.empty(), "clip focus resizes all and only parent rows"))
            return false;
        gui.selectTrack(gui.visibleTracks().indexOf(lane));
        if (!check(!gui.heightButton->isEnabled() && gui.heightForTrack(lane) == 44,
                   "drum lane retains fixed MIN and lane-only group disables control"))
            return false;
        gui.actionSelection.setClips({});
        clickHeight();
        if (!check(gui.heightForTrack(audio) == 76 && gui.heightForTrack(master) == 76
                && gui.heightForTrack(lane) == 44, "global MAX includes the Master, keeps lanes at MIN"))
            return false;
        clickHeight();
        if (!check(gui.heightForTrack(master) == 44 && gui.heightForTrack(midi) == 44
                && gui.visibleTracks().contains(lane) && gui.edit->state.isEquivalentTo(snapshot)
                && gui.edit->getUndoManager().getNumActionsInCurrentTransaction() == historyBefore
                && gui.edit->getTransport().getPosition() == position,
                   "global MIN preserves drum visibility, project content, history and transport position"))
            return false;

        gui.selectTrack(gui.visibleTracks().indexOf(midi));
        gui.editInspectorEffect(0);
        if (!check(gui.instrumentChoice.isVisible() && canInsertInstrument(*midi)
                && !canInsertInstrument(*audio) && !canInsertInstrument(*master)
                && gui.browserDestination(true),
                   "instrument destination eligibility"))
            return false;
        gui.selectTrackInstrument(*midi, InstrumentKind::fourOsc);
        auto* instrument = dynamic_cast<te::FourOscPlugin*>(midi->pluginList[0]);
        const auto pluginCount = midi->pluginList.size();
        gui.selectTrackInstrument(*midi, InstrumentKind::fourOsc);
        if (!check(instrument && pluginCount == midi->pluginList.size()
                && !canInsertInstrument(*midi) && gui.browserDestination(true)
                && midi->pluginList.indexOf(audioInserts(midi).front()) > 0,
                   "synth precedes the effect, duplicate is disabled"))
            return false;
        const auto effectID = audioInserts(midi).front()->itemID;
        const auto clipState = clip->state.createCopy();
        auto& history = gui.edit->getUndoManager();
        const auto intact = [&] {
            auto inserts = audioInserts(midi);
            return inserts.size() == 1 && inserts.front()->itemID == effectID
                && midi->getClips().contains(clip.get()) && clip->state.isEquivalentTo(clipState);
        };
        gui.selectTrackInstrument(*midi, InstrumentKind::none);
        if (!check(instrumentKind(*midi) == InstrumentKind::none && intact()
                   && history.undo() && instrumentKind(*midi) == InstrumentKind::fourOsc && intact()
                   && history.redo() && instrumentKind(*midi) == InstrumentKind::none && intact()
                   && history.undo() && instrumentKind(*midi) == InstrumentKind::fourOsc && intact(),
                   "instrument removal history preserves clip and downstream effect"))
            return false;
#if SIMPLEDAW_ENABLE_SOUNDFONT
        gui.selectTrackInstrument(*midi, InstrumentKind::soundFont);
        if (!check(instrumentKind(*midi) == InstrumentKind::soundFont && !trackSynth(*midi) && intact()
                   && history.undo() && instrumentKind(*midi) == InstrumentKind::fourOsc && intact()
                   && history.redo() && instrumentKind(*midi) == InstrumentKind::soundFont && intact()
                   && history.undo() && instrumentKind(*midi) == InstrumentKind::fourOsc && intact(),
                   "instrument replacement history preserves clip and downstream effect"))
            return false;
#endif
        if (!check(exportWave(*gui.edit, output.getFile()), "render built-in MIDI Synth"))
            return false;
        ju::WavAudioFormat format;
        std::unique_ptr<ju::AudioFormatReader> reader(format.createReaderFor(output.getFile().createInputStream().release(), true));
        if (!check(reader && reader->lengthInSamples >= 22050, "read synth render"))
            return false;
        ju::AudioBuffer<float> rendered(2, 22050);
        return check(reader->read(&rendered, 0, 22050, 0, true, true)
            && rendered.getMagnitude(0, 0, 22050) > 0.01f, "MIDI Synth note produces audible output");
    }

    static bool testWf2(te::Engine& engine)
    {
        const ju::TemporaryFile project(".tracktionedit"), settings(".settings");
        MainGui gui(engine, settings.getFile());
        const auto check = [](bool result, const char* label) {
            if (!result)
                std::fprintf(stderr, "WF2: %s\n", label);
            return result;
        };
        const auto menuContains = [&gui](int index, int id) {
            auto menu = gui.getMenuForIndex(index, {});
            for (ju::PopupMenu::MenuItemIterator it(menu, true); it.next();)
                if (it.getItem().itemID == id)
                    return true;
            return false;
        };
        if (!check(gui.getMenuBarNames() == ju::StringArray { "FILE", "EDIT", "INSERT", "SETTINGS", "HELP" }
                && menuContains(3, devices) && menuContains(3, monitoringReport)
                && menuContains(3, enableDrumMasterMenuItem) && menuContains(4, about)
                && menuContains(2, audioTrack) && menuContains(2, midiTrack),
                   "menu consolidation and retained command access"))
            return false;
        auto model = te::createEmptyEdit(engine, project.getFile());
        if (!drumMaster::provision(*model, true))
            return false;
        gui.setProject(std::move(model), project.getFile());
        auto* master = drumMaster::find(*gui.edit);
        const auto lanes = master ? drumMaster::lanes(*master) : ju::Array<te::AudioTrack*>{};
        if (!check(master && !lanes.isEmpty(), "Drum Master fixture"))
            return false;
        gui.selectTrack(gui.visibleTracks().indexOf(lanes.getFirst()));
        static_cast<ju::Button*>(gui.trackCreationButtons[1])->onClick();
        auto* midi = gui.actionTrack();
        if (!check(midi && trackType(*midi) == TrackType::midi
                && gui.trackAt(gui.visibleTracks().indexOf(lanes.getLast()) + 1) == midi
                && gui.actionSelection.clips.empty() && canInsertInstrument(*midi),
                   "MIDI button inserts below complete drum subtree and focuses the new track"))
            return false;

        gui.selectTrack(gui.visibleTracks().indexOf(midi));
        static_cast<ju::Button*>(gui.trackCreationButtons.front())->onClick();
        auto* audio = gui.actionTrack();
        if (!check(audio && gui.visibleTracks().indexOf(audio) == gui.visibleTracks().indexOf(midi) + 1
                && trackType(*audio) == TrackType::audio && !canInsertInstrument(*audio),
                   "Audio button inserts below the selected track"))
            return false;

        auto* clip = te::insertMIDIClip(*midi, "WF2 clip", { te::TimePosition{}, te::TimePosition::fromSeconds(2.0) }).get();
        if (!clip)
            return false;
        gui.actionSelection.setClips({ clip->itemID });
        gui.actionSelection.requestedArea = EditingArea::timeline;
        gui.addTrack(false);
        auto* middle = gui.actionTrack();
        if (!check(middle && gui.visibleTracks().indexOf(middle) == gui.visibleTracks().indexOf(midi) + 1
                && gui.actionSelection.clips.empty(), "clip parent insertion and exclusive focus"))
            return false;
        gui.actionSelection.selectTrack(midi->itemID);
        gui.actionSelection.selectTrack(audio->itemID, true);
        gui.addTrack(false);
        if (!check(gui.visibleTracks().indexOf(gui.actionTrack()) == gui.visibleTracks().indexOf(audio) + 1,
                   "track group chooses its lowest row"))
            return false;
        gui.actionSelection.selectTrack({});
        gui.addTrack(true);
        auto* last = gui.actionTrack();
        if (!check(last == gui.visibleTracks().getLast(), "empty selection inserts at the bottom"))
            return false;
        auto* secondClip = te::insertMIDIClip(*last, "WF2 lowest clip", { te::TimePosition{}, te::TimePosition::fromSeconds(2.0) }).get();
        if (!secondClip)
            return false;
        gui.actionSelection.setClips({ clip->itemID, secondClip->itemID });
        gui.actionSelection.requestedArea = EditingArea::timeline;
        gui.addTrack(false);
        if (!check(gui.visibleTracks().indexOf(gui.actionTrack()) == gui.visibleTracks().indexOf(last) + 1,
                   "cross-track clip groups insert below the lowest parent"))
            return false;
        if (!check(gui.heightButton->getBottom() <= gui.trackCreationButtons.front()->getY()
                && gui.mixerButton->getX() == gui.arrangement.getX() && gui.mixerButton->getWidth() == headerWidth
                && gui.heightButton->getWidth() == gui.trackCreationButtons.back()->getWidth() / 2
                && gui.trackCreationButtons.front()->getBounds().getRight() <= gui.trackCreationButtons.back()->getX(),
                   "MAX sits in the Tracks header and creation buttons are side by side"))
            return false;

        gui.selectTrack(gui.visibleTracks().indexOf(midi));
        if (!check(insertBuiltIn<te::FourOscPlugin>(*midi, true) && !canInsertInstrument(*midi),
                   "existing synth prevents a second instrument"))
            return false;
        const auto reset = [](ParameterSlider& slider, const auto& beforeSecondPress) {
            const auto now = ju::Time::getCurrentTime();
            const auto point = ju::Point<float>(12, 10);
            const auto event = [&](int count, bool down) {
                return ju::MouseEvent(ju::Desktop::getInstance().getMainMouseSource(), point,
                    ju::ModifierKeys(down ? ju::ModifierKeys::leftButtonModifier : 0), 0, 0, 0, 0, 0,
                    &slider, &slider, now, point, now, count, false);
            };
            slider.mouseDown(event(1, true));
            slider.mouseUp(event(1, false));
            if (!beforeSecondPress())
                return false;
            slider.mouseDown(event(2, true));
            slider.mouseUp(event(2, false));
            return true;
        };
        auto* volume = audioRouting::fader(*midi);
        gui.inspectorVolume.setValue(-8, ju::sendNotificationSync);
        if (!check(reset(gui.inspectorVolume, [&] { return std::abs(volume->getVolumeDb() + 8.0f) < 0.01f; })
                && std::abs(volume->getVolumeDb()) < 0.01f, "volume reset applies with no first-click mutation"))
            return false;
        if (!check(gui.save(), "save the reset to the project"))
            return false;
        gui.useHistory(false);
        if (!check(std::abs(volume->getVolumeDb() + 8.0f) < 0.01f, "one Undo restores pre-reset volume after saving"))
            return false;
        gui.useHistory(true);
        if (!check(std::abs(volume->getVolumeDb()) < 0.01f, "Redo restores the reset"))
            return false;
        gui.inspectorPan.setValue(-40, ju::sendNotificationSync);
        if (!check(reset(gui.inspectorPan, [&] { return std::abs(volume->getPan() + 0.4f) < 0.01f; })
                && std::abs(volume->getPan()) < 0.01f, "track pan resets to centre"))
            return false;
        for (auto& slider : gui.inspectorEQ)
        {
            slider.setValue(4, ju::sendNotificationSync);
            if (!check(reset(slider, [&] { return slider.getValue() == 4; }) && slider.getValue() == 0,
                       "EQ gain resets to 0 dB"))
                return false;
        }
        gui.actionSelection.setClips({ clip->itemID });
        gui.actionSelection.requestedArea = EditingArea::timeline;
        gui.updateControls();
        gui.inspectorTranspose.setValue(5, ju::sendNotificationSync);
        gui.inspectorVelocity.setValue(65, ju::sendNotificationSync);
        if (!check(reset(gui.inspectorTranspose, [&] { return int(clip->state[midiTransposeProperty]) == 5; })
                   && reset(gui.inspectorVelocity, [&] { return int(clip->state[midiVelocityProperty]) == 65; })
                   && int(clip->state[midiTransposeProperty]) == 0 && int(clip->state[midiVelocityProperty]) == 100,
                   "MIDI transpose and velocity return to neutral model values"))
            return false;

        gui.selectTrack(gui.visibleTracks().indexOf(midi));
        gui.inspectorPan.setValue(40, ju::sendNotificationSync);
        auto& transport = gui.edit->getTransport();
        transport.play(false);
        gui.updateControls();
        const bool playbackReset = transport.isPlaying()
            && reset(gui.inspectorPan, [&] { return std::abs(volume->getPan() - 0.4f) < 0.01f; })
            && std::abs(volume->getPan()) < 0.01f;
        transport.stop(false, false);
        if (!check(playbackReset, "track pan reset applies during playback"))
            return false;

        gui.editInspectorEffect(0);
        auto effects = audioInserts(midi);
        if (!check(effects.size() == 1 && gui.openEffectsEditor(midi->itemID, effects.front()->itemID),
                   "Inspector Reverb opens its native controls"))
            return false;
        for (const auto& control : gui.effectsEditor.controls)
        {
            auto parameter = effects.front()->getAutomatableParameterByID(control->definition.id);
            const auto defaultValue = parameter->getDefaultValue();
            if (!defaultValue)
                return false;
            const auto range = parameter->getValueRange();
            const auto changed = *defaultValue == range.getStart() ? range.getEnd() : range.getStart();
            control->slider.setValue(control->mapRatio(changed), ju::sendNotificationSync);
            if (!check(reset(control->slider, [&] { return std::abs(parameter->getCurrentExplicitValue() - changed) < 0.001f; })
                    && std::abs(parameter->getCurrentExplicitValue() - *defaultValue) < 0.001f,
                       "Reverb control resets to its Tracktion default"))
                return false;
        }

        const ju::TemporaryFile wave(".wav");
        if (!writeTestWave(wave.getFile()) || !insertAudio(*audio, wave.getFile()))
            return false;
        auto* audioClip = dynamic_cast<te::AudioClipBase*>(audio->getClips().getFirst());
        if (!audioClip)
            return false;
        gui.actionSelection.setClips({ audioClip->itemID });
        gui.actionSelection.requestedArea = EditingArea::timeline;
        gui.updateControls();
        for (auto* slider : { &gui.inspectorGain, &gui.inspectorFadeIn, &gui.inspectorFadeOut })
        {
            const double changed = slider == &gui.inspectorGain ? -4.0 : 0.05;
            slider->setValue(changed, ju::sendNotificationSync);
            if (!check(reset(*slider, [&] { return std::abs(slider->getValue() - changed) < 0.001; }),
                       "audio control leaves model unchanged before reset"))
                return false;
        }
        if (!check(std::abs(audioClip->getGainDB()) < 0.001f && audioClip->getFadeIn().inSeconds() == 0.0
                && audioClip->getFadeOut().inSeconds() == 0.0,
                   "clip gain and both fades reset to zero in the model"))
            return false;

        for (int remaining = maxTracks; remaining > 0 && gui.canAddTrack(); --remaining)
            gui.addTrack(false);
        const auto count = gui.trackCount();
        gui.addTrack(true);
        return check(gui.trackCount() == count && !gui.trackCreationButtons.front()->isEnabled()
                && count == maxTracks + 1 + lanes.size(), "ordinary track limit exempts Drum Master and lanes");
    }
