// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

    static bool testMidiGlue(MainGui& gui, te::MidiClip& loop)
    {
        auto& track = *loop.getAudioTrack();
        const auto start = loop.getPosition().getStart();
        const auto second = te::TimeDuration::fromSeconds(1);
        auto tail = te::insertMIDIClip(track, "Tail", { start + second * 4, second });
        if (!tail)
            return false;
        const auto duration = te::BeatDuration::fromBeats(0.25);
        loop.getSequence().addNote(60, {}, duration, 91, 0, nullptr);
        loop.getSequence().addControllerEvent(te::BeatPosition::fromBeats(0.125), 11, 8192, nullptr);
        loop.state.setProperty(midiTransposeProperty, 7, nullptr);
        loop.state.setProperty(midiVelocityProperty, 50, nullptr);
        tail->getSequence().addNote(62, {}, duration, 80, 0, nullptr);
        gui.actionSelection.requestedArea = EditingArea::timeline;
        gui.actionSelection.setClips({ loop.itemID, tail->itemID });
        tail->state.setProperty(clipLock::property, true, nullptr);
        gui.dispatchAction(UniversalAction::glue);
        if (track.getClips().size() != 2 || gui.canDispatch(UniversalAction::glue))
            return false;
        tail->state.removeProperty(clipLock::property, nullptr);
        const auto stride = loop.getLoopLengthBeats();
        const auto tailBeat = tail->getStartBeat() - loop.getStartBeat();
        gui.dispatchAction(UniversalAction::glue);
        auto* joined = dynamic_cast<te::MidiClip*>(gui.selectedClip());
        if (!joined || joined->isLooping() || track.getClips().size() != 1
            || joined->getPosition().getLength() != second * 5)
            return false;
        auto& events = joined->getSequence();
        if (events.getNumNotes() != 4 || events.getNumControllerEvents() != 3)
            return false;
        for (int i = 0; i < 3; ++i)
        {
            auto* note = events.getNote(i);
            auto* cc = events.getControllerEvent(i);
            if (note->getStartBeat() != te::BeatPosition{} + stride * i || note->getLengthBeats() != duration
                || note->getNoteNumber() != 67 || note->getVelocity() != 46
                || cc->getBeatPosition() != te::BeatPosition::fromBeats(0.125) + stride * i
                || cc->getType() != 11 || cc->getControllerValue() != 8192)
                return false;
        }
        const auto id = joined->itemID;
        if (events.getNote(3)->getStartBeat() != te::BeatPosition{} + tailBeat
            || events.getNote(3)->getNoteNumber() != 62 || events.getNote(3)->getVelocity() != 80)
            return false;
        gui.useHistory(false);
        if (track.getClips().size() != 2)
            return false;
        gui.useHistory(true);
        auto* redo = dynamic_cast<te::MidiClip*>(te::findClipForID(*gui.edit, id));
        if (!redo || redo->getSequence().getNumNotes() != 4 || !gui.save())
            return false;
        auto saved = te::loadEditFromFile(gui.engine, gui.projectFile);
        auto* restored = saved ? dynamic_cast<te::MidiClip*>(te::findClipForID(*saved, id)) : nullptr;
        return restored && restored->getSequence().getNumNotes() == 4
            && restored->getSequence().getNumControllerEvents() == 3;
    }

    static bool testAudioGlue(MainGui& gui, const ju::File& source)
    {
        gui.addTrack(false);
        auto* track = gui.actionTrack();
        const auto at = te::TimePosition::fromSeconds<double>;
        const auto add = [&](double t) {
            return track->insertWaveClip("Test", source, { { at(t), at(t + 0.3) }, {} }, false);
        };
        auto a = add(1.0), b = add(1.0), c = add(1.6), muted = add(1.3), other = add(1.3);
        if (!a || !b || !c || !muted || !other || !gui.setClipLoop(*c, true, 2) || !setInverted(*c, true))
            return false;
        b->setGainDB(-6.0206f);
        c->setFadeIn(te::TimeDuration::fromSeconds(0.1));
        c->setFadeInType(te::AudioFadeCurve::linear);
        muted->setMuted(true);
        audioRouting::fader(*track)->setVolumeDb(-40.0f);
        audioRouting::fader(*track)->setPan(1.0f);
        const auto untouched = other->state.createCopy();
        gui.actionSelection.requestedArea = EditingArea::timeline;
        gui.actionSelection.setClips({ a->itemID, b->itemID, c->itemID, muted->itemID });
        gui.dispatchAction(UniversalAction::glue);
        auto* joined = dynamic_cast<te::WaveAudioClip*>(gui.selectedClip());
        if (!joined || track->getClips().size() != 2 || !other->state.isEquivalentTo(untouched)
            || joined->getGainDB() != 0 || inverted(*joined) || joined->getFadeIn() != te::TimeDuration{})
            return false;
        const auto id = joined->itemID;
        const auto file = joined->getOriginalFile();
        if (file.getParentDirectory() != gui.projectFile.getParentDirectory().getChildFile("Audio"))
            return false;
        ju::AudioFormatManager formats;
        formats.registerBasicFormats();
        std::unique_ptr<ju::AudioFormatReader> reader(formats.createReaderFor(file));
        if (!reader || reader->sampleRate != 44100 || reader->lengthInSamples != 52920)
            return false;
        ju::AudioBuffer<float> samples(2, 52920);
        if (!reader->read(&samples, 0, 52920, 0, true, true))
            return false;
        // The fixture is a 0.15 peak sine with a 100-sample period.
        for (int ch = 0; ch < 2; ++ch)
            if (std::abs(samples.getMagnitude(ch, 2000, 8000) - 0.225f) > 0.005f
                || samples.getMagnitude(ch, 14000, 11000) > 0.0001f
                || std::abs(samples.getSample(ch, 26460 + 2225) + 0.075f) > 0.006f
                || std::abs(samples.getSample(ch, 26460 + 6025) + 0.15f) > 0.006f
                || std::abs(samples.getSample(ch, 39690 + 6025) + 0.15f) > 0.006f)
                return false;
        gui.useHistory(false);
        if (track->getClips().size() != 5 || !source.existsAsFile() || !file.existsAsFile())
            return false;
        gui.useHistory(true);
        if (track->getClips().size() != 2 || !gui.save())
            return false;
        auto reopened = te::loadEditFromFile(gui.engine, gui.projectFile);
        auto* restored = reopened ? dynamic_cast<te::WaveAudioClip*>(te::findClipForID(*reopened, id)) : nullptr;
        return restored && restored->getOriginalFile() == file && source.existsAsFile() && file.existsAsFile();
    }

    static bool testTakeMerge(te::Engine& engine, const ju::File& dir)
    {
        const auto project = dir.getChildFile("merge.tracktionedit");
        MainGui gui(engine, dir.getChildFile("merge.settings"));
        gui.setProject(te::createEmptyEdit(engine, project), project);
        gui.addTrack(true);
        auto* track = gui.actionTrack();
        if (!track)
            return false;
        const auto at = te::TimePosition::fromSeconds<double>;
        const te::TimeRange window { at(1), at(4) };
        auto original = te::insertMIDIClip(*track, "Original", window);
        auto pass = te::insertMIDIClip(*track, "Keys (D1)", { at(2), at(3) });
        auto other = te::insertMIDIClip(*track, "Outside", { at(5), at(6) });
        if (!original || !pass || !other)
            return false;
        for (auto* clip : { original.get(), pass.get() })
        {
            const bool recorded = clip == pass.get();
            clip->state.setProperty("simpleDawTakeGroup", "test", nullptr);
            clip->state.setProperty("simpleDawTakeAlternative", recorded ? "pass" : "original", nullptr);
            clip->state.setProperty("simpleDawTakeNumber", recorded ? 1 : 0, nullptr);
            clip->state.setProperty("simpleDawTakeActive", recorded, nullptr);
            clip->state.setProperty("simpleDawTakeOverdub", true, nullptr);
            clip->setMidiChannel(te::MidiChannel(1));
        }
        original->getSequence().addControllerEvent({}, 1, 8192, nullptr);
        pass->getSequence().addNote(62, {}, te::BeatDuration::fromBeats(0.25), 90, 0, nullptr);
        const auto offset = pass->getStartBeat() - original->getStartBeat();
        gui.actionSelection.requestedArea = EditingArea::timeline;
        gui.actionSelection.setClips({ other->itemID, pass->itemID });
        gui.updateControls();
        if (gui.canDispatch(UniversalAction::glue) || gui.canGlue({ other.get(), pass.get() }))
            return false;
        gui.dispatchAction(UniversalAction::glue);
        gui.actionSelection.selectClip(pass->itemID, false);
        gui.updateControls();
        if (track->getClips().size() != 3 || gui.canDispatch(UniversalAction::glue)
            || !gui.mergeTakes.isEnabled() || !gui.muteTake.isVisible() || !gui.soloTake.isVisible())
            return false;
        original->setMidiChannel(te::MidiChannel(2));
        gui.updateControls();
        if (gui.mergeTakes.isEnabled())
            return false;
        original->setMidiChannel(te::MidiChannel(1));
        original->setMPEMode(true);
        gui.updateControls();
        if (gui.mergeTakes.isEnabled())
            return false;
        original->setMPEMode(false);
        original->state.setProperty(clipLock::property, true, nullptr);
        gui.updateControls();
        gui.mergeTakes.onClick();
        if (gui.mergeTakes.isEnabled() || track->getClips().size() != 3)
            return false;
        original->state.removeProperty(clipLock::property, nullptr);
        gui.updateControls();
        gui.muteTake.onClick();
        if (!pass->isMuted() || !gui.muteTake.getToggleState() || !gui.selectMidiMember(*original)
            || gui.muteTake.getToggleState() || !pass->isMuted())
            return false;
        gui.muteTake.onClick();
        if (gui.mergeTakes.isEnabled())
            return false;
        gui.soloTake.onClick();
        if (original->isMuted() || !pass->isMuted() || !gui.soloTake.getToggleState()
            || gui.mergeTakes.isEnabled() || other->isMuted())
            return false;
        gui.soloTake.onClick();
        if (!original->isMuted() || !pass->isMuted() || !gui.selectMidiMember(*pass))
            return false;
        gui.muteTake.onClick();
        if (!gui.selectMidiMember(*original))
            return false;
        gui.soloTake.onClick();
        const auto originalState = original->state.createCopy();
        const auto passState = pass->state.createCopy();
        gui.mergeTakes.onClick();
        auto* joined = dynamic_cast<te::MidiClip*>(gui.selectedClip());
        if (!joined || track->getClips().size() != 2 || clipLock::takeMember(*joined)
            || joined->getName() != "Keys" || joined->getPosition().time != window
            || joined->getSequence().getNumControllerEvents() != 0 || joined->getSequence().getNumNotes() != 1
            || joined->getSequence().getNote(0)->getStartBeat() != te::BeatPosition{} + offset
            || !gui.edit->getUndoManager().undo())
            return false;
        auto* restored = te::findClipForID(*gui.edit, original->itemID);
        auto* sibling = te::findClipForID(*gui.edit, pass->itemID);
        if (!restored || !sibling || !restored->state.isEquivalentTo(originalState)
            || !sibling->state.isEquivalentTo(passState))
            return false;
        gui.actionSelection.selectClip(restored->itemID, false);
        gui.updateControls();
        gui.muteTake.onClick();
        gui.mergeTakes.onClick();
        joined = dynamic_cast<te::MidiClip*>(gui.selectedClip());
        return joined && joined->getSequence().getNumControllerEvents() == 1
            && joined->getSequence().getNumNotes() == 1 && !other->isMuted();
    }
