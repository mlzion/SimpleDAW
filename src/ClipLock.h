// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

namespace clipLock
{
    inline const ju::Identifier property { "simpleDawClipLocked" };

    inline bool locked(const te::Clip& clip)
    {
        return static_cast<bool>(clip.state.getProperty(property, false));
    }

    inline bool takeMember(const te::Clip& clip)
    {
        return clip.state.hasProperty("simpleDawTakeGroup");
    }

    // Only for operations whose write set already includes every alternative.
    template<typename Clips>
    bool unlocked(const Clips& clips)
    {
        return std::none_of(clips.begin(), clips.end(), [](auto* clip) { return locked(*clip); });
    }

    // Check the entire write set before beginning an edit. Linked MIDI sequences
    // must remain identical, even when only one member is protected.
    template<typename Clips>
    bool writable(const Clips& clips)
    {
        return std::none_of(clips.begin(), clips.end(), [](auto* clip) { return locked(*clip) || takeMember(*clip); });
    }
}
