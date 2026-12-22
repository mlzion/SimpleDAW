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
        configureSampleBrowser();
        browser.root = [this] { return resourceRoot(); };
        browser.dismiss = [this] {
            editorAnimator.cancelAnimation(&browser, false);
            browser.setVisible(false);
            resized();
            updateControls();
        };
        browser.allowed = [this](const pluginBrowser::Entry& item) {
            if (browser.mode == pluginBrowser::Mode::samples)
                return canChangeGraph();
            return editingStopped() || (canChangeGraph() && item.native
                && (!item.instrument || item.native != int(InstrumentKind::fourOsc)));
        };
        browser.choose = [this](pluginBrowser::Entry item) { applyBrowserEntry(item); };
        forEachNativeEffect([this]<typename Effect>(int id, const char* name, const char* category) {
            browser.builtins.push_back({"effect_" + ju::String(id), name, category, id, false, {}});
        });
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
        hideExport();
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

    bool browserDestination(const MixerTarget& target, bool instrument) const
    {
        if (!canChangePlugins(target.plugins) || !inspectorVisible())
            return false;
        auto* track = target.track;
        if (track && track->isFrozen(te::Track::anyFreeze))
            return false;
        return !instrument || (!panels.mixerOpen && track && !drumMaster::isDrum(*track)
                               && trackType(*track) == TrackType::midi
                               && (editingStopped() || track->getOutput().usesDefaultAudioOut()));
    }

    te::Plugin::Ptr loadBrowserPlugin(const ju::PluginDescription& description, te::AudioTrack* track,
                                       pluginBrowser::Mode expected)
    {
        if (pluginBrowser::externalMode(description) != expected)
        {
            report("Incompatible VST3 class: " + description.name);
            return {};
        }
        WorkMonitor::Operation operation(monitor, "Loading VST3");
        const EffectTiming timing(diagnostics, DiagnosticRecorder::effects, "VST3 initialization");
        if (diagnostics.enabled(DiagnosticRecorder::effects))
            timing.detail = " plugin=" + description.name + " [" + description.pluginFormatName + "] destination="
                + (track ? track->getName() : ju::String("Master"));
        auto plugin = edit->getPluginCache().createNewPlugin(te::ExternalPlugin::xmlTypeName, description);
        if (plugin && plugin->isSynth() == (expected == pluginBrowser::Mode::instrument))
            if (auto* processor = plugin->getWrappedAudioProcessor(); processor
                && processor->getTotalNumOutputChannels() > 0
                && (description.isInstrument || processor->getTotalNumInputChannels() > 0))
                return plugin;
        report("Could not load " + description.name);
        return {};
    }

    void applyBrowserEntry(const pluginBrowser::Entry& item)
    {
        using Mode = pluginBrowser::Mode;
        if (browser.mode == Mode::management || !item.belongsTo(browser.mode))
            return report("Incompatible browser selection: " + item.name);
        if (browser.mode == Mode::samples)
        {
            assignDrumSample(ju::File(item.key));
            return;
        }
        const auto target = resolveInspectorChannel();
        if (!browserDestination(target, item.instrument) || (!editingStopped() && !item.native))
            return;
        if (item.instrument)
        {
            const auto kind = item.native ? InstrumentKind(item.native) : InstrumentKind::external;
            selectTrackInstrument(*target.track, kind, item.native ? nullptr : &item.description);
            return browser.dismiss();
        }
        addInspectorEffect(target, item.native, item.native ? nullptr : &item);
    }
