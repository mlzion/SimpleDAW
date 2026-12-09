// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

    static bool testMx1B3A(te::Engine& engine)
    {
        const auto check = [](bool passed, const char* step) {
            if (!passed)
                std::fprintf(stderr, "MX1 B3A: %s\n", step);
            return passed;
        };
        const auto mouse = [](ju::Component& component, ju::Point<float> position, ju::Point<float> downPosition) {
            auto now = ju::Time::getCurrentTime();
            return ju::MouseEvent(ju::Desktop::getInstance().getMainMouseSource(), position,
                ju::ModifierKeys(ju::ModifierKeys::leftButtonModifier), 0, 0, 0, 0, 0,
                &component, &component, now, downPosition, now, 1, position != downPosition);
        };

        const ju::TemporaryFile file(".tracktionedit"), preferences(".settings");
        auto project = te::createEmptyEdit(engine, file.getFile());
        project->ensureNumberOfAudioTracks(2);
        const auto tracks = te::getAudioTracks(*project);
        if (!check(tracks.size() == 2, "create two ordinary tracks"))
            return false;
        auto* first = tracks[0];
        auto* second = tracks[1];
        MainGui gui(engine, preferences.getFile());
        gui.setProject(std::move(project), file.getFile());
        gui.panels.inspectorOpen = true;
        gui.panels.inspectorWidth = 280;
        gui.setSize(1060, 580);
        gui.selectTrack(gui.visibleTracks().indexOf(first));

        const auto buttonsAligned = [&gui] {
            const auto copy = gui.inspectorButtons[0]->getBounds();
            const auto apply = gui.inspectorButtons[1]->getBounds();
            return !copy.isEmpty() && !apply.isEmpty() && copy.getY() == apply.getY()
                && copy.getHeight() == apply.getHeight() && copy.getRight() < apply.getX()
                && std::abs(copy.getWidth() - apply.getWidth()) <= 1;
        };
        if (!check(ju::String(applicationTitle) == "SimpleDAW v0.26.7"
                   && ju::String(ProjectInfo::versionString) == "0.26.7", "application v0.26.7 metadata")
            || !check(buttonsAligned() && gui.inspectorVolume.getHeight() > 36 && gui.inspectorPan.getHeight() > 36
                      && gui.inspectorVolume.getHeight() == gui.inspectorPan.getHeight()
                      && gui.inspectorMeter.getHeight() == LevelMeter::horizontalStereoHeight
                      && gui.inspectorMeter.channels == 2
                      && !gui.inspectorVolume.getBounds().intersects(gui.inspectorMeter.getBounds())
                      && !gui.inspectorPan.getBounds().intersects(gui.inspectorMeter.getBounds()),
                      "side-by-side settings buttons and thicker horizontal sliders and stereo meter")
            || !check(gui.inspectorMasterSend.isVisible() && gui.inspectorSends[0].isVisible()
                      && gui.inspectorSends[1].isVisible() && gui.inspectorName.isVisible()
                      && gui.trackInputButtons[0]->isVisible() && gui.trackInputButtons[1]->isVisible(),
                      "retain track name, input, arm and sends"))
            return false;

        for (int index = 0; index < gui.inspectorControls.getNumChildComponents(); ++index)
        {
            auto* control = gui.inspectorControls.getChildComponent(index);
            const auto* button = dynamic_cast<const ju::TextButton*>(control);
            const bool obsoleteSelector = dynamic_cast<ju::ComboBox*>(control) && control != &gui.instrumentChoice;
            if (!check(control->getName() != "Track output" && !obsoleteSelector
                       && (!button || !button->getButtonText().contains(" HEIGHT")),
                       "obsolete routing, automation and height controls are absent"))
                return false;
        }

        const auto& scrollbar = gui.inspectorViewport.getVerticalScrollBar();
        if (!check(gui.inspectorViewport.getScrollBarThickness() == 22 && scrollbar.isVisible()
                   && scrollbar.getRight() == gui.inspectorViewport.getWidth()
                   && gui.inspectorDivider.getRight() == gui.inspector.getX(),
                   "scrollbar stays on the right and resize divider stays on the left"))
            return false;
        gui.inspectorViewport.setViewPosition(0, gui.inspectorControls.getHeight());
        if (!check(gui.inspectorViewport.getViewPositionY() > 0
                   && gui.inspectorViewport.getViewArea().contains(gui.inspectorButtons[1]->getBounds()),
                   "scrolling reaches the complete settings row"))
            return false;

        auto& divider = gui.inspectorDivider;
        divider.mouseDown(mouse(divider, {}, {}));
        divider.mouseDrag(mouse(divider, { -200.0f, 0.0f }, {}));
        if (!check(gui.inspector.getWidth() == gui.maxInspector()
                   && divider.getRight() == gui.inspector.getX() && buttonsAligned(),
                   "dragging wider respects the maximum and relays out the settings row"))
            return false;
        divider.mouseDrag(mouse(divider, { 200.0f, 0.0f }, {}));
        if (!check(gui.inspector.getWidth() == 200 && buttonsAligned()
                   && gui.inspectorViewport.getViewPositionY() > 0,
                   "dragging narrower respects the minimum and preserves scrolling"))
            return false;

        auto* fader = audioRouting::fader(*first);
        auto* meterPlugin = first->getLevelMeterPlugin();
        if (!check(fader && meterPlugin, "find the original native fader and track meter tap"))
            return false;
        const auto volumeParam = fader->getAutomatableParameterByID("volume");
        if (!check(volumeParam != nullptr, "retain the volume automation parameter"))
            return false;
        first->setCurrentlyShownAutoParam(volumeParam);
        auto* copy = static_cast<ju::Button*>(gui.inspectorButtons[0]);
        auto* apply = static_cast<ju::Button*>(gui.inspectorButtons[1]);
        fader->setVolumeDb(-9.0f);
        fader->setPan(-0.30f);
        copy->onClick();
        gui.selectTrack(gui.visibleTracks().indexOf(second));
        if (!check(apply->isEnabled(), "Copy Settings enables Apply Settings for another track"))
            return false;
        apply->onClick();
        auto* secondFader = audioRouting::fader(*second);
        if (!check(secondFader && std::abs(secondFader->getVolumeDb() + 9.0f) < 0.01f
                   && std::abs(secondFader->getPan() + 0.30f) < 0.01f
                   && first->getCurrentlyShownAutoParam() == volumeParam.get(), "settings round trip retains volume, pan and automation selection"))
            return false;
        // The height control still acts on the selected arrangement track.
        const int oldHeight = gui.heightForTrack(second);
        gui.heightButton->onClick();
        if (!check(gui.heightForTrack(second) != oldHeight, "arrangement track height control still works"))
            return false;

        first->getOutput().setOutputToTrack(second);
        gui.selectTrack(gui.visibleTracks().indexOf(first));
        if (!check(first->getOutput().getDestinationTrack() == second, "track output routing remains available"))
            return false;
        gui.pollMeters();
        ju::AudioBuffer<float> peaks(2, 64);
        std::fill_n(peaks.getWritePointer(0), peaks.getNumSamples(), 1.25f);
        std::fill_n(peaks.getWritePointer(1), peaks.getNumSamples(), 0.125f);
        meterPlugin->measurer.processBuffer(peaks, 0, peaks.getNumSamples());
        gui.pollMeters();
        gui.updateControls();
        const auto& shown = gui.inspectorMeter.reading;
        if (!check(gui.inspectorMeterTrack == first->itemID && shown[0].peak > 0.0f && shown[0].overload
                   && shown[1].peak < -17.0f && shown[1].peak > -19.0f && !shown[1].overload,
                   "Inspector shows independent stereo peaks and clips the correct side"))
            return false;

        gui.inspectorMeter.mouseDown(mouse(gui.inspectorMeter, {}, {}));
        gui.updateControls();
        if (!check(shown[0].peak == -60.0f && shown[1].peak == -60.0f
                   && !shown[0].overload && !shown[1].overload, "click resets both peak and clip latches"))
            return false;

        auto* secondMeterPlugin = second->getLevelMeterPlugin();
        if (!check(secondMeterPlugin != nullptr, "find the destination meter after applying settings"))
            return false;
        ju::AudioBuffer<float> mono(1, 64);
        std::fill_n(mono.getWritePointer(0), mono.getNumSamples(), 0.5f);
        secondMeterPlugin->measurer.processBuffer(mono, 0, mono.getNumSamples());
        gui.pollMeters();
        gui.selectTrack(gui.visibleTracks().indexOf(second));
        if (!check(gui.inspectorMeterTrack == second->itemID && shown[0].peak > -7.0f
                   && shown[1] == MeterReading{}, "selecting a mono track leaves the right channel at silence"))
            return false;

        te::LevelMeasurer tap;
        Meter reading(tap);
        tap.processBuffer(peaks, 0, peaks.getNumSamples());
        reading.poll(0.0f, false);
        return check(reading.trackStereo[0].overload && !reading.trackStereo[1].overload
                     && reading.stereo[0] == MeterReading{} && reading.stereo[1] == MeterReading{},
                     "Inspector keeps the native pre-mute tap while Mixer masks an inaudible track");
    }
