# Keep Tracktion's callback and MIDI setup while letting SimpleDAW decide what
# native audio configuration can be opened on Linux.
simpledaw_patch_midi("utilities/tracktion_EngineBehaviour.h" [=[
    virtual bool autoInitialiseDeviceManager()]=] [=[
    virtual bool initialiseLinuxAudio (juce::AudioDeviceManager&, const juce::XmlElement*) { return false; }

    virtual bool autoInitialiseDeviceManager()]=])

simpledaw_patch_midi("playback/tracktion_DeviceManager.cpp" [=[
            if (audioXml != nullptr)
                error = deviceManager.initialise]=] [=[
            if (engine.getEngineBehaviour().initialiseLinuxAudio (deviceManager, audioXml.get()))
            {
                // The application handled native audio opening or chose safe start.
            }
            else if (audioXml != nullptr)
                error = deviceManager.initialise]=])

# Keep established mono and stereo route names (Tracktion hashes them into
# project route IDs). Linux exposes both forms when both channels are active.
simpledaw_patch_midi("playback/tracktion_DeviceManager.cpp" [=[
            if (canBeStereo && (isInput ? dm.isDeviceInChannelStereo (i)
                                        : dm.isDeviceOutChannelStereo (i)))]=] [=[
           #if JUCE_LINUX
            if (isInput)
            {
                descriptions.emplace_back (channelNames[i], i, -1, isDeviceEnabled (i));

                const auto active = device.getActiveInputChannels();
                if (canBeStereo && i % 2 == 0 && active[i] && active[i + 1])
                    descriptions.emplace_back (mergeTwoNames (channelNames[i], channelNames[i + 1]),
                                               i, i + 1, isDeviceEnabled (i) && isDeviceEnabled (i + 1));
                continue;
            }
           #endif

            if (canBeStereo && (isInput ? dm.isDeviceInChannelStereo (i)
                                        : dm.isDeviceOutChannelStereo (i)))]=])
