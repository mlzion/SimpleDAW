# Literal replacements for both pinned frameworks. Count complete replacements
# first because many insertions retain the original anchor inside the result.
function(simpledaw_patch_source path before after)
    set(expected 1)
    if(ARGC GREATER 3)
        set(expected "${ARGV3}")
    endif()
    file(READ "${path}" source)
    string(REPLACE "\r\n" "\n" source "${source}")
    set(rest "${source}")
    foreach(key after before)
        string(LENGTH "${rest}" size)
        string(LENGTH "${${key}}" width)
        string(REPLACE "${${key}}" "" rest "${rest}")
        string(LENGTH "${rest}" remaining)
        math(EXPR ${key}_count "(${size} - ${remaining}) / ${width}")
    endforeach()
    if(after_count EQUAL expected AND before_count EQUAL 0)
        return()
    endif()
    if(NOT before_count EQUAL expected OR NOT after_count EQUAL 0)
        string(SUBSTRING "${before}" 0 100 anchor)
        message(FATAL_ERROR "${CMAKE_CURRENT_LIST_FILE}: ${path}: expected ${expected} original or applied matches, "
            "found ${before_count} original and ${after_count} applied. Check pinned sources. Anchor: ${anchor}")
    endif()
    string(REPLACE "${before}" "${after}" source "${source}")
    file(WRITE "${path}" "${source}")
endfunction()

function(simpledaw_patch_midi file before after)
    simpledaw_patch_source("${tracktion_SOURCE_DIR}/modules/tracktion_engine/${file}" "${before}" "${after}" ${ARGN})
endfunction()

# Keep the arrangement's MIDI sequence in source pitches. Map each emitted note
# after Tracktion has applied clip boundaries, looping, mute and timing.
set(clip_header model/clips/tracktion_MidiClip.h)
set(clip_source model/clips/tracktion_MidiClip.cpp)
set(graph_source playback/graph/tracktion_EditNodeBuilder.cpp)
simpledaw_patch_midi("${clip_header}" [=[    MidiClip() = delete;]=] [=[
    // Shared with playback so graph nodes can read settings even during clip deletion.
    const std::shared_ptr<std::atomic<int>> simpleDawPlaybackSettings =
        std::make_shared<std::atomic<int>> ((24 << 8) | 100);
    void refreshSimpleDawPlaybackSettings();

    MidiClip() = delete;]=])
simpledaw_patch_midi("${clip_source}" [=[    : Clip (v, targetParent, id, Type::midi)
{
    auto um = getUndoManager();]=] [=[    : Clip (v, targetParent, id, Type::midi)
{
    refreshSimpleDawPlaybackSettings();
    auto um = getUndoManager();]=])
simpledaw_patch_midi("${clip_source}" [=[void MidiClip::valueTreePropertyChanged (juce::ValueTree& tree, const juce::Identifier& id)
{
    if (tree == state)
    {
        if (id == IDs::mute)]=] [=[
void MidiClip::refreshSimpleDawPlaybackSettings()
{
    const auto transpose = juce::jlimit (-24, 24, int (state.getProperty ("simpleDawMidiTranspose", 0)));
    const auto velocity = juce::jlimit (0, 200, int (state.getProperty ("simpleDawMidiVelocity", 100)));
    simpleDawPlaybackSettings->store (((transpose + 24) << 8) | velocity, std::memory_order_relaxed);
}

void MidiClip::valueTreePropertyChanged (juce::ValueTree& tree, const juce::Identifier& id)
{
    if (tree == state)
    {
        if (id == juce::Identifier ("simpleDawMidiTranspose") || id == juce::Identifier ("simpleDawMidiVelocity"))
        {
            refreshSimpleDawPlaybackSettings();
            return;
        }
        if (id == IDs::mute)]=])
simpledaw_patch_midi("${graph_source}" [=[#define USE_DYNAMIC_OFFSET_CONTAINER_CLIP 1]=] [=[
#define USE_DYNAMIC_OFFSET_CONTAINER_CLIP 1
#include "MidiPlaybackNotes.h"]=])
simpledaw_patch_midi("${graph_source}" [=[std::unique_ptr<tracktion::graph::Node> createNodeForMidiClip (MidiClip& clip, const TrackMuteState& trackMuteState,]=] [=[
#include "MidiPlaybackNode.inc"

std::unique_ptr<tracktion::graph::Node> createUnmappedNodeForMidiClip (MidiClip& clip, const TrackMuteState& trackMuteState,]=])
simpledaw_patch_midi("${graph_source}" [=[clip.getSequence().exportToPlaybackMidiSequence (clip, timeBase, generateMPE)]=] [=[MidiList::createDefaultPlaybackMidiSequence (clip.getSequence(), clip, timeBase, generateMPE)]=])
simpledaw_patch_midi("${graph_source}" [=[clip.getSequenceLooped().exportToPlaybackMidiSequence (clip, timeBase, generateMPE)]=] [=[MidiList::createDefaultPlaybackMidiSequence (clip.getSequenceLooped(), clip, timeBase, generateMPE)]=])
simpledaw_patch_midi("${graph_source}" [=[return createNodeForMidiClip (*midiClip, trackMuteState, params, role);]=] [=[
return graph::makeNode<SimpleDawMidiPlaybackNode> (
            createUnmappedNodeForMidiClip (*midiClip, trackMuteState, params, role), *midiClip);]=])

# Index the exact seconds-based sequence after native loop expansion,
# timing conversion and JUCE note pairing, before the graph goes live.
simpledaw_patch_midi("playback/graph/tracktion_MidiNode.h" [=[    bool isReadyToProcess() override;]=] [=[
    const juce::MidiMessageSequence& simpleDawSequence() const { return ms.front(); }
    bool isReadyToProcess() override;]=])

# Beat-based playback already reconciles against the notes at the actual
# handoff beat. Carry its pending check over a second graph preparation
# even if the two replacement sequences have identical hashes.
set(loop_node playback/graph/tracktion_LoopingMidiNode.cpp)
simpledaw_patch_midi("${loop_node}" [=[    bool shouldCreateMessagesForTime = false, shouldSendNoteOffsForNotesNoLongerPlaying = false;]=] [=[
    bool shouldCreateMessagesForTime = false;
    std::atomic<bool> shouldSendNoteOffsForNotesNoLongerPlaying { false };]=])
simpledaw_patch_midi("${loop_node}" [=[    size_t getSequencesHash() const]=] [=[
    void inheritPendingNoteCheck (const GeneratorAndNoteList& previous)
    {
        shouldSendNoteOffsForNotesNoLongerPlaying.store (
            previous.shouldSendNoteOffsForNotesNoLongerPlaying.load (std::memory_order_acquire),
            std::memory_order_relaxed);
    }

    size_t getSequencesHash() const]=])
simpledaw_patch_midi("${loop_node}" [=[        lastSequencesHash = oldNode->generatorAndNoteList->getSequencesHash();]=] [=[
        generatorAndNoteList->inheritPendingNoteCheck (*oldNode->generatorAndNoteList);
        lastSequencesHash = oldNode->generatorAndNoteList->getSequencesHash();]=])

# Source-pitch cleanup cannot follow a removed transpose wrapper. Keep the old
# emitted-note state alive on its original track until the first replacement block.
set(combining_header playback/graph/tracktion_CombiningNode.h)
set(combining_source playback/graph/tracktion_CombiningNode.cpp)
simpledaw_patch_midi("${combining_header}" [=[/** An Node that mixes]=] [=[
struct SimpleDawMidiSource
{
    struct Emitted
    {
        virtual ~Emitted() = default;
        virtual void release (MidiMessageArray&) = 0;
    };
    virtual ~SimpleDawMidiSource() = default;
    virtual std::shared_ptr<Emitted> emittedNotes() const = 0;
};

/** An Node that mixes]=])
simpledaw_patch_midi("${combining_header}" [=[    MidiMessageArray noteOffEventsToSend;]=] [=[
    MidiMessageArray noteOffEventsToSend;
    std::vector<std::shared_ptr<SimpleDawMidiSource::Emitted>> retiredSources;
    std::atomic<bool> retiredSourcesReleased { false };]=])
simpledaw_patch_midi("${combining_source}" [=[    pc.buffers.midi.mergeFromAndClear (noteOffEventsToSend);]=] [=[
    if (! retiredSourcesReleased.load (std::memory_order_relaxed))
    {
        for (auto& source : retiredSources)
            source->release (pc.buffers.midi);
        retiredSourcesReleased.store (true, std::memory_order_release);
    }
    pc.buffers.midi.mergeFromAndClear (noteOffEventsToSend);]=])
simpledaw_patch_midi("${combining_source}" [=[    for (auto oldTimedNode : oldCombiningNode.inputs)
    {]=] [=[
    // Preparation can overlap the last old block. Only read immutable
    // ownership here, never the note map being written by the audio thread.
    if (! oldCombiningNode.retiredSourcesReleased.load (std::memory_order_acquire))
        retiredSources = oldCombiningNode.retiredSources;

    std::unordered_set<SimpleDawMidiSource::Emitted*> retained;
    for (auto timedNode : inputs)
        if (auto* source = dynamic_cast<SimpleDawMidiSource*> (timedNode->getNodes().back()))
            retained.insert (source->emittedNotes().get());

    for (auto oldTimedNode : oldCombiningNode.inputs)
    {
        if (auto* source = dynamic_cast<SimpleDawMidiSource*> (oldTimedNode->getNodes().back()))
        {
            auto notes = source->emittedNotes();
            if (retained.count (notes.get()) == 0)
                retiredSources.push_back (std::move (notes));
            continue;
        }]=])
