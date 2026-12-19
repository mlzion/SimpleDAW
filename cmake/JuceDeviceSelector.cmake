# Apply the selector fixes to the pinned JUCE source, including offline source builds.
set(selector "${juce_SOURCE_DIR}/modules/juce_audio_utils/gui/juce_AudioDeviceSelectorComponent.cpp")
simpledaw_patch_source("${selector}" [=[            deviceManager.setMidiInputDeviceEnabled (identifier, ! deviceManager.isMidiInputDeviceEnabled (identifier));]=] [=[
            deviceManager.setMidiInputDeviceEnabled (identifier, ! deviceManager.isMidiInputDeviceEnabled (identifier));
            repaintRow (row); // SimpleDAW selector refresh
]=])
simpledaw_patch_source("${selector}" [=[        deviceManager.setCurrentAudioDeviceType (type->getTypeName(), true);]=] [=[
        type->scanForDevices();
        deviceManager.setCurrentAudioDeviceType (type->getTypeName(), true);
]=])
simpledaw_patch_source("${selector}" [=[            error = setup.manager->setAudioDeviceSetup (config, true);

            updateSelectedInput();
            updateSelectedOutput();
            updateControlPanelButton();
            resized();
        }
        else if (updateSampleRate)]=] [=[            error = setup.manager->setAudioDeviceSetup (config, true);

        }
        else if (updateSampleRate)]=])
simpledaw_patch_source("${selector}" [=[        if (error.isNotEmpty())
            messageBox = AlertWindow::showScopedAsync]=] [=[
        triggerAsyncUpdate();

        if (error.isNotEmpty())
            messageBox = AlertWindow::showScopedAsync]=])
simpledaw_patch_source("${selector}" [=[                setup.manager->setAudioDeviceSetup (config, true);
            }
        }

        static void flipBit]=] [=[
                setup.manager->setAudioDeviceSetup (config, true);
                for (int channel = 0; channel < items.size(); ++channel)
                    repaintRow (channel);
            }
        }

        static void flipBit]=])

# Rebuild controls after the current ComboBox callback has unwound. In
# particular, a rate/buffer refresh must not clear or replace its own callback.
simpledaw_patch_source("${selector}" [=[class AudioDeviceSettingsPanel : public Component,
                                 private ChangeListener]=] [=[
class AudioDeviceSettingsPanel : public Component,
                                 private ChangeListener,
                                 private AsyncUpdater // SimpleDAW deferred device refresh]=])
simpledaw_patch_source("${selector}" [=[    ~AudioDeviceSettingsPanel() override
    {
        setup.manager->removeChangeListener (this);]=] [=[    ~AudioDeviceSettingsPanel() override
    {
        cancelPendingUpdate();
        setup.manager->removeChangeListener (this);]=])
simpledaw_patch_source("${selector}" [=[    void changeListenerCallback (ChangeBroadcaster*) override
    {
        updateAllControls();
    }]=] [=[    void changeListenerCallback (ChangeBroadcaster*) override
    {
        triggerAsyncUpdate();
    }

    void handleAsyncUpdate() override
    {
        updateAllControls();
    }]=])
foreach(dropdown sampleRateDropDown bufferSizeDropDown)
    simpledaw_patch_source("${selector}" "            ${dropdown}->clear();\n            ${dropdown}->onChange = nullptr;"
                                      "            ${dropdown}->clear (dontSendNotification);")
endforeach()
