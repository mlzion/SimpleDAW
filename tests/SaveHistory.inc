// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

    static bool testSaveHistory(te::Engine& engine)
    {
        const ju::TemporaryFile project(".tracktionedit"), settings(".settings");
        MainGui gui(engine, settings.getFile());
        const auto check = [](bool result, const char* label) {
            if (!result)
                std::fprintf(stderr, "Save history: %s\n", label);
            return result;
        };
        gui.setProject(te::createEmptyEdit(engine, project.getFile()), project.getFile());
        gui.addTrack(true);
        auto* midi = gui.actionTrack();
        if (!midi || !audioRouting::fader(*midi))
            return false;
        const auto reset = [](ParameterSlider& slider, const auto& beforeSecondPress) {
            const auto now = ju::Time::getCurrentTime();
            const auto point = ju::Point<float>(12, 10);
            const auto event = [&](int count, bool down) {
                return ju::MouseEvent(ju::Desktop::getInstance().getMainMouseSource(), point,
                    ju::ModifierKeys(down ? ju::ModifierKeys::leftButtonModifier : 0), 0, 0, 0, 0, 0,
                    &slider, &slider, now, point, now, count, false);
            };
            slider.mouseDown(event(1, true));
            slider.mouseUp(event(1, false));
            if (!beforeSecondPress())
                return false;
            slider.mouseDown(event(2, true));
            slider.mouseUp(event(2, false));
            return true;
        };
        auto* volume = audioRouting::fader(*midi);
        gui.inspectorVolume.setValue(-8, ju::sendNotificationSync);
        if (!check(reset(gui.inspectorVolume, [&] { return std::abs(volume->getVolumeDb() + 8.0f) < 0.01f; })
                && std::abs(volume->getVolumeDb()) < 0.01f, "volume reset applies with no first-click mutation"))
            return false;
        if (!check(gui.save(), "save the reset to the project"))
            return false;
        gui.useHistory(false);
        if (!check(std::abs(volume->getVolumeDb() + 8.0f) < 0.01f, "one Undo restores pre-reset volume after saving"))
            return false;
        gui.useHistory(true);
        if (!check(std::abs(volume->getVolumeDb()) < 0.01f, "Redo restores the reset"))
            return false;
        return true;
    }
