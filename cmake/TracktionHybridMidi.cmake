set(hybrid_graph playback/graph/tracktion_EditNodeBuilder.cpp)
set(hybrid_header playback/graph/tracktion_MidiInputDeviceNode.h)
set(hybrid_source playback/graph/tracktion_MidiInputDeviceNode.cpp)
simpledaw_patch_midi("model/edit/tracktion_Edit.h" [=[
    juce::ValueTree state { IDs::EDIT };]=] [=[
    // Zero disables live monitoring, max uint64_t uses the armed assignments.
    std::atomic<uint64_t> simpleDawLiveMidiTarget { 0 };
    juce::ValueTree state { IDs::EDIT };]=])
simpledaw_patch_midi("${hybrid_header}" [=[
    void discardRecordings (EditItemID) override;]=] [=[
    void discardRecordings (EditItemID) override;
    bool simpleDawHybridMonitor = false;
    bool simpleDawAssignedArmed = false;]=])
simpledaw_patch_midi("${hybrid_header}" [=[
        uint32_t numIncomingMessages = 0;]=] [=[
        uint32_t numIncomingMessages = 0;
        std::array<std::array<bool, 128>, 16> simpleDawNotes {};
        std::array<bool, 16> simpleDawPedals {};]=])
simpledaw_patch_midi("${hybrid_graph}" [=[
                if ((in->isLivePlayEnabled (track) || in->getInputDevice().isTrackDevice()) && in->getTargets().contains (track.itemID))
                    if (auto node = createLiveInputNodeForDevice (*in, playHeadState, params, track.itemID))
                        nodes.push_back (std::move (node));]=] [=[
            {
                const auto assigned = in->getTargets().contains (track.itemID);
                const bool ordinaryMidi = track.state.getProperty ("simpleDawTrackType").toString() == "MIDI"
                                          && ! bool (track.state.getProperty ("simpleDawDrumMaster", false));
                auto& device = in->getInputDevice();
                auto* midiDevice = dynamic_cast<MidiInputDevice*> (&device);
                const bool hybrid = ordinaryMidi && midiDevice && device.isEnabled()
                                    && (device.getDeviceType() == InputDevice::physicalMidiDevice
                                        || HostedAudioDeviceInterface::isHostedMidiInputDevice (*midiDevice));
                if (! hybrid && (! assigned || (! in->isLivePlayEnabled (track) && ! device.isTrackDevice())))
                    continue;
                if (hybrid)
                {
                    auto node = std::make_unique<MidiInputDeviceNode> (*in, *midiDevice, midiDevice->getMPESourceID(),
                                                               playHeadState, track.itemID);
                    node->simpleDawHybridMonitor = true;
                    node->simpleDawAssignedArmed = assigned && in->isRecordingActive (track.itemID);
                    nodes.push_back (std::move (node));
                }
                else if (auto node = createLiveInputNodeForDevice (*in, playHeadState, params, track.itemID))
                    nodes.push_back (std::move (node));
            }]=])
simpledaw_patch_midi("${hybrid_source}" [=[
    if (! playHeadState.isContiguousWithPreviousBlock())
        createProgramChanges (destMidi);]=] [=[
    const auto target = instance.edit.simpleDawLiveMidiTarget.load (std::memory_order_relaxed);
    const bool monitor = ! simpleDawHybridMonitor || target == targetID.getRawID()
                         || (target == std::numeric_limits<uint64_t>::max() && simpleDawAssignedArmed);
    if (monitor && ! playHeadState.isContiguousWithPreviousBlock())
        createProgramChanges (destMidi);]=])
simpledaw_patch_midi("${hybrid_source}" [=[
        if (auto num = juce::jmin ((size_t) state->numIncomingMessages, state->incomingMessages.size()))]=] [=[
        if (! monitor)
        {
            for (size_t channel = 0; channel < state->simpleDawNotes.size(); ++channel)
            {
                const auto midiChannel = static_cast<int> (channel) + 1;
                auto& pedal = state->simpleDawPedals[channel];
                if (pedal)
                    destMidi.addMidiMessage (juce::MidiMessage::controllerEvent (midiChannel, 64, 0), 0, midiSourceID);
                pedal = false;
                auto& notes = state->simpleDawNotes[channel];
                for (size_t pitch = 0; pitch < notes.size(); ++pitch)
                    if (notes[pitch])
                        destMidi.addMidiMessage (juce::MidiMessage::noteOff (midiChannel, static_cast<int> (pitch)), 0, midiSourceID);
                notes.fill (false);
            }
        }

        if (auto num = monitor ? juce::jmin ((size_t) state->numIncomingMessages, state->incomingMessages.size()) : 0)]=])
simpledaw_patch_midi("${hybrid_source}" [=[
                auto& m = *state->incomingMessages[i];

                destMidi.addMidiMessage]=] [=[
                auto& m = *state->incomingMessages[i];
                if (simpleDawHybridMonitor && m.getChannel() != 0)
                {
                    const auto channel = static_cast<size_t> (m.getChannel() - 1);
                    if (m.isNoteOnOrOff())
                        state->simpleDawNotes[channel][static_cast<size_t> (m.getNoteNumber())] = m.isNoteOn();
                    else if (m.isSustainPedalOn() || m.isSustainPedalOff())
                        state->simpleDawPedals[channel] = m.isSustainPedalOn();
                }

                destMidi.addMidiMessage]=])
