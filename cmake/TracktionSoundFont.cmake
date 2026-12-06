set(soundfont_graph playback/graph/tracktion_EditNodeBuilder.cpp)
simpledaw_patch_midi("${soundfont_graph}" [=[#include "MidiPlaybackNotes.h"]=] [=[
#include "MidiPlaybackNotes.h"
#if SIMPLEDAW_ENABLE_SOUNDFONT
#include "SoundFontRenderContext.h"
#endif]=])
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
        node = currentSoundFontGraph->add (at, std::move (node), params.forRendering);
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
    const std::shared_ptr<std::atomic<uint32_t>> simpleDawSoundFontLivePatch =
        std::make_shared<std::atomic<uint32_t>> (0);]=])
