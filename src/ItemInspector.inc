// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

    inline static const ju::Identifier slipProperty { "simpleDawSlipSeconds" };
    inline static const ju::Identifier polarityPlugin { "simpleDawPolarity" };

    static double slipSeconds(const te::AudioClipBase& clip)
    {
        return static_cast<double>(clip.state.getProperty(slipProperty, 0.0));
    }

    static te::VolumeAndPanPlugin* polarityStage(te::AudioClipBase& clip)
    {
        for (auto* plugin : *clip.getPluginList())
            if (plugin->state.hasProperty(polarityPlugin))
                return dynamic_cast<te::VolumeAndPanPlugin*>(plugin);
        return nullptr;
    }

    static bool inverted(te::AudioClipBase& clip)
    {
        auto* stage = polarityStage(clip);
        return stage && stage->polarity.get();
    }

    static bool setInverted(te::AudioClipBase& clip, bool enabled)
    {
        if (auto* stage = polarityStage(clip))
        {
            stage->polarity = enabled;
            return true;
        }
        if (!enabled)
            return true;
        // Clip plugins run after the source reader (including reverse/stretch).
        // Linear pan at centre and the native 0 dB default give unity magnitude.
        auto state = te::VolumeAndPanPlugin::create();
        state.setProperty(polarityPlugin, true, nullptr);
        state.setProperty(te::IDs::polarity, true, nullptr);
        state.setProperty(te::IDs::panLaw, static_cast<int>(te::PanLawLinear), nullptr);
        state.setProperty(te::IDs::ignoreVca, true, nullptr);
        return clip.getPluginList()->insertPlugin(state, -1) != nullptr;
    }

    static double sourceStart(const te::AudioClipBase& clip)
    {
        return (clip.isLooping() ? clip.getLoopStart().inSeconds()
                                 : clip.getPosition().getOffset().inSeconds()) * clip.getSpeedRatio();
    }

    static double sourceSpan(const te::AudioClipBase& clip)
    {
        return (clip.isLooping() ? clip.getLoopLength() : clip.getPosition().getLength()).inSeconds()
            * clip.getSpeedRatio();
    }

    static std::optional<float> gainForPeak(float peak)
    {
        if (!(peak > 0) || !std::isfinite(peak))
            return {};
        return std::clamp(-20.0f * std::log10(peak), -60.0f, 24.0f);
    }

    std::optional<float> normalizedGain(te::WaveAudioClip& clip)
    {
        std::unique_ptr<ju::AudioFormatReader> reader(arrangement.formats.createReaderFor(clip.getOriginalFile()));
        if (!reader || !reader->numChannels || reader->sampleRate <= 0)
            return {};
        const auto sample = [&](double seconds) {
            return std::clamp<ju::int64>(std::llround(seconds * reader->sampleRate), 0, reader->lengthInSamples);
        };
        const auto first = sample(sourceStart(clip));
        const auto last = sample(sourceStart(clip) + sourceSpan(clip));
        if (last <= first)
            return {};
        std::vector<ju::Range<float>> levels(reader->numChannels);
        reader->readMaxLevels(clip.getIsReversed() ? reader->lengthInSamples - last : first,
                              last - first, levels.data(), static_cast<int>(levels.size()));
        float peak = 0;
        for (const auto& channel : levels)
            peak = std::max({ peak, std::abs(channel.getStart()), std::abs(channel.getEnd()) });
        return gainForPeak(peak);
    }

    void slipAudio(te::WaveAudioClip& clip, double requested)
    {
        // Store displacement in source seconds. Trims move the reference with
        // the edge, and stretch changes only the timeline-to-source ratio.
        const auto base = sourceStart(clip) - slipSeconds(clip);
        const auto limit = std::max(0.0, clip.getSourceLength().inSeconds() - sourceSpan(clip));
        const auto start = std::clamp(base + requested, 0.0, limit);
        const auto offset = te::TimeDuration::fromSeconds(start / clip.getSpeedRatio());
        if (clip.isLooping())
        {
            const auto loopStart = te::TimePosition{} + offset;
            clip.setLoopRange({ loopStart, loopStart + clip.getLoopLength() });
        }
        else
            clip.setOffset(offset);
        clip.state.setProperty(slipProperty, start - base, &edit->getUndoManager());
    }

    enum class ItemEdit { pitch, stretch, slip, reverse, polarity, normalize };

    bool supportsItemEdit(const te::WaveAudioClip& wave, ItemEdit action) const
    {
        // A beat-synchronised source has no fixed seconds-to-samples ratio.
        // Do not silently strip its tempo map to enable source-time controls.
        if (action == ItemEdit::polarity || action == ItemEdit::pitch)
            return !wave.isUsingMelodyne() && !wave.getWarpTime() && wave.getOriginalFile().existsAsFile();
        return canControlLoop(wave);
    }

    bool itemTransportAllows(te::WaveAudioClip& wave, ItemEdit action) const
    {
        if (editingStopped())
            return true;
        if (!canEditClips())
            return false;
        // No offline scans, reverse renders, plugin insertion or proxy creation.
        if (action == ItemEdit::polarity)
            return polarityStage(wave) != nullptr;
        return liveClipSupported(wave) && (action == ItemEdit::slip
            || ((action == ItemEdit::pitch || action == ItemEdit::stretch) && !wave.canUseProxy()));
    }

    void editAudioItem(ItemEdit action, ParameterSlider* slider = nullptr)
    {
        auto* target = dynamic_cast<te::WaveAudioClip*>(inspectedAudioClip());
        if (!target || !canEditClips() || !familyWritable(*target))
            return;
        const auto value = slider ? slider->getValue() : 0.0;
        const auto members = cloneMembers(*target);
        for (auto* member : members)
        {
            auto* wave = dynamic_cast<te::WaveAudioClip*>(member);
            if (!wave || !supportsItemEdit(*wave, action) || !itemTransportAllows(*wave, action))
                return;
            if (action == ItemEdit::stretch)
            {
                const auto pos = wave->getPosition();
                if (pos.getStart() + pos.getLength() * (wave->getSpeedRatio() * value / 100.0)
                    > te::Edit::getMaximumEditEnd())
                    return;
            }
        }

        const auto gain = action == ItemEdit::normalize ? normalizedGain(*target) : std::optional<float>{};
        if (action == ItemEdit::normalize && !gain)
            return report("No measurable peak in the selected audio");
        const bool reverse = !target->getIsReversed();
        const bool invert = !inverted(*target);
        auto& undo = edit->getUndoManager();
        if (slider)
            beginParameterChange(*slider, slider->getName().toRawUTF8());
        else
            undo.beginNewTransaction(action == ItemEdit::normalize ? "Normalize clip"
                : action == ItemEdit::reverse ? "Reverse clip" : "Invert clip polarity");
        for (auto* member : members)
        {
            auto& wave = *dynamic_cast<te::WaveAudioClip*>(member);
            switch (action)
            {
                case ItemEdit::pitch:
                    wave.setAutoPitch(false);
                    wave.setTimeStretchMode(te::TimeStretcher::soundtouchBetter);
                    wave.setPitchChange(static_cast<float>(value));
                    break;
                case ItemEdit::stretch:
                {
                    wave.setAutoPitch(false);
                    wave.setTimeStretchMode(te::TimeStretcher::soundtouchBetter);
                    const auto pos = wave.getPosition();
                    // Speed persists in the edit. Duration * speed is the
                    // unstretched reference, including after a trim or split.
                    const auto factor = wave.getSpeedRatio() * value / 100.0;
                    wave.setSpeedRatio(100.0 / value);
                    wave.setPosition({ { pos.getStart(), pos.getStart() + pos.getLength() * factor },
                                       pos.getOffset() * factor });
                    wave.checkFadeLengthsForOverrun();
                    break;
                }
                case ItemEdit::slip:
                    slipAudio(wave, value / 1000.0);
                    break;
                case ItemEdit::reverse:
                    wave.setIsReversed(reverse);
                    // SimpleDAW loops always comprise whole pattern repeats.
                    if (wave.isLooping())
                        wave.setOffset({});
                    wave.state.setProperty(slipProperty, -slipSeconds(wave), &undo);
                    break;
                case ItemEdit::polarity:
                    if (!setInverted(wave, invert))
                    {
                        undo.undoCurrentTransactionOnly();
                        return report("Could not insert clip polarity plugin");
                    }
                    break;
                case ItemEdit::normalize:
                    wave.setGainDB(*gain);
                    break;
            }
        }
        edit->markAsChanged();
        edit->restartPlayback();
        updateControls();
    }

    void configureItemInspector()
    {
        configureTakes();
        const auto configure = [this](ParameterSlider& slider, ItemEdit action, const char* name,
                                      double low, double high, double step, double initial, const char* suffix) {
            configureInspectorSlider(slider);
            configureLiveSlider(slider);
            slider.setName(name);
            slider.setTooltip(name);
            slider.setTitle(name);
            slider.setRange(low, high, step);
            slider.setTextValueSuffix(suffix);
            slider.setDoubleClickReturnValue(true, initial);
            slider.setLookAndFeel(&inspectorParameterStyle);
            slider.setColour(ju::Slider::trackColourId, ju::Colour(0xff44bddb));
            slider.getProperties().set("drawParameterTitle", false);
            slider.onValueChange = [this, &slider, action] { editAudioItem(action, &slider); };
            inspectorControls.addChildComponent(slider);
        };
        configure(itemPitch, ItemEdit::pitch, "Pitch shift", -12, 12, 0.01, 0, " st");
        configure(itemStretch, ItemEdit::stretch, "Time stretch", 50, 200, 0.1, 100, " %");
        configure(itemSlip, ItemEdit::slip, "Slip offset", -500, 500, 0.1, 0, " ms");
        for (auto* label : { &pitchLabel, &stretchLabel, &slipLabel })
            inspectorControls.addChildComponent(*label);
        for (auto* button : { &itemLock, &itemReverse, &itemPolarity, &itemNormalize })
        {
            configureStatusButton(*button, muteColour);
            inspectorControls.addChildComponent(*button);
        }
        itemReverse.onClick = [this] { editAudioItem(ItemEdit::reverse); };
        itemPolarity.onClick = [this] { editAudioItem(ItemEdit::polarity); };
        itemNormalize.onClick = [this] { editAudioItem(ItemEdit::normalize); };
        itemLock.onClick = [this] {
            auto* clip = inspectorContext == EditingArea::timeline ? selectedClip() : nullptr;
            if (!clip || !canEditClips())
                return;
            auto& undo = edit->getUndoManager();
            undo.beginNewTransaction("Clip lock");
            const auto members = expandTakes({ clip });
            const bool lock = clipLock::unlocked(members);
            for (auto* member : members)
                member->state.setProperty(clipLock::property, lock, &undo);
            undo.beginNewTransaction();
            edit->markAsChanged();
            updateControls();
        };
    }

    int itemInspectorHeight() const
    {
        if (!takeCount.isVisible())
            return 536;
        // Insets, shared identity and lock, count, selector and three take actions.
        return 16 + 36 + 34 + 32 + 4 * 36 + (muteTake.isVisible() ? 36 : 0) + (mergeTakes.isVisible() ? 36 : 0);
    }

    void layoutItemInspector(ju::Rectangle<int> controls)
    {
        if (takeCount.isVisible())
        {
            itemLock.setBounds(controls.removeFromTop(34).reduced(2));
            takeCount.setBounds(controls.removeFromTop(32));
            layoutRow({ &activeTakeLabel, &activeTake }, controls.removeFromTop(36));
            if (muteTake.isVisible())
                layoutRow({ &muteTake, &soloTake }, controls.removeFromTop(36));
            if (mergeTakes.isVisible())
                mergeTakes.setBounds(controls.removeFromTop(36).reduced(2));
            keepTake.setBounds(controls.removeFromTop(36).reduced(2));
            explodeTakes.setBounds(controls.removeFromTop(36).reduced(2));
            deleteTake.setBounds(controls.removeFromTop(36).reduced(2));
            return;
        }

        layoutRow({ &clipMute, &itemLock }, controls.removeFromTop(34));
        auto midiControls = controls;
        inspectorVelocity.setBounds(midiControls.removeFromTop(36));
        inspectorTranspose.setBounds(midiControls.removeFromTop(36));
        auto layoutAudioSlider = [&controls](ju::Label& label, ju::Slider& slider) {
            auto row = controls.removeFromTop(36);
            label.setBounds(row.removeFromLeft(65));
            slider.setBounds(row);
        };
        layoutAudioSlider(clipGainLabel, inspectorGain);
        layoutAudioSlider(fadeInLabel, inspectorFadeIn);
        layoutRow({ &inCurveLabel, &fadeInCurve }, controls.removeFromTop(36));
        layoutAudioSlider(fadeOutLabel, inspectorFadeOut);
        layoutRow({ &outCurveLabel, &fadeOutCurve }, controls.removeFromTop(36));
        layoutRow({ &clipLoop, &inspectorLoopCount, &explodeLoop }, controls.removeFromTop(36), { 4, 2, 4 });
        layoutAudioSlider(pitchLabel, itemPitch);
        layoutAudioSlider(stretchLabel, itemStretch);
        layoutAudioSlider(slipLabel, itemSlip);
        layoutRow({ &itemReverse, &itemPolarity }, controls.removeFromTop(36));
        itemNormalize.setBounds(controls.removeFromTop(36).reduced(2));
    }

    void syncItemInspector(te::Clip* clip, bool writable)
    {
        const auto oldHeight = itemInspectorHeight();
        syncTakes(clip);
        if (!panels.mixerOpen && inspectorContext == EditingArea::timeline && itemInspectorHeight() != oldHeight)
        {
            resized();
            inspectorViewport.setViewPosition(0, 0);
        }
        itemLock.setVisible(clip != nullptr);
        itemLock.setEnabled(clip && canEditClips());
        itemLock.setToggleState(clip && clipLock::locked(*clip), ju::dontSendNotification);
        itemLock.setButtonText(itemLock.getToggleState() ? "LOCKED" : "CLIP LOCK");
        if (clip && clipLock::takeMember(*clip))
            clip = nullptr;
        auto* wave = dynamic_cast<te::WaveAudioClip*>(clip);
        const bool enabled = wave && writable && canControlLoop(*wave);
        for (auto* label : { &pitchLabel, &stretchLabel, &slipLabel })
            label->setVisible(wave != nullptr);
        for (auto* slider : { &itemPitch, &itemStretch, &itemSlip })
        {
            slider->setParameterContext(wave ? wave->state : ju::ValueTree{});
            slider->setVisible(wave != nullptr);
            slider->setEnabled(enabled);
        }
        for (auto* button : { &itemReverse, &itemPolarity, &itemNormalize })
        {
            button->setVisible(wave != nullptr);
            button->setEnabled(enabled);
        }
        if (!wave)
            return;
        const auto canProcess = writable && supportsItemEdit(*wave, ItemEdit::pitch);
        const auto allowed = [&](ItemEdit action) {
            for (auto* member : cloneMembers(*wave))
            {
                auto* part = dynamic_cast<te::WaveAudioClip*>(member);
                if (!part || !itemTransportAllows(*part, action))
                    return false;
            }
            return true;
        };
        itemPitch.setEnabled(canProcess && allowed(ItemEdit::pitch));
        itemPolarity.setEnabled(canProcess && allowed(ItemEdit::polarity));
        itemReverse.setEnabled(enabled && editingStopped());
        itemNormalize.setEnabled(enabled && editingStopped());
        itemStretch.setEnabled(enabled && allowed(ItemEdit::stretch));
        itemSlip.setEnabled(enabled && allowed(ItemEdit::slip));
        itemReverse.setToggleState(wave->getIsReversed(), ju::dontSendNotification);
        itemPolarity.setToggleState(inverted(*wave), ju::dontSendNotification);
        if (!itemPitch.isMouseButtonDown())
            itemPitch.setValue(wave->getPitchChange(), ju::dontSendNotification);
        if (!itemStretch.isMouseButtonDown())
            itemStretch.setValue(100.0 / wave->getSpeedRatio(), ju::dontSendNotification);
        if (!itemSlip.isMouseButtonDown())
            itemSlip.setValue(1000.0 * slipSeconds(*wave), ju::dontSendNotification);
    }
