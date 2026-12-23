// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#if JUCE_LINUX
#include <sys/stat.h>
#endif

namespace simpleDaw
{
struct SoundFontStamp
{
    juce::File file;
    juce::Time modified, metadataChanged;
    juce::int64 bytes = -1;
    juce::uint64 identifier = 0;
#if JUCE_LINUX
    long modifiedNs = 0, changedNs = 0;
    juce::uint64 device = 0;
#endif

    static SoundFontStamp read(const juce::File& file)
    {
#if JUCE_LINUX
        struct stat info {};
        if (::stat(file.getFullPathName().toRawUTF8(), &info) != 0 || !S_ISREG(info.st_mode))
            return { file };
        return { file, juce::Time(info.st_mtim.tv_sec * 1000LL), juce::Time(info.st_ctim.tv_sec * 1000LL),
                 info.st_size, info.st_ino, info.st_mtim.tv_nsec, info.st_ctim.tv_nsec, info.st_dev };
#else
        return file.existsAsFile() ? SoundFontStamp { file, file.getLastModificationTime(),
                                                 file.getCreationTime(), file.getSize(), file.getFileIdentifier() }
                                   : SoundFontStamp { file };
#endif
    }
    bool operator==(const SoundFontStamp&) const = default;
};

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
    if (!file.isAChildOf(root))
        return {};
    return file.getRelativePathFrom(root).replaceCharacter(juce::File::getSeparatorChar(), '/');
}

inline juce::File resolveSoundFontLibrary(const juce::File& root, const juce::String& relative,
                                          const juce::String& original, const juce::String& fingerprint,
                                          const std::function<juce::String(const juce::File&)>& hash = soundFontFingerprint)
{
    const auto matches = [&](const juce::File& file) {
        return file.existsAsFile() && (fingerprint.isEmpty() || hash(file) == fingerprint);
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
