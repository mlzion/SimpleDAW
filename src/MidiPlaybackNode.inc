// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

class SimpleDawMidiPlaybackNode final : public graph::Node, public SimpleDawMidiSource
{
public:
    SimpleDawMidiPlaybackNode(std::unique_ptr<graph::Node> source, const MidiClip& clip)
        : input(std::move(source)), settings(clip.simpleDawPlaybackSettings),
          track(clip.getTrack() ? clip.getTrack()->itemID : EditItemID{}),
          position(clip.getPosition()), loop(clip.getLoopRangeBeats()), muted(clip.isMuted()),
          channel(clip.getMidiChannel().getChannelNumber())
    {
        // LoopingMidiNode reconciles in beats. Only MidiNode needs a
        // separate lifetime lookup. Build it off the audio thread.
        if (secondsNode)
        {
            const auto& sequence = secondsNode->simpleDawSequence();
            for (int i = 0; i < sequence.getNumEvents(); ++i)
            {
                const auto& message = sequence.getEventPointer(i)->message;
                if (message.isNoteOn())
                    lifetimes.emplace_back(message.getChannel(), message.getNoteNumber(),
                                           message.getTimeStamp(), sequence.getTimeOfMatchingKeyUp(i));
            }
            std::sort(lifetimes.begin(), lifetimes.end());
        }
    }

    std::shared_ptr<Emitted> emittedNotes() const override { return notes; }

    graph::NodeProperties getNodeProperties() override
    {
        auto properties = input->getNodeProperties();
        properties.nodeID = static_cast<size_t>(hash(0x7c3c061u, properties.nodeID));
        return properties;
    }

    std::vector<graph::Node*> getDirectInputNodes() override { return { input.get() }; }
    bool isReadyToProcess() override { return input->hasProcessed(); }

    void prepareToPlay(const graph::PlaybackInitialisationInfo& info) override
    {
        if (auto* previous = graph::findNodeWithIDIfNonZero<SimpleDawMidiPlaybackNode>(
                info.nodeGraphToReplace, getNodeProperties().nodeID);
            previous && previous->settings == settings && previous->track == track
                && previous->position == position && previous->loop == loop && previous->muted == muted
                && previous->channel == channel)
        {
            notes = previous->notes;
            pending.store(secondsNode && (previous->pending.load(std::memory_order_acquire)
                                           || previous->lifetimes != lifetimes));
        }
    }

    void process(ProcessContext& context) override
    {
        const auto& inputMidi = input->getProcessedOutput().midi;
        auto& output = context.buffers.midi;
        output.isAllNotesOff = inputMidi.isAllNotesOff;
        if (pending.load(std::memory_order_relaxed))
        {
            // The old graph may have played more blocks since preparation.
            // JUCE pairs retriggers, so only the last onset before this
            // block can still own a given channel/key. New onsets at the
            // boundary are handled below by the normal retrigger path.
            const double head = (secondsNode->getEditTimeRange().getStart() - position.getStart()).inSeconds();
            notes->releaseIf([&](juce::MidiMessage off) {
                output.addMidiMessage(std::move(off), notes->source);
            }, [&](int chan, int pitch) {
                const auto next = std::lower_bound(lifetimes.begin(), lifetimes.end(),
                    std::tuple { chan, pitch, head, 0.0 });
                if (next == lifetimes.begin())
                    return true;
                const auto& [c, key, start, end] = *std::prev(next);
                return c != chan || key != pitch || start >= head || end <= head;
            });
            pending.store(false, std::memory_order_release);
        }
        const auto values = settings->load(std::memory_order_relaxed);
        const auto transpose = (values >> 8) - 24;
        const auto velocity = values & 255;
        for (auto event : inputMidi)
        {
            const auto sendNoteOff = [&](juce::MidiMessage off) {
                output.addMidiMessage(std::move(off), event.mpeSourceID);
            };
            notes->source = event.mpeSourceID;
            if (notes->map(event, transpose, velocity, sendNoteOff, true))
                output.add(std::move(event));
        }
    }

private:
    std::unique_ptr<graph::Node> input;
    std::shared_ptr<std::atomic<int>> settings;
    const EditItemID track;
    const ClipPosition position;
    const BeatRange loop;
    const bool muted;
    const int channel;
    const MidiNode* const secondsNode = dynamic_cast<const MidiNode*>(input.get());
    std::vector<std::tuple<int, int, double, double>> lifetimes;
    std::atomic<bool> pending { false };

    struct Notes final : Emitted, simpleDaw::MidiPlaybackNotes
    {
        MPESourceID source {};
        void release(MidiMessageArray& output) override
        {
            simpleDaw::MidiPlaybackNotes::release([&](juce::MidiMessage off) {
                output.addMidiMessage(std::move(off), source);
            });
        }
    };
    std::shared_ptr<Notes> notes = std::make_shared<Notes>();
};
