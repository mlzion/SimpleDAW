// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

    bool canGlue(const std::vector<te::Clip*>& clips) const
    {
        if (!canEditClips() || clips.size() < 2 || !clipLock::writable(clips))
            return false;
        auto* track = dynamic_cast<te::AudioTrack*>(clips.front()->getTrack());
        auto* midi = dynamic_cast<te::MidiClip*>(clips.front());
        // Audio glue runs a synchronous offline file render.
        if ((!midi && !editingStopped()) || !destinationAvailable(track, 1) || drumMaster::isLane(*track))
            return false;
        for (auto* clip : clips)
        {
            auto* part = dynamic_cast<te::MidiClip*>(clip);
            if (!ordinaryClip(*clip) || clip->getTrack() != track || missingWave(clip)
                || (part != nullptr) != (midi != nullptr)
                || (part && (!part->hasValidSequence() || part->getMPEMode() != midi->getMPEMode())))
                return false;
        }
        return true;
    }

    // Use mergeMidiClips' list operations on detached copies. Each source needs
    // its own playback mapping before the events share one neutral clip.
    static void appendGlueMidi(te::MidiList& result, te::MidiClip& clip, te::BeatPosition first)
    {
        te::MidiList events;
        events.copyFrom(clip.getSequenceLooped(), nullptr);
        const auto origin = clip.getContentStartBeat();
        const auto offset = clip.getStartBeat() - origin;
        events.trimOutside(te::BeatPosition{} + offset,
                           te::BeatPosition{} + offset + clip.getLengthInBeats(), nullptr);
        events.moveAllBeatPositions(origin - first, nullptr);

        const int shift = ju::jlimit(-24, 24, int(clip.state.getProperty(midiTransposeProperty, 0)));
        const int velocity = ju::jlimit(0, 200, int(clip.state.getProperty(midiVelocityProperty, 100)));
        if (velocity == 0)
            events.removeAllNotes(nullptr);
        for (auto* note : events.getNotes())
        {
            note->setNoteNumber(ju::jlimit(0, 127, note->getNoteNumber() + shift), nullptr);
            note->setVelocity(ju::jlimit(1, 127, (note->getVelocity() * velocity + 50) / 100), nullptr);
        }
        for (auto* event : events.getControllerEvents())
            if (event->getType() == te::MidiControllerEvent::aftertouchType)
                event->setMetadata(ju::jlimit(0, 127, event->getMetadata() + shift), nullptr);
        result.addFrom(events, nullptr);
    }

    bool renderGlue(const std::vector<te::Clip*>& clips, te::TimeRange range, const ju::File& file)
    {
        // Follow Edit::createEditForPreviewingClip to reuse native source and
        // stretch proxies. Only the selected clip states enter this graph.
        auto isolated = te::Edit::createSingleTrackEdit(engine, te::Edit::forRendering);
        isolated->setTempDirectory(edit->getTempDirectory(true));
        isolated->tempoSequence.copyFrom(edit->tempoSequence);
        isolated->pitchSequence.copyFrom(edit->pitchSequence);
        auto* track = te::getAudioTracks(*isolated).getFirst();
        if (!track)
            return false;
        track->pluginList.clear();
        for (auto* item : clips)
        {
            auto& source = *static_cast<te::WaveAudioClip*>(item);
            auto state = source.state.createCopy();
            state.setProperty(te::IDs::source, source.getOriginalFile().getFullPathName(), nullptr);
            auto* copy = dynamic_cast<te::WaveAudioClip*>(track->insertClipWithState(state));
            if (!copy || copy->getPosition() != source.getPosition() || inverted(*copy) != inverted(source))
                return false;
            if (!source.isMuted())
            {
                source.beginRenderingNewProxyIfNeeded();
                const auto playback = source.getPlaybackFile();
                if (!playback.isValid() || !playback.getFile().existsAsFile() || !(copy->getPlaybackFile() == playback))
                    return false;
            }
        }

        ju::WavAudioFormat wave;
        const te::Edit::ScopedRenderStatus rendering(*isolated, true);
        te::Renderer::Parameters options(*isolated);
        options.destFile = file;
        options.audioFormat = &wave;
        options.time = range;
        options.tracksToDo = te::toBitSet(te::getAllTracks(*isolated));
        options.usePlugins = true; // includes the clip polarity stage
        options.useMasterPlugins = false;
        options.trimSilenceAtEnds = false;
        options.shouldNormalise = false;
        options.endAllowance = {};
        options.canRenderInMono = false;
        options.checkNodesForAudio = std::any_of(clips.begin(), clips.end(), [](auto* c) { return !c->isMuted(); });
        options.bitDepth = 32;
        if (auto* device = engine.getDeviceManager().deviceManager.getCurrentAudioDevice())
            options.sampleRateForAudio = device->getCurrentSampleRate();
        if (te::Renderer::renderToFile("Glue audio clips", options) != file)
            return false;

        std::unique_ptr<ju::AudioFormatReader> reader(wave.createReaderFor(file.createInputStream().release(), true));
        const auto frames = std::llround(range.getLength().inSeconds() * options.sampleRateForAudio);
        return reader && reader->numChannels == 2 && reader->sampleRate == options.sampleRateForAudio
            && reader->lengthInSamples > 0 && std::abs(reader->lengthInSamples - frames) <= 1
            && te::AudioFile(engine, file).isValid();
    }

    // Validate the entire replacement set, but only compare musical
    // properties of contributors. Original can contain several fragments.
    te::MidiClip* mergeSource(const Alternatives& takes) const
    {
        if (!canChangeTakes(takes))
            return nullptr;
        te::MidiClip* source = nullptr;
        for (const auto& entry : takes)
            for (auto* clip : entry.second)
            {
                auto* midi = dynamic_cast<te::MidiClip*>(clip);
                if (!midi || midi->isLinked() || midi->isGrouped())
                    return nullptr;
                if (takeMuted(*midi))
                    continue;
                if (!midi->hasValidSequence() || (source && (source->getMidiChannel() != midi->getMidiChannel()
                    || source->getMPEMode() != midi->getMPEMode())))
                    return nullptr;
                if (!source)
                    source = midi;
            }
        auto* track = source ? dynamic_cast<te::AudioTrack*>(source->getTrack()) : nullptr;
        return destinationAvailable(track, 1) && !drumMaster::isLane(*track) ? source : nullptr;
    }

    void mergeMidiTakes()
    {
        auto* member = inspectorContext == EditingArea::timeline ? selectedClip() : nullptr;
        if (!member || !midiTake(*member) || !visibleTake(*member) || !canSelectTake())
            return;
        const auto takes = alternativesFor(member);
        if (auto* source = mergeSource(takes))
        {
            std::vector<te::Clip*> members;
            for (const auto& entry : takes)
                members.insert(members.end(), entry.second.begin(), entry.second.end());
            replaceWithGlue(std::move(members), source);
            updateControls();
        }
    }

    void glueClips(const std::vector<te::Clip*>& clips)
    {
        if (canGlue(clips))
            replaceWithGlue(clips, nullptr);
    }

    void replaceWithGlue(std::vector<te::Clip*> clips, te::MidiClip* mergeMember)
    {
        std::stable_sort(clips.begin(), clips.end(), [](auto* a, auto* b) {
            return a->getPosition().getStart() < b->getPosition().getStart();
        });
        auto& track = *static_cast<te::AudioTrack*>(clips.front()->getTrack());
        auto range = clips.front()->getPosition().time;
        for (auto* clip : clips)
            range = { range.getStart(), std::max(range.getEnd(), clip->getPosition().getEnd()) };

        ju::File file;
        te::MidiList events;
        auto* midi = mergeMember ? mergeMember : dynamic_cast<te::MidiClip*>(clips.front());
        if (midi)
        {
            const auto firstBeat = static_cast<te::MidiClip*>(clips.front())->getStartBeat();
            for (auto* clip : clips)
            {
                const bool muted = mergeMember ? takeMuted(*clip) : clip->isMuted();
                if (!muted)
                    appendGlueMidi(events, *static_cast<te::MidiClip*>(clip), firstBeat);
            }
        }
        else
        {
            const auto folder = projectFile.getParentDirectory().getChildFile("Audio");
            if (folder.createDirectory().failed())
                return report("Could not create the project Audio folder");
            file = folder.getChildFile("Glue-" + ju::Uuid().toString() + ".wav");
            // Rendering may pump the message loop. Recheck the live selection
            // and source states before dereferencing the original clip pointers.
            const auto* project = edit.get();
            const auto ids = actionSelection.clips;
            std::vector<ju::ValueTree> snapshots;
            for (auto* clip : clips)
                snapshots.push_back(clip->state.createCopy());
            const auto unchanged = [&] {
                if (edit.get() != project || actionSelection.clips != ids || !canDispatch(UniversalAction::glue))
                    return false;
                const auto live = selectedClips();
                for (size_t i = 0; i < clips.size(); ++i)
                    if (std::find(live.begin(), live.end(), clips[i]) == live.end()
                        || clips[i]->getTrack() != &track || !clips[i]->state.isEquivalentTo(snapshots[i]))
                        return false;
                return true;
            };
            if (!renderGlue(clips, range, file) || !unchanged())
            {
                file.deleteFile();
                return report("Glue could not render the selection. Check source files and wait for audio processing to finish.");
            }
        }

        auto& undo = edit->getUndoManager();
        undo.beginNewTransaction(mergeMember ? "Merge MIDI takes" : "Glue clips");
        te::Clip* replacement = nullptr;
        if (midi)
        {
            ju::String name = "Glue";
            if (mergeMember)
            {
                name = midi->getName();
                const auto suffix = " (" + takeLabel(takeNumber(*midi), overdubTake(*midi)) + ")";
                if (takeNumber(*midi) && name.endsWith(suffix))
                    name = name.dropLastCharacters(suffix.length());
            }
            if (auto joined = te::insertMIDIClip(track, name, range))
            {
                joined->setMidiChannel(midi->getMidiChannel());
                setDrumClipChannel(*joined);
                joined->setMPEMode(midi->getMPEMode());
                joined->getSequence().addFrom(events, &undo);
                replacement = joined.get();
            }
        }
        else if (auto joined = track.insertWaveClip("Glue", file, { range, {} }, false))
        {
            // No import defaults, clone linkage or new de-click envelope.
            joined->setAutoTempo(false);
            joined->setAutoPitch(false);
            joined->setAutoCrossfade(false);
            joined->setFadeIn({});
            joined->setFadeOut({});
            joined->setPosition({ range, {} });
            replacement = joined.get();
        }
        if (!replacement || replacement->getPosition().time != range)
        {
            undo.undoCurrentTransactionOnly();
            undo.beginNewTransaction();
            if (!midi)
                file.deleteFile();
            return report("Could not insert glued clip");
        }
        for (auto* clip : clips)
            clip->removeFromParent();
        actionSelection.setClips({ replacement->itemID });
        undo.beginNewTransaction();
        if (mergeMember)
            edit->markAsChanged();
        edit->restartPlayback();
    }
