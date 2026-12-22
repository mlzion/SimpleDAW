// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

namespace simpleDaw
{
// Called only by library selectors and the plugin discovery worker.
// A VST3 directory is a single module, never another search root.
template<class Cancel>
juce::Array<juce::File> libraryFiles(const juce::File& root, const juce::String& extension, Cancel cancelled)
{
    juce::Array<juce::File> result;
    if (!root.isDirectory() && !root.existsAsFile())
        return result;
    juce::Array<juce::File> pending { root };
    while (!pending.isEmpty() && !cancelled())
    {
        const auto folder = pending.removeAndReturn(pending.size() - 1);
        if (folder.hasFileExtension("vst3") && folder.exists())
        {
            if (extension == "vst3")
                result.add(folder);
            continue;
        }
        for (const auto& child : folder.findChildFiles(juce::File::findFilesAndDirectories, false))
        {
            if (cancelled())
                return {};
            if (child.hasFileExtension("vst3"))
            {
                if (extension == "vst3")
                    result.add(child);
            }
            else if (child.isDirectory())
            {
                if (!child.isSymbolicLink())
                    pending.add(child);
            }
            else if (child.hasFileExtension(extension))
                result.add(child);
        }
    }
    result.sort();
    return result;
}

inline juce::Array<juce::File> libraryFiles(const juce::File& root, const juce::String& extension)
{
    return libraryFiles(root, extension, [] { return false; });
}
}
