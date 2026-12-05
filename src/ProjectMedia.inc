// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

    static ju::File managedProjectFile(const ju::File& choice)
    {
        return choice.getParentDirectory().getChildFile(choice.getFileNameWithoutExtension())
            .getChildFile(choice.getFileName());
    }

    static ju::Result prepareProjectDirectories(const ju::File& directory)
    {
        if (!directory.isDirectory())
            return ju::Result::fail("Project storage is unavailable: " + directory.getFullPathName());
        for (const auto* name : { "Audio", "Samples", "Backups", "Exports" })
            if (const auto child = directory.getChildFile(name); child.createDirectory().failed())
                return ju::Result::fail("Could not create " + child.getFullPathName());
        return ju::Result::ok();
    }

    static auto fileSystemPath(const ju::File& file)
    {
        return std::filesystem::u8path(file.getFullPathName().toRawUTF8());
    }

    static bool copyWithoutReplacing(const ju::File& source, const ju::File& target)
    {
        std::error_code error;
        return std::filesystem::copy_file(fileSystemPath(source), fileSystemPath(target), error);
    }

    bool reserveProjectFolder(const ju::File& directory)
    {
        std::error_code error;
        if (!std::filesystem::create_directory(fileSystemPath(directory), error))
        {
            report("Could not create a new project folder: " + directory.getFullPathName());
            return false;
        }
        const auto result = prepareProjectDirectories(directory);
        if (result.failed())
        {
            report(result.getErrorMessage());
            return false;
        }
        return true;
    }

    bool managedProject() const
    {
        return edit && static_cast<bool>(edit->state.getProperty(managedProjectProperty, false));
    }

    static ju::File copyProjectMedia(const ju::File& source, const ju::File& directory)
    {
        if (!source.existsAsFile() || !directory.isDirectory())
            return {};
        if (source.getParentDirectory() == directory)
            return source;
        auto target = directory.getChildFile(source.getFileName());
        if (target.existsAsFile() && source.hasIdenticalContentTo(target))
            return target;
        target = target.getNonexistentSibling(true);
        return copyWithoutReplacing(source, target) ? target : ju::File{};
    }

    ju::File adoptProjectMedia(const ju::File& source, const ju::String& subdirectory)
    {
        if (!managedProject())
            return source;
        const auto folder = projectFile.getParentDirectory();
        const auto result = prepareProjectDirectories(folder);
        if (result.failed())
        {
            report(result.getErrorMessage());
            return {};
        }
        const auto adopted = copyProjectMedia(source, folder.getChildFile(subdirectory));
        if (adopted == ju::File{})
            report("Could not copy project media: " + source.getFullPathName());
        return adopted;
    }

    bool copyProjectReferences(ju::ValueTree state, const ju::File& directory)
    {
        std::map<ju::File, ju::File> audio, samples;
        const auto copyReference = [&](ju::ValueTree node, const ju::Identifier& property, bool sample) {
            const auto reference = node.getProperty(property).toString();
            if (reference.isEmpty() || (sample && reference.startsWith("library:")))
                return true;
            const auto source = te::SourceFileReference::findFileFromString(*edit, reference);
            auto& copied = sample ? samples : audio;
            auto it = copied.find(source);
            if (it == copied.end())
            {
                auto target = copyProjectMedia(source, directory.getChildFile(sample ? "Samples" : "Audio"));
                if (target == ju::File{})
                {
                    report("Could not copy " + reference + ". Locate this media in the original project and retry.");
                    return false;
                }
                it = copied.emplace(source, std::move(target)).first;
            }
            auto path = it->second.getRelativePathFrom(directory);
#if JUCE_WINDOWS
            path = path.replaceCharacter('\\', '/');
#endif
            node.setProperty(property, path, nullptr);
            return true;
        };
        const auto visit = [&](const auto& self, ju::ValueTree node) -> bool {
            if ((node.hasType(te::IDs::AUDIOCLIP) || node.hasType(te::IDs::TAKE))
                && !copyReference(node, te::IDs::source, false))
                return false;
            if (node.hasType(drumMaster::laneType) && !copyReference(node, drumMaster::sampleProperty, true))
                return false;
            const auto type = node.getProperty(te::IDs::type).toString();
            if (node.hasType(te::IDs::PLUGIN)
                && (type == americanClean::Insert::xmlTypeName || type == americanClean::BritishPlexi::xmlTypeName))
            {
                const auto id = cabinetIR::selected(node);
                const auto source = cabinetIR::fileFor(*edit, id);
                if (source.existsAsFile())
                {
                    const auto target = directory.getChildFile(id);
                    if (target.getParentDirectory().createDirectory().failed()
                        || (!target.existsAsFile() && !copyWithoutReplacing(source, target)))
                    {
                        report("Could not copy cabinet IR " + node.getProperty(cabinetIR::name).toString());
                        return false;
                    }
                }
            }
            for (auto child : node)
                if (!self(self, child))
                    return false;
            return true;
        };
        return visit(visit, state);
    }
