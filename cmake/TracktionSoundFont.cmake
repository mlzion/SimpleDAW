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
#include "SoundFontLibrary.h"
#include <thread>]=] [=[
#include "SoundFontLibrary.h"
#include <mutex>
#include <thread>]=])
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
file(READ "${tracktion_SOURCE_DIR}/modules/tracktion_engine/model/tracks/tracktion_AudioTrack.h" soundfont_track_header)
if(NOT soundfont_track_header MATCHES "struct SoundFontDisplay")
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
        juce::File requestedFile, verifiedFile;
        juce::Time verifiedTime;
        juce::String fingerprint;
        int bank = 0, program = 0;
        std::atomic<uint32_t> request { 0 }, active { 0 }, failed { 0 };
    };
    const std::shared_ptr<SoundFontDisplay> soundFontDisplay = std::make_shared<SoundFontDisplay>();]=])
endif()
simpledaw_patch_midi("model/edit/tracktion_Edit.h" [=[
    EditPlaybackContext* getCurrentPlaybackContext() const;]=] [=[
    EditPlaybackContext* getCurrentPlaybackContext() const;
    std::shared_ptr<const juce::File> simpleDawSoundFontRoot;]=])

simpledaw_patch_midi("model/tracks/tracktion_AudioTrack.h" [=[
        std::atomic<uint32_t> request { 0 }, active { 0 }, failed { 0 };]=] [=[
        std::atomic<uint32_t> request { 0 }, active { 0 }, failed { 0 };
        std::atomic<unsigned> libraryLoads { 0 }, patchPreparations { 0 }, runtimeReuses { 0 };]=])
simpledaw_patch_midi("model/edit/tracktion_Edit.h" [=[
    std::shared_ptr<const juce::File> simpleDawSoundFontRoot;]=] [=[
    std::shared_ptr<const juce::File> simpleDawSoundFontRoot;
    std::function<void(const juce::String&, double)> simpleDawSoundFontReporter;]=])
simpledaw_patch_midi("model/edit/tracktion_Edit.h" [=[
    std::function<void(const juce::String&, double)> simpleDawSoundFontReporter;]=] [=[
    std::function<void(const juce::String&, double)> simpleDawSoundFontReporter;
    juce::ThreadPool* simpleDawSoundFontWorker = nullptr;
    std::function<juce::String(const juce::File&)> simpleDawSoundFontHash;]=])
simpledaw_patch_midi("model/edit/tracktion_Edit.h" [=[
    std::function<juce::String(const juce::File&)> simpleDawSoundFontHash;]=] [=[
    std::function<juce::String(const juce::File&)> simpleDawSoundFontHash;
    std::function<bool()> simpleDawSoundFontDiagnosticsEnabled;]=])
simpledaw_patch_midi("model/tracks/tracktion_AudioTrack.h" [=[
        std::atomic<unsigned> libraryLoads { 0 }, patchPreparations { 0 }, runtimeReuses { 0 };]=] [=[
        std::atomic<unsigned> libraryLoads { 0 }, patchPreparations { 0 }, runtimeReuses { 0 };
        uint32_t editorRequest = 0;]=])
