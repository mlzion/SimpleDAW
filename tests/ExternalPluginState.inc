// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

    static bool testExternalPluginState(te::Engine& engine)
    {
        using Payload = std::array<uint8_t, 6>;
        struct Processor final : ju::AudioPluginInstance
        {
            Processor(const ju::PluginDescription& info, unsigned instanceNumber)
                : AudioPluginInstance(BusesProperties().withInput("Input", ju::AudioChannelSet::stereo(), true)
                                                       .withOutput("Output", ju::AudioChannelSet::stereo(), true)),
                  description(info), instanceNumber(instanceNumber) {}

            void fillInPluginDescription(ju::PluginDescription& result) const override { result = description; }
            const ju::String getName() const override { return description.name; }
            bool acceptsMidi() const override { return description.isInstrument; }
            bool producesMidi() const override { return false; }
            double getTailLengthSeconds() const override { return 0.0; }
            void prepareToPlay(double, int) override {}
            void releaseResources() override {}
            void processBlock(ju::AudioBuffer<float>&, ju::MidiBuffer&) override {}
            int getNumPrograms() override { return 1; }
            int getCurrentProgram() override { return 0; }
            void setCurrentProgram(int) override {}
            const ju::String getProgramName(int) override { return {}; }
            void changeProgramName(int, const ju::String&) override {}
            bool hasEditor() const override { return false; }
            ju::AudioProcessorEditor* createEditor() override { return nullptr; }
            void getStateInformation(ju::MemoryBlock& out) override { out.replaceAll(payload.data(), payload.size()); }
            void setStateInformation(const void* data, int size) override
            {
                if (size == static_cast<int>(payload.size()))
                {
                    std::memcpy(payload.data(), data, payload.size());
                    ++restoreCount;
                }
            }

            ju::PluginDescription description;
            Payload payload {};
            unsigned instanceNumber, restoreCount = 0;
        };

        const auto check = [](bool condition, const char* message) {
            if (!condition)
                std::fprintf(stderr, "External plugin state regression failed: %s\n", message);
            return condition;
        };
        const auto dir = ju::File::getSpecialLocation(ju::File::tempDirectory)
            .getNonexistentChildFile("SimpleDAW-external-state", {});
        if (dir.createDirectory().failed())
            return false;
        const ju::ScopeGuard cleanup { [&] { dir.deleteRecursively(); } };
        const auto describe = [&](const char* name, int id, bool instrument) {
            ju::PluginDescription info;
            info.name = name;
            info.manufacturerName = "SimpleDAW test";
            info.pluginFormatName = "VST3";
            info.fileOrIdentifier = dir.getChildFile(info.name + ".vst3").getFullPathName();
            info.uniqueId = id;
            info.isInstrument = instrument;
            info.numInputChannels = info.numOutputChannels = 2;
            return info;
        };
        const auto synth = describe("Opaque instrument", 31009, true);
        const auto effect = describe("Opaque effect", 31010, false);
        auto& manager = engine.getPluginManager();
        manager.knownPluginList.addType(synth);
        manager.knownPluginList.addType(effect);
        const auto factory = manager.createPluginInstance;
        unsigned nextInstance = 0;
        manager.createPluginInstance = [&](const auto& info, double rate, int blockSize, ju::String& error)
            -> std::unique_ptr<ju::AudioPluginInstance> {
            if (info.fileOrIdentifier == synth.fileOrIdentifier || info.fileOrIdentifier == effect.fileOrIdentifier)
                return std::make_unique<Processor>(info, ++nextInstance);
            return factory(info, rate, blockSize, error);
        };
        const ju::ScopeGuard restoreFactory { [&] {
            manager.createPluginInstance = factory;
            manager.knownPluginList.removeType(synth);
            manager.knownPluginList.removeType(effect);
        } };

        MainGui gui(engine, dir.getChildFile("fixture.settings"));
        const auto project = dir.getChildFile("state.tracktionedit");
        gui.setProject(te::createEmptyEdit(engine, project), project);
        gui.addTrack(true);
        auto* track = gui.actionTrack();
        if (!check(track && gui.browserDestination(gui.resolveInspectorChannel(), true), "prepare MIDI Inspector"))
            return false;
        const auto trackID = track->itemID;
        auto clip = te::insertMIDIClip(*track, "Keep MIDI",
            {te::TimePosition{}, te::TimePosition::fromSeconds(1)});
        if (!check(clip != nullptr, "insert MIDI fixture"))
            return false;
        clip->getSequence().addNote(63, te::BeatPosition{}, te::BeatDuration::fromBeats(0.5), 91, 0, nullptr);
        const auto clipID = clip->itemID;
        clip = nullptr;

        const auto processor = [](te::Plugin* plugin) {
            return plugin ? dynamic_cast<Processor*>(plugin->getWrappedAudioProcessor()) : nullptr;
        };
        const auto hasPayload = [&](te::Plugin* plugin, const Payload& payload) {
            const auto* instance = processor(plugin);
            return instance && instance->payload == payload;
        };
        // These values are only available through get/setStateInformation.
        const Payload firstState { 0, 0x91, 5, 0x37, 0, 0xff };
        const Payload secondState { 8, 0, 0xff, 0x29, 2, 0x81 };
        const Payload effectState { 0xc4, 0, 7, 0xee, 4, 1 };
        gui.selectTrackInstrument(*track, InstrumentKind::external, &synth);
        auto* original = trackSynth(*track);
        if (!check(processor(original), "assign original VST3 instrument"))
            return false;
        const auto instrumentID = original->itemID;
        const auto instrumentTree = original->state;
        const auto originalInstance = processor(original)->instanceNumber;
        processor(original)->payload = firstState;
        gui.openBrowser(pluginBrowser::Mode::effects);
        gui.applyBrowserEntry({ {}, synth.name, {}, 0, false, synth });
        if (!check(audioInserts(track).empty(), "instrument class rejected in effect slot"))
            return false;
        gui.applyBrowserEntry({ {}, effect.name, {}, 0, false, effect });
        const auto downstreamEffects = audioInserts(track);
        if (!check(downstreamEffects.size() == 1 && processor(downstreamEffects.front()), "add downstream VST3 effect"))
            return false;
        const auto effectID = downstreamEffects.front()->itemID;
        processor(downstreamEffects.front())->payload = effectState;

        // Let Tracktion finish the track and clip sorts queued by fixture setup.
        // Cache retirement pumps messages and would otherwise run them mid-test.
        auto* messages = ju::MessageManager::getInstance();
        const auto setupDispatched = std::make_shared<bool>(false);
        if (!check(ju::MessageManager::callAsync([setupDispatched] { *setupDispatched = true; }),
                   "queue a marker after the fixture's pending setup"))
            return false;
        const auto setupDeadline = ju::Time::getMillisecondCounterHiRes() + 4000.0;
        while (!*setupDispatched && ju::Time::getMillisecondCounterHiRes() < setupDeadline
               && messages->runDispatchLoopUntil(20)) {}
        if (!check(*setupDispatched, "dispatch the fixture's pending setup before testing history"))
            return false;

        const auto retire = [&](te::EditItemID id) {
            auto& edit = *gui.edit;
            edit.getTransport().freePlaybackContext();
            const auto deadline = ju::Time::getMillisecondCounterHiRes() + 4000.0;
            while (edit.getPluginCache().getPluginFor(id) && ju::Time::getMillisecondCounterHiRes() < deadline)
                messages->runDispatchLoopUntil(20);
            return edit.getPluginCache().getPluginFor(id) == nullptr;
        };
        auto& history = gui.edit->getUndoManager();
        gui.selectTrackInstrument(*track, InstrumentKind::fourOsc);
        if (!check(instrumentKind(*track) == InstrumentKind::fourOsc && !instrumentTree.getParent().isValid(),
                   "FA-01 replacement detaches the original instrument"))
            return false;
        ju::MemoryBlock captured;
        if (!check(captured.fromBase64Encoding(instrumentTree[te::IDs::state].toString())
                       && captured == ju::MemoryBlock(firstState.data(), firstState.size()),
                   "FA-01 detached tree contains the exact opaque snapshot"))
            return false;
        if (!check(retire(instrumentID) && !gui.edit->getPluginCache().getPluginFor(instrumentTree),
                   "FA-01 original instrument retires from the cache by ID and tree"))
            return false;
        if (!check(history.getUndoDescription() == "Select track instrument",
                   "FA-01 instrument replacement is the next Undo transaction")
            || !check(history.undo(), "FA-01 Undo replays the instrument replacement transaction"))
            return false;
        auto* restoredSynth = trackSynth(*track);
        const auto* restoredProcessor = processor(restoredSynth);
        if (!check(restoredSynth && restoredSynth->state == instrumentTree && restoredSynth->itemID == instrumentID,
                   "FA-01 Undo reattaches the captured instrument tree"))
            return false;
        if (!check(restoredProcessor && restoredProcessor->instanceNumber != originalInstance
                       && restoredProcessor->restoreCount != 0,
                   "FA-01 Undo reconstructs the processor and calls setStateInformation"))
            return false;
        if (!check(hasPayload(restoredSynth, firstState), "FA-01 reconstructed processor has the exact opaque payload"))
            return false;

        processor(trackSynth(*track))->payload = secondState;
        if (!check(history.redo() && instrumentKind(*track) == InstrumentKind::fourOsc && retire(instrumentID)
                   && history.undo() && hasPayload(trackSynth(*track), secondState),
                   "Redo detachment snapshots the most recent processor state without consuming history"))
            return false;

        gui.selectTrackInstrument(*track, InstrumentKind::none);
        if (!check(!trackSynth(*track) && retire(instrumentID) && history.undo()
                   && hasPayload(trackSynth(*track), secondState), "FA-02 Undo restores retired instrument after None"))
            return false;

        gui.actionSelection.effects = { effectID };
        gui.editInspectorEffect(UniversalAction::copy);
        gui.editInspectorEffect(UniversalAction::paste);
        auto effects = audioInserts(track);
        if (!check(effects.size() == 2 && effects[0]->itemID == effectID && effects[1]->itemID != effectID
                   && hasPayload(effects[0], effectState) && hasPayload(effects[1], effectState)
                   && processor(effects[0]) != processor(effects[1]), "effect Copy/Paste creates an independent full-state instance"))
            return false;
        const auto copyID = effects[1]->itemID;
        processor(effects[1])->payload = firstState;
        toggleEffectBypass(*effects[1]);
        gui.actionSelection.effects = { effectID, copyID };
        gui.editInspectorEffect(UniversalAction::remove);
        if (!check(audioInserts(track).empty() && retire(effectID) && retire(copyID) && history.undo(),
                   "Undo restores a retired group of VST3 effects"))
            return false;
        effects = audioInserts(track);
        if (!check(effects.size() == 2 && effects[0]->itemID == effectID && effects[1]->itemID == copyID
                   && effects[0]->isEnabled() && !effects[1]->isEnabled()
                   && hasPayload(effects[0], effectState) && hasPayload(effects[1], firstState),
                   "group Undo restores full independent state, bypass and order"))
            return false;

        if (!check(gui.save() && !gui.hasProjectChanges(), "save restored VST3 instrument and effect"))
            return false;
        processor(trackSynth(*track))->payload = firstState;
        if (!check(gui.hasProjectChanges() && gui.save(),
                   "detect and save a processor-private change with no parameter notification"))
            return false;
        auto reopened = te::loadEditFromFile(engine, project);
        if (!check(reopened != nullptr, "reopen saved project"))
            return false;
        gui.setProject(std::move(reopened), project);
        track = gui.trackForID(trackID);
        auto* restoredClip = track ? dynamic_cast<te::MidiClip*>(te::findClipForID(*gui.edit, clipID)) : nullptr;
        const auto downstream = gui.edit->getPluginCache().getPluginFor(effectID);
        return check(track && trackSynth(*track) && trackSynth(*track)->itemID == instrumentID
                     && hasPayload(trackSynth(*track), firstState)
                     && restoredClip && restoredClip->getSequence().getNotes().size() == 1
                     && downstream && track->pluginList.contains(downstream.get())
                     && hasPayload(downstream.get(), effectState),
                     "FA-02 save/reopen restores both full payloads and preserves the MIDI clip and downstream effect");
    }
