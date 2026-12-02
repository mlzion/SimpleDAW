// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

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
        if (!check(gui.heightButton->getX() == gui.arrangement.getX()
                && gui.heightButton->getWidth() == headerWidth
                && gui.trackCreationButtons.front()->getBounds().getRight() <= gui.trackCreationButtons.back()->getX(),
                   "MAX spans the left Track List and creation buttons are side by side"))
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
        auto* volume = midi->getVolumePlugin();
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
