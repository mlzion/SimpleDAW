set(soundfont_graph playback/graph/tracktion_EditNodeBuilder.cpp)
set(graph_path "${tracktion_SOURCE_DIR}/modules/tracktion_engine/${soundfont_graph}")
file(READ "${graph_path}" graph_text)
if(NOT graph_text MATCHES "#include \"SoundFontLibrary.h\"")
    if(graph_text MATCHES "#include \"SoundFontRenderContext.h\"")
        simpledaw_patch_midi("${soundfont_graph}" [=[#include "SoundFontRenderContext.h"]=] [=[
#include "SoundFontRenderContext.h"
#include <juce_cryptography/juce_cryptography.h>
#include "SoundFontLibrary.h"
#include <thread>]=])
    else()
        simpledaw_patch_midi("${soundfont_graph}" [=[#include "MidiPlaybackNotes.h"]=] [=[
#include "MidiPlaybackNotes.h"
#if SIMPLEDAW_ENABLE_SOUNDFONT
#include "SoundFontRenderContext.h"
#include <juce_cryptography/juce_cryptography.h>
#include "SoundFontLibrary.h"
#include <thread>
#endif]=])
    endif()
endif()
simpledaw_patch_midi("${soundfont_graph}" [=[
std::unique_ptr<tracktion::graph::Node> createNodeForAudioTrack (AudioTrack& at, const CreateNodeParams& params)
{
    CRASH_TRACER]=] [=[
#if SIMPLEDAW_ENABLE_SOUNDFONT
#include "SoundFontGraph.inc"
#endif
std::unique_ptr<tracktion::graph::Node> createNodeForAudioTrack (AudioTrack& at, const CreateNodeParams& params)
{
    CRASH_TRACER]=])
simpledaw_patch_midi("${soundfont_graph}" [=[
    auto liveInputNode = createLiveInputsNode (at, playHeadState, params);]=] [=[
#if SIMPLEDAW_ENABLE_SOUNDFONT
    const bool soundFontTrack = params.includePlugins && at.state.hasProperty ("simpleDawSoundFontFile");
    if (soundFontTrack && ! node)
        node = makeNode<SilentNode> (2);
#endif
    auto liveInputNode = createLiveInputsNode (at, playHeadState, params);]=])
simpledaw_patch_midi("${soundfont_graph}" [=[
    if (! inputTracks.isEmpty())
    {
        auto sumNode = std::make_unique<SummingNode>();

        if (node)
            sumNode->addInput (std::move (node));

        for (auto inputTrack : inputTracks)]=] [=[
#if SIMPLEDAW_ENABLE_SOUNDFONT
    if (soundFontTrack && currentSoundFontGraph)
        node = currentSoundFontGraph->add (at, std::move (node), playHeadState, params.forRendering);
#endif
    if (! inputTracks.isEmpty())
    {
        auto sumNode = std::make_unique<SummingNode>();

        if (node)
            sumNode->addInput (std::move (node));

        for (auto inputTrack : inputTracks)]=])
simpledaw_patch_midi("${soundfont_graph}" [=[
    Edit& edit = epc.edit;
    auto& playHeadState = params.processState.playHeadState;]=] [=[
#if SIMPLEDAW_ENABLE_SOUNDFONT
    SimpleDawSoundFontGraphScope soundFontScope;
#endif
    Edit& edit = epc.edit;
    auto& playHeadState = params.processState.playHeadState;]=])
simpledaw_patch_midi("${soundfont_graph}" [=[
    auto params = originalParams;
    auto& playHeadState = params.processState.playHeadState;]=] [=[
#if SIMPLEDAW_ENABLE_SOUNDFONT
    SimpleDawSoundFontGraphScope soundFontScope;
#endif
    auto params = originalParams;
    auto& playHeadState = params.processState.playHeadState;]=])
simpledaw_patch_midi("model/tracks/tracktion_AudioTrack.h" [=[
    AudioTrack (Edit&, const juce::ValueTree&);]=] [=[
    AudioTrack (Edit&, const juce::ValueTree&);
    struct SoundFontDisplay
    {
        std::array<std::atomic<float>, 2> peak {};
        std::array<std::atomic<uint64_t>, 2> pressed {};
        std::array<std::atomic<uint64_t>, 2> struck {};
        std::array<std::atomic<float>, 7> controls {};
        std::atomic<bool> controlsChanged { false };
        std::atomic<uint32_t> stopGeneration { 0 };
        juce::CriticalSection requestLock;
        juce::File requestedFile;
        juce::String fingerprint;
        int bank = 0, program = 0;
        std::atomic<uint32_t> request { 0 }, active { 0 }, failed { 0 };
    };
    const std::shared_ptr<SoundFontDisplay> soundFontDisplay = std::make_shared<SoundFontDisplay>();]=])
simpledaw_patch_midi("model/edit/tracktion_Edit.h" [=[
    EditPlaybackContext* getCurrentPlaybackContext() const;]=] [=[
    EditPlaybackContext* getCurrentPlaybackContext() const;
    std::shared_ptr<const juce::File> simpleDawSoundFontRoot;]=])

# Graph preparation is already outside this lock. Retire the old graph after
# the swap so a SoundFont worker join or sample reclamation cannot hold it.
set(soundfont_player "${tracktion_SOURCE_DIR}/modules/tracktion_graph/tracktion_graph/tracktion_MultiThreadedNodePlayer.cpp")
file(READ "${soundfont_player}" soundfont_player_text)
set(soundfont_swap_old [=[
    // Then swap the storage under the lock so the old Node isn't being processed whilst it is deleted
    const std::lock_guard<RealTimeSpinLock> lock (preparedNodeMutex);
    preparedNode = std::move (newPreparedNode);]=])
set(soundfont_swap_new [=[
    decltype(preparedNode) retired;
    {
        const std::lock_guard<RealTimeSpinLock> lock (preparedNodeMutex);
        retired = std::exchange (preparedNode, std::move (newPreparedNode));
    }]=])
string(FIND "${soundfont_player_text}" "${soundfont_swap_new}" soundfont_swap_already)
if(soundfont_swap_already EQUAL -1)
    string(FIND "${soundfont_player_text}" "${soundfont_swap_old}" soundfont_swap_anchor)
    if(soundfont_swap_anchor EQUAL -1)
        message(FATAL_ERROR "SoundFont graph retirement requires the pinned Tracktion source")
    endif()
    string(REPLACE "${soundfont_swap_old}" "${soundfont_swap_new}" soundfont_player_text "${soundfont_player_text}")
    file(WRITE "${soundfont_player}" "${soundfont_player_text}")
endif()
