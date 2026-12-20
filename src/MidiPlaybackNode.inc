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
        // The seconds-based MidiNode does not reconcile edits to an existing
        // sequence. Compare note lifetimes on the preparation thread. Velocity
        // and live transpose changes leave already emitted notes with their owner.
        if (clip.hasValidSequence())
            for (auto* note : clip.getSequence().getNotes())
                lifetimes.emplace_back(note->getNoteNumber(), note->getStartBeat().inBeats(),
                                       note->getLengthBeats().inBeats());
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
            if (previous->pending.load(std::memory_order_acquire))
                removed = previous->removed;
            if (previous->lifetimes != lifetimes)
            {
                // Compare multisets so an insertion or a velocity-only edit
                // doesn't cut a held chord. Reconcile only affected pitches.
                auto old = previous->lifetimes;
                auto current = lifetimes;
                std::sort(old.begin(), old.end());
                std::sort(current.begin(), current.end());
                auto next = current.begin();
                for (const auto& note : old)
                {
                    while (next != current.end() && *next < note)
                        ++next;
                    if (next != current.end() && *next == note)
                        ++next;
                    else
                        removed[juce::jlimit(0, 127, std::get<0>(note))] = true;
                }
            }
            pending.store(std::find(removed.begin(), removed.end(), true) != removed.end());
        }
    }

    void process(ProcessContext& context) override
    {
        const auto& inputMidi = input->getProcessedOutput().midi;
        auto& output = context.buffers.midi;
        output.isAllNotesOff = inputMidi.isAllNotesOff;
        if (pending.load(std::memory_order_relaxed))
        {
            notes->releaseRemoved(output, &removed);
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
    std::vector<std::tuple<int, double, double>> lifetimes;

    simpleDaw::MidiPlaybackNotes::PitchMask removed {};
    std::atomic<bool> pending { false };

    struct Notes final : Emitted, simpleDaw::MidiPlaybackNotes
    {
        MPESourceID source {};
        void release(MidiMessageArray& output) override { releaseRemoved(output, nullptr); }

        void releaseRemoved(MidiMessageArray& output, const PitchMask* pitches)
        {
            simpleDaw::MidiPlaybackNotes::release([&](juce::MidiMessage off) {
                output.addMidiMessage(std::move(off), source);
            }, pitches);
        }
    };
    std::shared_ptr<Notes> notes = std::make_shared<Notes>();
};
