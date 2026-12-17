// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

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
        const auto secondChoice = second.getChildFile("Demo.tracktionedit");
        const auto copyChoice = root.getChildFile("Copy With Spaces.tracktionedit");
        const auto project = managedProjectFile(projectChoice);
        const auto sameName = managedProjectFile(secondChoice);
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
        const auto key = pluginBrowser::identity(fixture);
        const auto sample = resourceRoot.getChildFile("Drum Samples/Shaker_Tight.wav");
        {
            MainGui gui(engine, preferences);
            for (int i = 0; i < 7; ++i)
                if (!gui.openProjectFile(root.getChildFile("Project " + ju::String(i) + ".tracktionedit"), true))
                    return false;
            if (!check(gui.recentProjects().size() == 6
                    && gui.recentProjects().getFirst().getFileName() == "Project 6.tracktionedit"
                    && gui.recentProjects().getLast().getFileName() == "Project 1.tracktionedit",
                       "six-item limit and access order"))
                return false;
            if (!gui.openProjectFile(projectChoice, true) || !gui.openProjectFile(secondChoice, true))
                return false;
            ju::PopupMenu file;
            gui.addRecentProjects(file);
            bool distinguished = false;
            for (ju::PopupMenu::MenuItemIterator item(file, false); item.next();)
                if (item.getItem().text.startsWith("Demo - ") && item.getItem().text.endsWith(project.getParentDirectory().getFullPathName()))
                {
                    item.getItem().action();
                    distinguished = gui.projectFile == project;
                    break;
                }
            if (!check(distinguished && gui.recentProjects().getFirst() == project && gui.recentProjects().size() == 6,
                       "direct menu open disambiguates names and promotes paths without duplicates"))
                return false;
            if (!gui.openProjectFile(sameName, false))
                return false;
            const auto media = root.getChildFile("Piano Take.wav");
            if (!writeTestWave(media))
                return false;
            const auto adopted = gui.adoptProjectMedia(media, "Audio");
            if (adopted == ju::File{} || adopted == media || adopted != gui.adoptProjectMedia(media, "Audio"))
                return false;
            auto* ordinary = te::getAudioTracks(*gui.edit).getFirst();
            if (!ordinary || drumMaster::isDrum(*ordinary) || !insertAudio(*ordinary, adopted)
                || !insertAudio(*ordinary, adopted, te::TimePosition::fromSeconds(1.0)))
                return false;
            if (!gui.save() || !gui.saveProjectAsFile(copyChoice) || !gui.save())
                return false;
            if (!check(gui.projectFile == copy && sameName.existsAsFile() && adopted.existsAsFile()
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

            auto* track = gui.trackAt(gui.selection);
            if (!track)
                return false;
            auto& undo = gui.edit->getUndoManager();
            undo.beginNewTransaction("Rename track");
            track->setName("Unsaved test");
            if (!check(gui.hasProjectChanges() && undo.undo() && !gui.hasProjectChanges()
                    && undo.redo() && gui.hasProjectChanges(), "Undo restores the saved checkpoint and Redo marks it dirty"))
                return false;
            const auto cancelled = std::make_shared<bool>(false);
            ju::Timer::callAfterDelay(100, [cancelled] {
                if (auto* modal = ju::Component::getCurrentlyModalComponent())
                {
                    *cancelled = true;
                    modal->exitModalState(0);
                }
            });
            if (!check(!gui.openProjectFile(project, false) && *cancelled && gui.projectFile == copy
                    && gui.recentProjects() == last, "cancelling unsaved-project confirmation preserves history"))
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

            if (!writeTestWave(sample))
                return false;
            const auto available = drumMaster::scanLibrary(restarted.configuredFolder(DefaultFolder::drums));
            if (!check(available.contains(sample) && drumMaster::sampleCategory(sample.getFileName()) == "Shaker"
                    && drumMaster::sampleCategory("no-prefix.wav") == "Other"
                    && drumMaster::sampleLibraryReference(sample) == sample.getFullPathName()
                    && !drumMaster::scanLibrary(root.getChildFile("offline")).contains(sample),
                       "library discovers prefixed user WAV files and retains absolute references"))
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
