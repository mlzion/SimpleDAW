// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

    void configureBrowser()
    {
        editingPanelArea.addChildComponent(browser);
        browser.scanStatus = [this](const ju::String& text) {
            monitor.scanning(text);
            if (!diagnostics.enabled(DiagnosticRecorder::background))
                return;
            const auto now = ju::Time::getMillisecondCounterHiRes();
            if (text == "Scanning plugins")
            {
                scanDiagnosticStart = now;
                diagnostics.event(DiagnosticRecorder::background, "Plugin scan started");
            }
            else if (text.isEmpty() && scanDiagnosticStart > 0)
            {
                diagnostics.event(DiagnosticRecorder::background, "Plugin scan ended", now - scanDiagnosticStart);
                scanDiagnosticStart = 0;
            }
        };
        browser.root = [this] { return resourceRoot(); };
        browser.dismiss = [this] {
            editorAnimator.cancelAnimation(&browser, false);
            browser.setVisible(false);
            resized();
            updateControls();
        };
        browser.choose = [this](pluginBrowser::Entry item) { applyBrowserEntry(item); };
        const auto effect = [this](int id, ju::String name, ju::String category) {
            browser.builtins.push_back({"effect_" + ju::String(id), name, category, id, false, {}});
        };
        effect(1, "Reverb", "Reverb");
        effect(2, "Compressor", "Dynamics");
        effect(5, batch2::Equaliser::getPluginName(), "EQ");
        effect(6, batch2::Limiter::getPluginName(), "Dynamics");
        effect(7, batch2::NoiseGate::getPluginName(), "Dynamics");
        libraryFx::forEachType([&]<typename Effect> {
            constexpr auto kind = Effect::effectKind;
            const auto category = kind == libraryFx::delay ? "Delay"
                : (kind >= libraryFx::boost && kind <= libraryFx::fuzz) || kind == libraryFx::rat
                    ? "Drive" : "Modulation";
            effect(firstLibraryEffectChoice + kind, Effect::getPluginName(), category);
        });
        const auto amp = firstLibraryEffectChoice + libraryFx::count;
        effect(amp, americanClean::Insert::getPluginName(), "Amplifier");
        effect(amp + 1, americanClean::BritishPlexi::getPluginName(), "Amplifier");
        effect(amp + 2, americanClean::BritishClassA::getPluginName(), "Amplifier");
        effect(amp + 3, americanClean::ModernHighGain::getPluginName(), "Amplifier");
        effect(amp + 4, americanClean::VintageBass::getPluginName(), "Amplifier");
        const auto instrument = [this](InstrumentKind kind, ju::String name) {
            browser.builtins.push_back({"instrument_" + ju::String(int(kind)), name, "Instrument", int(kind), true, {}});
        };
        instrument(InstrumentKind::none, "None");
        instrument(InstrumentKind::fourOsc, "Four Oscillator");
#if SIMPLEDAW_ENABLE_SOUNDFONT
        instrument(InstrumentKind::soundFont, "SoundFont Player");
#endif
    }

    void openBrowser(pluginBrowser::Mode mode)
    {
        closeSoundFontEditor();
        hidePianoRoll();
        hideDrumEditor();
        hideEffectsEditor();
        slideEditorOut({});
        browser.open(mode);
        browser.setVisible(true);
        browser.toFront(false);
        resized();
        updateControls();
        if (browser.isShowing())
        {
            const auto bounds = editingPanelArea.getLocalBounds();
            browser.setBounds(bounds.translated(0, bounds.getHeight()));
            editorAnimator.animateComponent(&browser, bounds, 1.0f, 220, false, 1.0, 0.0);
        }
    }

    bool browserDestination(bool instrument) const
    {
        if (!editingStopped() || !inspectorChannelPlugins() || !inspectorVisible())
            return false;
        auto* track = inspectorChannelTrack();
        if (track && track->isFrozen(te::Track::anyFreeze))
            return false;
        return !instrument || (!panels.mixerOpen && track && !drumMaster::isDrum(*track)
                               && trackType(*track) == TrackType::midi);
    }

    te::Plugin::Ptr loadBrowserPlugin(const ju::PluginDescription& description)
    {
        WorkMonitor::Operation operation(monitor, "Loading VST3");
        const EffectTiming timing(diagnostics, DiagnosticRecorder::effects, "VST3 initialization");
        if (diagnostics.enabled(DiagnosticRecorder::effects))
            timing.detail = " plugin=" + description.name + " [" + description.pluginFormatName + "] destination="
                + (inspectorChannelTrack() ? inspectorChannelTrack()->getName() : ju::String("Master"));
        auto plugin = edit->getPluginCache().createNewPlugin(te::ExternalPlugin::xmlTypeName, description);
        if (plugin && plugin->isSynth() == description.isInstrument)
            if (auto* processor = plugin->getWrappedAudioProcessor(); processor
                && processor->getTotalNumOutputChannels() > 0
                && (description.isInstrument || processor->getTotalNumInputChannels() > 0))
                return plugin;
        report("Could not load " + description.name);
        return {};
    }

    void applyBrowserEntry(const pluginBrowser::Entry& item)
    {
        if (!browserDestination(item.instrument))
            return;
        if (item.instrument)
        {
            auto& track = *inspectorChannelTrack();
            const auto kind = item.native ? InstrumentKind(item.native) : InstrumentKind::external;
            selectTrackInstrument(track, kind, item.native ? nullptr : &item.description);
            return browser.dismiss();
        }
        if (item.native)
            return editInspectorEffect(0, item.native);

        WorkMonitor::Operation operation(monitor, "Adding VST3 effect");
        const EffectTiming timing(diagnostics, DiagnosticRecorder::effects, "VST3 effect add");
        if (inspectorEffectsList().size() >= 8)
            return;
        auto* list = inspectorChannelPlugins();
        auto plugin = loadBrowserPlugin(item.description);
        if (!plugin || !browserDestination(false) || inspectorChannelPlugins() != list
            || inspectorEffectsList().size() >= 8)
            return;
        {
            const EffectTiming insertion(diagnostics, DiagnosticRecorder::effects, "VST3 insertion");
            auto& undo = edit->getUndoManager();
            undo.beginNewTransaction("Add " + item.name);
            if (!list->insertPlugin(plugin->state, audioInsertIndex(*list, inspectorChannelVolume().get())))
                return report("Could not insert " + item.name);
            undo.beginNewTransaction();
        }
        edit->markAsChanged();
        updateControls();
    }
