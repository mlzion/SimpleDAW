// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

    struct DiagnosticsWindow final : ju::DocumentWindow, private ju::Timer
    {
        explicit DiagnosticsWindow(MainGui& gui)
            : ju::DocumentWindow("Diagnostic Recorder", ju::Colour(0xff222222), closeButton), owner(gui)
        {
            setUsingNativeTitleBar(true);
            setContentNonOwned(&content, false);
            content.setSize(510, 334);
            centreWithSize(510, 334);
            content.addAndMakeVisible(state);
            state.setBounds(12, 8, 486, 28);
            for (size_t i = 0; i < categories.size(); ++i)
            {
                auto& box = categories[i];
                const auto category = static_cast<DiagnosticRecorder::Category>(i);
                box.setButtonText(DiagnosticRecorder::names[i]);
                box.setToggleState(owner.diagnostics.checked(category), ju::dontSendNotification);
                box.onClick = [this, category, i] { owner.diagnostics.setChecked(category, categories[i].getToggleState()); };
                content.addAndMakeVisible(box);
                box.setBounds(12, 40 + static_cast<int>(i) * 29, 486, 27);
            }
            int x = 12;
            for (auto* button : { &start, &stop, &folder, &save })
            {
                content.addAndMakeVisible(*button);
                button->setBounds(x, 282, 116, 32);
                x += 123;
            }
            start.onClick = [this] { owner.startDiagnostics(); timerCallback(); };
            stop.onClick = [this] { owner.diagnostics.stop(); timerCallback(); };
            folder.onClick = [this] { owner.diagnostics.logFile().getParentDirectory().revealToUser(); };
            save.onClick = [this] {
                owner.chooseFile("Save diagnostic log as", "*.log",
                    ju::FileBrowserComponent::saveMode | ju::FileBrowserComponent::canSelectFiles
                        | ju::FileBrowserComponent::warnAboutOverwriting,
                    [this](const ju::File& file) { owner.diagnostics.exportTo(file); }, DefaultFolder::resourceRoot);
            };
            timerCallback();
            startTimerHz(5);
        }

        ~DiagnosticsWindow() override { clearContentComponent(); }
        void closeButtonPressed() override { setVisible(false); }

        void timerCallback() override
        {
            state.setText(owner.diagnostics.status(), ju::dontSendNotification);
            start.setEnabled(owner.diagnostics.canStart());
            stop.setEnabled(owner.diagnostics.recording());
            folder.setEnabled(owner.diagnostics.logFile() != ju::File{});
            save.setEnabled(owner.diagnostics.canExport());
        }

        MainGui& owner;
        ju::Component content;
        ju::Label state;
        std::array<ju::ToggleButton, DiagnosticRecorder::names.size()> categories;
        ju::TextButton start { "Start Recording" }, stop { "Stop Recording" },
                       folder { "Open Log Folder" }, save { "Save Log As" };
    };

    void startDiagnostics()
    {
        auto& manager = engine.getDeviceManager().deviceManager;
        auto* device = manager.getCurrentAudioDevice();
        ju::String metadata = "SimpleDAW " SIMPLEDAW_RELEASE_VERSION " build " SIMPLEDAW_DIAGNOSTIC_BUILD
            "\nOS: " + ju::SystemStats::getOperatingSystemName()
            + "\nAudio backend: " + manager.getCurrentAudioDeviceType()
            + "\nAudio device: " + (device ? device->getName() : ju::String("None"));
        if (device)
            metadata += "\nSample rate: " + ju::String(device->getCurrentSampleRate())
                      + "\nBuffer samples: " + ju::String(device->getCurrentBufferSizeSamples());
        diagnostics.start(resourceRoot().getChildFile("Diagnostics"), metadata);
    }

    void showDiagnostics()
    {
        if (!diagnosticsWindow)
            diagnosticsWindow = std::make_unique<DiagnosticsWindow>(*this);
        diagnosticsWindow->setVisible(true);
        diagnosticsWindow->toFront(true);
    }

    void recordTrackSelection(const char* source, te::AudioTrack* next)
    {
        if (!diagnostics.enabled(DiagnosticRecorder::selection))
            return;
        const auto describe = [this](te::AudioTrack* track) -> ju::String {
            if (!track) return "(none)";
            const auto* type = drumMaster::isMaster(*track) ? "Drum Master"
                : drumMaster::isLane(*track) ? "drum lane"
                : trackType(*track) == TrackType::audio ? "audio"
                : trackType(*track) == TrackType::midi ? "MIDI" : "mixed";
            return track->getName() + " (" + type + ")";
        };
        diagnostics.event(DiagnosticRecorder::selection, ju::String(source) + " previous="
            + describe(trackAt(selection)) + " requested=" + describe(next));
    }

    void requestGraphRestart(te::Edit& target)
    {
        const DiagnosticRecorder::Scope timing(diagnostics, DiagnosticRecorder::engine, "Tracktion restartPlayback request returned");
        target.restartPlayback();
    }

    void sampleEngineDiagnostics()
    {
        if (!diagnostics.recording())
        {
            soundFontDiagnosticStart = scanDiagnosticStart = 0;
            lastXruns = -1;
            nextEngineSample = 0;
            return;
        }
        const auto now = ju::Time::getMillisecondCounterHiRes();
#if SIMPLEDAW_ENABLE_SOUNDFONT
        if (diagnostics.enabled(DiagnosticRecorder::effects))
        {
            const bool pending = edit && soundFontLoadsPending();
            if (pending && soundFontDiagnosticStart == 0)
            {
                soundFontDiagnosticStart = now;
                diagnostics.event(DiagnosticRecorder::effects, "Deferred SoundFont load pending");
            }
            else if (!pending && soundFontDiagnosticStart > 0)
            {
                diagnostics.event(DiagnosticRecorder::effects, "Deferred SoundFont load no longer pending (observed)",
                                  now - soundFontDiagnosticStart);
                soundFontDiagnosticStart = 0;
            }
        }
#endif
        if (now < nextEngineSample || !diagnostics.enabled(DiagnosticRecorder::engine))
            return;
        nextEngineSample = now + 1000;
        auto* device = engine.getDeviceManager().deviceManager.getCurrentAudioDevice();
        const int count = device ? device->getXRunCount() : -1;
        if (count != lastXruns && count >= 0)
            diagnostics.event(DiagnosticRecorder::engine, "Backend cumulative xrun counter=" + ju::String(count));
        lastXruns = count;
    }

    double scanDiagnosticStart = 0, soundFontDiagnosticStart = 0, nextEngineSample = 0;
    int lastXruns = -1;
    const std::shared_ptr<DiagnosticRecorder> diagnosticOwner = std::make_shared<DiagnosticRecorder>();
    DiagnosticRecorder& diagnostics = *diagnosticOwner;
    std::unique_ptr<DiagnosticsWindow> diagnosticsWindow;

public:
    static bool testDiagnosticRecorder(te::Engine& engine)
    {
        const auto directory = ju::File::getSpecialLocation(ju::File::tempDirectory)
            .getNonexistentChildFile("simpledaw-diagnostics-test", {});
        if (directory.createDirectory().failed())
            return false;
        const ju::ScopeGuard cleanup { [&] { directory.deleteRecursively(); } };
        MainGui gui(engine, directory.getChildFile("settings"));
        auto& recorder = gui.diagnostics;
        if (recorder.recording())
            return false;
        recorder.setChecked(DiagnosticRecorder::project, false);
        recorder.start(directory, "Diagnostic test");
        gui.diagnosticsWindow = std::make_unique<DiagnosticsWindow>(gui);
        gui.diagnosticsWindow->closeButtonPressed();
        if (!recorder.recording())
            return false;
        recorder.event(DiagnosticRecorder::project, "filtered-marker");
        recorder.event(DiagnosticRecorder::selection, "visible-marker");
        recorder.setChecked(DiagnosticRecorder::selection, false);
        {
            const EffectTiming operation(recorder, DiagnosticRecorder::effects, "Effect timing test");
            gui.updateControls();
        }
        // No message loop runs here. The independent watchdog must still report.
        std::this_thread::sleep_for(std::chrono::milliseconds(230));
        recorder.heartbeat();
        for (int i = 0; i < 5; ++i)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
            recorder.heartbeat();
        }
        recorder.stop();
        const auto wait = [&] {
            for (int i = 0; i < 200 && !recorder.canStart(); ++i)
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
            return recorder.canStart();
        };
        if (!wait() || !recorder.canExport())
            return false;
        const auto log = recorder.logFile().loadFileAsString();
        if (!log.contains("Diagnostic test") || !log.contains("visible-marker") || log.contains("filtered-marker")
            || !log.contains("Controls refresh including Mixer") || !log.contains("Inspector refresh")
            || !log.contains("Mixer refresh")
            || !log.contains("stall detected") || !log.contains("recovered"))
            return false;
        const auto copy = directory.getChildFile("export.log");
        recorder.exportTo(copy);
        return wait() && copy.loadFileAsString() == log;
    }
