// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

namespace simpleDaw
{
inline juce::String soundFontFingerprint(const juce::File& file)
{
    juce::FileInputStream input(file);
    if (!input.openedOk())
        return {};
    const juce::SHA256 hash(input);
    return input.getStatus().wasOk() && input.getPosition() == input.getTotalLength()
        ? hash.toHexString() : juce::String();
}

inline juce::String soundFontRelativePath(const juce::File& file, const juce::File& root)
{
    return file.isAChildOf(root) ? file.getRelativePathFrom(root) : juce::String();
}

inline juce::File resolveSoundFontLibrary(const juce::File& root, const juce::String& relative,
                                          const juce::String& original, const juce::String& fingerprint)
{
    const auto matches = [&](const juce::File& file) {
        return file.existsAsFile() && (fingerprint.isEmpty() || soundFontFingerprint(file) == fingerprint);
    };
    if (root != juce::File() && relative.isNotEmpty() && !juce::File::isAbsolutePath(relative))
    {
        const auto candidate = root.getChildFile(relative);
        if (candidate.isAChildOf(root) && matches(candidate))
            return candidate;
    }
    if (juce::File::isAbsolutePath(original))
    {
        const juce::File candidate(original);
        if (matches(candidate))
            return candidate;
    }
    return {};
}
}
