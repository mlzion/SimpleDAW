// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

// Render the native graph in fixed blocks without an audio device. Keep the
// same player and timeline running when changing routing gains and mute/solo.
class RoutingTestPlayer
{
public:
    explicit RoutingTestPlayer(te::Edit& edit)
        : state(playheadState, edit.tempoSequence), player(state)
    {
        te::CreateNodeParams params { state };
        params.sampleRate = 44100.0;
        params.blockSize = frames;
        params.forRendering = true;
        player.setNode(te::createNodeForEdit(edit, params), params.sampleRate, frames);
        player.setNumThreads(0);
        playhead.playSyncedToRange({});
    }

    std::array<float, 2> peaks(int blocks = 8)
    {
        std::array<float, 2> result {};
        for (int i = 0; i < blocks; ++i)
        {
            audio.clear();
            midi.clear();
            auto view = choc::buffer::createChannelArrayView(audio.getArrayOfWritePointers(), 2, frames);
            player.process({ frames, { position, position + frames }, { view, midi } });
            position += frames;
            for (int channel = 0; channel < 2; ++channel)
                result[channel] = std::max(result[channel], audio.getMagnitude(channel, 0, frames));
        }
        return result;
    }

    bool isContinuous() { return playhead.isPlaying() && playheadState.isContiguousWithPreviousBlock(); }

private:
    static constexpr int frames = 256;
    te::graph::PlayHead playhead;
    te::graph::PlayHeadState playheadState { playhead };
    te::ProcessState state;
    te::TracktionNodePlayer player;
    ju::AudioBuffer<float> audio { 2, frames };
    te::MidiMessageArray midi;
    int64_t position = 0;
};

bool testAudioRouting(te::Engine& engine)
{
    using namespace audioRouting;
    const auto check = [](bool passed, const char* scenario) {
        if (!passed)
            std::fprintf(stderr, "MX1 B1 audio routing: %s\n", scenario);
        return passed;
    };
    const auto matches = [](const auto& actual, const auto& reference, float gain = 1.0f) {
        return std::abs(actual[0] - reference[0] * gain) < 0.0002f
            && std::abs(actual[1] - reference[1] * gain) < 0.0002f;
    };
    const auto silent = [](const auto& peaks) { return peaks[0] == 0.0f && peaks[1] == 0.0f; };
    const auto previousLaw = te::getDefaultPanLaw();
    te::setDefaultPanLaw(te::PanLaw3dBCenter);
    const ju::ScopeGuard restoreLaw { [&] { te::setDefaultPanLaw(previousLaw); } };

    const ju::TemporaryFile project(".tracktionedit"), wave(".wav"), drumWave(".wav");
    if (!writeTestWave(wave.getFile(), 44100 * 3) || !writeTestWave(drumWave.getFile()))
        return false;
    auto edit = te::createEmptyEdit(engine, project.getFile());
    edit->ensureNumberOfAudioTracks(2);
    auto tracks = te::getAudioTracks(*edit);
    auto& source = *tracks[0];
    auto& other = *tracks[1];
    if (!insertAudio(source, wave.getFile()) || !insertAudio(other, wave.getFile()))
        return false;
    other.setMute(true);
    auto* channelFader = source.getVolumePlugin();
    auto* meter = source.getLevelMeterPlugin();
    auto effectState = te::VolumeAndPanPlugin::create();
    effectState.setProperty(te::IDs::volume, te::decibelsToVolumeFaderPosition(-4.0f), nullptr);
    if (!source.pluginList.insertPlugin(effectState, 0))
        return false;
    channelFader->setVolumeDb(-7.0f);
    channelFader->setPan(-0.35f);
    const auto output = source.getOutput().state.createCopy();
    std::array<float, 2> baseline {};
    {
        RoutingTestPlayer dry(*edit);
        dry.peaks();
        baseline = dry.peaks();
    }
    if (!check(baseline[0] > 0.01f && baseline[0] > baseline[1], "legacy panned signal fixture")
        || !check(prepare(*edit) && prepare(*edit), "idempotent provisioning"))
        return false;

    auto* fx1 = returnTrack(*edit, Bus::fx1);
    auto* fx2 = returnTrack(*edit, Bus::fx2);
    auto* send1 = routingPlugin<te::AuxSendPlugin>(source, busRole(Bus::fx1));
    auto* send2 = routingPlugin<te::AuxSendPlugin>(source, busRole(Bus::fx2));
    auto* gate = routingPlugin<te::VolumeAndPanPlugin>(source, directRole);
    if (!check(fx1 && fx2 && send1 && send2 && gate && fader(source) == channelFader
               && source.getLevelMeterPlugin() == meter && source.pluginList.indexOf(meter) < source.pluginList.indexOf(send1)
               && source.pluginList.indexOf(send1) < source.pluginList.indexOf(send2)
               && source.pluginList.indexOf(send2) < source.pluginList.indexOf(gate)
               && te::getAudioTracks(*edit).size() == 4
               && fx1->getOutput().usesDefaultAudioOut() && fx2->getOutput().usesDefaultAudioOut(),
               "protected graph order, preserved fader and meter, and two Master returns"))
        return false;

    {
        RoutingTestPlayer graph(*edit);
        const auto settled = [&] { graph.peaks(12); return graph.peaks(); };
        if (!check(matches(settled(), baseline), "default path preserves legacy gain and pan law"))
            return false;
        setMasterSend(source, false);
        const auto rampStart = graph.peaks(1);
        const auto rampMiddle = graph.peaks(4);
        if (!check(rampStart[0] > rampMiddle[0] && rampMiddle[0] > 0.0f
                   && silent(settled()) && graph.isContinuous(), "live direct gate ramps to exact silence"))
            return false;
        setSendLevel(source, Bus::fx1, 0.0f);
        if (!check(matches(settled(), baseline), "FX1 exclusively receives post-effects, post-fader and post-pan audio"))
            return false;
        setSendLevel(source, Bus::fx2, -6.0f);
        const auto fx2Gain = te::dbToGain(-6.0f);
        if (!check(matches(settled(), baseline, 1.0f + fx2Gain), "sum of two independent returns"))
            return false;
        fx1->setMute(true);
        if (!check(matches(settled(), baseline, fx2Gain), "FX1 mute leaves FX2 audible"))
            return false;
        setSendLevel(source, Bus::fx1, -100.0f);
        fx1->setMute(false);
        other.setMute(false);
        source.setSolo(true);
        if (!check(matches(settled(), baseline, fx2Gain), "source solo retains its return and excludes other sources"))
            return false;
        setMasterSend(source, true);
        source.setMute(true);
        if (!check(silent(settled()), "source mute silences direct audio and its outgoing send"))
            return false;
        source.setMute(false);
        if (!check(matches(settled(), baseline, 1.0f + fx2Gain) && graph.isContinuous()
                   && source.getOutput().state.isEquivalentTo(output), "live switching preserves graph continuity and destination"))
            return false;
    }

    // Distinct return gains make it possible to detect a leaking return or a
    // pre-effects tap. Keep source solo and the other track's send active.
    auto returnEffect = te::VolumeAndPanPlugin::create();
    returnEffect.setProperty(te::IDs::volume, te::decibelsToVolumeFaderPosition(-6.0f), nullptr);
    returnEffect.setProperty(te::IDs::panLaw, static_cast<int>(te::PanLawLinear), nullptr);
    auto fx1Effect = fx1->pluginList.insertPlugin(returnEffect, 1);
    if (!fx1Effect)
        return false;
    setSendLevel(source, Bus::fx1, 0.0f);
    setSendLevel(source, Bus::fx2, -12.0f);
    setSendLevel(other, Bus::fx1, 6.0f);
    setMasterSend(other, false);
    const auto fx1Gain = te::dbToGain(-6.0f);
    const auto fx2Gain = te::dbToGain(-12.0f);
    {
        RoutingTestPlayer graph(*edit);
        const auto settled = [&] { graph.peaks(12); return graph.peaks(); };
        if (!check(matches(settled(), baseline, 1.0f + fx1Gain + fx2Gain),
                   "bus solo fixture has dry audio and both returns"))
            return false;
        const auto normalState = edit->state.createCopy();
        if (!check(setBusSolo(*edit, Bus::fx1, true) && isBusSoloed(*edit, Bus::fx1)
                      && matches(settled(), baseline, fx1Gain) && graph.isContinuous(),
                      "FX1 solo auditions its processed return only and honours source solo")
            || !check(setBusSolo(*edit, Bus::fx2, true) && !isBusSoloed(*edit, Bus::fx1)
                      && setBusSolo(*edit, Bus::fx1, false) && isBusSoloed(*edit, Bus::fx2)
                      && matches(settled(), baseline, fx2Gain) && graph.isContinuous(),
                      "switch directly to FX2 and ignore release of the previous bus")
            || !check(edit->state.isEquivalentTo(normalState),
                      "bus solo leaves saved routing, levels and mute/solo states intact")
            || !check(setBusSolo(*edit, Bus::fx2, false) && !isBusSoloed(*edit, Bus::fx2)
                      && matches(settled(), baseline, 1.0f + fx1Gain + fx2Gain) && graph.isContinuous(),
                      "releasing bus solo restores dry audio and both returns"))
            return false;

        fx1->setMute(true);
        if (!check(setBusSolo(*edit, Bus::fx1, true) && silent(settled()) && fx1->isMuted(false),
                   "audition respects mute on the selected return"))
            return false;
        fx1->setMute(false);
        source.setMute(true);
        if (!check(silent(settled()) && source.isMuted(false), "audition respects upstream source mute"))
            return false;
        source.setMute(false);
        setBusSolo(*edit, Bus::fx1, false);
    }

    setSendLevel(other, Bus::fx1, -100.0f);
    setMasterSend(other, true);
    source.setSolo(false);
    {
        RoutingTestPlayer graph(*edit);
        graph.peaks(12);
        if (!check(graph.peaks()[0] > baseline[0] * (1.0f + fx1Gain + fx2Gain) + 0.01f,
                   "unrelated track contributes direct audio before audition"))
            return false;
        if (!check(setBusSolo(*edit, Bus::fx2, true), "select FX2 with an unrelated track playing"))
            return false;
        graph.peaks(12);
        if (!check(matches(graph.peaks(), baseline, fx2Gain) && setBusSolo(*edit, Bus::fx2, false),
                   "FX2 solo suppresses an unrelated track's direct audio"))
            return false;
    }
    // Establish an FX2-only reference using the existing mute and Master
    // Send controls, with the second track feeding the FX2 sender.
    source.setSolo(true);
    other.getOutput().setOutputToTrack(&source);
    fx1->setMute(true);
    setMasterSend(source, false);
    std::array<float, 2> summedReturn {};
    {
        RoutingTestPlayer graph(*edit);
        graph.peaks(12);
        summedReturn = graph.peaks();
    }
    if (!check(summedReturn[0] > baseline[0] * fx2Gain + 0.01f,
               "routed input contributes to the sending track"))
        return false;
    fx1->setMute(false);
    setMasterSend(source, true);
    {
        RoutingTestPlayer graph(*edit);
        const auto settled = [&] { graph.peaks(12); return graph.peaks(); };
        if (!check(setBusSolo(*edit, Bus::fx2, true) && matches(settled(), summedReturn)
                   && graph.isContinuous(), "bus solo retains routed upstream inputs")
            || !check(setBusSolo(*edit, Bus::fx2, false), "release the routed-input audition"))
            return false;
    }
    other.getOutput().setOutputToDefaultDevice(false);
    setSendLevel(source, Bus::fx1, -100.0f);
    fx1Effect->removeFromParent();
    fx1Effect = nullptr;

    source.setSolo(false);
    other.setMute(true);
    setMasterSend(source, false);
    setSendLevel(source, Bus::fx2, 0.0f);
    if (!insertBuiltIn<te::ReverbPlugin>(*fx2, false, 1))
        return false;
    auto* reverb = fx2->pluginList.findFirstPluginOfType<te::ReverbPlugin>();
    if (!reverb)
        return false;
    reverb->setWet(1.0f);
    reverb->setDry(0.0f);
    reverb->setRoomSize(0.7f);
    {
        RoutingTestPlayer tail(*edit);
        if (!check(tail.peaks(40)[0] > 0.001f, "excite FX2 reverb"))
            return false;
        source.setMute(true);
        tail.peaks(3);
        const auto decay = tail.peaks(8);
        tail.peaks(650);
        if (!check(decay[0] > 0.0001f && tail.peaks()[0] < decay[0] * 0.1f,
                   "source mute lets existing FX2 tail decay"))
            return false;
    }
    reverb->removeFromParent();
    source.setMute(false);

    auto* drum = drumMaster::provision(*edit, true);
    if (!drum || !prepareSource(*drum))
        return false;
    const auto lanes = drumMaster::lanes(*drum);
    for (auto* lane : lanes)
    {
        auto* sampler = drumMaster::sampler(*lane);
        if (!check(sampler && lane->getOutput().getDestinationTrack() == drum
                   && !routingPlugin<te::AuxSendPlugin>(*lane, busRole(Bus::fx1)), "drum lane routing remains local"))
            return false;
        sampler->state.getChildWithName(drumMaster::laneType).setProperty(
            drumMaster::sampleProperty, drumWave.getFile().getFullPathName(), nullptr);
    }
    auto pattern = te::insertMIDIClip(*drum, "Routing fixture", { {}, te::TimePosition::fromSeconds(1.0) });
    if (!pattern)
        return false;
    pattern->setMidiChannel(te::MidiChannel(drumMaster::midiChannel));
    pattern->getSequence().addNote(36, te::BeatPosition::fromBeats(0.25),
                                   te::BeatDuration::fromBeats(0.125), 100, 0, nullptr);
    drum->setSolo(true);
    setMasterSend(*drum, false);
    setSendLevel(*drum, Bus::fx1, 0.0f);
    {
        RoutingTestPlayer drumGraph(*edit);
        if (!check(drumGraph.peaks(60)[0] > 0.001f, "Drum Master exclusive FX return carries lane audio"))
            return false;
    }
    const auto sourceID = source.itemID;
    const auto fx1ID = fx1->itemID;
    const auto fx2ID = fx2->itemID;
    if (!setBusSolo(*edit, Bus::fx1, true))
        return false;
    if (!te::EditFileOperations(*edit).save(false, true, false))
        return false;
    pattern = nullptr;
    edit.reset();
    edit = te::loadEditFromFile(engine, project.getFile());
    if (!edit || !prepare(*edit))
        return false;
    auto* restored = te::findAudioTrackForID(*edit, sourceID);
    auto* restoredFx1 = returnTrack(*edit, Bus::fx1);
    auto* restoredFx2 = returnTrack(*edit, Bus::fx2);
    if (!restored || !restoredFx1 || !restoredFx2)
        return false;
    auto* restoredSend = routingPlugin<te::AuxSendPlugin>(*restored, busRole(Bus::fx2));
    auto* restoredGate = routingPlugin<te::VolumeAndPanPlugin>(*restored, directRole);
    return check(restoredFx1->itemID == fx1ID && restoredFx2->itemID == fx2ID
                 && restoredSend && std::abs(restoredSend->getGainDb()) < 0.0001f
                 && restoredGate && restoredGate->getSliderPos() == 0.0f
                 && !isBusSoloed(*edit, Bus::fx1) && !isBusSoloed(*edit, Bus::fx2),
                 "save/reopen preserves the mix and clears transient bus solo");
}
