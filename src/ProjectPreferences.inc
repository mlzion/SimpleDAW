// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

    enum class DefaultFolder { projects, audio, midi, drums, soundFonts, vst3, exports, resourceRoot };
    static constexpr const char* resourceRootKey = "resourceRoot";
    static constexpr std::array resourceSubdirectories {
        "Projects", "Drum Samples", "Drum Patterns", "SoundFonts", "Impulse Responses", "Presets"
    };
    static constexpr const char* recentProjectsKey = "recentProjects";
    static constexpr int recentProjectsLimit = 6;

    ju::Array<ju::File> recentProjects() const
    {
        ju::Array<ju::File> result;
        if (const auto xml = settings.getXmlValue(recentProjectsKey))
            for (auto* entry : xml->getChildIterator())
            {
                const auto path = entry->getStringAttribute("path");
                if (ju::File::isAbsolutePath(path))
                    result.addIfNotAlreadyThere(ju::File(path));
                if (result.size() == recentProjectsLimit)
                    break;
            }
        return result;
    }

    void rememberProject(const ju::File& file)
    {
        auto files = recentProjects();
        files.removeFirstMatchingValue(file);
        files.insert(0, file);
        ju::XmlElement xml("RECENT_PROJECTS");
        for (int i = 0; i < std::min(files.size(), recentProjectsLimit); ++i)
            xml.createNewChildElement("PROJECT")->setAttribute("path", files[i].getFullPathName());
        settings.setValue(recentProjectsKey, &xml);
        settings.saveIfNeeded();
    }

    void addRecentProjects(ju::PopupMenu& menu)
    {
        const auto files = recentProjects();
        menu.addSeparator();
        if (!files.isEmpty())
            menu.addSectionHeader("Recent Projects");
        for (const auto& file : files)
        {
            auto label = file.getFileNameWithoutExtension();
            const auto sameName = [&file](const ju::File& other) {
                return file.getFileNameWithoutExtension().equalsIgnoreCase(other.getFileNameWithoutExtension());
            };
            if (std::count_if(files.begin(), files.end(), sameName) > 1)
            {
                auto folder = file.getParentDirectory().getFileName();
                const auto sameFolderName = [&](const ju::File& other) {
                    return sameName(other) && other.getParentDirectory().getFileName().equalsIgnoreCase(folder);
                };
                if (folder.isEmpty() || std::count_if(files.begin(), files.end(), sameFolderName) > 1)
                    folder = file.getParentDirectory().getFullPathName();
                label += " - " + folder;
            }
            menu.addItem(label, !edit || editingStopped(), false, [this, file] { openProjectFile(file, false); });
        }
        menu.addItem("Clear Recent Projects", !files.isEmpty(), false, [this] {
            settings.removeValue(recentProjectsKey);
            settings.saveIfNeeded();
        });
    }

    ju::File resourceRoot() const
    {
        const auto path = settings.getValue(resourceRootKey);
        if (ju::File::isAbsolutePath(path))
            return ju::File(path);
        return ju::File::getSpecialLocation(ju::File::userDocumentsDirectory).getChildFile("SimpleDAW");
    }

    static ju::Result prepareResourceDirectories(const ju::File& root)
    {
        if (!root.isDirectory())
            return ju::Result::fail("SimpleDAW resource root is unavailable: " + root.getFullPathName());
        for (auto name : resourceSubdirectories)
        {
            const auto directory = root.getChildFile(name);
            if (const auto result = directory.createDirectory(); result.failed())
                return ju::Result::fail("Could not prepare " + directory.getFullPathName() + " (" + result.getErrorMessage() + ")");
        }
        return ju::Result::ok();
    }

    bool ensureResourceDirectories()
    {
        const auto root = resourceRoot();
        if (!settings.containsKey(resourceRootKey) && !root.isDirectory())
        {
            if (const auto result = root.createDirectory(); result.failed())
            {
                report(result.getErrorMessage());
                return false;
            }
        }
        const auto result = prepareResourceDirectories(root);
        if (result.failed())
            report(result.getErrorMessage() + " — retry or choose another root in Settings.");
        return result.wasOk();
    }

    bool setResourceRoot(const ju::File& root)
    {
        if (const auto result = prepareResourceDirectories(root); result.failed())
        {
            report(result.getErrorMessage());
            return false;
        }
        const auto previous = settings.getValue(resourceRootKey);
        settings.setValue(resourceRootKey, root.getFullPathName());
        if (!settings.saveIfNeeded())
        {
            if (previous.isEmpty())
                settings.removeValue(resourceRootKey);
            else
                settings.setValue(resourceRootKey, previous);
            report("Could not save the resource root preference");
            return false;
        }
        refreshDrumLibrary();
#if SIMPLEDAW_ENABLE_SOUNDFONT
        closeSoundFontEditor();
        if (edit)
        {
            std::atomic_store(&edit->simpleDawSoundFontRoot,
                              std::make_shared<const ju::File>(configuredFolder(DefaultFolder::soundFonts)));
            edit->restartPlayback();
        }
#endif
        return true;
    }

    ju::File configuredFolder(DefaultFolder folder) const
    {
        switch (folder)
        {
            case DefaultFolder::resourceRoot: return resourceRoot();
            case DefaultFolder::drums: return resourceRoot().getChildFile("Drum Samples");
            case DefaultFolder::soundFonts: return resourceRoot().getChildFile("SoundFonts");
            case DefaultFolder::exports:
                if (projectFile != ju::File{})
                    return managedProject() ? projectFile.getParentDirectory().getChildFile("Exports")
                                            : projectFile.getParentDirectory();
                break;
            case DefaultFolder::vst3:
            {
                for (const auto& path : engine.getPluginManager().pluginFormatManager.getFormats())
                    if (path->getName() == "VST3")
                    {
                        const auto directories = path->getDefaultLocationsToSearch();
                        for (int i = 0; i < directories.getNumPaths(); ++i)
                            if (auto directory = directories[i]; directory.isDirectory())
                                return directory;
                    }
                return ju::File::getSpecialLocation(ju::File::userDocumentsDirectory);
            }
            case DefaultFolder::projects:
            case DefaultFolder::audio:
            case DefaultFolder::midi:
                break;
        }
        return resourceRoot().getChildFile("Projects");
    }

    ju::File chooserFolder(DefaultFolder folder)
    {
        if (folder == DefaultFolder::resourceRoot)
        {
            auto start = resourceRoot();
            while (!start.isDirectory() && !start.isRoot())
                start = start.getParentDirectory();
            return start;
        }
        if (folder != DefaultFolder::vst3 && folder != DefaultFolder::exports && !ensureResourceDirectories())
            return {};
        if (folder == DefaultFolder::exports && managedProject())
        {
            const auto result = prepareProjectDirectories(projectFile.getParentDirectory());
            if (result.failed())
            {
                report(result.getErrorMessage());
                return {};
            }
        }
        const auto directory = configuredFolder(folder);
        if (!directory.isDirectory())
        {
            report("Folder is unavailable: " + directory.getFullPathName());
            return {};
        }
        return directory;
    }

    void chooseResourceRoot()
    {
        chooseFile("Choose the SimpleDAW resource root", "*",
            ju::FileBrowserComponent::openMode | ju::FileBrowserComponent::canSelectDirectories,
            [this](const ju::File& folder) { setResourceRoot(folder); }, DefaultFolder::resourceRoot);
    }
