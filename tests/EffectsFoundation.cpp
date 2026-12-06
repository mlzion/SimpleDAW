// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

#include <JuceHeader.h>
#include <cmath>
#include <cstdio>
#include <numeric>
#include <tuple>

namespace te = tracktion;
namespace ju = juce;
#include "Batch2Effects.h"
#include "LibraryEffects.h"
#include "AmericanClean.h"
#include <chrono>
#if JUCE_LINUX
#include <dlfcn.h>
#endif

namespace
{
using Audio = ju::AudioBuffer<float>;

bool check(bool passed, const char* description)
{
    if (!passed)
        std::fprintf(stderr, "Effects foundation: %s\n", description);
    return passed;
}

bool near(float actual, float expected, float tolerance = 1.0e-6f)
{
    return std::abs(actual - expected) <= tolerance;
}

bool finite(const Audio& audio)
{
    if (audio.getNumSamples() == 0 || audio.getNumChannels() == 0)
        return false;
    for (int channel = 0; channel < audio.getNumChannels(); ++channel)
        for (int sample = 0; sample < audio.getNumSamples(); ++sample)
            if (!std::isfinite(audio.getSample(channel, sample)))
                return false;
    return true;
}

bool equivalent(const Audio& a, const Audio& b, float tolerance, int firstSample = 0)
{
    if (!finite(a) || a.getNumChannels() != b.getNumChannels()
        || a.getNumSamples() != b.getNumSamples() || firstSample >= a.getNumSamples())
        return false;
    for (int channel = 0; channel < a.getNumChannels(); ++channel)
        for (int sample = firstSample; sample < a.getNumSamples(); ++sample)
            if (!near(a.getSample(channel, sample), b.getSample(channel, sample), tolerance))
                return false;
    return true;
}

Audio signal(int channels, int samples, double rate)
{
    Audio buffer(channels, samples);
    for (int channel = 0; channel < channels; ++channel)
        for (int i = 0; i < samples; ++i)
        {
            const double phase = ju::MathConstants<double>::twoPi * i / rate;
            buffer.setSample(channel, i, static_cast<float>(
                0.24 * std::sin(phase * (channel == 0 ? 173 : 197))
                + 0.13 * std::sin(phase * (channel == 0 ? 1543 : 1723))));
        }
    return buffer;
}

template <typename Plugin>
ju::ReferenceCountedObjectPtr<Plugin> add(te::AudioTrack& track, int index)
{
    const auto plugin = track.edit.getPluginCache().createNewPlugin(
        Plugin::xmlTypeName, te::PluginManager::createBuiltInPluginDescription<Plugin>(false));
    if (plugin)
        return dynamic_cast<Plugin*>(track.pluginList.insertPlugin(plugin->state, index).get());
    return {};
}

Audio process(te::Plugin& plugin, const Audio& input, double rate, int block)
{
    Audio output(input);
    plugin.baseClassInitialise({{}, rate, block});
    plugin.reset();
    const ju::ScopeGuard deinitialise{[&] { plugin.baseClassDeinitialise(); }};
    const auto channels = ju::AudioChannelSet::canonicalChannelSet(input.getNumChannels());
    for (int start = 0; start < output.getNumSamples(); start += block)
    {
        const int count = ju::jmin(block, output.getNumSamples() - start);
        plugin.applyToBuffer({&output, channels, start, count, nullptr, 0.0,
                              {}, true, false, true, false});
    }
    return output;
}

bool testReverb(te::ReverbPlugin& reverb)
{
    if (!check(near(reverb.getRoomSize(), 0.3f) && near(reverb.getDamp(), 0.5f)
               && near(reverb.getWet(), 1.0f / 3) && near(reverb.getDry(), 0.5f)
               && near(reverb.getWidth(), 1.0f) && near(reverb.getMode(), 0.0f)
               && reverb.isEnabled(), "native Reverb defaults"))
        return false;

    reverb.setRoomSize(-1.0f);
    reverb.setDamp(2.0f);
    reverb.setWet(-1.0f);
    reverb.setDry(2.0f);
    if (!check(near(reverb.getRoomSize(), 0.0f) && near(reverb.getDamp(), 1.0f)
               && near(reverb.getWet(), 0.0f) && near(reverb.getDry(), 1.0f),
               "native Reverb setters clamp out-of-range values"))
        return false;

    reverb.setRoomSize(2.0f);
    reverb.setDamp(-1.0f);
    reverb.setWet(2.0f);
    reverb.setDry(-1.0f);
    if (!check(near(reverb.getRoomSize(), 1.0f) && near(reverb.getDamp(), 0.0f)
               && near(reverb.getWet(), 1.0f) && near(reverb.getDry(), 0.0f),
               "native Reverb setters clamp the opposite endpoints"))
        return false;

    for (int channels : {1, 2})
        for (double rate : {44100.0, 48000.0})
            for (int block : {128, 512})
            {
                const int samples = static_cast<int>(rate);
                const auto input = signal(channels, samples, rate);
                Audio silence(channels, samples);
                silence.clear();

                reverb.setWet(0.0f);
                reverb.setDry(0.5f); // JUCE doubles the native dry value.
                const auto dry = process(reverb, input, rate, block);
                // JUCE smooths gain changes over 10 ms.
                const int settled = static_cast<int>(rate * 0.02);
                bool dryMatches = finite(dry);
                for (int channel = 0; channel < channels; ++channel)
                    for (int i = settled; i < samples; ++i)
                        dryMatches &= near(dry.getSample(channel, i), input.getSample(channel, i));

                reverb.setWet(1.0f / 3);
                reverb.setDry(0.0f);
                reverb.setRoomSize(0.25f);
                reverb.setDamp(0.2f);
                const auto wet = process(reverb, input, rate, block);
                reverb.setRoomSize(0.8f);
                const auto larger = process(reverb, input, rate, block);
                reverb.setDamp(0.85f);
                const auto damped = process(reverb, input, rate, block);
                const auto silent = process(reverb, silence, rate, block);
                const int responseStart = static_cast<int>(rate * 0.1);

                if (!check(dryMatches, "Reverb dry endpoint after gain smoothing")
                    || !check(finite(wet) && wet.getMagnitude(settled, samples - settled) > 0.001f
                              && !equivalent(wet, input, 0.001f), "Reverb wet endpoint produces processed audio")
                    || !check(finite(larger) && !equivalent(wet, larger, 0.001f, responseStart),
                              "Room Size changes wet output")
                    || !check(finite(damped) && !equivalent(larger, damped, 0.001f, responseStart),
                              "Damping changes wet output")
                    || !check(equivalent(silent, silence, 0.0f), "fresh Reverb remains silent on silence"))
                {
                    std::fprintf(stderr, "  %d channel(s), %.0f Hz, %d samples/block\n", channels, rate, block);
                    return false;
                }
            }
    return true;
}

bool testCompressorParameters(te::CompressorPlugin& compressor)
{
    if (!check(near(compressor.getThreshold(), ju::Decibels::decibelsToGain(-6.0f))
               && near(compressor.getRatio(), 0.5f) && compressor.isEnabled(),
               "native Compressor defaults"))
        return false;

    compressor.setThreshold(-1.0f);
    compressor.setRatio(-1.0f);
    if (!check(near(compressor.getThreshold(), 0.01f) && near(compressor.getRatio(), 0.05f),
               "Compressor public setters clamp low values"))
        return false;

    compressor.setThreshold(2.0f);
    compressor.setRatio(2.0f);
    return check(near(compressor.getThreshold(), 1.0f) && near(compressor.getRatio(), 0.95f),
                 "Compressor parameter range further limits the public ratio setter");
}

bool insertFixture(te::AudioTrack& track, const ju::File& file)
{
    return track.insertWaveClip("Effects input", file,
        {{ {}, te::TimePosition::fromSeconds(1.0) }, {}}, false) != nullptr;
}

bool writeFixture(const ju::File& file)
{
    ju::WavAudioFormat wave;
    auto stream = file.createOutputStream();
    if (!stream)
        return false;
    std::unique_ptr<ju::AudioFormatWriter> writer(wave.createWriterFor(stream.get(), 44100, 2, 24, {}, 0));
    if (!writer)
        return false;
    stream.release();
    return writer->writeFromAudioSampleBuffer(signal(2, 44100, 44100), 0, 44100);
}

Audio render(te::AudioTrack& track, const ju::File& destination)
{
    auto& edit = track.edit;
    ju::WavAudioFormat wave;
    const te::Edit::ScopedRenderStatus rendering(edit, true);
    te::Renderer::Parameters options(edit);
    options.destFile = destination;
    options.audioFormat = &wave;
    const int trackIndex = te::getAllTracks(edit).indexOf(&track);
    if (trackIndex < 0)
        return {};
    // The pinned toBitSet helper sets bits for every track in the Edit.
    options.tracksToDo.setBit(trackIndex);
    options.time = {{}, te::TimePosition::fromSeconds(1.0)};
    options.bitDepth = 24;
    options.sampleRateForAudio = 44100.0;
    options.blockSizeForAudio = 512;
    options.canRenderInMono = false;
    if (te::Renderer::renderToFile("Test effects", options) != destination)
        return {};

    auto stream = destination.createInputStream();
    if (!stream)
        return {};
    std::unique_ptr<ju::AudioFormatReader> reader(wave.createReaderFor(stream.release(), true));
    if (!reader || reader->numChannels != 2 || reader->lengthInSamples < 44100)
        return {};
    Audio result(2, 44100);
    if (!reader->read(&result, 0, result.getNumSamples(), 0, true, true))
        return {};
    return result;
}

bool testChain(te::Engine& engine, const ju::File& folder)
{
    const auto path = folder.getChildFile("effects.tracktionedit");
    const auto fixture = folder.getChildFile("input.wav");
    if (!check(writeFixture(fixture), "write stereo fixture"))
        return false;

    auto edit = te::createEmptyEdit(engine, path);
    edit->ensureNumberOfAudioTracks(2);
    const auto tracks = te::getAudioTracks(*edit);
    if (!check(tracks.size() == 2 && insertFixture(*tracks[0], fixture) && insertFixture(*tracks[1], fixture),
               "create tracks and insert fixtures"))
        return false;
    auto& track = *tracks[0];
    auto& otherTrack = *tracks[1];
    auto renderTrack = [&](te::AudioTrack& source, const char* name)
    {
        return render(source, folder.getChildFile(name));
    };
    const auto dry = renderTrack(track, "dry.wav");
    const auto otherDry = renderTrack(otherTrack, "other-dry.wav");
    if (!check(finite(dry) && dry.getMagnitude(0, dry.getNumSamples()) > 0.1f
               && equivalent(dry, otherDry, 1.0e-5f), "audible matching dry track renders"))
        return false;

    auto reverb = add<te::ReverbPlugin>(track, 0);
    auto compressor = add<te::CompressorPlugin>(track, 1);
    auto otherReverb = add<te::ReverbPlugin>(otherTrack, 0);
    if (!check(reverb && compressor && otherReverb && reverb->itemID != otherReverb->itemID,
               "create native effects with independent identities")
        || !testReverb(*reverb) || !testCompressorParameters(*compressor))
        return false;

    reverb->setRoomSize(0.8f);
    reverb->setDamp(0.25f);
    reverb->setWet(0.3f);
    reverb->setDry(0.2f);
    compressor->setThreshold(0.04f);
    compressor->setRatio(0.15f);
    compressor->attackMs.setParameter(2.0f, ju::sendNotification);
    compressor->outputDb.setParameter(6.0f, ju::sendNotification);
    otherReverb->setEnabled(false);

    constexpr float renderTolerance = 1.0e-5f;
    constexpr float signalDifference = 0.001f;
    const auto otherBypassed = renderTrack(otherTrack, "other-bypassed.wav");
    if (!check(near(otherReverb->getRoomSize(), 0.3f) && near(otherReverb->getDamp(), 0.5f)
               && near(otherReverb->getWet(), 1.0f / 3) && near(otherReverb->getDry(), 0.5f)
               && reverb->isEnabled() && compressor->isEnabled() && !otherReverb->isEnabled(),
               "other track retains default parameters and independent bypass state")
        || !check(equivalent(otherDry, otherBypassed, renderTolerance),
                  "bypassed second track matches its dry render"))
        return false;

    const auto reverbFirst = renderTrack(track, "reverb-first.wav");
    otherReverb->setEnabled(true);
    otherReverb->setRoomSize(0.1f);
    otherReverb->setDry(0.1f);
    const auto otherProcessed = renderTrack(otherTrack, "other-processed.wav");
    if (!check(finite(otherProcessed) && !equivalent(otherProcessed, otherDry, signalDifference)
               && near(reverb->getRoomSize(), 0.8f) && near(reverb->getDry(), 0.2f),
               "second Reverb processes its track using independent parameters"))
        return false;
    otherReverb->setEnabled(false);
    auto& list = track.pluginList;
    const auto compID = compressor->itemID;
    const auto reverbID = reverb->itemID;
    const auto otherID = otherReverb->itemID;
    list.state.moveChild(list.state.indexOf(compressor->state), list.state.indexOf(reverb->state),
                         &edit->getUndoManager());
    const auto compressorFirst = renderTrack(track, "compressor-first.wav");
    // Compare after the startup transient so gain smoothing cannot pass the order check.
    constexpr int settledStart = 4410;
    if (!check(list[0] == compressor.get() && list[1] == reverb.get()
               && finite(reverbFirst) && finite(compressorFirst)
               && !equivalent(reverbFirst, compressorFirst, signalDifference, settledStart),
               "Tracktion graph renders the two orders differently with the same instances"))
        return false;

    reverb->setEnabled(false);
    const auto compressorOnly = renderTrack(track, "compressor-only.wav");
    compressor->setEnabled(false);
    const auto bypassed = renderTrack(track, "bypassed.wav");
    reverb->setEnabled(true);
    const auto reverbOnly = renderTrack(track, "reverb-only.wav");
    compressor->setEnabled(true);
    const auto restored = renderTrack(track, "restored.wav");
    if (!check(finite(compressorOnly) && finite(reverbOnly)
               && !equivalent(compressorOnly, dry, signalDifference)
               && !equivalent(reverbOnly, dry, signalDifference)
               && !equivalent(compressorOnly, compressorFirst, signalDifference)
               && !equivalent(reverbOnly, compressorFirst, signalDifference),
               "each effect processes audio independently of the other's bypass")
        || !check(equivalent(bypassed, dry, renderTolerance), "both bypassed effects match the dry render")
        || !check(equivalent(restored, compressorFirst, renderTolerance), "re-enabling restores chain output"))
        return false;

    compressor->setEnabled(false);
    if (!check(te::EditFileOperations(*edit).save(false, true, false), "save effects project"))
        return false;

    reverb = nullptr;
    compressor = nullptr;
    otherReverb = nullptr;
    edit.reset();
    edit = te::loadEditFromFile(engine, path);
    if (!check(edit != nullptr, "reopen effects project"))
        return false;
    const auto reopened = te::getAudioTracks(*edit);
    if (!check(reopened.size() == 2, "restore both tracks"))
        return false;
    auto& reopenedList = reopened[0]->pluginList;
    auto& otherList = reopened[1]->pluginList;
    auto* savedCompressor = dynamic_cast<te::CompressorPlugin*>(reopenedList[0]);
    auto* savedReverb = dynamic_cast<te::ReverbPlugin*>(reopenedList[1]);
    auto* savedOther = dynamic_cast<te::ReverbPlugin*>(otherList[0]);
    if (!check(savedCompressor && savedReverb && savedOther && savedCompressor->itemID == compID
               && savedReverb->itemID == reverbID && savedOther->itemID == otherID,
               "reopen ordered effects with stable IDs on both tracks")
        || !check(!savedCompressor->isEnabled() && savedReverb->isEnabled() && !savedOther->isEnabled()
                  && near(savedCompressor->getThreshold(), 0.04f) && near(savedCompressor->getRatio(), 0.15f)
                  && near(savedCompressor->attackMs.getCurrentValue(), 2.0f)
                  && near(savedCompressor->outputDb.getCurrentValue(), 6.0f)
                  && near(savedReverb->getRoomSize(), 0.8f) && near(savedReverb->getDamp(), 0.25f)
                  && near(savedReverb->getWet(), 0.3f) && near(savedReverb->getDry(), 0.2f)
                  && near(savedOther->getRoomSize(), 0.1f) && near(savedOther->getDry(), 0.1f),
                  "reopen parameters and individual bypass state")
        || !check(equivalent(reverbOnly, renderTrack(*reopened[0], "reopened.wav"),
                              renderTolerance, settledStart),
                  "reopened settings reproduce the settled chain output"))
        return false;

    savedCompressor->setEnabled(true);
    if (!check(equivalent(compressorFirst, renderTrack(*reopened[0], "reopened-enabled.wav"),
                          renderTolerance, settledStart),
               "reopened Compressor processes with saved parameters"))
        return false;
    const int effectsBeforeRemoval = reopenedList.size();
    savedCompressor->deleteFromParent();
    savedReverb->deleteFromParent();
    return check(reopenedList.size() == effectsBeforeRemoval - 2 && otherList[0] == savedOther
                 && equivalent(dry, renderTrack(*reopened[0], "removed.wav"), renderTolerance),
                 "remove effects and restore dry audio on the target track");
}
} // namespace

bool runEffectsFoundationTest(te::Engine& engine)
{
    const auto folder = ju::File::getSpecialLocation(ju::File::tempDirectory)
        .getNonexistentChildFile("SimpleDAW-effects", {});
    if (!check(folder.createDirectory().wasOk(), "create temporary test directory"))
        return false;
    const ju::ScopeGuard cleanup{[&] { folder.deleteRecursively(); }};
    return testChain(engine, folder);
}

bool runBatch2DspTest(te::Engine& engine)
{
    const auto folder = ju::File::getSpecialLocation(ju::File::tempDirectory)
        .getNonexistentChildFile("SimpleDAW-batch2-effects", {});
    if (!check(folder.createDirectory().wasOk(), "create Batch 2 test directory"))
        return false;
    const ju::ScopeGuard cleanup { [&] { folder.deleteRecursively(); } };
    auto edit = te::createEmptyEdit(engine, folder.getChildFile("batch2.tracktionedit"));
    edit->ensureNumberOfAudioTracks(1);
    auto& track = *te::getAudioTracks(*edit)[0];
    auto eq = add<batch2::Equaliser>(track, 0);
    auto gate = add<batch2::NoiseGate>(track, 1);
    auto limiter = add<batch2::Limiter>(track, 2);
    if (!check(eq && gate && limiter, "register all Batch 2 plug-in types"))
        return false;

    const auto current = [](te::Plugin& plugin, const char* id) {
        return plugin.getAutomatableParameterByID(id)->getCurrentValue();
    };
    if (!check(near(eq->loFreq->getCurrentValue(), 100) && near(eq->midFreq1->getCurrentValue(), 400)
        && near(eq->midFreq2->getCurrentValue(), 2500) && near(eq->hiFreq->getCurrentValue(), 8000)
        && near(eq->loQ->getCurrentValue(), .7f) && near(eq->hiQ->getCurrentValue(), .7f)
        && near(current(*limiter, "threshold"), -1) && near(current(*limiter, "release"), 100)
        && near(current(*gate, "threshold"), -48) && near(current(*gate, "ratio"), 10)
        && near(current(*gate, "attack"), 2) && near(current(*gate, "release"), 120),
        "verify EQ, Limiter and Noise Gate defaults"))
        return false;

    for (const auto rate : { 44100.0, 48000.0 })
        for (const auto channels : { 1, 2 })
        {
            Audio tone(channels, static_cast<int>(rate));
            for (int channel = 0; channel < channels; ++channel)
                for (int sample = 0; sample < tone.getNumSamples(); ++sample)
                    tone.setSample(channel, sample, 0.1f * std::sin(ju::MathConstants<double>::twoPi * 400 * sample / rate));

            eq->setMidGain1(0);
            eq->setHighGain(0);
            if (!check(equivalent(tone, process(*eq, tone, rate, 128), 1.0e-6f), "EQ flat transfer"))
                return false;
            eq->setMidGain1(12);
            const auto boosted = process(*eq, tone, rate, 128);
            const auto tail = tone.getNumSamples() / 2;
            const auto measured = ju::Decibels::gainToDecibels(boosted.getRMSLevel(0, tail, tail) / tone.getRMSLevel(0, tail, tail));
            if (!check(near(measured, 12.0f, 0.08f), "EQ bell response at center"))
                return false;
            eq->setHighFreq(20000);
            eq->setHighGain(20);
            if (!check(finite(process(*eq, tone, 32000, 128)), "EQ frequency guard below Nyquist"))
                return false;

            Audio quiet(tone);
            quiet.applyGain(0.0005f);
            const auto gated = process(*gate, quiet, rate, 128);
            const auto open = process(*gate, tone, rate, 128);
            if (!check(gated.getRMSLevel(0, tail, tail) < quiet.getRMSLevel(0, tail, tail) * 0.01f
                && near(open.getRMSLevel(0, tail, tail), tone.getRMSLevel(0, tail, tail), 1.0e-5f),
                "gate attenuates a quiet tone and opens on a loud tone"))
                return false;

            Audio loud(tone);
            loud.applyGain(40);
            const auto limited = process(*limiter, loud, rate, 128);
            const auto quietLimited = process(*limiter, quiet, rate, 128);
            ju::dsp::Limiter<float> oracle;
            oracle.setThreshold(-1);
            oracle.setRelease(100);
            oracle.prepare({ rate, 128, static_cast<ju::uint32>(channels) });
            Audio expected(loud);
            ju::dsp::AudioBlock<float> reference(expected);
            for (size_t start = 0; start < reference.getNumSamples(); start += 128)
            {
                auto block = reference.getSubBlock(start, std::min<size_t>(128, reference.getNumSamples() - start));
                oracle.process(ju::dsp::ProcessContextReplacing<float>(block));
            }
            if (!check(equivalent(limited, expected, 1.0e-6f) && limited.getMagnitude(0, limited.getNumSamples()) <= 1.0f
                && quietLimited.getRMSLevel(0, tail, tail) > quiet.getRMSLevel(0, tail, tail),
                "limiter matches JUCE, clamps sample peaks and applies automatic makeup"))
                return false;

            constexpr int frames = 128;
            for (auto* dynamics : std::array<te::Plugin*, 2>{ gate.get(), limiter.get() })
            {
                Audio metered(dynamics == gate.get() ? quiet : loud);
                const auto expectedOutput = process(*dynamics, metered, rate, frames);
                dynamics->baseClassInitialise({ {}, rate, frames });
                dynamics->reset();
                dynamics->simpleDawMeter.active.store(true);
                const auto layout = ju::AudioChannelSet::canonicalChannelSet(channels);
                for (int start = 0; start < metered.getNumSamples(); start += frames)
                    dynamics->applyToBuffer({ &metered, layout, start, std::min(frames, metered.getNumSamples() - start),
                        nullptr, 0.0, {}, true, false, false, false });
                dynamics->simpleDawMeter.active.store(false);
                dynamics->baseClassDeinitialise();
                if (!check(dynamics->simpleDawMeter.reduction.exchange(0) > 1.0f
                    && equivalent(expectedOutput, metered, 1.0e-6f), "live attenuation reports actual reduction without changing output"))
                    return false;
            }
        }

    const auto setParameter = [](te::Plugin& p, const char* id, float value) {
        p.getAutomatableParameterByID(id)->setParameter(value, ju::sendNotification);
    };
    for (const auto [processor, id, low, high] : std::array<std::tuple<te::Plugin*, const char*, float, float>, 6> {{
        { limiter.get(), "threshold", -24, 0 },
        { limiter.get(), "release", 10, 500 },
        { gate.get(), "threshold", -80, 0 },
        { gate.get(), "ratio", 1, 20 },
        { gate.get(), "attack", .1f, 100 },
        { gate.get(), "release", 5, 1000 } }})
    {
        const auto range = processor->getAutomatableParameterByID(id)->getValueRange();
        if (!check(near(range.getStart(), low) && near(range.getEnd(), high), "dynamics controls expose the approved ranges"))
            return false;
    }
    constexpr int envelopeRate = 48000;
    Audio step(1, envelopeRate);
    for (int sample = 0; sample < step.getNumSamples(); ++sample)
        step.setSample(0, sample, sample >= 9600 && sample < 24000 ? 0.1f : 0.001f);
    setParameter(*gate, "attack", .1f);
    setParameter(*gate, "release", 1000);
    const auto fastOpen = process(*gate, step, envelopeRate, 64);
    setParameter(*gate, "attack", 100);
    setParameter(*gate, "release", 5);
    const auto fastClose = process(*gate, step, envelopeRate, 512);
    if (!check(fastOpen.getRMSLevel(0, 9600, 24) > fastClose.getRMSLevel(0, 9600, 24)
        && fastOpen.getRMSLevel(0, 30000, 480) > 10 * fastClose.getRMSLevel(0, 30000, 480),
        "gate attack and release change the opening and closing transients"))
        return false;
    setParameter(*gate, "attack", 2);
    setParameter(*gate, "release", 120);

    const auto fixture = folder.getChildFile("input.wav");
    if (!check(writeFixture(fixture) && insertFixture(track, fixture), "prepare a mixed chain for audio export"))
        return false;
    eq->setHighFreq(8000);
    const auto effected = render(track, folder.getChildFile("mixed-effects.wav"));
    eq->setEnabled(false);
    limiter->setEnabled(false);
    gate->setEnabled(false);
    const auto bypassed = render(track, folder.getChildFile("mixed-bypassed.wav"));
    eq->deleteFromParent();
    limiter->deleteFromParent();
    gate->deleteFromParent();
    const auto dry = render(track, folder.getChildFile("mixed-removed.wav"));
    if (!check(finite(effected) && finite(bypassed) && !equivalent(effected, bypassed, 0.001f, 4096)
               && equivalent(bypassed, dry, 0.0001f, 4096), "render active mixed effects and dry bypass"))
        return false;

    // Offline single-thread processing, excluding signal preparation.
    constexpr auto rate = 48000.0;
    constexpr int frames = 128, blocks = 240;
    const auto layout = ju::AudioChannelSet::stereo();
    const auto input = signal(2, frames, rate);
    Audio buffer(2, frames);
    for (const int count : { 8, 32, 96 })
    {
        std::vector<te::Plugin::Ptr> chain;
        chain.reserve(static_cast<size_t>(count));
        for (int i = 0; i < count; ++i)
        {
            const auto addEffect = [&]<class Effect> {
                return edit->getPluginCache().createNewPlugin(Effect::xmlTypeName,
                    te::PluginManager::createBuiltInPluginDescription<Effect>());
            };
            te::Plugin::Ptr effect;
            switch (i % 5)
            {
                case 0: effect = addEffect.template operator()<batch2::Equaliser>(); break;
                case 1: effect = addEffect.template operator()<batch2::Limiter>(); break;
                case 2: effect = addEffect.template operator()<batch2::NoiseGate>(); break;
                case 3: effect = addEffect.template operator()<te::CompressorPlugin>(); break;
                default: effect = addEffect.template operator()<te::ReverbPlugin>(); break;
            }
            if (!effect)
                return false;
            if (auto* parametric = dynamic_cast<batch2::Equaliser*>(effect.get()))
            {
                parametric->setLowGain(2);
                parametric->setMidGain1(-3);
                parametric->setHighGain(2);
            }
            effect->baseClassInitialise({ {}, rate, frames });
            chain.push_back(effect);
        }
        std::array<double, blocks> timings {};
        for (auto& elapsed : timings)
        {
            const auto start = ju::Time::getMillisecondCounterHiRes();
            for (size_t i = 0; i < chain.size(); ++i)
            {
                if (i % 8 == 0)
                    for (int channel = 0; channel < 2; ++channel)
                        buffer.copyFrom(channel, 0, input, channel, 0, frames);
                chain[i]->applyToBuffer({ &buffer, layout, 0, frames, nullptr, 0.0, {}, true, false, true, false });
            }
            elapsed = ju::Time::getMillisecondCounterHiRes() - start;
        }
        for (const auto& effect : chain)
            effect->baseClassDeinitialise();
        std::sort(timings.begin(), timings.end());
        const auto average = std::accumulate(timings.begin(), timings.end(), 0.0) / blocks;
        std::fprintf(stderr, "BATCH2 perf %d inserts, chains of up to 8: average %.3f ms, p95 %.3f ms, max %.3f ms (%.3f ms nominal buffer)\n",
            count, average, timings[blocks * 95 / 100 - 1], timings.back(), frames * 1000 / rate);
        if (!check(finite(buffer), "mixed insert workload produces finite audio"))
            return false;
    }
    return true;
}

bool runCombinedEffectsDspTest(te::Engine& engine)
{
    using namespace libraryFx;
    const ju::TemporaryFile project(".tracktionedit");
    auto edit = te::createEmptyEdit(engine, project.getFile());
    edit->ensureNumberOfAudioTracks(1);
    auto& track = *te::getAudioTracks(*edit).getFirst();
    std::array<te::Plugin::Ptr, count> plugins;
    forEachType([&]<typename Effect> {
        plugins[Effect::effectKind] = add<Effect>(track, Effect::effectKind);
    });
    if (!check(std::all_of(plugins.begin(), plugins.end(), [](const auto& p) { return p != nullptr; }), "create seven library inserts"))
        return false;

    const auto set = [&](Kind kind, const char* id, float value) {
        plugins[kind]->getAutomatableParameterByID(id)->setParameter(value, ju::sendNotification);
    };
    const auto sine = [](int channels, int frames, double frequency, double sampleRate, float amplitude) {
        Audio buffer(channels, frames);
        for (int i = 0; i < frames; ++i)
            for (int ch = 0; ch < channels; ++ch)
                buffer.setSample(ch, i, amplitude * std::sin(ju::MathConstants<double>::twoPi * frequency * i / sampleRate));
        return buffer;
    };
    const auto magnitudeAt = [](const Audio& buffer, double cyclesPerSample, int offset) {
        double real = 0, imaginary = 0;
        for (int i = offset; i < buffer.getNumSamples(); ++i)
        {
            const auto angle = ju::MathConstants<double>::twoPi * cyclesPerSample * i;
            real += std::cos(angle) * buffer.getSample(0, i);
            imaginary += std::sin(angle) * buffer.getSample(0, i);
        }
        return 2.0 * std::hypot(real, imaginary) / (buffer.getNumSamples() - offset);
    };

    for (double rate : { 44100.0, 48000.0 })
    {
        const auto samples = static_cast<int>(rate);
        Audio impulse(2, samples);
        impulse.clear();
        impulse.setSample(0, 0, 1);
        set(delay, "time", 100);
        set(delay, "feedback", 50);
        set(delay, "mix", 100);
        const auto echo = process(*plugins[delay], impulse, rate, 128);
        const auto tap = static_cast<int>(rate * .1);
        if (!check(near(echo.getSample(0, tap), 1, 1.0e-4f) && near(echo.getSample(0, tap * 2), .5f, 1.0e-4f)
            && echo.getMagnitude(1, 0, samples) == 0, "stereo delay tap spacing, feedback and channel isolation"))
            return false;
        set(delay, "time", 1);
        set(delay, "feedback", 95);
        const auto feedback = process(*plugins[delay], impulse, rate, 64);
        if (!check(finite(feedback) && feedback.getMagnitude(0, samples) <= 1.0001f
            && feedback.getMagnitude(0, samples - 512, 512) < .02f, "maximum feedback decays"))
            return false;

        for (int channels : { 1, 2 })
        {
            const auto input = sine(channels, samples, 220, rate, .28f);
            const auto boosted = process(*plugins[boost], input, rate, 128);
            if (!check(equivalent(input, boosted, 1.0e-6f), "clean boost is unity by default"))
                return false;
            set(boost, "gain", 12);
            Audio expected(input);
            expected.applyGain(ju::Decibels::decibelsToGain(12.0f));
            if (!check(equivalent(expected, process(*plugins[boost], input, rate, 128), 1.0e-5f), "clean boost gain law"))
                return false;
            set(boost, "gain", 0);

            for (const auto id : { delay, chorus, soft, mid, hard, fuzz })
            {
                auto& plugin = *plugins[id];
                Audio varying(input);
                plugin.baseClassInitialise({ {}, rate, 128 });
                plugin.reset();
                const auto layout = ju::AudioChannelSet::canonicalChannelSet(channels);
                for (int start = 0; start < samples; start += 128)
                {
                    if (start % 2048 == 0)
                        for (const auto& param : definitions[id].parameters)
                            set(id, param.id, (start / 2048) % 2 == 0 ? param.high : param.low);
                    plugin.applyToBuffer({ &varying, layout, start, std::min(128, samples - start), nullptr,
                        0, {}, true, false, true, false });
                }
                plugin.baseClassDeinitialise();
                if (!check(finite(varying) && varying.getMagnitude(0, samples) < 100,
                           "bounded mono and stereo output during live endpoint sweeps"))
                    return false;
                for (const auto& parameter : definitions[id].parameters)
                    set(id, parameter.id, parameter.initial);
            }
        }

        std::array<std::array<double, 3>, 4> harmonics {};
        for (const auto id : { soft, mid, hard, fuzz })
        {
            const auto tone = sine(1, 32768, rate / 128, rate, .36f);
            const auto output = process(*plugins[id], tone, rate, 512);
            const auto fundamental = magnitudeAt(output, 1.0 / 128, 8192);
            if (!check(fundamental > .01 && finite(output), "drive produces a bounded output with a usable fundamental"))
                return false;
            for (size_t i = 0; i < 3; ++i)
                harmonics[id - soft][i] = magnitudeAt(output, static_cast<double>(i + 2) / 128, 8192) / fundamental;
        }
        for (size_t a = 0; a < harmonics.size(); ++a)
            for (size_t b = 0; b < a; ++b)
            {
                double difference = 0;
                for (size_t harmonic = 0; harmonic < 3; ++harmonic)
                    difference += std::abs(harmonics[a][harmonic] - harmonics[b][harmonic]);
                if (!check(difference > .018, "drive transfer harmonic signatures differ at matched fundamental"))
                    return false;
            }

        set(fuzz, "bias", 80);
        Audio silence(1, 32768);
        silence.clear();
        const auto silent = process(*plugins[fuzz], silence, rate, 256);
        const auto fuzzTone = sine(1, 32768, rate / 128, rate, .4f);
        const auto fuzzOutput = process(*plugins[fuzz], fuzzTone, rate, 256);
        if (!check(silent.getMagnitude(0, silent.getNumSamples()) < 1.0e-6f
            && magnitudeAt(fuzzOutput, 0, 8192) < .001, "biased fuzz stays silent and rejects DC"))
            return false;
        set(fuzz, "bias", 0);

        const auto high = sine(1, 32768, rate * 3 / 16, rate, .65f);
        const auto hardOutput = process(*plugins[hard], high, rate, 128);
        Audio raw(high);
        const auto driveGain = ju::Decibels::decibelsToGain(12.0f);
        const auto coefficient = 1 - std::exp(-ju::MathConstants<double>::twoPi * 5000 / rate);
        double filtered = 0;
        for (int i = 0; i < raw.getNumSamples(); ++i)
        {
            filtered += coefficient * (std::clamp(raw.getSample(0, i) * driveGain, -.82f, .82f) - filtered);
            raw.setSample(0, i, static_cast<float>(filtered));
        }
        const auto alias = magnitudeAt(hardOutput, 7.0 / 16, 8192);
        const auto rawAlias = magnitudeAt(raw, 7.0 / 16, 8192);
        std::fprintf(stderr, "COMBINED alias %.0f Hz: hard clip folded third %.1f dB vs base-rate reference\n",
            rate, 20 * std::log10(std::max(1.0e-10, alias / rawAlias)));
        if (!check(alias < rawAlias * .7, "2x hard clip reduces the measured folded third"))
            return false;
        const auto fuzzHigh = process(*plugins[fuzz], high, rate, 128);
        Audio fuzzRaw(high);
        const auto fuzzGain = ju::Decibels::decibelsToGain(18.0f);
        double lowState = 0, lastIn = 0, lastOut = 0;
        const auto dc = std::exp(-ju::MathConstants<double>::twoPi * 20 / rate);
        for (int i = 0; i < fuzzRaw.getNumSamples(); ++i)
        {
            const auto x = fuzzRaw.getSample(0, i) * fuzzGain;
            const auto shaped = x >= 0 ? .9 * (1 - std::exp(-3 * x)) : -.55 * (1 - std::exp(5 * x));
            const auto highPassed = shaped - lastIn + dc * lastOut;
            lastIn = shaped;
            lastOut = highPassed;
            lowState += coefficient * (highPassed - lowState);
            fuzzRaw.setSample(0, i, static_cast<float>(lowState));
        }
        const auto fuzzAlias = magnitudeAt(fuzzHigh, 7.0 / 16, 8192);
        const auto fuzzRawAlias = magnitudeAt(fuzzRaw, 7.0 / 16, 8192);
        std::fprintf(stderr, "COMBINED alias %.0f Hz: fuzz folded third %.1f dB vs base-rate reference\n",
            rate, 20 * std::log10(std::max(1.0e-10, fuzzAlias / fuzzRawAlias)));
        if (!check(fuzzAlias < fuzzRawAlias * .7, "2x fuzz reduces the measured folded third"))
            return false;
        for (const auto kind : { soft, mid })
        {
            const auto output = process(*plugins[kind], high, rate, 128);
            const auto folded = magnitudeAt(output, 7.0 / 16, 8192);
            const auto fundamental = magnitudeAt(output, 3.0 / 16, 8192);
            std::fprintf(stderr, "COMBINED alias %.0f Hz: %s folded third %.1f dBc\n",
                rate, definitions[kind].name, 20 * std::log10(std::max(1.0e-10, folded / fundamental)));
        }

        for (const auto kind : { hard, fuzz })
        {
            auto& processor = *plugins[kind];
            set(kind, "mix", 0);
            processor.baseClassInitialise({ {}, rate, 128 });
            const auto latency = ju::roundToInt(processor.getLatencySeconds() * rate);
            processor.baseClassDeinitialise();
            auto dry = process(processor, impulse, rate, 128);
            std::fprintf(stderr, "COMBINED latency %s at %.0f: %d samples\n", definitions[kind].name, rate, latency);
            if (!check(latency > 0 && latency < 128 && near(dry.getSample(0, latency), 1, .001f)
                && near(dry.getMagnitude(0, 0, latency), 0, .001f), "dry path matches fixed oversampling latency"))
                return false;
            set(kind, "mix", 100);
        }
    }

    const ju::TemporaryFile input(".wav"), active(".wav"), dryFile(".wav"), removed(".wav"), compensated(".wav");
    if (!check(writeFixture(input.getFile()) && insertFixture(track, input.getFile()), "prepare combined chain export"))
        return false;
    const auto activeOutput = render(track, active.getFile());
    for (const auto& effect : plugins)
        effect->setEnabled(false);
    const auto bypassed = render(track, dryFile.getFile());
    for (const auto kind : { hard, fuzz })
    {
        set(kind, "mix", 0);
        plugins[kind]->setEnabled(true);
    }
    const auto compensatedDry = render(track, compensated.getFile());
    for (const auto& effect : plugins)
        effect->deleteFromParent();
    const auto dry = render(track, removed.getFile());
    if (!check(finite(activeOutput) && !equivalent(activeOutput, dry, .001f, 4096)
        && equivalent(bypassed, dry, .001f, 4096) && equivalent(compensatedDry, dry, .001f, 4096),
        "combined export compensates latency for zero wet mix and bypass"))
        return false;

    const auto rss = [] {
#if JUCE_LINUX
        for (const auto& line : ju::StringArray::fromLines(ju::File("/proc/self/status").loadFileAsString()))
            if (line.startsWith("VmRSS:"))
                return line.fromFirstOccurrenceOf(":", false, false).trimStart().getIntValue();
#endif
        return 0;
    };
    constexpr int blockFrames = 128, blocks = 160;
    constexpr double sampleRate = 48000;
    const auto source = signal(2, blockFrames, sampleRate);
    Audio buffer(2, blockFrames);
    for (int size : { 7, 32, 96 })
    {
        const auto before = rss();
        std::vector<te::Plugin::Ptr> instances;
        for (int i = 0; i < size; ++i)
            forEachType([&]<typename Effect> {
                if (i % count == Effect::effectKind)
                {
                    auto plugin = edit->getPluginCache().createNewPlugin(Effect::xmlTypeName,
                        te::PluginManager::createBuiltInPluginDescription<Effect>());
                    if (plugin)
                    {
                        plugin->baseClassInitialise({ {}, sampleRate, blockFrames });
                        instances.push_back(plugin);
                    }
                }
            });
        if (instances.size() != static_cast<size_t>(size))
            return false;
        std::array<double, blocks> timings {};
        for (auto& elapsed : timings)
        {
            const auto start = ju::Time::getMillisecondCounterHiRes();
            for (size_t i = 0; i < instances.size(); ++i)
            {
                if (i % 8 == 0)
                    for (int ch = 0; ch < 2; ++ch)
                        buffer.copyFrom(ch, 0, source, ch, 0, blockFrames);
                instances[i]->applyToBuffer({ &buffer, ju::AudioChannelSet::stereo(), 0, blockFrames,
                    nullptr, 0, {}, true, false, true, false });
            }
            elapsed = ju::Time::getMillisecondCounterHiRes() - start;
        }
        const auto incrementalRSS = std::max(0, rss() - before);
        for (const auto& instance : instances)
            instance->baseClassDeinitialise();
        std::sort(timings.begin(), timings.end());
        std::fprintf(stderr, "COMBINED perf %d inserts: mean %.3f ms p95 %.3f ms max %.3f ms RSS delta %d KiB\n",
            size, std::accumulate(timings.begin(), timings.end(), 0.0) / blocks,
            timings[blocks * 95 / 100 - 1], timings.back(), incrementalRSS);
        if (!check(finite(buffer), "mixed new-insert throughput produces finite audio"))
            return false;
    }
    return true;
}

bool runWf5cDspTest(te::Engine& engine)
{
    using Block = ju::dsp::AudioBlock<float>;
    const auto initial = [] {
        americanClean::Values values {};
        for (size_t i = 0; i < values.size(); ++i)
            values[i] = americanClean::parameters[i].initial;
        return values;
    }();
    const auto signalAt = [](int ch, int count, double cycles, float amplitude) {
        Audio buffer(ch, count);
        for (int i = 0; i < count; ++i)
            for (int channel = 0; channel < ch; ++channel)
                buffer.setSample(channel, i, amplitude * std::sin(ju::MathConstants<double>::twoPi * cycles * i));
        return buffer;
    };
    const auto magnitudeAt = [](const Audio& audio, double cycles) {
        double real = 0, imaginary = 0;
        const auto start = audio.getNumSamples() / 2;
        for (int i = start; i < audio.getNumSamples(); ++i)
        {
            const auto angle = ju::MathConstants<double>::twoPi * cycles * i;
            real += std::cos(angle) * audio.getSample(0, i);
            imaginary += std::sin(angle) * audio.getSample(0, i);
        }
        return std::hypot(real, imaginary) * 2 / (audio.getNumSamples() - start);
    };
    const auto transfer = [](Audio audio, double rate, int stages, const americanClean::Values& values) {
        americanClean::Core core;
        core.prepare({ rate, 128, 2 }, stages, values);
        Block view(audio);
        for (size_t start = 0; start < view.getNumSamples(); start += 128)
            core.process(view.getSubBlock(start, std::min<size_t>(128, view.getNumSamples() - start)), values);
        return audio;
    };
    constexpr int toneFrames = 16384;
    for (const auto rate : { 44100.0, 48000.0, 96000.0 })
    {
        const auto dry = signalAt(1, toneFrames, 3.0 / 16, .8f);
        auto hot = initial;
        hot[1] = 14;
        double nativeAlias = 0, selectedAlias = 0;
        for (int stages = 0; stages < 3; ++stages)
        {
            auto high = transfer(dry, rate, stages, hot);
            const auto fundamental = magnitudeAt(high, 3.0 / 16);
            const auto fold = 20 * std::log10(magnitudeAt(high, 7.0 / 16) / fundamental);
            americanClean::Core core;
            core.prepare({ rate, 128, 2 }, stages, initial);
            Audio buffer(2, 128);
            auto fixture = signal(2, 128, rate);
            std::array<double, 288> times;
            for (auto& elapsed : times)
            {
                for (int ch = 0; ch < 2; ++ch)
                    buffer.copyFrom(ch, 0, fixture, ch, 0, 128);
                const auto start = ju::Time::getMillisecondCounterHiRes();
                core.process(Block(buffer), initial);
                elapsed = (ju::Time::getMillisecondCounterHiRes() - start) * 1000;
            }
            std::sort(times.begin(), times.end());
            std::fprintf(stderr, "WF5C AMP %.0f %dx folded %.2f dBc latency %.0f samples p95 %.2f us\n",
                rate, 1 << stages, fold, core.latency(), times[272]);
            if (stages == 0) nativeAlias = fold;
            if (stages == americanClean::Insert::stages) selectedAlias = fold;
        }
        if (!check(selectedAlias < nativeAlias - 10, "selected oversampling reduces folded third by at least 10 dB"))
            return false;

        const auto quiet = transfer(signalAt(1, toneFrames, 1.0 / 128, .035f), rate, 1, initial);
        const auto loud = transfer(signalAt(1, toneFrames, 1.0 / 128, .28f), rate, 1, initial);
        const auto quietGain = magnitudeAt(quiet, 1.0 / 128);
        const auto loudGain = magnitudeAt(loud, 1.0 / 128);
        if (!check(loudGain > quietGain * 6 && loudGain < quietGain * 8.1,
            "clean pickup step retains transient level contrast with modest compression"))
            return false;

        for (size_t control : { 2, 3, 4, 5 })
        {
            auto low = initial, high = initial;
            high[control] = americanClean::parameters[control].high;
            low[control] = americanClean::parameters[control].low;
            const auto cycles = control == 2 ? 1.0 / 512 : control == 3 ? 1.0 / 64 : 1.0 / 8;
            const auto fixture = signalAt(2, toneFrames, cycles, .08f);
            const auto a = magnitudeAt(transfer(fixture, rate, 1, low), cycles);
            const auto b = magnitudeAt(transfer(fixture, rate, 1, high), cycles);
            if (!check(b > a * 1.1, "American Clean tone controls change their intended band"))
                return false;
        }
    }

    using Clock = std::chrono::steady_clock;
    size_t qualified = 0;
    for (const auto rate : { 44100.0, 48000.0, 96000.0 })
        for (const auto frames : { 64, 128, 256, 512 })
        {
            cabinetIR::Processor cabinet;
            cabinet.prepare({ rate, static_cast<ju::uint32>(frames), 2 }, "modelled_4x12_ceramic_room", {}, false);
            if (!check(!cabinet.missing() && cabinet.latency() == 0, "JUCE room convolution has zero algorithmic latency"))
                return false;
            Audio buffer(2, frames);
            const auto fixture = signal(2, frames, rate);
            std::array<double, 240> timings {};
            for (auto& elapsed : timings)
            {
                for (int ch = 0; ch < 2; ++ch)
                    buffer.copyFrom(ch, 0, fixture, ch, 0, frames);
                const auto start = Clock::now();
                cabinet.process(Block(buffer), false);
                elapsed = std::chrono::duration<double, std::micro>(Clock::now() - start).count();
            }
            std::sort(timings.begin(), timings.end());
            std::fprintf(stderr, "WF5C CAB %.0f %d p95 %.2f us p99 %.2f us max %.2f us\n",
                rate, frames, timings[227], timings[237], timings.back());
            if (!check(finite(buffer), "JUCE convolution finite with full room IR"))
                return false;
            ++qualified;
        }
    for (const auto& factory : cabinetIR::factories)
    {
        const auto impulse = cabinetIR::read(factory.id, {});
        const auto frames = impulse.audio.getNumSamples();
        if (!check(frames > 0 && frames <= 8192 && impulse.rate == 48000, "all licensed factory IRs embedded"))
            return false;
        cabinetIR::Processor cabinet;
        cabinet.prepare({ 48000.0, 128, 2 }, factory.id, {}, false);
        Audio output(2, frames);
        output.clear();
        output.setSample(0, 0, 1);
        Block audio(output);
        for (size_t frame = 0; frame < audio.getNumSamples(); frame += 128)
            cabinet.process(audio.getSubBlock(frame, std::min<size_t>(128, audio.getNumSamples() - frame)), false);
        for (int frame = 0; frame < frames; ++frame)
            if (!check(near(output.getSample(0, frame), impulse.audio.getSample(0, frame), 0.00003f)
                && near(output.getSample(1, frame), 0, 0.00003f), "measured cabinet impulse matches WAV and preserves channel isolation"))
                return false;
    }

    const ju::TemporaryFile userWave(".wav");
    ju::WavAudioFormat wave;
    {
        auto stream = userWave.getFile().createOutputStream();
        if (!stream)
            return false;
        std::unique_ptr<ju::AudioFormatWriter> writer(wave.createWriterFor(stream.get(), 44100, 2, 24, {}, 0));
        if (!writer)
            return false;
        stream.release();
        Audio impulses(2, 10000);
        impulses.clear();
        impulses.setSample(0, 64, .65f);
        impulses.setSample(1, 128, -.40f);
        if (!writer->writeFromAudioSampleBuffer(impulses, 0, impulses.getNumSamples()))
            return false;
    }
    const auto userId = "Samples/CabinetIR/0000000000000000.wav";
    if (!check(cabinetIR::read(userId, userWave.getFile()).truncated, "user WAV honours the time window"))
        return false;
    cabinetIR::Processor stereo;
    stereo.prepare({ 48000, 256, 2 }, userId, userWave.getFile(), false);
    Audio routed(2, 256);
    routed.clear();
    routed.setSample(0, 0, 1);
    routed.setSample(1, 0, 1);
    stereo.process(Block(routed), false);
    if (!check(routed.getMagnitude(0, 62, 17) > .25f && routed.getMagnitude(1, 132, 18) > .19f
        && routed.getMagnitude(1, 62, 17) < .001f && routed.getMagnitude(0, 132, 18) < .001f,
        "44.1 kHz stereo user IR resamples to 48 kHz with left/right routing"))
        return false;
    cabinetIR::Processor mono;
    mono.prepare({ 48000, 256, 2 }, userId, userWave.getFile(), false);
    Audio monoOutput(1, 256);
    monoOutput.clear();
    monoOutput.setSample(0, 0, 1);
    mono.process(Block(monoOutput), false);
    for (int sample = 0; sample < 256; ++sample)
        if (!check(near(monoOutput.getSample(0, sample), routed.getSample(0, sample), 1.0e-6f),
            "mono processing uses the left channel of a stereo IR"))
            return false;
    cabinetIR::Processor missing;
    missing.prepare({ 48000, 256, 2 }, userId, {}, false);
    const auto saved = routed;
    missing.process(Block(routed), false);
    if (!check(missing.missing() && equivalent(routed, saved, 1.0e-6f), "missing IR passes cabinet input through"))
        return false;

    // One stream changes cabinet while running. A bounded sample step catches a hard swap.
    cabinetIR::Processor switching;
    switching.prepare({ 48000, 128, 2 }, cabinetIR::defaultCabinet, {}, false);
    switching.request("modelled_1x15_vintage", {});
    const auto until = Clock::now() + std::chrono::seconds(2);
    while (switching.loading() && Clock::now() < until)
        ju::Thread::sleep(1);
    if (!check(!switching.loading() && !switching.missing(), "worker prepared a replacement cabinet"))
        return false;
    auto steady = signalAt(2, 8192, 1.0 / 512, .12f);
    const auto clean = steady;
    Block mixed(steady);
#if JUCE_LINUX
    const auto beginAudit = reinterpret_cast<void(*)()>(dlsym(RTLD_DEFAULT, "wf5c_begin"));
    const auto finishAudit = reinterpret_cast<void(*)(uint64_t*)>(dlsym(RTLD_DEFAULT, "wf5c_end"));
    if (beginAudit && finishAudit)
        beginAudit();
#endif
    for (size_t i = 0; i < mixed.getNumSamples(); i += 128)
        switching.process(mixed.getSubBlock(i, 128), i >= 4096);
#if JUCE_LINUX
    if (beginAudit && finishAudit)
    {
        std::array<uint64_t, 3> counts {};
        finishAudit(counts.data());
        std::fprintf(stderr, "WF5C RT switch malloc/free/blocking-lock %llu/%llu/%llu\n",
            static_cast<unsigned long long>(counts[0]), static_cast<unsigned long long>(counts[1]),
            static_cast<unsigned long long>(counts[2]));
        if (!check(counts == std::array<uint64_t, 3>{}, "cabinet callback allocation and lock audit"))
            return false;
    }
#endif
    float step = 0;
    for (int i = 1; i < steady.getNumSamples(); ++i)
        step = std::max(step, std::abs(steady.getSample(0, i) - steady.getSample(0, i - 1)));
    if (!check(step < .025f && equivalent(steady, clean, 1.0e-6f, 6144),
        "cabinet switching and bypass transition smoothly to latency-aligned dry"))
        return false;

    const ju::TemporaryFile project(".tracktionedit"), input(".wav"), exported(".wav");
    auto edit = te::createEmptyEdit(engine, project.getFile());
    edit->ensureNumberOfAudioTracks(2);
    auto& track = *te::getAudioTracks(*edit).getFirst();
    if (!check(add<americanClean::Insert>(track, 0) != nullptr && writeFixture(input.getFile())
        && insertFixture(track, input.getFile()) && finite(render(track, exported.getFile())),
        "Tracktion exports American Clean and cabinet from cold state"))
        return false;

    for (int tracks : { 1, 8, 24 })
    {
        std::vector<te::Plugin::Ptr> workload;
        const auto push = [&]<typename Effect>() {
            auto plugin = edit->getPluginCache().createNewPlugin(Effect::xmlTypeName,
                te::PluginManager::createBuiltInPluginDescription<Effect>());
            plugin->baseClassInitialise({ {}, 48000, 128 });
            workload.push_back(std::move(plugin));
        };
        for (int i = 0; i < tracks; ++i)
        {
            push.template operator()<americanClean::Insert>();
            push.template operator()<batch2::Equaliser>();
            push.template operator()<te::CompressorPlugin>();
        }
        Audio material(2, 128);
        const auto fixture = signal(2, 128, 48000);
        const auto layout = ju::AudioChannelSet::stereo();
        std::array<double, 256> timings {};
        for (auto& elapsed : timings)
        {
            const auto start = Clock::now();
            for (size_t i = 0; i < workload.size(); ++i)
            {
                if (i % 3 == 0)
                    for (int ch = 0; ch < 2; ++ch)
                        material.copyFrom(ch, 0, fixture, ch, 0, 128);
                workload[i]->applyToBuffer({ &material, layout, 0, 128, nullptr, 0, {}, true, false, true, false });
            }
            elapsed = std::chrono::duration<double, std::milli>(Clock::now() - start).count();
        }
#if JUCE_LINUX
        if (beginAudit && finishAudit)
        {
            std::array<uint64_t, 3> counts {};
            beginAudit();
            for (int block = 0; block < 64; ++block)
                workload.front()->applyToBuffer({ &material, layout, 0, 128, nullptr, 0, {}, true, false, true, false });
            finishAudit(counts.data());
            std::fprintf(stderr, "WF5C RT amp malloc/free/blocking-lock %llu/%llu/%llu\n",
                static_cast<unsigned long long>(counts[0]), static_cast<unsigned long long>(counts[1]),
                static_cast<unsigned long long>(counts[2]));
            if (!check(counts == std::array<uint64_t, 3>{}, "amp callback allocation and lock audit"))
                return false;
        }
#endif
        for (auto& item : workload)
            item->baseClassDeinitialise();
        std::sort(timings.begin(), timings.end());
        std::fprintf(stderr, "WF5C MIX %d amps + %d native effects p95 %.3f ms p99 %.3f ms max %.3f ms\n",
            tracks, tracks * 2, timings[242], timings[252], timings.back());
        if (!check(finite(material), "mixed native and amp workload is finite"))
            return false;
    }
    return qualified == 12;
}

bool runWf5c3AmplifierTest(te::Engine& engine)
{
    using namespace americanClean;
    constexpr int rate = 48000, blockSize = 128, frames = 16384;
    const auto sine = [](double frequency, float peak, int channels = 2) {
        Audio result(channels, frames);
        for (int ch = 0; ch < channels; ++ch)
            for (int i = 0; i < frames; ++i)
                result.setSample(ch, i, peak * std::sin(2 * std::numbers::pi_v<double> * frequency * i / rate));
        return result;
    };
    const auto db = [](double value) { return 20 * std::log10(std::max(1.0e-12, value)); };
    const auto spectral = [](const Audio& data, double frequency) {
        double re = 0, im = 0;
        for (int i = frames / 2; i < frames; ++i)
        {
            const double phase = 2 * std::numbers::pi_v<double> * frequency * i / rate;
            re += data.getSample(0, i) * std::cos(phase);
            im += data.getSample(0, i) * std::sin(phase);
        }
        return std::max(1.0e-12, std::hypot(re, im));
    };
    const auto defaults = [](Model model) {
        Knobs result {};
        const auto definitions = Insert::definitionsFor(model);
        for (size_t i = 0; i < definitions.size(); ++i)
            result[i] = definitions[i].initial;
        return result;
    };
    const auto rms = [](const Audio& data) { return data.getRMSLevel(0, frames / 2, frames / 2); };
    const auto fixture = signal(2, blockSize, rate);
    const auto recorded = [](const char* name, std::array<double, 256>& times, float latency) {
        std::sort(times.begin(), times.end());
        std::fprintf(stderr, "WF5C3 TIME %s P95 %.3f ms P99 %.3f ms max %.3f ms latency %.0f samples\n",
            name, times[243], times[253], times.back(), latency);
    };

    const std::array models { Model::classA, Model::modern, Model::bass };
    const std::array names { "ClassA", "Modern", "Bass" };
    for (size_t i = 0; i < models.size(); ++i)
    {
        const auto model = models[i];
        const auto count = Insert::definitionsFor(model).size();
        const auto settings = defaults(model);
        const auto processVoice = [&](int stages, Audio data, const Knobs& values, double sampleRate = 48000) {
            AmplifierVoice voice(model);
            voice.prepare({ sampleRate, blockSize, 2 }, values, count, stages);
            for (int frame = 0; frame < frames; frame += blockSize)
                voice.process(Block(data).getSubBlock(frame, blockSize), values);
            return data;
        };
        const auto production = AmplifierVoice::productionStages(model);
        const auto ref = processVoice(production, sine(375, .18f), settings);
        const auto soft = processVoice(production, sine(375, .045f), settings);
        const auto low = processVoice(production, sine(46.875, .095f), settings);
        const auto treble = processVoice(production, sine(4500, .095f), settings);
        auto fullGain = settings;
        fullGain[1] = Insert::definitionsFor(model)[1].high;
        const auto stressed = processVoice(production, signal(2, frames, rate), fullGain);
        const auto mono = processVoice(production, sine(375, .18f, 1), settings, 44100);
        if (!check(finite(ref) && finite(soft) && finite(low) && finite(treble) && finite(stressed)
            && finite(mono) && rms(ref) > .01f && rms(soft) > .001f && stressed.getMagnitude(0, frames) < 2.5f,
            "amp is stable and audible in mono/stereo and at max gain"))
            return false;
        const auto fundamental = spectral(ref, 375);
        std::fprintf(stderr, "WF5C3 RESPONSE %s RMS %.2f dBFS step %.2f dB H2 %.2f dBc H3 %.2f dBc low %.2f dBFS top %.2f dBFS\n",
            names[i], db(rms(ref)), db(rms(ref) / rms(soft)), db(spectral(ref, 750) / fundamental),
            db(spectral(ref, 1125) / fundamental), db(rms(low)), db(rms(treble)));

        if (model == Model::classA)
        {
            auto cut = settings;
            cut[4] = 10;
            const auto rolled = processVoice(production, sine(4500, .095f), cut);
            if (!check(rms(rolled) < .78f * rms(treble), "Class A power-stage Cut reduces high-frequency response"))
                return false;
        }
        if (model == Model::bass && !check(rms(low) > rms(treble) * 1.15f, "Vintage Bass retains its low foundation"))
            return false;

        for (int stages : { 0, 1, 2 })
        {
            const auto high = processVoice(stages, sine(9000, .45f), fullGain);
            const auto folded = db(spectral(high, 21000) / spectral(high, 9000));
            AmplifierVoice voice(model);
            voice.prepare({ rate, blockSize, 2 }, settings, count, stages);
            Audio work(2, blockSize);
            std::array<double, 256> times {};
            for (auto& time : times)
            {
                for (int ch = 0; ch < 2; ++ch)
                    work.copyFrom(ch, 0, fixture, ch, 0, blockSize);
                const auto start = std::chrono::steady_clock::now();
                voice.process(Block(work), settings);
                time = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
            }
            const auto label = ju::String(names[i]) + "-" + ju::String(1 << stages) + "x";
            std::fprintf(stderr, "WF5C3 FOLD %s %.2f dBc\n", label.toRawUTF8(), folded);
            recorded(label.toRawUTF8(), times, voice.latency());
        }
    }

    {
        NativePlexi plexi;
        const PlexiKnobs values { 0, 12, 5, 6, 5, 5, -6 };
        plexi.prepare({ rate, blockSize, 2 }, values);
        Audio work(2, blockSize);
        std::array<double, 256> times {};
        for (auto& time : times)
        {
            for (int ch = 0; ch < 2; ++ch)
                work.copyFrom(ch, 0, fixture, ch, 0, blockSize);
            const auto start = std::chrono::steady_clock::now();
            plexi.process(Block(work), values);
            time = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
        }
        recorded("Plexi-native", times, plexi.latency());
    }

    auto edit = te::createEmptyEdit(engine, ju::File{});
    edit->ensureNumberOfAudioTracks(1);
    auto& track = *te::getAudioTracks(*edit)[0];
    const std::array<te::Plugin::Ptr, 5> amps {
        add<Insert>(track, 0), add<BritishPlexi>(track, 1), add<BritishClassA>(track, 2),
        add<ModernHighGain>(track, 3), add<VintageBass>(track, 4)
    };
    if (!check(std::all_of(amps.begin(), amps.end(), [](const auto& p) { return p != nullptr; }), "five amp types register"))
        return false;
    const auto testSignal = signal(2, frames, rate);
    const ju::TemporaryFile input(".wav"), exported(".wav");
    if (!check(writeFixture(input.getFile()) && insertFixture(track, input.getFile()), "amp render fixture"))
        return false;
    for (auto& amp : amps)
        amp->setEnabled(false);
    for (size_t i = 2; i < amps.size(); ++i)
    {
        auto& amp = *amps[i];
        const auto cab = process(amp, testSignal, rate, blockSize);
        amp.state.setProperty(cabinetIR::bypass, true, nullptr);
        const auto direct = process(amp, testSignal, rate, blockSize);
        amp.state.removeProperty(cabinetIR::bypass, nullptr);
        amp.setEnabled(true);
        const auto bounce = render(track, exported.getFile());
        amp.setEnabled(false);
        if (!check(finite(bounce) && bounce.getMagnitude(0, bounce.getNumSamples()) > .001f
            && finite(cab) && finite(direct) && !equivalent(cab, direct, .0003f, frames / 2),
            "new amp export and independent cabinet bypass"))
            return false;
    }

    auto& plexi = *amps[1];
    plexi.state.setProperty(retiredComparison::variant, true, nullptr);
    const auto dry = process(plexi, testSignal, rate, blockSize);
    plexi.state.removeProperty(retiredComparison::variant, nullptr);
    const auto wet = process(plexi, testSignal, rate, blockSize);
    if (!check(!equivalent(wet, dry, .0003f) && near(dry.getSample(0, 99), testSignal.getSample(0, 95)),
        "retired Plexi passes latency-aligned dry signal"))
        return false;
    auto retiredFuzz = add<libraryFx::Insert<libraryFx::fuzz>>(track, 5);
    if (!retiredFuzz)
        return false;
    retiredFuzz->state.setProperty(retiredComparison::variant, true, nullptr);
    const auto fuzzDry = process(*retiredFuzz, testSignal, rate, blockSize);
    if (!check(near(fuzzDry.getSample(0, 99), testSignal.getSample(0, 95)), "retired fuzz passes latency-aligned dry signal"))
        return false;

#if JUCE_LINUX
    const auto beginAudit = reinterpret_cast<void(*)()>(dlsym(RTLD_DEFAULT, "wf5c_begin"));
    const auto finishAudit = reinterpret_cast<void(*)(uint64_t*)>(dlsym(RTLD_DEFAULT, "wf5c_end"));
    std::array<uint64_t, 3> total {};
#endif
    const auto layout = ju::AudioChannelSet::stereo();
    for (const auto& amp : amps)
    {
        amp->baseClassInitialise({ {}, rate, blockSize });
        auto work = fixture;
        const auto gain = amp->getAutomatableParameterByID("drive");
        for (int i = 0; i < 32; ++i)
        {
            gain->setParameter(i % 2 != 0 ? gain->getValueRange().getEnd() : 0, ju::sendNotification);
#if JUCE_LINUX
            if (beginAudit && finishAudit)
                beginAudit();
#endif
            amp->applyToBuffer({ &work, layout, 0, blockSize, nullptr, 0, {}, true, false, false, false });
#if JUCE_LINUX
            if (beginAudit && finishAudit)
            {
                std::array<uint64_t, 3> counts {};
                finishAudit(counts.data());
                for (size_t index = 0; index < total.size(); ++index)
                    total[index] += counts[index];
            }
#endif
            if (!check(finite(work), "live gain moves remain finite"))
                return false;
        }
        amp->baseClassDeinitialise();
    }
#if JUCE_LINUX
    if (beginAudit && finishAudit)
    {
        std::fprintf(stderr, "WF5C3 RT allocations/free/locks %llu/%llu/%llu\n",
            static_cast<unsigned long long>(total[0]), static_cast<unsigned long long>(total[1]),
            static_cast<unsigned long long>(total[2]));
        if (!check(total == std::array<uint64_t, 3>{}, "amp callbacks avoid wrapped allocation and blocking locks"))
            return false;
    }
#endif

    for (const int count : { 1, 8, 24, 48 })
    {
        using Chain = std::vector<te::Plugin::Ptr>;
        std::vector<Chain> chains(count == 48 ? 24 : count);
        const auto push = [&]<typename Effect>(Chain& chain) {
            auto effect = edit->getPluginCache().createNewPlugin(Effect::xmlTypeName,
                te::PluginManager::createBuiltInPluginDescription<Effect>());
            effect->baseClassInitialise({ {}, rate, blockSize });
            chain.push_back(std::move(effect));
        };
        for (size_t i = 0; i < chains.size(); ++i)
        {
            auto& chain = chains[i];
            if (count == 48 || i % 3 == 0)
                switch (i % amps.size())
                {
                    case 0: push.template operator()<Insert>(chain); break;
                    case 1: push.template operator()<BritishPlexi>(chain); break;
                    case 2: push.template operator()<BritishClassA>(chain); break;
                    case 3: push.template operator()<ModernHighGain>(chain); break;
                    case 4: push.template operator()<VintageBass>(chain); break;
                }
            push.template operator()<batch2::Equaliser>(chain);
            push.template operator()<libraryFx::Insert<libraryFx::soft>>(chain);
        }
        Audio work(2, blockSize);
        std::array<double, 256> times {};
        for (auto& time : times)
        {
            const auto start = std::chrono::steady_clock::now();
            for (auto& chain : chains)
            {
                for (int ch = 0; ch < 2; ++ch)
                    work.copyFrom(ch, 0, fixture, ch, 0, blockSize);
                for (const auto& effect : chain)
                    effect->applyToBuffer({ &work, layout, 0, blockSize, nullptr, 0, {}, true, false, false, false });
            }
            time = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
        }
        for (auto& chain : chains)
            for (const auto& effect : chain)
                effect->baseClassDeinitialise();
        recorded(count == 48 ? "24-amp-stress" : (ju::String(count) + "-mixed-tracks").toRawUTF8(), times, 0);
        if (!check(finite(work), "mixed amp chain remains finite"))
            return false;
    }
    return true;
}

bool runWf5c5ModulationTest(te::Engine& engine)
{
    using namespace libraryFx;
    const ju::TemporaryFile project(".tracktionedit");
    auto edit = te::createEmptyEdit(engine, project.getFile());
    edit->ensureNumberOfAudioTracks(1);
    auto& track = *te::getAudioTracks(*edit).getFirst();
    std::array<te::Plugin::Ptr, count> plugins;
    forEachType([&]<typename Effect> {
        if constexpr (Effect::effectKind < boost || (Effect::effectKind >= flanger && Effect::effectKind <= wah))
            plugins[Effect::effectKind] = add<Effect>(track, static_cast<int>(Effect::effectKind));
    });
    const auto set = [&](Kind kind, const char* id, float value) {
        plugins[kind]->getAutomatableParameterByID(id)->setParameter(value, ju::sendNotification);
    };
    const std::array effects { flanger, phaser, tremolo, vibrato, doubler, wah };
    for (const auto kind : effects)
    {
        if (!check(plugins[kind] != nullptr, "modulation insert registered"))
            return false;
        for (const auto rate : { 44100, 48000, 96000 })
            for (int frames : { 64, 128, 512 })
                for (int channels : { 1, 2 })
                {
                    for (const auto& parameter : definitions[kind].parameters)
                        set(kind, parameter.id, parameter.initial);
                    const auto source = signal(channels, 4096, rate);
                    const auto wet = process(*plugins[kind], source, rate, frames);
                    if (!check(finite(wet) && !equivalent(source, wet, .00001f),
                        "every modulation effect processes mono and stereo at all qualified rates"))
                        return false;
                    for (const auto& parameter : definitions[kind].parameters)
                        set(kind, parameter.id, parameter.high);
                    const auto extreme = process(*plugins[kind], source, rate, frames);
                    if (!check(finite(extreme) && extreme.getMagnitude(0, extreme.getNumSamples()) < 20,
                        "maximum controls and feedback remain bounded"))
                        return false;
                }
        for (const auto& parameter : definitions[kind].parameters)
            set(kind, parameter.id, parameter.initial);
    }

    constexpr double rate = 48000;
    constexpr int frames = 128;
    const auto layout = ju::AudioChannelSet::stereo();
    const auto bpmAtZero = [&](double bpm) {
        edit->tempoSequence.getTempoAt(te::TimePosition{}).setBpm(bpm);
        edit->tempoSequence.getBpmAt({});
        ju::MessageManager::getInstance()->runDispatchLoopUntil(70);
    };
    bpmAtZero(120);
    set(delay, "sync", 1);
    set(delay, "division", 10);
    set(delay, "feedback", 0);
    set(delay, "mix", 100);
    auto impulse = Audio(2, 36000);
    impulse.clear();
    impulse.setSample(0, 0, 1);
    const auto dotted = process(*plugins[delay], impulse, rate, frames);
    bpmAtZero(150);
    const auto faster = process(*plugins[delay], impulse, rate, frames);
    if (!check(near(dotted.getSample(0, 18000), 1.f, .001f)
            && near(faster.getSample(0, 14400), 1.f, .001f)
            && near(syncedPeriod(120, 8), 1.f / 3, 1e-6f) && near(syncedPeriod(20, 1), 18.f, 1e-6f),
            "tempo updates reach delay and yield exact dotted/triplet arithmetic"))
        return false;
    // Keep the same prepared delay alive while moving into a new tempo region.
    edit->tempoSequence.insertTempo(te::BeatPosition::fromBeats(8), 200, 0);
    edit->tempoSequence.getBpmAt(te::TimePosition::fromSeconds(10));
    ju::MessageManager::getInstance()->runDispatchLoopUntil(70);
    {
        auto& running = *plugins[delay];
        running.baseClassInitialise({ {}, rate, frames });
        const ju::ScopeGuard stop { [&] { running.baseClassDeinitialise(); } };
        Audio movement(2, 48000);
        movement.clear();
        const auto positionAt = [](int frame) {
            return te::TimePosition::fromSeconds((frame < 4096 ? 0.0 : 10.0) + frame / 48000.0);
        };
        movement.setSample(0, 8192, 1.f);
        for (int frame = 0; frame < movement.getNumSamples(); frame += frames)
        {
            const auto start = positionAt(frame);
            running.applyToBuffer({ &movement, layout, frame, std::min(frames, movement.getNumSamples() - frame),
                nullptr, 0, { start, start + te::TimeDuration::fromSeconds(frames / rate) }, true, false, false, false });
        }
        if (!check(near(movement.getSample(0, 8192 + 10800), 1.f, .001f)
            && near(movement.getSample(0, 8192 + 14400), 0.f, .001f),
            "a prepared delay follows tempo at a different render position"))
            return false;
    }
    set(chorus, "sync", 1);
    set(chorus, "division", 17);
    const auto chorusBefore = process(*plugins[chorus], signal(2, 8192, rate), rate, frames);
    bpmAtZero(220);
    const auto chorusAfter = process(*plugins[chorus], signal(2, 8192, rate), rate, frames);
    if (!check(!equivalent(chorusBefore, chorusAfter, .0001f), "Chorus follows project tempo"))
        return false;
    set(tremolo, "sync", 1);
    set(tremolo, "division", 6);
    set(tremolo, "depth", 100);
    set(tremolo, "spread", 0);
    auto dc = Audio(2, 48000);
    for (int channel = 0; channel < 2; ++channel)
        std::fill_n(dc.getWritePointer(channel), dc.getNumSamples(), .5f);
    bpmAtZero(120);
    const auto pulsed = process(*plugins[tremolo], dc, rate, frames);
    if (!check(near(pulsed.getSample(0, 0), .5f, .001f)
        && near(pulsed.getSample(0, 12000), 0.f, .01f), "quarter-note tremolo phase speed"))
        return false;
    set(vibrato, "pitchDepth", 0);
    const auto centred = process(*plugins[vibrato], impulse, rate, frames);
    if (!check(near(centred.getSample(0, 864), 1.f, .001f), "zero-pitch vibrato matches fixed latency"))
        return false;
    const auto source = signal(1, 8192, rate);
    Audio doubledInput(2, source.getNumSamples());
    for (int channel = 0; channel < 2; ++channel)
        doubledInput.copyFrom(channel, 0, source, 0, 0, source.getNumSamples());
    const auto doubled = process(*plugins[doubler], doubledInput, rate, frames);
    Audio fold(1, source.getNumSamples());
    fold.copyFrom(0, 0, doubled, 0, 0, source.getNumSamples());
    fold.addFrom(0, 0, doubled, 1, 0, source.getNumSamples());
    fold.applyGain(.5f);
    const auto foldRatio = fold.getRMSLevel(0, 2048, 6144) / source.getRMSLevel(0, 2048, 6144);
    if (!check(foldRatio > .45f && foldRatio < 1.4f, "Doubler default mono fold retains usable level"))
        return false;
    auto low = source;
    low.applyGain(.08f);
    auto soft = process(*plugins[wah], low, rate, frames);
    soft.applyGain(12.5f);
    const auto hard = process(*plugins[wah], source, rate, frames);
    if (!check(!equivalent(soft, hard, .008f, 4096), "Auto Wah sweep responds to input level"))
        return false;
    std::fprintf(stderr, "WF5C5 MONO doubler fold RMS ratio %.4f\n", foldRatio);

    const ju::TemporaryFile input(".wav"), exported(".wav"), dryExport(".wav");
    for (auto& plugin : plugins)
        if (plugin)
            plugin->setEnabled(plugin == plugins[phaser]);
    if (!check(writeFixture(input.getFile()) && insertFixture(track, input.getFile()), "modulation render fixture"))
        return false;
    const auto fxRender = render(track, exported.getFile());
    plugins[phaser]->setEnabled(false);
    const auto dry = render(track, dryExport.getFile());
    if (!check(finite(dry) && finite(fxRender) && !equivalent(dry, fxRender, .0001f), "insert renders through Tracktion export"))
        return false;

#if JUCE_LINUX
    const auto auditBegin = reinterpret_cast<void(*)()>(dlsym(RTLD_DEFAULT, "wf5c_begin"));
    const auto auditEnd = reinterpret_cast<void(*)(uint64_t*)>(dlsym(RTLD_DEFAULT, "wf5c_end"));
    std::array<uint64_t, 3> total {};
#endif
    Audio work(2, frames);
    work.clear();
    const auto material = signal(2, frames, rate);
    for (const auto kind : { delay, chorus, flanger, phaser, tremolo, vibrato, doubler, wah })
    {
        const auto& plug = plugins[kind];
        plug->baseClassInitialise({ {}, rate, frames });
        for (int i = 0; i < 96; ++i)
        {
            const auto& spec = definitions[kind].parameters.front();
            set(kind, spec.id, i % 2 ? spec.low : spec.high);
#if JUCE_LINUX
            if (auditBegin && auditEnd) auditBegin();
#endif
            plug->applyToBuffer({ &work, layout, 0, frames, nullptr, 0, {}, true, false, false, false });
#if JUCE_LINUX
            if (auditBegin && auditEnd)
            {
                std::array<uint64_t, 3> observed {};
                auditEnd(observed.data());
                for (size_t n = 0; n < observed.size(); ++n)
                    total[n] += observed[n];
            }
#endif
            if (!check(finite(work), "live parameter changes remain finite"))
                return false;
            for (int channel = 0; channel < 2; ++channel)
                work.copyFrom(channel, 0, material, channel, 0, frames);
        }
        plug->baseClassDeinitialise();
    }
#if JUCE_LINUX
    if (auditBegin && auditEnd)
    {
        std::fprintf(stderr, "WF5C5 RT allocations/free/locks %llu/%llu/%llu\n",
            static_cast<unsigned long long>(total[0]), static_cast<unsigned long long>(total[1]),
            static_cast<unsigned long long>(total[2]));
        if (!check(total == std::array<uint64_t, 3>{}, "steady-state callback avoids wrapped operations"))
            return false;
    }
#endif

    for (int tracks : { 8, 16, 24 })
    {
        std::vector<std::array<te::Plugin::Ptr, 2>> chains(static_cast<size_t>(tracks));
        for (int i = 0; i < tracks; ++i)
        {
            forEachType([&]<typename Effect> {
                if (effects[static_cast<size_t>(i) % effects.size()] == Effect::effectKind)
                    chains[static_cast<size_t>(i)][0] = edit->getPluginCache().createNewPlugin(Effect::xmlTypeName,
                        te::PluginManager::createBuiltInPluginDescription<Effect>());
            });
            if (i % 4 == 0)
                chains[static_cast<size_t>(i)][1] = edit->getPluginCache().createNewPlugin(americanClean::BritishPlexi::xmlTypeName,
                    te::PluginManager::createBuiltInPluginDescription<americanClean::BritishPlexi>());
            else
                chains[static_cast<size_t>(i)][1] = edit->getPluginCache().createNewPlugin(batch2::Equaliser::xmlTypeName,
                    te::PluginManager::createBuiltInPluginDescription<batch2::Equaliser>());
        }
        for (auto& chain : chains)
            for (auto& plugin : chain)
                plugin->baseClassInitialise({ {}, rate, frames });
        std::array<double, 256> times {};
        for (auto& time : times)
        {
            const auto start = std::chrono::steady_clock::now();
            for (auto& chain : chains)
            {
                for (int ch = 0; ch < 2; ++ch)
                    work.copyFrom(ch, 0, material, ch, 0, frames);
                for (auto& plugin : chain)
                    plugin->applyToBuffer({ &work, layout, 0, frames, nullptr, 0, {}, true, false, false, false });
            }
            time = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
        }
        for (auto& chain : chains)
            for (auto& plugin : chain)
                plugin->baseClassDeinitialise();
        std::sort(times.begin(), times.end());
        std::fprintf(stderr, "WF5C5 TIME %d P95 %.3f ms P99 %.3f ms max %.3f ms\n", tracks, times[243], times[253], times.back());
    }
    return true;
}

bool runWf5c6b1RatTest(te::Engine& engine)
{
    using namespace libraryFx;
    const ju::TemporaryFile project(".tracktionedit");
    auto edit = te::createEmptyEdit(engine, project.getFile());
    edit->ensureNumberOfAudioTracks(1);
    auto& track = *te::getAudioTracks(*edit).getFirst();
    auto pedal = add<Insert<rat>>(track, 0);
    if (!check(pedal != nullptr, "RAT-style insert registered"))
        return false;
    const auto set = [&](const char* id, float value) {
        pedal->getAutomatableParameterByID(id)->setParameter(value, ju::sendNotification);
    };
    for (const auto& spec : ratParameters)
    {
        const auto parameter = pedal->getAutomatableParameterByID(spec.id);
        if (!check(parameter != nullptr && near(parameter->getCurrentValue(), spec.initial)
            && near(parameter->getValueRange().getStart(), spec.low)
            && near(parameter->getValueRange().getEnd(), spec.high), "RAT parameter limits/defaults"))
            return false;
    }

    for (const auto rate : { 44100, 48000, 96000 })
        for (const auto channels : { 1, 2 })
        {
            const auto source = signal(channels, 4096, rate);
            set("distortion", 10);
            set("filter", 0);
            const auto reference = process(*pedal, source, rate, 128);
            if (!check(near(static_cast<float>(rate * pedal->getLatencySeconds()), 4, .001f),
                "four-sample oversampling latency reported to Tracktion"))
                return false;
            for (const auto block : { 64, 512 })
                if (!check(equivalent(reference, process(*pedal, source, rate, block), .000002f),
                    "RAT output invariant across block size and independently initialized runs"))
                    return false;
            set("filter", 10);
            const auto dark = process(*pedal, source, rate, 128);
            if (!check(dark.getRMSLevel(0, 1024, 3072) < reference.getRMSLevel(0, 1024, 3072),
                "increasing Filter reduces high-frequency energy"))
                return false;
            set("distortion", 0);
            const auto lowDrive = process(*pedal, source, rate, 128);
            if (!check(finite(lowDrive) && !equivalent(lowDrive, dark, .0001f, 1024),
                "low and high distortion settings differ"))
                return false;
        }

    const ju::TemporaryFile input(".wav"), wetFile(".wav"), dryFile(".wav"), removedFile(".wav");
    if (!check(writeFixture(input.getFile()) && insertFixture(track, input.getFile()), "RAT export fixture"))
        return false;
    set("distortion", 6);
    set("filter", 4);
    const auto wet = render(track, wetFile.getFile());
    pedal->setEnabled(false);
    const auto bypassed = render(track, dryFile.getFile());
    pedal->deleteFromParent();
    const auto removed = render(track, removedFile.getFile());
    if (!check(finite(wet) && !equivalent(wet, bypassed, .0001f, 4096)
        && equivalent(bypassed, removed, .0001f, 4096), "RAT wet export, bypass and removed dry export"))
        return false;

    constexpr auto rate = 48000.;
    constexpr int frames = 128;
    const auto material = signal(2, frames, rate);
    std::vector<RatProcessor> processors(8);
    const RatProcessor::Values initial { 6, 4, -3 };
    for (auto& processor : processors)
        processor.prepare({ rate, frames, 2 }, initial);
    Audio work(2, frames);
    std::array<double, 720> timing {};
#if JUCE_LINUX
    const auto begin = reinterpret_cast<void(*)()>(dlsym(RTLD_DEFAULT, "wf5c_begin"));
    const auto end = reinterpret_cast<void(*)(uint64_t*)>(dlsym(RTLD_DEFAULT, "wf5c_end"));
    std::array<uint64_t, 3> total {};
#endif
    for (const auto instances : { 1, 8 })
        for (const bool sweep : { false, true })
        {
            const ju::ScopedNoDenormals noDenormals;
            for (size_t i = 0; i < timing.size(); ++i)
            {
                const RatProcessor::Values settings = sweep ? RatProcessor::Values {
                    i % 2 ? 0.f : 10.f, i % 2 ? 10.f : 0.f, i % 2 ? -24.f : 12.f } : initial;
                auto elapsed = 0.;
                for (int j = 0; j < instances; ++j)
                {
                    work.makeCopyOf(material, true);
#if JUCE_LINUX
                    if (begin && end) begin();
#endif
                    const auto start = std::chrono::steady_clock::now();
                    processors[static_cast<size_t>(j)].process(RatProcessor::Block(work), settings);
                    elapsed += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
#if JUCE_LINUX
                    if (begin && end)
                    {
                        std::array<uint64_t, 3> counts {};
                        end(counts.data());
                        for (size_t k = 0; k < counts.size(); ++k)
                            total[k] += counts[k];
                    }
#endif
                    if (!check(finite(work) && work.getMagnitude(0, frames) < 3, "RAT parameter sweep bounded"))
                        return false;
                }
                timing[i] = elapsed;
            }
            std::sort(timing.begin(), timing.end());
            std::fprintf(stderr, "WF5C6B1 RT %d %s P95/P99/max ms %.4f %.4f %.4f\n", instances,
                sweep ? "sweep" : "steady", timing[683], timing[712], timing.back());
        }
#if JUCE_LINUX
    if (begin && end)
    {
        std::fprintf(stderr, "WF5C6B1 RT allocations/free/locks %llu/%llu/%llu\n",
            static_cast<unsigned long long>(total[0]), static_cast<unsigned long long>(total[1]),
            static_cast<unsigned long long>(total[2]));
        if (!check(total == std::array<uint64_t, 3>{}, "RAT callback avoids wrapped operations"))
            return false;
    }
#endif
    // Sequential per-track processing approximates a graph callback without audio I/O or scheduling.
    using Chain = std::vector<te::Plugin::Ptr>;
    for (const int tracks : { 8, 16, 24 })
    {
        std::vector<Chain> chains(static_cast<size_t>(tracks));
        const auto append = [&]<typename Effect>(Chain& chain) {
            auto plugin = edit->getPluginCache().createNewPlugin(Effect::xmlTypeName,
                te::PluginManager::createBuiltInPluginDescription<Effect>());
            plugin->baseClassInitialise({ {}, rate, frames });
            chain.push_back(std::move(plugin));
        };
        const ju::ScopeGuard deinitialise{ [&] {
            for (auto& chain : chains)
                for (auto& plugin : chain)
                    plugin->baseClassDeinitialise();
        } };
        for (int i = 0; i < tracks; ++i)
        {
            auto& chain = chains[static_cast<size_t>(i)];
            if (i % 4 == 0)
            {
                append.template operator()<Insert<rat>>(chain);
                append.template operator()<americanClean::BritishPlexi>(chain);
            }
            else if (i % 4 == 1)
            {
                append.template operator()<Insert<hard>>(chain);
                append.template operator()<americanClean::Insert>(chain);
            }
            else if (i % 4 == 2)
                append.template operator()<Insert<delay>>(chain);
            append.template operator()<batch2::Equaliser>(chain);
        }
        const auto layout = ju::AudioChannelSet::stereo();
        std::array<double, 256> times {};
        for (auto& time : times)
        {
            const auto start = std::chrono::steady_clock::now();
            for (auto& chain : chains)
            {
                work.makeCopyOf(material, true);
                for (const auto& plugin : chain)
                    plugin->applyToBuffer({ &work, layout, 0, frames, nullptr, 0, {}, true, false, false, false });
            }
            time = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
            if (!check(finite(work), "RAT mixed-track workload remains finite"))
                return false;
        }
        std::sort(times.begin(), times.end());
        std::fprintf(stderr, "WF5C6B1 MIX %d P95/P99/max ms %.4f %.4f %.4f\n",
            tracks, times[243], times[253], times.back());
    }
    return true;
}
