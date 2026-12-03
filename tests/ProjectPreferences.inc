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
        const auto project = first.getChildFile("Demo.tracktionedit");
        const auto sameName = second.getChildFile("Demo.tracktionedit");
        const auto copy = second.getChildFile("Copy.tracktionedit");
        const auto sample = first.getChildFile("Shaker_Tight.wav");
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
            if (!gui.openProjectFile(project, true) || !gui.openProjectFile(sameName, true))
                return false;
            ju::PopupMenu file;
            gui.addRecentProjects(file);
            bool distinguished = false;
            for (ju::PopupMenu::MenuItemIterator item(file, false); item.next();)
                if (item.getItem().text == "Demo - First")
                {
                    item.getItem().action();
                    distinguished = gui.projectFile == project;
                    break;
                }
            if (!check(distinguished && gui.recentProjects().getFirst() == project && gui.recentProjects().size() == 6,
                       "direct menu open disambiguates names and promotes paths without duplicates"))
                return false;
            if (!gui.openProjectFile(sameName, false) || !gui.saveProjectAsFile(copy) || !gui.save())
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

            gui.edit->markAsChanged();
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
            gui.settings.setValue(folderSettings[0].key, first.getFullPathName());
            gui.settings.setValue(folderSettings[1].key, second.getFullPathName());
            gui.settings.setValue(folderSettings[3].key, first.getFullPathName());
            gui.settings.saveIfNeeded();
        }
        {
            MainGui restarted(engine, preferences);
            if (!check(restarted.recentProjects().getFirst() == copy
                    && restarted.chooserFolder(DefaultFolder::projects) == first
                    && restarted.chooserFolder(DefaultFolder::audio) == second,
                       "history and independent folders persist"))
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
            if (!check(selectMenuItem(restarted.defaultFoldersMenu(), "Restore Defaults")
                    && restarted.chooserFolder(DefaultFolder::projects) != first
                    && sample.existsAsFile(), "restoring defaults keeps user files"))
                return false;
            ju::PopupMenu file;
            restarted.addRecentProjects(file);
            return check(selectMenuItem(std::move(file), "Clear Recent Projects")
                && restarted.recentProjects().isEmpty() && copy.existsAsFile() && project.existsAsFile(),
                "clearing recent projects leaves project files intact");
        }
    }
