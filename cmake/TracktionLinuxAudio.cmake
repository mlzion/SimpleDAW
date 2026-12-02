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
