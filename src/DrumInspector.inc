// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

    void editDrumLanes(bool toggleCollapse)
    {
        auto* track = actionTrack();
        if (!track || !(toggleCollapse ? canEditMetadata() : canChangeGraph()))
            return;
        if (!drumMaster::isMaster(*track))
        {
            if (!toggleCollapse)
                if (auto* sampler = drumMaster::sampler(*track))
                    showDrumLaneControls(*track, *sampler);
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

    void showDrumLaneControls(te::AudioTrack& track, drumMaster::Sampler& sampler)
    {
        using namespace drumMaster;
        auto lane = sampler.state.getChildWithName(laneType);
        ju::PopupMenu menu;
        const auto file = sampler.resolveSample(lane);
        const auto reference = lane[sampleProperty].toString();
        menu.addSectionHeader(reference.isEmpty() ? ju::String("No sample")
            : file.existsAsFile() ? file.getFileName() : "Missing sample: " + reference);
        menu.addItem(1, "GM note: " + (static_cast<int>(lane[noteProperty]) < 0 ? ju::String("Unassigned")
            : lane[noteProperty].toString()), editingStopped());
        menu.addItem(2, "Overlap", editingStopped(), static_cast<bool>(lane[overlapProperty]));
        menu.addItem(4, "Locate WAV");

        const auto userRoot = configuredFolder(DefaultFolder::drums);
        const auto files = scanLibrary(userRoot);
        ju::StringArray categories;
        for (const auto& sample : files)
            categories.addIfNotAlreadyThere(sampleCategory(sample.getFileName()), true);
        categories.sort(true);
        for (const auto& category : categories)
        {
            ju::PopupMenu choices;
            for (int i = 0; i < files.size(); ++i)
                if (sampleCategory(files[i].getFileName()).equalsIgnoreCase(category))
                {
                    const bool bundled = files[i].isAChildOf(libraryDirectory());
                    const auto label = files[i].getRelativePathFrom(bundled ? libraryDirectory()
                        : userRoot) + (bundled ? "" : " (user)");
                    choices.addItem(100 + i, label, true, file == files[i]);
                }
            menu.addSubMenu(category, choices);
        }

        menu.addItem(5, "Refresh Library", editingStopped());
        const int choice = menu.show();
        if (!choice || !canChangeGraph() || !lane.isAChildOf(edit->state)
            || (!editingStopped() && choice < 100 && choice != 4))
            return;
        auto& history = edit->getUndoManager();
        if (choice == 1)
        {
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
            history.beginNewTransaction("Map drum note");
            lane.setProperty(noteProperty, note, &history);
        }
        else if (choice == 2)
            toggleDrumOverlap(lane);
        else if (choice == 4)
        {
            const auto trackID = track.itemID;
            chooseFile("Locate drum sample", "*.wav", ju::FileBrowserComponent::openMode
                    | ju::FileBrowserComponent::canSelectFiles, [this, trackID, lane](const ju::File& selected) mutable {
                auto* current = trackForID(trackID);
                auto* instrument = current ? drumMaster::sampler(*current) : nullptr;
                if (canChangeGraph() && instrument && lane.getParent() == instrument->state)
                {
                    if (!te::AudioFile(engine, selected).isValid())
                        return report("Choose a readable drum sample");
                    const auto adopted = adoptProjectMedia(selected, "Samples");
                    if (adopted == ju::File{} || !canChangeGraph() || !lane.isAChildOf(edit->state))
                        return;
                    auto& undo = edit->getUndoManager();
                    undo.beginNewTransaction("Locate drum sample");
                    lane.setProperty(drumMaster::sampleProperty,
                        te::SourceFileReference::findPathFromFile(*edit, adopted, true), &undo);
                }
            }, DefaultFolder::drums);
        }
        else if (choice == 5)
            refreshDrumLibrary();
        else if (ju::isPositiveAndBelow(choice - 100, files.size()))
        {
            const auto selected = files[choice - 100];
            ju::String reference = sampleLibraryReference(selected);
            if (managedProject() && !selected.isAChildOf(libraryDirectory()))
            {
                const auto adopted = adoptProjectMedia(selected, "Samples");
                if (adopted == ju::File{})
                    return;
                reference = te::SourceFileReference::findPathFromFile(*edit, adopted, true);
            }
            if (!canChangeGraph() || !lane.isAChildOf(edit->state))
                return;
            history.beginNewTransaction("Select drum sample");
            lane.setProperty(sampleProperty, reference, &history);
        }
        updateControls();
    }
