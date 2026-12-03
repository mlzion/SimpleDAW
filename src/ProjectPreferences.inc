// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

    enum class DefaultFolder { projects, audio, midi, drums, soundFonts, vst3, exports };
    struct FolderSetting { DefaultFolder kind; const char* key; const char* label; };

    static constexpr std::array folderSettings {
        FolderSetting { DefaultFolder::projects, "folderProjects", "Projects" },
        FolderSetting { DefaultFolder::audio, "folderAudioImports", "Audio imports" },
        FolderSetting { DefaultFolder::midi, "folderMidiImports", "MIDI imports" },
        FolderSetting { DefaultFolder::drums, "folderDrumSamples", "Drum Samples" },
        FolderSetting { DefaultFolder::soundFonts, "folderSoundFonts", "SoundFonts" },
        FolderSetting { DefaultFolder::vst3, "folderVst3", "VST3 additional search location" },
        FolderSetting { DefaultFolder::exports, "folderExports", "Exports" }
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

    ju::File configuredFolder(DefaultFolder folder) const
    {
        const auto path = settings.getValue(folderSettings[static_cast<size_t>(folder)].key);
        if (ju::File::isAbsolutePath(path))
            return ju::File(path);
        const auto documents = ju::File::getSpecialLocation(ju::File::userDocumentsDirectory);
        return folder == DefaultFolder::drums ? documents.getChildFile("SimpleDAW").getChildFile("Drum Samples") : documents;
    }

    ju::File chooserFolder(DefaultFolder folder) const
    {
        auto current = configuredFolder(folder);
        if (current.isDirectory())
            return current;
        return ju::File::getSpecialLocation(ju::File::userDocumentsDirectory);
    }

    ju::PopupMenu defaultFoldersMenu()
    {
        ju::PopupMenu menu;
        for (const auto setting : folderSettings)
            menu.addItem(setting.label, [this, setting] {
                chooseFile(ju::String("Choose folder for ") + setting.label, "*",
                    ju::FileBrowserComponent::openMode | ju::FileBrowserComponent::canSelectDirectories,
                    [this, setting](const ju::File& folder) {
                        if (!folder.isDirectory())
                            return report("Folder is unavailable; previous setting retained");
                        settings.setValue(setting.key, folder.getFullPathName());
                        settings.saveIfNeeded();
                        report(ju::String(setting.label) + ": " + folder.getFullPathName());
                    }, setting.kind);
            });
        menu.addSeparator();
        menu.addItem("Refresh Library", [this] { refreshDrumLibrary(); });
        menu.addItem("Restore Defaults", [this] {
            for (const auto setting : folderSettings)
                settings.removeValue(setting.key);
            settings.saveIfNeeded();
            report("Default folders restored");
        });
        return menu;
    }
