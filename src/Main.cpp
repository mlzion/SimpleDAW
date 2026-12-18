// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

#include <JuceHeader.h>
#include <tracktion_graph/tracktion_graph.h>
#include <tracktion_engine/playback/graph/tracktion_TracktionEngineNode.h>
#include <tracktion_engine/playback/graph/tracktion_EditNodeBuilder.h>
#include <tracktion_engine/playback/graph/tracktion_TracktionNodePlayer.h>
#include "MidiPlaybackNotes.h"
#include "VmiProtocol.h"
#include "VmiMidiPort.h"
#include "LinuxAudioStartup.h"
#include <memory>
#include <variant>
#include <array>
#include <cstdio>
#include <charconv>
#include <cstring>
#include <filesystem>
#include <numeric>
#include <set>
#include <thread>

namespace te = tracktion;
namespace ju = juce;
#include "WorkMonitor.h"
#include "DiagnosticRecorder.h"
#include "DrumMaster.h"
#include "AudioRouting.h"
#include "MixerAutomation.h"
#include "TunerWindow.h"
#include "Batch2Effects.h"
#include "LibraryEffects.h"
#include "AmericanClean.h"
#if SIMPLEDAW_ENABLE_SOUNDFONT
#include "EffectParameterStyle.h"
#include "LevelMeter.h"
#include "SoundFontLibrary.h"
#include "SoundFontEditor.h"
#endif

bool runEffectsFoundationTest(te::Engine&);
bool runBatch2DspTest(te::Engine&);
bool runCombinedEffectsDspTest(te::Engine&);
bool runWf5cDspTest(te::Engine&);
bool runWf5c3AmplifierTest(te::Engine&);
bool runWf5c5ModulationTest(te::Engine&);
bool runWf5c6b1RatTest(te::Engine&);

const ju::Identifier trackTypeProperty("simpleDawTrackType");

void ensureTypedAudioTracks(te::Edit& edit, int count)
{
    const auto existing = te::getAudioTracks(edit);
    edit.ensureNumberOfAudioTracks(count);
    for (auto* track : te::getAudioTracks(edit))
        if (!existing.contains(track))
            track->state.setProperty(trackTypeProperty, "Audio", nullptr);
}

namespace
{
// Keep native clip names intact for editing and Tracktion's recording numbering.
ju::String clipDisplayName(const ju::String& name)
{
    const ju::String prefix("Recording ");
    const auto start = name.lastIndexOf(prefix);
    if (start < 0 || (start > 0 && name[start - 1] != ' '))
        return name;
    const auto suffix = name.substring(start + prefix.length());
    if (suffix.isEmpty() || !ju::CharacterFunctions::isDigit(suffix[0]))
        return name;
    return name.substring(0, start) + "Rec " + suffix;
}

#include "PianoRoll.h"
#include "DrumPattern.h"
#include "ExternalPluginWindow.h"

constexpr int maxTracks = 24;
constexpr const char* applicationTitle = "SimpleDAW v" SIMPLEDAW_RELEASE_VERSION;

class SimpleDawUIBehaviour final : public te::UIBehaviour
{
public:
    inline static thread_local WorkMonitor* exportMonitor = nullptr;

    std::unique_ptr<ju::Component> createPluginWindow(te::PluginWindowState& state) override
    {
        if (auto* window = dynamic_cast<te::Plugin::WindowState*>(&state))
            if (auto* plugin = dynamic_cast<te::ExternalPlugin*>(&window->plugin); plugin && plugin->isVST3())
                if (auto* processor = plugin->getWrappedAudioProcessor())
                    return ExternalPluginWindow::create(*window, *processor);
        return {};
    }

    void runTaskWithProgressBar(te::ThreadPoolJobWithProgress& job) override
    {
        auto* render = exportMonitor ? dynamic_cast<te::Renderer::RenderTask*>(&job) : nullptr;
        while (job.runJob() == ju::ThreadPoolJob::jobNeedsRunningAgain)
            if (render)
                exportMonitor->renderProgress(render->getCurrentTaskProgress());
    }
};

const ju::Identifier managedProjectProperty("simpleDawManagedProject");
const ju::Identifier midiVelocityProperty("simpleDawMidiVelocity");
const ju::Identifier midiTransposeProperty("simpleDawMidiTranspose");

class SimpleDawEngineBehaviour final : public te::EngineBehaviour
{
public:
    explicit SimpleDawEngineBehaviour(bool testingIn) : testing(testingIn) {}
    bool canScanPluginsOutOfProcess() override { return true; }
    bool autoInitialiseDeviceManager() override { return !testing; }

    te::EditLimits getEditLimits() override
    {
        auto limits = te::EngineBehaviour::getEditLimits();
        limits.maxNumMasterPlugins = 10; // Eight inserts, channel EQ and protected mute.
        return limits;
    }

    bool shouldProcessAuxSendWhenTrackIsMuted(te::AuxSendPlugin& send) override
    {
        return !audioRouting::isInternal(send);
    }
#if JUCE_LINUX
    LinuxAudioStartup* startup = nullptr;

    bool initialiseLinuxAudio(ju::AudioDeviceManager& manager, const ju::XmlElement* setup) override
    {
        return startup && startup->initialise(manager, setup);
    }
#endif

    ju::MidiMessageSequence createPlaybackMidiSequence(const te::MidiList& list, te::MidiClip& clip,
        te::MidiList::TimeBase timeBase, bool generateMPE) override
    {
        auto source = te::MidiList::createDefaultPlaybackMidiSequence(list, clip, timeBase, generateMPE);
        const int velocity = ju::jlimit(0, 200, static_cast<int>(clip.state.getProperty(midiVelocityProperty, 100)));
        const int transpose = ju::jlimit(-24, 24, static_cast<int>(clip.state.getProperty(midiTransposeProperty, 0)));
        if (velocity == 100 && transpose == 0)
            return source;

        ju::MidiMessageSequence playback;
        simpleDaw::MidiPlaybackNotes notes;
        for (const auto* event : source)
        {
            auto message = event->message;
            if (notes.map(message, transpose, velocity, [&](ju::MidiMessage off) { playback.addEvent(off); }))
                playback.addEvent(message);
        }
        return playback;
    }

private:
    bool testing;
};

bool insertAudio(te::AudioTrack& track, const ju::File& file, te::TimePosition start = {},
                 std::function<void(te::AudioClipBase&)> initialise = {})
{
    te::AudioFile audio(track.edit.engine, file);
    if (!audio.isValid() || audio.getLength() <= 0.0)
        return false;

    auto clip = track.insertWaveClip(file.getFileNameWithoutExtension(), file,
        {{ start, start + te::TimeDuration::fromSeconds(audio.getLength()) }, {}}, false);
    if (!clip)
        return false;
    if (initialise)
        initialise(*clip);
    return true;
}

template<typename PluginType>
bool insertBuiltIn(te::PluginList& list, bool synth = false, int index = 0)
{
    auto plugin = list.getEdit().getPluginCache().createNewPlugin(PluginType::xmlTypeName,
        te::PluginManager::createBuiltInPluginDescription<PluginType>(synth));
    return plugin != nullptr && list.insertPlugin(plugin->state, index) != nullptr;
}

template<typename PluginType>
bool insertBuiltIn(te::AudioTrack& track, bool synth = false, int index = 0)
{
    return insertBuiltIn<PluginType>(track.pluginList, synth, index);
}

bool exportWave(te::Edit& edit, const ju::File& destination, bool paused = false)
{
    if (edit.getLength().inSeconds() <= 0.0)
        return false;

    ju::TemporaryFile output(destination);
    ju::WavAudioFormat wave;
    mixerAutomation::followTransport(edit, true, {});
    const ju::ScopeGuard restoreMix { [&] {
        mixerAutomation::followTransport(edit, paused, edit.getTransport().getPosition());
    } };
    const te::Edit::ScopedRenderStatus rendering(edit, true);
    te::Renderer::Parameters options(edit);
    options.destFile = output.getFile();
    options.audioFormat = &wave;
    options.time = {{}, edit.getLength()};
    options.tracksToDo = te::toBitSet(te::getAllTracks(edit));
    options.canRenderInMono = false;
    options.useMasterPlugins = true;
    options.bitDepth = 24;
    return te::Renderer::renderToFile("Export stereo WAV", options) == output.getFile()
        && output.overwriteTargetFileWithTemporary();
}

bool writeTestWave(const ju::File& file, int frames = 4410)
{
    ju::WavAudioFormat wave;
    std::unique_ptr<ju::OutputStream> stream = file.createOutputStream();
    if (!stream)
        return false;
    std::unique_ptr<ju::AudioFormatWriter> writer(
        wave.createWriterFor(stream.get(), 44100.0, 1, 16, {}, 0));
    if (!writer)
        return false;
    stream.release();
    ju::AudioBuffer<float> samples(1, frames);
    for (int i = 0; i < samples.getNumSamples(); ++i)
        samples.setSample(0, i, 0.15f * std::sin(ju::MathConstants<float>::twoPi * i / 100.0f));
    return writer->writeFromAudioSampleBuffer(samples, 0, samples.getNumSamples());
}

#include "../tests/AudioRouting.inc"

bool smokeTest(te::Engine& engine)
{
    auto folder = ju::File::getSpecialLocation(ju::File::tempDirectory)
        .getNonexistentChildFile("SimpleDAW-test", {});
    if (folder.createDirectory().failed())
        return false;

    const ju::ScopeGuard cleanup{[&] { folder.deleteRecursively(); }};
    auto input = folder.getChildFile("input.wav");
    if (!writeTestWave(input))
        return false;

    auto path = folder.getChildFile("test.tracktionedit");
    auto edit = te::createEmptyEdit(engine, path);
    ensureTypedAudioTracks(*edit, 2);
    const auto tracks = te::getAudioTracks(*edit);
    if (tracks.size() != 2 || !insertAudio(*tracks[0], input) || !insertAudio(*tracks[1], input)
        || !insertBuiltIn<te::ReverbPlugin>(*tracks[0])
        || !te::EditFileOperations(*edit).save(false, true, false))
        return false;

    edit.reset();
    edit = te::loadEditFromFile(engine, path);
    const auto reopened = te::getAudioTracks(*edit);
    if (reopened.size() != 2 || reopened[0]->getClips().size() != 1 || reopened[1]->getClips().size() != 1)
        return false;

    bool reverbReopened = false;
    for (auto* plugin : reopened[0]->pluginList.getPlugins())
        reverbReopened |= plugin->getPluginType() == te::ReverbPlugin::xmlTypeName;
    if (!reverbReopened)
        return false;

    auto output = folder.getChildFile("mix.wav");
    if (!exportWave(*edit, output))
        return false;

    ju::WavAudioFormat wave;
    std::unique_ptr<ju::AudioFormatReader> reader(wave.createReaderFor(output.createInputStream().release(), true));
    if (!reader || reader->numChannels != 2 || reader->sampleRate != 44100.0
        || reader->bitsPerSample != 24 || reader->lengthInSamples < 4410)
        return false;

    ju::AudioBuffer<float> samples(2, 4410);
    return reader->read(&samples, 0, samples.getNumSamples(), 0, true, true)
        && samples.getMagnitude(0, samples.getNumSamples()) > 0.01f;
}

class DeviceSetup final : public ju::Component
{
public:
    explicit DeviceSetup(ju::AudioDeviceManager& managerIn, DiagnosticRecorder* recorder = nullptr) : manager(managerIn), diagnostics(recorder)
    {
        addAndMakeVisible(refresh);
        refresh.onClick = [this] { refreshDevices(); };
#if JUCE_WINDOWS && ! JUCE_ASIO
        addAndMakeVisible(driverHelp);
        driverHelp.setText("Windows Audio uses WASAPI. ASIO is unavailable in this build.",
                           ju::dontSendNotification);
#endif
        refreshDevices();
        setSize(540, 600);
    }

    static std::unique_ptr<ju::DialogWindow> createDialog(ju::AudioDeviceManager& manager, ju::Component* owner, DiagnosticRecorder* recorder = nullptr)
    {
        ju::DialogWindow::LaunchOptions options;
        options.dialogTitle = "Audio and MIDI devices";
        options.dialogBackgroundColour = ju::Colours::darkgrey;
        options.componentToCentreAround = owner;
        options.useNativeTitleBar = true;
        options.content.setOwned(new DeviceSetup(manager, recorder));
        return std::unique_ptr<ju::DialogWindow>(options.create());
    }

    static bool test(te::Engine& engine);

    void resized() override
    {
        auto area = getLocalBounds().reduced(12);
        refresh.setBounds(area.removeFromTop(32).removeFromLeft(155));
#if JUCE_WINDOWS && ! JUCE_ASIO
        driverHelp.setBounds(area.removeFromTop(28));
#endif
        if (selector)
            selector->setBounds(area);
    }

private:
    void refreshDevices()
    {
        // Scan only. The manager retains its active device and saved setup.
        const auto start = diagnostics && diagnostics->enabled(DiagnosticRecorder::engine) ? ju::Time::getMillisecondCounterHiRes() : 0;
        for (auto* type : manager.getAvailableDeviceTypes())
            type->scanForDevices();
        if (start != 0)
            diagnostics->event(DiagnosticRecorder::engine, "Audio device enumeration", ju::Time::getMillisecondCounterHiRes() - start);

        selector.reset();
        selector = std::make_unique<ju::AudioDeviceSelectorComponent>(manager,
            0, 32, 2, 32, true, false, true, false);
        addAndMakeVisible(*selector);
        resized();
    }

    ju::AudioDeviceManager& manager;
    DiagnosticRecorder* diagnostics;
    ju::TextButton refresh { "Refresh Devices" };
#if JUCE_WINDOWS && ! JUCE_ASIO
    ju::Label driverHelp;
#endif
    std::unique_ptr<ju::AudioDeviceSelectorComponent> selector;
};

bool DeviceSetup::test(te::Engine& engine)
{
    auto& devices = engine.getDeviceManager();
    devices.getHostedAudioDeviceInterface().initialise({});
    devices.dispatchPendingUpdates();
    auto& manager = devices.deviceManager;
    auto* activeDevice = manager.getCurrentAudioDevice();
    if (activeDevice == nullptr || manager.getCurrentAudioDeviceType() != "Hosted Device")
        return false;

    const auto findCombo = [](ju::Component& component, const auto& match, const auto& find) -> ju::ComboBox* {
        for (auto* child : component.getChildren())
        {
            if (auto* box = dynamic_cast<ju::ComboBox*>(child); box && match(*box))
                return box;
            if (auto* box = find(*child, match, find))
                return box;
        }
        return nullptr;
    };
    const auto isDeviceBox = [](const ju::ComboBox& box) {
        return box.getItemText(0) == "Hosted Device" && box.indexOfItemId(-1) >= 0;
    };

    const auto drainMessages = [] {
        ju::MessageManager::getInstance()->runDispatchLoopUntil(40);
    };
    const ju::TemporaryFile project(".tracktionedit");
    auto edit = te::createEmptyEdit(engine, project.getFile());
    edit->getTransport().ensureContextAllocated();

    auto dialog = createDialog(manager, nullptr);
    dialog->enterModalState(true);
    auto& setup = *static_cast<DeviceSetup*>(dialog->getContentComponent());
    const auto original = manager.getAudioDeviceSetup();

    // Use the real message queue and the same visible dialog across repeated
    // changes, with an Edit playback context attached to the DeviceManager.
    for (int i = 0; i < 3; ++i)
        for (int id : { -1, 1 })
        {
            auto* choice = findCombo(*setup.selector, isDeviceBox, findCombo);
            if (!choice)
                return false;
            choice->setSelectedId(id, ju::sendNotificationAsync);
            drainMessages();
            choice = findCombo(*setup.selector, isDeviceBox, findCombo);
            if (!choice || choice->getSelectedId() != id
                || (manager.getCurrentAudioDevice() != nullptr) != (id == 1))
                return false;
        }
    if (manager.getAudioDeviceSetup().outputDeviceName != original.outputDeviceName)
        return false;

    // A driver can fall back to its supported rate or buffer. A control
    // rebuild must reflect that result without emitting another change.
    struct ChangeCount final : ju::ComboBox::Listener
    {
        void comboBoxChanged(ju::ComboBox*) override { ++count; }
        int count = 0;
    };
    for (const auto* pattern : { " Hz", " samples (" })
    {
        auto* choice = findCombo(*setup.selector, [pattern](const ju::ComboBox& box) {
            return box.getItemText(0).contains(pattern);
        }, findCombo);
        if (!choice || choice->getSelectedId() <= 0)
            return false;
        const auto actual = choice->getSelectedId();
        ChangeCount changes;
        choice->addListener(&changes);
        const ju::ScopeGuard removeListener { [&] { choice->removeListener(&changes); } };
        constexpr int unsupported = 99999;
        choice->addItem("Unsupported test value", unsupported);
        choice->setSelectedId(unsupported, ju::sendNotificationAsync);
        drainMessages();
        drainMessages();
        if (choice->getSelectedId() != actual || changes.count != 1)
            return false;
    }

    auto* beforeRefreshDevice = manager.getCurrentAudioDevice();
    const auto beforeRefresh = manager.getAudioDeviceSetup();
    const auto saved = manager.createStateXml();
    setup.refresh.onClick();
    drainMessages();
    const auto restored = manager.createStateXml();
    if (manager.getCurrentAudioDevice() != beforeRefreshDevice || manager.getAudioDeviceSetup() != beforeRefresh
        || !saved || !restored || !saved->isEquivalentTo(restored.get(), true))
        return false;

    // MIDI inventory is refreshed independently of the selected audio endpoint.
    auto* midiInputs = setup.selector->getMidiInputSelectorListBox();
    const auto availableMidi = ju::MidiInput::getAvailableDevices();
    if (!midiInputs || midiInputs->getListBoxModel()->getNumRows() != availableMidi.size())
        return false;

    dialog->closeButtonPressed();
    drainMessages();
    if (dialog->isVisible() || dialog->isCurrentlyModal())
        return false;
    dialog.reset();
    const auto persisted = engine.getPropertyStorage().getXmlProperty(te::SettingID::audio_device_setup);
    if (!persisted || !persisted->isEquivalentTo(saved.get(), true))
        return false;
    edit.reset();
    manager.closeAudioDevice();
    if (manager.initialise(2, 2, persisted.get(), false).isNotEmpty())
        return false;
    drainMessages();
    return manager.getCurrentAudioDevice() && manager.getAudioDeviceSetup() == beforeRefresh;
}

#if JUCE_LINUX
// Used by the offline ALSA fixture. The device manager mixes its test sound
// after the registered callback, so the fixture verifies it at the PCM sink.
static bool testLinuxAlsa(bool duplex)
{
    ju::AudioDeviceManager manager;
    ju::AudioDeviceManager::AudioDeviceSetup setup;
    setup.outputDeviceName = "SimpleDAW L0 Output";
    setup.inputDeviceName = duplex ? "SimpleDAW L0 Input" : "";
    setup.sampleRate = 48000;
    setup.bufferSize = 256;
    setup.useDefaultInputChannels = setup.useDefaultOutputChannels = false;
    setup.inputChannels.setRange(0, duplex ? 2 : 0, true);
    setup.outputChannels.setRange(0, 2, true);
    (void) manager.getAvailableDeviceTypes();
    manager.setCurrentAudioDeviceType("ALSA", false);
    const auto error = manager.setAudioDeviceSetup(setup, true);
    auto* device = manager.getCurrentAudioDevice();
    if (error.isNotEmpty() || device == nullptr || !device->isOpen())
    {
        std::fprintf(stderr, "ALSA fixture could not open: %s\n", error.toRawUTF8());
        return false;
    }

    struct Counter final : ju::AudioIODeviceCallback
    {
        std::atomic<int> blocks { 0 };
        void audioDeviceAboutToStart(ju::AudioIODevice*) override {}
        void audioDeviceStopped() override {}
        void audioDeviceIOCallbackWithContext(const float* const*, int, float* const* output,
                                              int outputs, int frames,
                                              const ju::AudioIODeviceCallbackContext&) override
        {
            for (int channel = 0; channel < outputs; ++channel)
                if (output[channel] != nullptr)
                    ju::FloatVectorOperations::clear(output[channel], frames);
            ++blocks;
        }
    } counter;
    manager.addAudioCallback(&counter);
    const auto rate = device->getCurrentSampleRate();
    const auto buffer = device->getCurrentBufferSizeSamples();
    const auto inputs = device->getActiveInputChannels().countNumberOfSetBits();
    const auto outputs = device->getActiveOutputChannels().countNumberOfSetBits();
    const auto wait = [](int ms) { ju::MessageManager::getInstance()->runDispatchLoopUntil(ms); };
    wait(100);
    const auto before = counter.blocks.load();
    manager.playTestSound();
    wait(650);
    const auto midway = counter.blocks.load();
    wait(650);
    const auto after = counter.blocks.load();
    manager.removeAudioCallback(&counter);
    manager.closeAudioDevice();
    std::fprintf(stderr, "ALSA %s: %.0f Hz / %d frames, %d inputs / %d outputs, callbacks %d -> %d -> %d\n",
                 duplex ? "duplex" : "output-only", rate, buffer, inputs, outputs, before, midway, after);
    return rate == setup.sampleRate && buffer == setup.bufferSize && inputs == (duplex ? 2 : 0)
        && outputs == 2 && before > 0 && midway > before && after > midway;
}
#endif

#include "../tests/DrumMaster.inc"
#include "ParameterSlider.h"
#include "LevelMeter.h"
#include "EffectParameterStyle.h"
#include "ParameterPresetStore.h"
#include "EffectsEditor.h"
#include "PluginBrowser.h"

class MainGui final : public ju::Component, private ju::Timer, private ju::MenuBarModel,
                      private ju::ApplicationCommandTarget, private te::TransportControl::Listener
{
    #include "MainGui.inc"
    #include "DiagnosticsWindow.inc"

private:
    using FileAction = std::function<void(const ju::File&)>;

    void report(const ju::String& text)
    {
        if (diagnostics.enabled(DiagnosticRecorder::warnings)
            && (text.startsWithIgnoreCase("Could not") || text.startsWithIgnoreCase("Error")
                || text.startsWithIgnoreCase("Failed") || text == noPlaybackOutputMessage))
            diagnostics.event(DiagnosticRecorder::warnings, text);
        status.setText(text, ju::dontSendNotification);
    }

    bool ready()
    {
        if (!edit)
            report("Create or open a project first");
        else if (countInPending())
            report("Stop the count-in first");
        else if (edit->getTransport().isRecording())
            report("Stop recording first");
        else if (edit->getTransport().isPlaying())
            report("Stop playback first");
        else
            return true;
        return false;
    }

    void chooseFile(const ju::String& title, const ju::String& filter, int flags, FileAction action, DefaultFolder folder)
    {
        const auto directory = chooserFolder(folder);
        if (directory == ju::File{})
            return;
#if JUCE_LINUX
        jassert(ju::MessageManager::getInstance()->isThisTheMessageThread());
        if (chooser)
            return;

        // The internal chooser stays in this component's peer on Linux, so
        // opening it does not map another compositor-managed X11 window.
        chooser = std::make_unique<ju::FileChooser>(title,
            directory, filter, false, false, this);
        const ju::Component::SafePointer<MainGui> owner(this);
        chooser->launchAsync(flags, [owner, action = std::move(action)](const ju::FileChooser& dialog) {
            // The pinned JUCE implementation still holds its modal component
            // during this callback. Complete after that callback unwinds.
            ju::MessageManager::callAsync([owner, file = dialog.getResult(), action] {
                if (auto* gui = owner.getComponent())
                {
                    gui->chooser.reset();
                    if (file != ju::File{})
                        action(file);
                }
            });
        });
#else
        chooser = std::make_unique<ju::FileChooser>(title,
            directory, filter);
        chooser->launchAsync(flags, [action = std::move(action)](const ju::FileChooser& dialog) {
            if (auto file = dialog.getResult(); file != ju::File{})
                action(file);
        });
#endif
    }

    void chooseProject(bool create)
    {
        if (edit && !ready())
            return;
        chooseFile(create ? "Create project" : "Open project", "*.tracktionedit",
            ju::FileBrowserComponent::canSelectFiles
                | (create ? ju::FileBrowserComponent::saveMode : ju::FileBrowserComponent::openMode),
            [this, create](const ju::File& choice) {
                openProjectFile(create ? choice.withFileExtension("tracktionedit") : choice, create);
            }, DefaultFolder::projects);
    }

    bool openProjectFile(const ju::File& choice, bool create)
    {
        if (edit && !ready())
            return false;
        const auto fail = [this](const ju::String& message) {
            report(message);
            return false;
        };
        const DiagnosticRecorder::Scope timing(diagnostics, DiagnosticRecorder::project, create ? "Create project" : "Open project");
        WorkMonitor::Operation operation(monitor, create ? "Creating project" : "Loading project");
        const auto file = create ? managedProjectFile(choice) : choice;
        if (create && file.getParentDirectory().exists())
            return fail("Choose a new project folder name");
        if (!create)
        {
            if (!file.existsAsFile())
                return fail("Project unavailable: " + file.getFullPathName());
            const auto xml = ju::parseXML(file);
            if (!xml || !xml->hasTagName("EDIT"))
                return fail("Could not read this project");
        }
        if (!confirmProjectChanges())
            return false;

        if (create && !reserveProjectFolder(file.getParentDirectory()))
            return false;
        auto next = create ? te::createEmptyEdit(engine, file) : te::loadEditFromFile(engine, file);
        if (!next)
            return fail("Could not open project");
        if (create)
        {
            next->state.setProperty(managedProjectProperty, true, nullptr);
            ensureTypedAudioTracks(*next, 1);
        }
        if (!validTrackTypes(*next))
            return fail("Project contains a missing or invalid track type or incompatible clips");
        if (!drumMaster::provision(*next, create))
            return fail("Could not prepare the Master Drum Track");
        if (!audioRouting::prepare(*next))
            return fail("Could not prepare audio routing");
        if (create && !te::EditFileOperations(*next).save(false, true, false))
            return fail("Could not create project file");
        setProject(std::move(next), file);
        rememberProject(file);
        report("Project ready");
        warnUnavailablePlugins();
        return true;
    }

    static ju::ValueTree projectProperties(const ju::ValueTree& state)
    {
        ju::ValueTree properties(state.getType());
        properties.copyPropertiesFrom(state, nullptr);
        for (const auto& property : { te::IDs::lastSignificantChange, te::IDs::modifiedBy, te::IDs::appVersion })
            properties.removeProperty(property, nullptr);
        return properties;
    }

    bool differsFromCheckpoint() const
    {
        const EffectTiming comparison(diagnostics, DiagnosticRecorder::project, "Dirty-state comparison");
        // Compare live subtrees in place. Only the save checkpoint needs a deep copy.
        const auto& live = edit->state;
        if (!savedProjectState.isValid() || !projectProperties(live).isEquivalentTo(projectProperties(savedProjectState)))
            return true;
        int index = 0;
        for (auto child : live)
        {
            if (child.hasType(te::IDs::TRANSPORT))
                continue;
            if (index >= savedProjectState.getNumChildren() || !child.isEquivalentTo(savedProjectState.getChild(index++)))
                return true;
        }
        return index != savedProjectState.getNumChildren();
    }

    bool hasProjectChanges()
    {
        edit->getUndoManager().dispatchPendingMessages();
        if (differsFromCheckpoint())
            return true;

        // Vendor edits can change only the processor's private state. Check at
        // project close or replacement, outside the periodic title refresh.
        for (auto* plugin : te::getAllPlugins(*edit, false))
            if (auto* external = dynamic_cast<te::ExternalPlugin*>(plugin);
                external && external->isVST3() && external->getAudioPluginInstance())
                external->flushPluginStateToValueTree();

        return differsFromCheckpoint();
    }

    void setSavedProjectCheckpoint()
    {
        savedProjectState = edit->state.createCopy();
        if (const auto transport = savedProjectState.getChildWithName(te::IDs::TRANSPORT); transport.isValid())
            savedProjectState.removeChild(transport, nullptr);
        projectTitleRevision = {};
        updateProjectTitle(true);
    }

    void updateProjectTitle(bool force = false)
    {
        auto* window = findParentComponentOfClass<ju::DocumentWindow>();
        if (!edit || !window)
            return;
        if (force)
            edit->getUndoManager().dispatchPendingMessages();
        const auto revision = edit->getTimeOfLastChange();
        if (!force && revision == projectTitleRevision)
            return;
        const auto dirty = differsFromCheckpoint();
        projectTitleRevision = edit->getTimeOfLastChange();
        const auto title = ju::String(applicationTitle) + " - " + projectFile.getFileName() + (dirty ? "*" : "");
        if (window->getName() != title)
            window->setName(title);
    }

    bool confirmProjectChanges()
    {
        if (!edit)
            return true;
        if (!ready())
            return false;

        if (!hasProjectChanges())
            return true;

        const int choice = ju::AlertWindow::showYesNoCancelBox(ju::MessageBoxIconType::QuestionIcon,
            "Unsaved changes", "Save changes to " + projectFile.getFileName() + "?",
            "Save", "Discard", "Cancel", this);
        return choice == 2 || (choice == 1 && save());
    }

    te::AudioTrack* selectedTrack()
    {
        if (!ready())
            return nullptr;
        auto* track = trackAt(selection);
        if (!track)
            report("Select a track first");
        return track;
    }

    bool hasPlaybackOutput()
    {
        auto& manager = engine.getDeviceManager().deviceManager;
        auto* device = manager.getCurrentAudioDevice();
        return device && device->isOpen() && device->isPlaying()
            && manager.getAudioDeviceSetup().outputDeviceName.isNotEmpty()
            && !manager.getAudioDeviceSetup().outputChannels.isZero()
            && !device->getActiveOutputChannels().isZero()
            && device->getCurrentSampleRate() > 0.0 && device->getCurrentBufferSizeSamples() > 0;
    }

    static constexpr auto noPlaybackOutputMessage =
        "No active audio output. Select one in Settings > Audio and MIDI Devices.";

    void reportNoPlaybackOutput()
    {
        report(noPlaybackOutputMessage);
    }

    void configureDevices()
    {
        if (edit && !ready())
            return;

        if (deviceSetupDialog && deviceSetupDialog->isVisible())
        {
            deviceSetupDialog->toFront(true);
            return;
        }

        deviceSetupDialog = DeviceSetup::createDialog(engine.getDeviceManager().deviceManager, this, &diagnostics);
        deviceSetupDialog->enterModalState(true);
    }

    void armInput(bool midi)
    {
        if (!edit || edit->getTransport().isRecording())
            return;
        const bool playing = edit->getTransport().isPlaying();
        if (midi && playing)
            return;
        auto* track = actionTrack();
        if (!track || drumMaster::isDrum(*track))
            return;

        if (const auto error = placementError(midi ? TrackType::midi : TrackType::audio, *track); error.isNotEmpty())
            return warnPlacement(error);

        auto& devices = engine.getDeviceManager();
        if (midi)
        {
            for (const auto& input : devices.getMidiInDevices())
                if (input->getDeviceType() == te::InputDevice::physicalMidiDevice)
                    input->setEnabled(true);
        }
        else if (!playing)
        {
            for (int i = 0; i < devices.getNumWaveInDevices(); ++i)
                if (auto* input = devices.getWaveInDevice(i))
                    input->setEnabled(true);
        }

        edit->getTransport().ensureContextAllocated();
        ju::PopupMenu menu;
        ju::StringArray choices;
        const auto trackID = track->itemID;
        const auto type = midi ? te::InputDevice::physicalMidiDevice : te::InputDevice::waveDevice;
        for (auto* instance : edit->getAllInputDevices())
        {
            auto& device = instance->getInputDevice();
            if (device.getDeviceType() == type && device.isEnabled())
            {
                choices.add(device.getDeviceID());
                const bool armed = isArmed(*instance, trackID);
                menu.addItem(choices.size(), inputRouteLabel(device), !playing || armed, armed);
            }
        }

        if (choices.isEmpty())
            return report("No input available. Check Devices and try again");

        const int choice = menu.show();
        if (choice == 0)
            return;

        if (!edit || edit->getTransport().isRecording())
            return;
        track = te::findAudioTrackForID(*edit, trackID);
        if (!track)
            return;

        for (auto* input : edit->getAllInputDevices())
            if (input->getInputDevice().getDeviceType() == type
                && input->getInputDevice().getDeviceID() == choices[choice - 1])
            {
                if (edit->getTransport().isPlaying() && !isArmed(*input, trackID))
                    return report("Stop playback before assigning a new input");
                const auto inputName = input->getInputDevice().getName();
                if (const auto result = toggleInput(*input, *track, &diagnostics); result.failed())
                    return report(result.getErrorMessage());
                report(inputName + (isArmed(*input, trackID) ? " armed on " : " removed from ") + track->getName());
                updateControls();
                return;
            }
        report("The selected input is no longer available");
    }

    void showMonitoringReport()
    {
        auto& manager = engine.getDeviceManager().deviceManager;
        auto* device = manager.getCurrentAudioDevice();
        if (!device)
            return report("Open Audio and MIDI Devices to select an interface first");

        const auto rate = device->getCurrentSampleRate();
        if (rate <= 0.0)
            return report("The selected audio device is inactive");
        const auto samples = [rate](int n) {
            return ju::String(n) + " samples (" + ju::String(n * 1000.0 / rate, 2) + " ms)";
        };
        const auto setup = manager.getAudioDeviceSetup();
        auto detail = manager.getCurrentAudioDeviceType()
            + "\nInput: " + setup.inputDeviceName + " / " + ju::String(device->getActiveInputChannels().countNumberOfSetBits()) + " ch"
            + "\nOutput: " + setup.outputDeviceName + " / " + ju::String(device->getActiveOutputChannels().countNumberOfSetBits()) + " ch"
            + "\nSample rate: " + ju::String(rate, 0) + " Hz"
            + "\nProcessing buffer: " + samples(device->getCurrentBufferSizeSamples())
            + "\nDriver input delay: " + samples(device->getInputLatencyInSamples())
            + "\nDriver output delay: " + samples(device->getOutputLatencyInSamples());

        if (edit)
        {
            if (auto* context = edit->getTransport().getCurrentPlaybackContext())
                detail += "\nTracktion graph latency: " + samples(context->getLatencySamples());
            if (auto* track = trackAt(selection))
            {
                detail += "\n\nSelected track: " + track->getName();
                bool routed = false;
                for (auto* input : edit->getAllInputDevices())
                    if (input->getInputDevice().getDeviceType() == te::InputDevice::waveDevice
                        && input->getTargets().contains(track->itemID))
                    {
                        routed = true;
                        const auto& source = input->getInputDevice();
                        using Mode = te::InputDevice::MonitorMode;
                        const auto mode = source.getMonitorMode();
                        const auto* label = mode == Mode::automatic ? "Auto" : mode == Mode::on ? "On" : "Off";
                        detail += "\n" + source.getName() + " - " + (isArmed(*input, track->itemID) ? "armed" : "disarmed")
                            + ", monitor " + label + (input->isLivePlayEnabled(*track) ? " (audible)" : " (inactive)");
                    }
                if (!routed)
                    detail += "\nNo physical audio input routed to this track.";
            }

            for (auto* plugin : te::getAllPlugins(*edit, true))
                if (plugin->isEnabled() && plugin->getLatencySeconds() > 0.0)
                {
                    auto* owner = plugin->getOwnerTrack();
                    detail += "\n" + (owner ? owner->getName() : ju::String("Master")) + " / " + plugin->getName()
                        + ": " + ju::String(plugin->getLatencySeconds() * 1000.0, 2) + " ms";
                }
        }
        detail += "\n\nReported delays are component values. Measuring guitar-to-speaker delay requires the interface.";
        ju::AlertWindow::showMessageBoxAsync(ju::MessageBoxIconType::InfoIcon, "Audio Monitoring Report", detail);
    }

    #include "AudioPunch.inc"

    void record(bool restarting = false)
    {
        if (!ready() || countInPending() || edit->getTransport().isRecording())
            return;

        if (edit->recordingPunchInOut && (!timeSelection || timeSelection->isEmpty()))
            return report("Drag across the ruler to select the punch range");
        if (edit->recordingPunchInOut && editCursor >= timeSelection->getStart())
            return warnPunch("Place the edit cursor before the punch selection.");
        PunchDestinations destinations;
        if (paused && !edit->recordingPunchInOut)
            editCursor = edit->getTransport().getPosition();

        // Reopening an edit can restore arming before the first playback context exists.
        edit->getTransport().ensureContextAllocated();
#if SIMPLEDAW_ENABLE_SOUNDFONT
        if (!restarting && !edit->getTransport().isPlaying() && soundFontLoadsPending())
        {
            pendingSoundFontPlay = false;
            pendingSoundFontRecord = true;
            return report("Loading SoundFont instruments...");
        }
#endif
        bool armed = false, midiArmed = false, audioArmed = false;
        for (auto* instance : edit->getAllInputDevices())
            for (auto* track : te::getAudioTracks(*edit))
                if (isArmed(*instance, track->itemID))
                {
                    const auto deviceType = instance->getInputDevice().getDeviceType();
                    const auto type = deviceType == te::InputDevice::waveDevice || deviceType == te::InputDevice::trackWaveDevice
                        ? TrackType::audio : TrackType::midi;
                    if (const auto error = placementError(type, *track); error.isNotEmpty())
                        return warnPlacement(error);
                    if (edit->recordingPunchInOut)
                    {
                        auto& destination = destinations[track->itemID];
                        ++destination.inputs;
                        destination.midi = type == TrackType::midi;
                    }
                    audioArmed |= type == TrackType::audio;
                    midiArmed |= type == TrackType::midi;
                    armed = true;
                }
        if (edit->recordingPunchInOut && loopEnabled() && midiArmed && audioArmed)
            return warnPunch("Repeated Punch requires either audio or MIDI inputs only.");
        if (restarting && (!edit->recordingPunchInOut || destinations.empty()))
            return;
        if (armed)
        {
            if (managedProject())
                if (const auto result = prepareProjectDirectories(projectFile.getParentDirectory()); result.failed())
                    return report(result.getErrorMessage());
            pianoRoll.stopAudition();
            pianoRoll.cancelGesture();
            auto& transport = edit->getTransport();
            const bool newStart = !transport.isPlaying();
            if (newStart && !hasPlaybackOutput())
                return reportNoPlaybackOutput();
            if (!destinations.empty())
            {
                const auto rate = engine.getDeviceManager().getSampleRate();
                if (rate <= 0)
                    return reportNoPlaybackOutput();
                const auto snap = [rate](te::TimePosition pos) {
                    return te::TimePosition::fromSamples(tracktion::toSamples(pos, rate), rate);
                };
                const te::TimeRange window { snap(timeSelection->getStart()), snap(timeSelection->getEnd()) };
                if (window.isEmpty() || snap(editCursor) >= window.getStart())
                    return warnPunch("Place the edit cursor at least one sample before a valid punch selection.");
                if (loopEnabled() && window.getLength().inSeconds() < 2.0)
                    return warnPunch("Select at least two seconds for repeated Punch.");
                if (restarting)
                {
                    if (!prepareNextPass(destinations, window))
                        return warnPunch("Punch destinations or recording window changed.");
                }
                else if (!preparePunch(std::move(destinations), window))
                    return;
                if (repeatPunch)
                    edit->simpleDawMetronome.punchEndFrame.store(tracktion::toSamples(window.getEnd(), rate),
                                                                  std::memory_order_release);
                transport.setLoopRange(midiArmed ? window : *timeSelection);
            }
            const auto target = transport.looping.get() ? transport.getLoopRange().getStart() : editCursor;
            if (newStart)
                transport.setPosition(target);
            closeTuner();
            const bool countIn = newStart && beginCountIn(PendingTransport::recording, target);
            edit->setCountInMode(te::Edit::CountIn::none);
            mixerAutomation::followTransport(*edit, true, transport.getPosition());
            transport.record(false);
            if (!transport.isPlaying())
                mixerAutomation::followTransport(*edit, false, {});
            if (countIn)
                finishCountInPreparation();
            if (!punchDestinations.empty() && !transport.isRecording())
                finishPunch(false);
            updateControls();
            if (!countInPending())
                report(transport.isRecording() ? "Recording" : "Could not start recording");
            return;
        }

        report("Arm an audio or MIDI input first");
    }

    void stop(bool automatic = false)
    {
        if (!edit)
            return;

        const bool punching = !punchDestinations.empty();
        const bool recording = edit->getTransport().isRecording();
        const bool cancelled = countInPending() && pendingCountGeneration
            != edit->simpleDawTransportStart.started.load(std::memory_order_acquire);
        bool discard = cancelled;
        if (punching)
        {
            auto* context = edit->getTransport().getCurrentPlaybackContext();
            // Latch even a Stop during the compensated tail, before returning.
            repeatPunch &= automatic && hasPlaybackOutput();
            const auto status = punchStatus();
            if (!cancelled && recording && context && context->getUnloopedPosition() >= punchWindow.getEnd()
                && status == PunchStatus::capturing && hasPlaybackOutput())
                return;
            discard |= !recording || status != PunchStatus::finished;
        }
        if (auto* master = drumMaster::find(*edit); master && master->isProcessing(false))
            for (auto* lane : drumMaster::lanes(*master))
                if (auto* sampler = drumMaster::sampler(*lane))
                    sampler->midiPanic();
#if SIMPLEDAW_ENABLE_SOUNDFONT
        pendingSoundFontRecord = pendingSoundFontPlay = false;
        if (soundFontPanel)
            static_cast<simpleDaw::SoundFontEditor*>(soundFontPanel->getViewedComponent())->transportStopped();
        for (auto* track : te::getAudioTracks(*edit))
            if (track->state.hasProperty("simpleDawSoundFontFile"))
                track->soundFontDisplay->stopGeneration.fetch_add(1, std::memory_order_relaxed);
#endif
        // MIDI needs synchronous native finalisation even on early Stop.
        // A cancelled count-in still discards every input.
        edit->midiPunchResults.keepPartial = punching && !cancelled && discard;
        edit->getTransport().stop(discard && recording, false);
        if (punching)
            edit->simpleDawMetronome.stopGeneration.fetch_add(1, std::memory_order_release);
        bool insertionFailed = false;
        const bool retained = punching ? finishPunch(!discard, &insertionFailed) : recording && !discard;
        cancelCountIn();
        edit->getTransport().setPosition(editCursor);
        paused = false;
        mixerAutomation::followTransport(*edit, false, {});
        if (cancelled)
            report("Count-in cancelled");
        else if (retained)
        {
            edit->markAsChanged();
            report("Recording stopped. Save the project to keep the new items.");
        }
        else if (punching && !repeatPunch)
            report(completedPasses ? "No new take. Previous takes restored."
                                   : "No takes recorded. Original clips restored.");
        if (insertionFailed)
            warnPunch("Could not insert a MIDI recording. Repetition stopped.");
        if (punching && repeatPunch)
        {
            record(true);
            if (!punchDestinations.empty() && !edit->getTransport().isRecording())
                finishPunch(false);
        }
    }

    bool save()
    {
        if (!ready())
            return false;
        WorkMonitor::Operation operation(monitor, "Saving project");

        if (managedProject())
        {
            const auto directory = projectFile.getParentDirectory();
            const auto result = prepareProjectDirectories(directory);
            if (result.failed())
            {
                report(result.getErrorMessage());
                return false;
            }
            if (projectFile.existsAsFile())
            {
                const auto backup = directory.getChildFile("Backups").getNonexistentChildFile(
                    projectFile.getFileNameWithoutExtension(), projectFile.getFileExtension());
                if (!copyWithoutReplacing(projectFile, backup))
                {
                    report("Could not back up the current project file");
                    return false;
                }
            }
        }
#if SIMPLEDAW_ENABLE_SOUNDFONT
        saveSoundFontFingerprints();
#endif
        if (paused)
            mixerAutomation::followTransport(*edit, false, {});
        const ju::ScopeGuard resumeMix { [&] {
            if (paused)
                mixerAutomation::followTransport(*edit, true, edit->getTransport().getPosition());
        } };
        const bool saved = [&] {
            const EffectTiming serialization(diagnostics, DiagnosticRecorder::project, "Project save");
            return te::EditFileOperations(*edit).save(false, true, false);
        }();
        if (saved)
        {
            setSavedProjectCheckpoint();
            rememberProject(projectFile);
        }
        report(saved ? "Project saved" : "Could not save project");
        return saved;
    }

    void importWave()
    {
        auto* destination = selectedTrack();
        if (!destination)
            return;
        if (const auto error = placementError(TrackType::audio, *destination); error.isNotEmpty())
            return warnPlacement(error);

        const auto trackID = destination->itemID;
        auto* project = edit.get();
        const auto start = te::TimePosition::fromSeconds(snapSeconds(editCursor.inSeconds()));
        chooseFile("Import WAV at the edit cursor", "*.wav",
            ju::FileBrowserComponent::openMode | ju::FileBrowserComponent::canSelectFiles,
            [this, project, trackID, start](const ju::File& file) {
                if (edit.get() == project && ready())
                    if (auto* track = te::findAudioTrackForID(*edit, trackID))
                    {
                        if (const auto error = placementError(TrackType::audio, *track); error.isNotEmpty())
                            return warnPlacement(error);
                        const auto adopted = adoptProjectMedia(file, "Audio");
                        if (adopted == ju::File{})
                            return;
                        edit->getUndoManager().beginNewTransaction("Import audio");
                        report(insertAudio(*track, adopted, start, [this](auto& audio) { initialiseFades(audio); })
                            ? "WAV imported" : "Could not import WAV");
                    }
            }, DefaultFolder::audio);
    }

    ju::Result importMidi(te::AudioTrack& track, const ju::File& file, te::TimePosition start)
    {
        if (const auto error = placementError(TrackType::midi, track); error.isNotEmpty())
            return ju::Result::fail(error);

        ju::FileInputStream stream(file);
        ju::MidiFile midi;
        if (!stream.openedOk() || !midi.readFrom(stream, true))
            return ju::Result::fail("Could not read the MIDI file");
        const auto ticksPerBeat = midi.getTimeFormat();
        if (ticksPerBeat <= 0)
            return ju::Result::fail("MIDI import requires musical ticks per quarter note");

        const ju::MidiMessageSequence* notes = nullptr;
        for (int index = 0; index < midi.getNumTracks(); ++index)
        {
            const auto* sequence = midi.getTrack(index);
            bool hasNotes = false;
            for (const auto* event : *sequence)
                if (event->message.isNoteOn())
                {
                    hasNotes = true;
                    break;
                }
            if (!hasNotes)
                continue;
            if (notes)
                return ju::Result::fail("The MIDI file has multiple note-bearing tracks");
            notes = sequence;
        }
        if (!notes)
            return ju::Result::fail("The MIDI file contains no notes");

        const auto endTick = notes->getEndTime();
        for (const auto* event : *notes)
            if (event->message.isNoteOn()
                && (!event->noteOffObject
                    || event->noteOffObject->message.getTimeStamp() <= event->message.getTimeStamp()))
                return ju::Result::fail("The MIDI track contains a note without a valid duration");

        const auto startBeat = edit->tempoSequence.toBeats(start);
        const auto end = edit->tempoSequence.toTime(startBeat + te::BeatDuration::fromBeats(endTick / ticksPerBeat));
        if (start < te::TimePosition{} || end <= start || end > te::Edit::getMaximumEditEnd())
            return ju::Result::fail("The MIDI clip would exceed the available timeline");

        auto& undo = edit->getUndoManager();
        undo.beginNewTransaction("Import MIDI");
        auto clip = te::insertMIDIClip(track, file.getFileNameWithoutExtension(), { start, end });
        if (!clip)
            return ju::Result::fail("Could not create the MIDI clip");
        setDrumClipChannel(*clip);
        for (const auto* event : *notes)
        {
            const auto& note = event->message;
            if (!note.isNoteOn())
                continue;
            const auto tick = note.getTimeStamp();
            const auto duration = event->noteOffObject->message.getTimeStamp() - tick;
            clip->getSequence().addNote(note.getNoteNumber(), te::BeatPosition::fromBeats(tick / ticksPerBeat),
                te::BeatDuration::fromBeats(duration / ticksPerBeat), note.getVelocity(), 0, &undo);
        }
        actionSelection.setClips({ clip->itemID });
        actionSelection.requestedArea = EditingArea::timeline;
        edit->markAsChanged();
        updateControls();
        return ju::Result::ok();
    }

    void chooseMidiImport()
    {
        if (!ready())
            return;
        auto* track = selectedTrack();
        if (!track)
            return report("Select a MIDI track first");
        if (const auto error = placementError(TrackType::midi, *track); error.isNotEmpty())
            return warnPlacement(error);
        const auto trackID = track->itemID;
        auto* project = edit.get();
        const auto start = editCursor;
        chooseFile("Import MIDI at the edit cursor", "*.mid;*.midi",
            ju::FileBrowserComponent::openMode | ju::FileBrowserComponent::canSelectFiles,
            [this, project, trackID, start](const ju::File& file) {
                if (edit.get() != project || !ready())
                    return;
                if (auto* destination = te::findAudioTrackForID(*edit, trackID))
                {
                    const auto result = importMidi(*destination, file, start);
                    report(result.wasOk() ? ju::String("MIDI imported") : result.getErrorMessage());
                }
            }, DefaultFolder::midi);
    }

    void exportProject()
    {
        if (!ready())
            return;

        chooseFile("Export stereo WAV", "*.wav",
            ju::FileBrowserComponent::saveMode | ju::FileBrowserComponent::canSelectFiles,
            [this](const ju::File& file) {
                if (file.withFileExtension("wav").exists())
                    return report("Choose a new WAV filename");
                if (ready())
                {
                    WorkMonitor::Operation operation(monitor, "Exporting WAV");
                    ju::ScopedValueSetter<WorkMonitor*> progress(SimpleDawUIBehaviour::exportMonitor, &monitor);
                    report(exportWave(*edit, file.withFileExtension("wav"), paused) ? "WAV exported" : "WAV export failed");
                }
            }, DefaultFolder::exports);
    }

    std::unique_ptr<ju::FileChooser> chooser;
    std::unique_ptr<ju::DialogWindow> deviceSetupDialog;
};

#include "../tests/EffectsEditor.inc"

class Application final : public ju::JUCEApplication
{
public:
    const ju::String getApplicationName() override { return "SimpleDAW"; }
    const ju::String getApplicationVersion() override { return ProjectInfo::versionString; }

    void initialise(const ju::String& command) override
    {
        if (te::PluginManager::startChildProcessPluginScan(command))
            return;

#if JUCE_LINUX
        if (command == "--linux-alsa-output-test" || command == "--linux-alsa-duplex-test")
        {
            setApplicationReturnValue(testLinuxAlsa(command == "--linux-alsa-duplex-test") ? 0 : 1);
            quit();
            return;
        }
#endif
#if SIMPLEDAW_ENABLE_SOUNDFONT
        if (command == "--soundfont-test" && ju::SystemStats::getEnvironmentVariable("SIMPLEDAW_TEST_SF2", {}).isEmpty())
        {
            setApplicationReturnValue(77);
            quit();
            return;
        }
#endif
        const bool testing =
#if SIMPLEDAW_ENABLE_SOUNDFONT
            command == "--soundfont-test" ||
#endif
            command == "--smoke-test" || command == "--gui-test"
            || command == "--correction-test" || command == "--uat-test" || command == "--direct-editing-test"
            || command == "--effects-foundation-test" || command == "--effects-editor-test"
            || command == "--external-plugin-windows-test" || command == "--external-plugin-state-test"
            || command == "--batch2-effects-test"
            || command == "--combined-effects-test"
            || command == "--wf5c-pilot-test"
            || command == "--wf5c3-test"
            || command == "--wf5c5-test"
            || command == "--wf5c6b1-test"
            || command == "--midi-import-test" || command == "--midi-inspector-test"
            || command == "--inspector-loop-test" || command == "--inspector-clone-test"
            || command == "--inspector-effects-test" || command == "--audio-overlap-test"
            || command == "--mx1-b1-test" || command == "--mx1-b2-test" || command == "--mx1-b3a-test" || command == "--mx1-b3b-test" || command == "--mx1-b4b-test"
            || command == "--ma1-b1-test"
            || command == "--ma1-b2-test"
            || command == "--ma1-b3-test" || command == "--ma1-b4-test"
            || command == "--mixer-b1-test" || command == "--mixer-b2-test" || command == "--mixer-b3-test"
            || command == "--vmi-application-test" || command == "--tuner-lifecycle-test"
            || command == "--diagnostic-recorder-test" || command == "--device-setup-test" || command == "--drum-master-test" || command == "--piano-roll-test" || command == "--drum-grid-test";
        auto storage = std::make_unique<te::PropertyStorage>(testing ? "SimpleDAWSmokeTest" : "SimpleDAW");
        auto behaviour = std::make_unique<SimpleDawEngineBehaviour>(testing);
#if JUCE_LINUX
        if (!testing)
        {
            audioStartup = std::make_unique<LinuxAudioStartup>(storage->getAppPrefsFolder(), command);
            behaviour->startup = audioStartup.get();
        }
#endif
        engine = std::make_unique<te::Engine>(std::move(storage),
            std::make_unique<SimpleDawUIBehaviour>(), std::move(behaviour));
#if JUCE_LINUX
        if (audioStartup)
            audioStartup->watch();
#endif
        engine->getPluginManager().createBuiltInType<drumMaster::Sampler>();
        engine->getPluginManager().createBuiltInType<audioRouting::BusSoloGate>();
        engine->getPluginManager().createBuiltInType<batch2::Equaliser>();
        engine->getPluginManager().createBuiltInType<batch2::Limiter>();
        engine->getPluginManager().createBuiltInType<batch2::NoiseGate>();
        libraryFx::forEachType([&]<typename Effect> { engine->getPluginManager().createBuiltInType<Effect>(); });
        engine->getPluginManager().createBuiltInType<americanClean::Insert>();
        engine->getPluginManager().createBuiltInType<americanClean::BritishPlexi>();
        engine->getPluginManager().createBuiltInType<americanClean::BritishClassA>();
        engine->getPluginManager().createBuiltInType<americanClean::ModernHighGain>();
        engine->getPluginManager().createBuiltInType<americanClean::VintageBass>();
        if (testing)
        {
            bool passed = false;
            if (command == "--gui-test")
                passed = MainGui::test(*engine);
            else if (command == "--correction-test")
                passed = MainGui::testCorrections(*engine);
            else if (command == "--uat-test")
                passed = MainGui::testUniversalActions(*engine) && MainGui::testWf2(*engine)
                    && MainGui::testProjectPreferences(*engine) && MainGui::testWf2Corrective(*engine);
            else if (command == "--direct-editing-test")
                passed = MainGui::testDirectEditing(*engine);
            else if (command == "--mx1-b1-test")
                passed = testAudioRouting(*engine);
            else if (command == "--mx1-b2-test")
                passed = MainGui::testMx1B2(*engine);
            else if (command == "--mx1-b3a-test")
                passed = MainGui::testMx1B3A(*engine);
            else if (command == "--mx1-b3b-test")
                passed = MainGui::testMx1B3B(*engine);
            else if (command == "--mx1-b4b-test")
                passed = MainGui::testMx1B4B(*engine);
            else if (command == "--ma1-b1-test")
                passed = MainGui::testNativeAutomation(*engine);
            else if (command == "--ma1-b2-test")
                passed = MainGui::testAutomationSliders(*engine);
            else if (command == "--ma1-b3-test" || command == "--ma1-b4-test")
                passed = MainGui::testAutomationWorkspace(*engine, command == "--ma1-b4-test");
            else if (command == "--mixer-b1-test")
                passed = MainGui::testMixerB1(*engine);
            else if (command == "--mixer-b2-test")
                passed = MainGui::testMixerB2(*engine);
            else if (command == "--mixer-b3-test")
                passed = MainGui::testMixerB3(*engine);
            else if (command == "--vmi-application-test")
                passed = MainGui::testVmiApplication(*engine);
            else if (command == "--drum-grid-test")
                passed = MainGui::testDrumGrid(*engine);
            else if (command == "--drum-master-test")
                passed = runDrumMasterTest(*engine) && MainGui::testDrumUi(*engine) && MainGui::testDrumPlayback(*engine);
            else if (command == "--tuner-lifecycle-test")
                passed = MainGui::testTunerLifecycle(*engine);
            else if (command == "--diagnostic-recorder-test")
                passed = MainGui::testDiagnosticRecorder(*engine);
            else if (command == "--device-setup-test")
                passed = DeviceSetup::test(*engine) && MainGui::testPlaybackOutput(*engine);
            else if (command == "--audio-overlap-test")
                passed = MainGui::testAudioOverlap(*engine);
            else if (command == "--inspector-effects-test")
                passed = MainGui::testInspectorEffects(*engine);
            else if (command == "--inspector-clone-test")
                passed = MainGui::testInspectorClone(*engine);
            else if (command == "--inspector-loop-test")
                passed = MainGui::testInspectorLoop(*engine);
            else if (command == "--midi-inspector-test")
                passed = MainGui::testMidiInspector(*engine);
            else if (command == "--midi-import-test")
                passed = MainGui::testMidiImport(*engine);
            else if (command == "--wf5c5-test")
                passed = runWf5c5ModulationTest(*engine) && MainGui::testWf5c5(*engine);
#if SIMPLEDAW_ENABLE_SOUNDFONT
            else if (command == "--soundfont-test")
                passed = MainGui::testSoundFont(*engine);
#endif
            else if (command == "--wf5c6b1-test")
                passed = runWf5c6b1RatTest(*engine) && MainGui::testWf5c6b1(*engine);
            else if (command == "--wf5c3-test")
                passed = runWf5c3AmplifierTest(*engine) && MainGui::testWf5c3(*engine);
            else if (command == "--wf5c-pilot-test")
                passed = runWf5cDspTest(*engine) && MainGui::testWf5cPilot(*engine);
            else if (command == "--combined-effects-test")
                passed = runCombinedEffectsDspTest(*engine) && MainGui::testCombinedEffects(*engine);
            else if (command == "--batch2-effects-test")
                passed = runBatch2DspTest(*engine) && MainGui::testBatch2Effects(*engine);
            else if (command == "--external-plugin-state-test")
                passed = MainGui::testExternalPluginState(*engine);
            else if (command == "--external-plugin-windows-test")
                passed = MainGui::testExternalPluginWindows(*engine);
            else if (command == "--effects-editor-test")
                passed = MainGui::testEffectsEditor(*engine);
            else if (command == "--piano-roll-test")
                passed = MainGui::testPianoRoll(*engine);
            else if (command == "--effects-foundation-test")
                passed = runEffectsFoundationTest(*engine);
            else
                passed = smokeTest(*engine);
            setApplicationReturnValue(passed ? 0 : 1);
            quit();
            return;
        }

        window = std::make_unique<Window>();
        window->setUsingNativeTitleBar(true);
        auto* gui = new MainGui(*engine);
        window->setContentOwned(gui, true);
        gui->installWindowShortcuts(*window);
        window->setResizable(true, false);
        window->setResizeLimits(1060, 580, 7680, 4320);
        auto bounds = window->getBounds();
        if (const auto* display = ju::Desktop::getInstance().getDisplays().getPrimaryDisplay())
            bounds = bounds.withSize(ju::jmax(1060, ju::jmin(bounds.getWidth(), display->userArea.getWidth() - 16)),
                                     ju::jmax(580, ju::jmin(bounds.getHeight(), display->userArea.getHeight() - 32)));
        window->centreWithSize(bounds.getWidth(), bounds.getHeight());
        window->setVisible(true);
#if JUCE_LINUX
        if (audioStartup && audioStartup->status().isNotEmpty())
            gui->showAudioStartupStatus(audioStartup->status());
#endif
    }

    void systemRequestedQuit() override
    {
        if (window)
            if (auto* gui = dynamic_cast<MainGui*>(window->getContentComponent()); gui && !gui->prepareToQuit())
                return;
        quit();
    }

    void shutdown() override
    {
        window.reset();
#if JUCE_LINUX
        audioStartup.reset();
#endif
        engine.reset();
    }

private:
    struct Window final : ju::DocumentWindow
    {
        Window() : DocumentWindow(applicationTitle, ju::Colours::black, allButtons) {}
        void closeButtonPressed() override { ju::JUCEApplication::getInstance()->systemRequestedQuit(); }
        void activeWindowStatusChanged() override
        {
            ju::DocumentWindow::activeWindowStatusChanged();
            if (!isActiveWindow())
                if (auto* gui = dynamic_cast<MainGui*>(getContentComponent()))
                    gui->cancelRulerInteraction();
        }

    };

    std::unique_ptr<te::Engine> engine;
#if JUCE_LINUX
    std::unique_ptr<LinuxAudioStartup> audioStartup;
#endif
    std::unique_ptr<Window> window;
};
}

START_JUCE_APPLICATION(Application)
