# Reserve selected VMI ports from the normal musical MIDI device inventory.
set(vmi_device_manager playback/tracktion_DeviceManager)
simpledaw_patch_midi("${vmi_device_manager}.h" [=[    void rescanMidiDeviceList();]=] [=[
    void rescanMidiDeviceList();
    void setSimpleDawRemoteMidiPorts (juce::MidiDeviceInfo input, juce::MidiDeviceInfo output);
    const juce::MidiDeviceInfo& getSimpleDawRemoteMidiInput() const { return simpleDawRemoteMidiInput; }
    const juce::MidiDeviceInfo& getSimpleDawRemoteMidiOutput() const { return simpleDawRemoteMidiOutput; }
]=])
simpledaw_patch_midi("${vmi_device_manager}.h" [=[    void applyNewMidiDeviceList();]=] [=[
    juce::MidiDeviceInfo simpleDawRemoteMidiInput, simpleDawRemoteMidiOutput;
    void applyNewMidiDeviceList();]=])
simpledaw_patch_midi("${vmi_device_manager}.cpp" [=[juce::AudioDeviceManager* gDeviceManager = nullptr; // TODO]=] [=[
#include "VmiMidiPort.h"

juce::AudioDeviceManager* gDeviceManager = nullptr; // TODO]=])
simpledaw_patch_midi("${vmi_device_manager}.cpp" [=[            scanHardwareDevices (sourceEngine);]=] [=[
            scanHardwareDevices (sourceEngine);
            auto& manager = sourceEngine.getDeviceManager();
            midiIns.removeFirstMatchingValue (::simpleDaw::vmi::resolvePort (midiIns, manager.getSimpleDawRemoteMidiInput()));
            midiOuts.removeFirstMatchingValue (::simpleDaw::vmi::resolvePort (midiOuts, manager.getSimpleDawRemoteMidiOutput()));]=])
simpledaw_patch_midi("${vmi_device_manager}.cpp" [=[void DeviceManager::rescanMidiDeviceList()]=] [=[
void DeviceManager::setSimpleDawRemoteMidiPorts (juce::MidiDeviceInfo input, juce::MidiDeviceInfo output)
{
    TRACKTION_ASSERT_MESSAGE_THREAD
    if (simpleDawRemoteMidiInput == input && simpleDawRemoteMidiOutput == output)
        return;

    simpleDawRemoteMidiInput = std::move (input);
    simpleDawRemoteMidiOutput = std::move (output);
    applyNewMidiDeviceList();
}

void DeviceManager::rescanMidiDeviceList()]=])
