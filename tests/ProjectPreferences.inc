// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

    te::AudioTrack* createManagedFixture(const ju::File& choice)
    {
        if (!openProjectFile(choice, true) || !managedProject() || projectFile != managedProjectFile(choice)
            || !projectFile.existsAsFile())
            return nullptr;
        auto sources = audioRouting::arrangementTracks(*edit);
        sources.removeIf([](auto* track) { return drumMaster::isDrum(*track); });
        return sources.size() == 1 ? sources.getFirst() : nullptr;
    }

    static bool testProjectPreferences(te::Engine& engine)
    {
        auto root = ju::File::getSpecialLocation(ju::File::tempDirectory)
            .getNonexistentChildFile("SimpleDAW-project-preferences", {});
        if (root.createDirectory().failed())
            return false;
        const ju::ScopeGuard cleanup { [&] { root.deleteRecursively(); } };
        const auto preferences = root.getChildFile("gui.settings");
        const auto check = [](bool passed, const char* detail) {
            if (!passed)
                std::fprintf(stderr, "Project preferences: %s\n", detail);
            return passed;
        };
        auto first = root.getChildFile("First");
        auto second = root.getChildFile("Second");
        if (first.createDirectory().failed() || second.createDirectory().failed())
            return false;
        const auto projectChoice = first.getChildFile("Demo.tracktionedit");
        const auto copyChoice = root.getChildFile("Copy With Spaces.tracktionedit");
        const auto project = managedProjectFile(projectChoice);
        const auto copy = managedProjectFile(copyChoice);
        const auto resourceRoot = root.getChildFile("Resources with spaces");
        if (resourceRoot.createDirectory().failed())
            return false;
        ju::PluginDescription fixture;
        fixture.name = "Fixture";
        fixture.pluginFormatName = "VST3";
        fixture.category = "EQ";
        fixture.uniqueId = 123;
        fixture.numInputChannels = fixture.numOutputChannels = 2;
        fixture.fileOrIdentifier = resourceRoot.getChildFile("Plugins/VST3/Fixture.vst3").getFullPathName();
        {
            // Separate classes exported by one bundle must survive the portable cache.
            using Mode = pluginBrowser::Mode;
            ju::KnownPluginList classes;
            classes.addType(fixture);
            auto instrument = fixture;
            instrument.uniqueId = 124;
            instrument.name = "Synth";
            instrument.category = "Instrument|Synth";
            instrument.numInputChannels = instrument.numOutputChannels = 0;
            classes.addType(instrument);
            auto unknown = instrument;
            unknown.uniqueId = 125;
            unknown.category = "";
            classes.addType(unknown);
            auto ambiguous = instrument;
            ambiguous.uniqueId = 126;
            ambiguous.category = "Instrument|Fx";
            classes.addType(ambiguous);
            ju::PropertySet cache;
            pluginBrowser::saveInventory(cache, classes, resourceRoot);
            std::vector<pluginBrowser::Entry> entries;
            ju::StringArray unsupported;
            pluginBrowser::appendInventory(entries, cache, classes, resourceRoot, &unsupported);
            if (!check(entries.size() == 2 && unsupported.size() == 2, "report unknown and conflicting classes"))
                return false;
            for (const auto& item : entries)
            {
                const bool synth = item.description.uniqueId == 124;
                if (!check(item.matches(Mode::instrument, "VST3", "", "", false, true) == synth
                        && item.matches(Mode::effects, "VST3", "", "", false, true) != synth,
                           "VST3 class metadata determines exclusive selector membership"))
                    return false;
            }
        }
        const auto key = pluginBrowser::identity(fixture);
        const auto sample = resourceRoot.getChildFile("Drum Samples/Shaker_Tight.wav");
        te::EditItemID sourceID;
        {
            MainGui creator(engine, preferences);
            auto* source = creator.createManagedFixture(projectChoice);
            if (!check(source && trackType(*source) == TrackType::audio && drumMaster::find(*creator.edit),
                       "New Project creates a typed audio source and Drum Master"))
                return false;
            sourceID = source->itemID;
        }
        {
            MainGui gui(engine, preferences);
            gui.installWindowShortcuts(gui);
            auto& reminder = gui.saveReminder;
            reminder.dismiss();
            if (!check(reminder.scheduled()
                    && !reminder.keyPressed(ju::KeyPress('j', ju::ModifierKeys::noModifiers, 0), &gui)
                    && reminder.keyPressed(ju::KeyPress('j', ju::ModifierKeys::ctrlModifier, 0), &gui)
                    && !reminder.scheduled(), "dismissal retains the interval and disabling cancels it"))
                return false;
            if (!check(gui.openProjectFile(project, false) && gui.managedProject() && gui.projectFile == project,
                       "reopen the initial New Project file before any subsequent save"))
                return false;
            auto* ordinary = gui.trackForID(sourceID);
            if (!check(ordinary && trackType(*ordinary) == TrackType::audio, "persisted audio source"))
                return false;
            const auto media = root.getChildFile("Piano Take.wav");
            if (!writeTestWave(media))
                return false;
            const auto adopted = gui.adoptProjectMedia(media, "Audio");
            if (adopted == ju::File{} || adopted == media || adopted != gui.adoptProjectMedia(media, "Audio"))
                return false;
            if (!insertAudio(*ordinary, adopted)
                || !insertAudio(*ordinary, adopted, te::TimePosition::fromSeconds(1.0)))
                return false;
            if (!gui.save() || !gui.saveProjectAsFile(copyChoice) || !gui.save())
                return false;
            if (!check(!reminder.scheduled(), "the reminder stays disabled across project changes"))
                return false;
            if (!check(gui.projectFile == copy && project.existsAsFile() && adopted.existsAsFile()
                    && copy.getParentDirectory().getChildFile("Audio").getNumberOfChildFiles(ju::File::findFiles) == 1
                    && copy.getParentDirectory().getChildFile("Backups").getNumberOfChildFiles(ju::File::findFiles) == 1
                    && copy.getParentDirectory().getChildFile("Exports").isDirectory()
                    && copy.loadFileAsString().contains("Audio/Piano Take.wav")
                    && !gui.saveProjectAsFile(copyChoice) && gui.projectFile == copy,
                    "Save As copies shared references once and preserves both projects when a destination conflicts"))
                return false;
            const auto last = gui.recentProjects();
            const auto missing = first.getChildFile("disconnected");
            if (!project.moveFileTo(missing))
                return false;
            if (!check(!gui.openProjectFile(project, false) && gui.recentProjects() == last
                    && gui.projectFile == copy && gui.recentProjects().getFirst() == copy,
                       "failed opens preserve the active project and recent paths"))
                return false;
            if (!missing.moveFileTo(project))
                return false;

            auto* track = te::getAudioTracks(*gui.edit).getFirst();
            if (!track)
                return false;
            auto& undo = gui.edit->getUndoManager();
            undo.beginNewTransaction("Rename track");
            track->setName("Unsaved test");
            if (!check(gui.hasProjectChanges() && undo.undo() && !gui.hasProjectChanges()
                    && undo.redo() && gui.hasProjectChanges(), "Undo restores the saved checkpoint and Redo marks it dirty"))
                return false;
            ju::KnownPluginList inventory;
            inventory.addType(fixture);
            auto duplicate = fixture;
            duplicate.fileOrIdentifier = root.getChildFile("Other/Fixture.vst3").getFullPathName();
            inventory.addType(duplicate);
            gui.settings.setValue(key + "_category", "Mix");
            gui.settings.setValue(key + "_favorite", true);
            gui.settings.setValue(key + "_hidden", true);
            if (!check(pluginBrowser::saveInventory(gui.settings, inventory, resourceRoot) == 1,
                       "one entry per VST3 class across search locations"))
                return false;
            if (!gui.setResourceRoot(resourceRoot))
                return false;
        }
        {
            MainGui restarted(engine, preferences);
            restarted.installWindowShortcuts(restarted);
            if (!check(!restarted.saveReminder.scheduled(), "disabled reminder survives settings reload"))
                return false;
            const auto ir = resourceRoot.getChildFile("Impulse Responses");
            if (!check(ir.deleteFile() && restarted.chooserFolder(DefaultFolder::impulseResponses) == ir
                    && ir.isDirectory(), "Load IR recreates the configured impulse response directory"))
                return false;
            using Mode = pluginBrowser::Mode;
            ju::KnownPluginList empty;
            std::vector<pluginBrowser::Entry> entries;
            pluginBrowser::appendInventory(entries, restarted.settings, empty, second);
            if (entries.size() != 1)
                return false;
            auto& entry = entries.front();
            entry.restore(restarted.settings);
            if (!check(entry.description.fileOrIdentifier == second.getChildFile("Plugins/VST3/Fixture.vst3").getFullPathName()
                       && entry.matches(Mode::effects, "VST3", "Mix", "FIX", true, true)
                       && !entry.matches(Mode::effects, "All", "Mix", "", false, false)
                       && !entry.matches(Mode::instrument, "All", "", "", false, true)
                       && !entry.matches(Mode::management, "LV2", "Mix", "", false, true)
                       && !entry.matches(Mode::effects, "VST3", "EQ", "", false, true),
                       "portable inventory and independent organization filters survive restart"))
                return false;
            if (!check(restarted.recentProjects().getFirst() == copy
                    && restarted.chooserFolder(DefaultFolder::projects) == resourceRoot.getChildFile("Projects")
                    && restarted.chooserFolder(DefaultFolder::audio) == resourceRoot.getChildFile("Projects")
                    && resourceRoot.getChildFile("Drum Patterns").isDirectory()
                    && resourceRoot.getChildFile("Impulse Responses").isDirectory()
                    && resourceRoot.getChildFile("Plugins/VST3").isDirectory()
                    && resourceRoot.getChildFile("Plugins/LV2").isDirectory()
                    && resourceRoot.getChildFile("Plugins/JSFX").isDirectory()
                    && resourceRoot.getChildFile("Presets").isDirectory(),
                       "history and the resource root persist"))
                return false;

            const auto nested = sample.getParentDirectory().getChildFile("Kit/Extras").getChildFile(sample.getFileName());
            const auto bundle = sample.getParentDirectory().getChildFile("Kit/Module.vst3");
            if (nested.getParentDirectory().createDirectory().failed() || !writeTestWave(sample)
                || !writeTestWave(nested) || bundle.getChildFile("Contents/Inner.vst3").createDirectory().failed())
                return false;
            const auto modules = simpleDaw::libraryFiles(sample.getParentDirectory(), "vst3");
            if (!check(modules.size() == 1 && modules[0] == bundle, "VST3 bundle is a single discovery result"))
                return false;
            const auto available = drumMaster::scanLibrary(restarted.configuredFolder(DefaultFolder::drums));
            if (!check(available.contains(sample) && available.contains(nested)
                    && drumMaster::sampleCategory(sample, sample.getParentDirectory()) == "Drum Samples"
                    && drumMaster::sampleCategory(nested, sample.getParentDirectory()) == "Drum Samples/Kit/Extras"
                    && drumMaster::sampleLibraryReference(sample) == sample.getFullPathName()
                    && !drumMaster::scanLibrary(root.getChildFile("offline")).contains(sample),
                       "library discovers prefixed user WAV files and retains absolute references"))
                return false;

            int nativeCount = 0;
            for (const auto& item : restarted.browser.sampleSource())
            {
                const ju::File file(item.key);
                if (file.isAChildOf(drumMaster::libraryDirectory()))
                {
                    ++nativeCount;
                    if (!check(item.category == "Native Set" && item.name.startsWith("ND_")
                            && item.name == file.getFileName()
                            && drumMaster::bundledSample(item.name.substring(3)) == file
                            && drumMaster::bundledSample(item.name) == file
                            && drumMaster::sampleLibraryReference(file) == "library:" + item.name,
                               "bundled drum names and references survive grouping"))
                        return false;
                }
                else if (!check(item.category != "Native Set", "user folders stay separate"))
                    return false;
            }
            if (!check(nativeCount > 0, "discover the bundled Native Set"))
                return false;

            const auto selectMenuItem = [](ju::PopupMenu menu, const ju::String& text) {
                for (ju::PopupMenu::MenuItemIterator item(menu, false); item.next();)
                    if (item.getItem().text == text && item.getItem().action)
                    {
                        item.getItem().action();
                        return true;
                    }
                return false;
            };
            const auto otherRoot = root.getChildFile("Other Resources");
            if (!otherRoot.createDirectory().wasOk()
                || !otherRoot.getChildFile("Projects").replaceWithText("occupied"))
                return false;
            if (!check(!restarted.setResourceRoot(otherRoot) && restarted.resourceRoot() == resourceRoot,
                       "a conflicting child directory leaves the configured root in place"))
                return false;
            const auto offline = root.getChildFile("Offline");
            if (!resourceRoot.moveFileTo(offline)
                || !check(restarted.chooserFolder(DefaultFolder::projects) == ju::File{}
                    && restarted.chooserFolder(DefaultFolder::impulseResponses) == ju::File{}
                    && restarted.resourceRoot() == resourceRoot && !resourceRoot.exists(),
                    "an unavailable resource root does not fall back or recreate the location")
                || !offline.moveFileTo(resourceRoot)
                || !check(restarted.chooserFolder(DefaultFolder::drums) == sample.getParentDirectory()
                    && sample.existsAsFile(), "retry finds restored resource storage"))
                return false;
            ju::PopupMenu file;
            restarted.addRecentProjects(file);
            return check(selectMenuItem(std::move(file), "Clear Recent Projects")
                && restarted.recentProjects().isEmpty() && copy.existsAsFile() && project.existsAsFile(),
                "clearing recent projects leaves project files intact");
        }
    }
