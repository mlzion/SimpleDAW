// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

    void editDrumLanes(bool toggleCollapse)
    {
        auto* track = actionTrack();
        if (!track || !(toggleCollapse ? canEditMetadata() : canChangeGraph()))
            return;
        if (!drumMaster::isMaster(*track))
        {
            if (!toggleCollapse && drumMaster::sampler(*track))
            {
                sampleTarget = track->itemID;
                openBrowser(pluginBrowser::Mode::samples);
            }
            return;
        }
        auto& master = *track;
        auto& undo = edit->getUndoManager();
        if (!toggleCollapse)
        {
            if (drumMaster::lanes(master).size() >= drumMaster::maxLanes)
                return;
            undo.beginNewTransaction("Add drum lane");
            if (auto* lane = drumMaster::addLane(master, "Drum " + ju::String(drumMaster::lanes(master).size() + 1), drumMaster::nextLaneNote(master)))
            {
                master.state.setProperty(drumMaster::collapsedProperty, false, &undo);
                selectTrack(visibleTracks().indexOf(lane));
                revealTrack(selection);
                edit->restartPlayback();
            }
        }
        else
        {
            const bool collapsed = static_cast<bool>(master.state[drumMaster::collapsedProperty]);
            undo.beginNewTransaction(collapsed ? "Show drum lanes" : "Collapse drum lanes");
            master.state.setProperty(drumMaster::collapsedProperty, !collapsed, &undo);
            edit->markAsChanged();
            selection = visibleTracks().indexOf(&master);
            revealTrack(selection);
        }
        updateControls();
    }

    bool canDuplicateDrumLane(const te::AudioTrack& track) const
    {
        if (!edit || !drumMaster::isLane(track))
            return false;
        auto* master = drumMaster::find(*edit);
        return master && drumMaster::lanes(*master).size() < drumMaster::maxLanes;
    }

    void duplicateDrumLane(te::AudioTrack& track)
    {
        using namespace drumMaster;
        if (!canChangeGraph() || !canDuplicateDrumLane(track) || (!editingStopped() && !liveTrackStructure(track, false)))
            return;
        auto* master = drumMaster::find(*edit);
        auto& history = edit->getUndoManager();
        if (editingStopped())
            track.flushStateToValueTree();
        auto copy = editingStopped() ? track.state.createCopy() : explicitSnapshot(track.state);
        te::EditItemID::remapIDs(copy, nullptr, *edit);
        copy.setProperty(sourceProperty, master->itemID, nullptr);
        const auto base = track.getName() + " Copy";
        auto name = base;
        const auto children = lanes(*master);
        for (int suffix = 2; std::any_of(children.begin(), children.end(), [&](auto* child) {
                 return child->getName().equalsIgnoreCase(name);
             }); ++suffix)
            name = base + " " + ju::String(suffix);
        copy.setProperty(te::IDs::name, name, nullptr);
        const auto id = te::EditItemID::fromID(copy);
        auto parent = track.state.getParent();
        history.beginNewTransaction("Duplicate drum lane");
        parent.addChild(copy, parent.indexOf(track.state) + 1, &history);
        selectTrack(visibleTracks().indexOf(trackForID(id)));
        revealTrack(selection);
        edit->restartPlayback();
    }

    void toggleDrumOverlap(ju::ValueTree lane)
    {
        if (!editingStopped())
            return;
        auto& history = edit->getUndoManager();
        history.beginNewTransaction("Set drum overlap");
        lane.setProperty(drumMaster::overlapProperty, !static_cast<bool>(lane[drumMaster::overlapProperty]), &history);
    }

    void refreshDrumLibrary()
    {
        if (edit && !editingStopped())
            return;
        if (edit)
            for (auto* track : te::getAudioTracks(*edit))
                if (auto* instrument = drumMaster::sampler(*track))
                    instrument->reloadSample();
        const auto folder = configuredFolder(DefaultFolder::drums);
        const auto count = drumMaster::scanLibrary(folder).size();
        report("Drum library: " + ju::String(count) + " WAV files"
            + (folder.isDirectory() ? ju::String{} : " (user folder unavailable; bundled samples retained)"));
        updateControls();
    }

    void auditionLane(te::AudioTrack& track)
    {
        if (!ordinaryTransport())
            return;
        if (auto* instrument = drumMaster::sampler(track))
        {
            if (editingStopped())
                edit->getTransport().ensureContextAllocated();
            instrument->audition();
        }
    }

    te::EditItemID sampleTarget;

    ju::ValueTree sampleLane() const
    {
        auto* track = edit ? trackForID(sampleTarget) : nullptr;
        if (track && drumMaster::isLane(*track))
            if (auto* sampler = drumMaster::sampler(*track))
                return sampler->state.getChildWithName(drumMaster::laneType);
        return {};
    }

    void refreshSampleDestination()
    {
        using namespace drumMaster;
        auto lane = sampleLane();
        const bool ready = lane.isValid() && canChangeGraph();
        auto* track = lane.isValid() ? trackForID(sampleTarget) : nullptr;
        auto title = track ? track->getName() : ju::String("Lane unavailable");
        if (track)
        {
            const auto file = sampler(*track)->resolveSample(lane);
            title += ju::String::fromUTF8(" — ") + (lane[sampleProperty].toString().isEmpty() ? ju::String("No sample") : file.getFileName());
        }
        browser.destination(title, ready);
        browser.note.setButtonText("GM note: " + (static_cast<int>(lane[noteProperty]) < 0
            ? ju::String("Unassigned") : lane[noteProperty].toString()));
        browser.overlap.setButtonText(static_cast<bool>(lane[overlapProperty]) ? "Overlap ON" : "Overlap OFF");
        browser.note.setEnabled(ready && editingStopped());
        browser.overlap.setEnabled(ready && editingStopped());
        browser.locate.setEnabled(ready);
        browser.refreshSamples.setEnabled(editingStopped());
    }

    void configureSampleBrowser()
    {
        using namespace drumMaster;
        browser.sampleSource = [this] {
            std::vector<pluginBrowser::Entry> entries;
            const auto root = configuredFolder(DefaultFolder::drums);
            const auto bundled = libraryDirectory();
            for (const auto& file : scanLibrary(root))
            {
                const bool local = file.isAChildOf(bundled);
                const auto name = file.getRelativePathFrom(local ? bundled : root) + (local ? "" : " (user)");
                entries.push_back({ file.getFullPathName(), name, sampleCategory(file, root) });
            }
            return entries;
        };
        browser.refreshSamples.onClick = [this] {
            refreshDrumLibrary();
            browser.open(pluginBrowser::Mode::samples);
            refreshSampleDestination();
        };
        browser.overlap.onClick = [this] {
            if (auto lane = sampleLane(); lane.isValid())
                toggleDrumOverlap(lane);
            refreshSampleDestination();
        };
        browser.note.onClick = [this] {
            auto lane = sampleLane();
            if (!lane.isValid() || !editingStopped())
                return;
            ju::AlertWindow dialog("GM drum note", "Enter a note from 35 to 81, or -1 to leave the lane unassigned.",
                                   ju::MessageBoxIconType::NoIcon);
            dialog.addTextEditor("note", lane[noteProperty].toString());
            dialog.addButton("Apply", 1);
            dialog.addButton("Cancel", 0, ju::KeyPress(ju::KeyPress::escapeKey));
            if (dialog.runModalLoop() != 1 || !editingStopped() || !lane.isAChildOf(edit->state))
                return;
            const auto text = dialog.getTextEditorContents("note").trim();
            const auto note = text.getIntValue();
            if (text != "-1" && (!text.containsOnly("0123456789") || note < 35 || note > 81))
                return report("Enter a GM drum note from 35 to 81, or -1");
            auto& history = edit->getUndoManager();
            history.beginNewTransaction("Map drum note");
            lane.setProperty(noteProperty, note, &history);
            refreshSampleDestination();
        };
        browser.locate.onClick = [this] {
            const auto lane = sampleLane();
            chooseFile("Locate drum sample", "*.wav", ju::FileBrowserComponent::openMode
                | ju::FileBrowserComponent::canSelectFiles, [this, lane](const ju::File& file) {
                    if (lane == sampleLane())
                        assignDrumSample(file, true);
                }, DefaultFolder::drums);
        };
    }

    void assignDrumSample(const ju::File& selected, bool locate = false)
    {
        using namespace drumMaster;
        auto lane = sampleLane();
        if (!browser.isVisible() || browser.mode != pluginBrowser::Mode::samples
            || !lane.isValid() || !canChangeGraph())
            return;
        if (!selected.existsAsFile() || (locate && !te::AudioFile(engine, selected).isValid()))
            return report("Choose a readable drum sample");
        ju::String reference = sampleLibraryReference(selected);
        if (locate || (managedProject() && !selected.isAChildOf(libraryDirectory())))
        {
            const auto adopted = adoptProjectMedia(selected, "Samples");
            if (adopted == ju::File{})
                return;
            reference = te::SourceFileReference::findPathFromFile(*edit, adopted, true);
        }
        if (!canChangeGraph() || lane != sampleLane() || !browser.isVisible()
            || browser.mode != pluginBrowser::Mode::samples)
            return;
        auto& history = edit->getUndoManager();
        history.beginNewTransaction(locate ? "Locate drum sample" : "Select drum sample");
        lane.setProperty(sampleProperty, reference, &history);
        browser.dismiss();
    }
