// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

    static bool testAutomationWorkspace(te::Engine& engine)
    {
        using Strip = MixerStrip;
        using Operation = AutomationEditor::Operation;
        const auto fail = [](const char* check) {
            std::fprintf(stderr, "Automation curves: %s\n", check);
            return false;
        };
        const auto seconds = [](double t) { return te::TimePosition::fromSeconds(t); };
        const auto near = [](double a, double b) { return std::abs(a - b) < 0.00001; };
        const ju::TemporaryFile file(".tracktionedit"), preferences(".settings");
        MainGui gui(engine, preferences.getFile());
        auto project = te::createEmptyEdit(engine, file.getFile());
        if (!project)
            return fail("create edit");
        ensureTypedAudioTracks(*project, 1);
        const auto id = te::getAudioTracks(*project)[0]->itemID;
        gui.setProject(std::move(project), file.getFile());
        gui.setMixerOpen(true);
        gui.timeSelection.reset();
        gui.setAutoSelect(true);
        if (gui.autoSelecting)
            return fail("selection requires a window");
        gui.timeSelection = te::TimeRange(seconds(1), seconds(5));
        gui.setAutoSelect(true);
        const Strip::Destination pan { id, Strip::balance }, gain { id, Strip::gain }, send { id, Strip::fx1Send };
        gui.toggleAutomation(pan);
        gui.toggleAutomation(gain);
        gui.toggleAutomation(send);
        if (gui.automationSelection.size() != 3 || gui.displayedAutomation != pan)
            return fail("independent destinations");
        auto* parameter = gui.mixerAutomationParameter(pan);
        if (!parameter || parameter->hasAutomationPoints())
            return fail("selection must not populate curves");
        gui.toggleAutomation(gain);
        if (gui.automationContains(gain) || gui.displayedAutomation != pan || !gui.automationContains(send))
            return fail("filter keeps stable parameter identity");
        gui.timeSelection.reset();
        gui.reconcileAutomation();
        if (gui.autoSelecting || gui.displayedAutomation || !gui.automationSelection.empty()
            || parameter->hasAutomationPoints())
            return fail("invalid window clears only temporary state");
        gui.timeSelection = te::TimeRange(seconds(1), seconds(5));
        gui.setAutoSelect(true);
        gui.toggleAutomation(pan);
        gui.toggleAutomation(gain);
        gui.toggleAutomation(send);

        gui.autoEditing = true;
        gui.updateControls();
        auto& editor = gui.automationEditor;
        gui.edit->tempoSequence.getTempoAt(te::TimePosition{}).setBpm(120);
        gui.setTimelineSnap(snapOff);
        if (!near(editor.snap(1.03), 1.03125) || !near(gui.snapSeconds(1.03), 1.03))
            return fail("local 1/64 snap");
        gui.setTimelineSnap(4);
        if (!near(editor.snap(1.13), gui.snapSeconds(1.13)) || near(editor.snap(1.13), 1.13))
            return fail("shared musical snap");
        auto& curve = parameter->getCurve();
        if (!editor.commit(Operation::insert, { { 1.5, 0.0f }, { 2.25, 1.0f } })
            || curve.getNumPoints() != 2 || !near(curve.getValueAt(seconds(1.875)), 0.5))
            return fail("native interpolation without boundary nodes");
        auto& history = gui.edit->getUndoManager();
        history.clearUndoHistory();
        if (editor.editNumber(true, "2"))
            return fail("numeric edit requires one selected node");
        editor.selected = { editor.read(curve, 0) };
        for (const auto* invalid : { "nan", "inf", "2junk", "-1", "0.99", "2.25", "3", "6" })
            if (editor.editNumber(true, invalid))
                return fail("time validation, collision and neighbour ordering");
        for (const auto* invalid : { "nan", "1.5s", "-101", "101", "1e999", "" })
            if (editor.editNumber(false, invalid))
                return fail("pan validation");
        if (history.canUndo() || !editor.editNumber(true, "1.76 s")
            || !near(curve.getPointTime(0).inSeconds(), editor.snap(1.76))
            || !editor.editNumber(false, "-25 %") || !near(curve.getPointValue(0), -0.25))
            return fail("numeric edit uses musical snap and pan units");
        gui.useHistory(false);
        if (!near(curve.getPointValue(0), 0) || !near(curve.getPointTime(0).inSeconds(), editor.snap(1.76)))
            return fail("undo numeric value independently");
        gui.useHistory(false);
        if (curve.getPointTime(0) != seconds(1.5))
            return fail("undo numeric time");
        gui.useHistory(true);
        gui.useHistory(true);
        if (!near(curve.getPointValue(0), -0.25) || !near(curve.getPointTime(0).inSeconds(), editor.snap(1.76)))
            return fail("redo numeric edits");
        gui.useHistory(false);
        gui.useHistory(false);
        editor.selected = { editor.read(curve, 0), editor.read(curve, 1) };
        history.clearUndoHistory();
        if (!editor.commit(Operation::move, { { 2, 0.0f }, { 2.75, 1.0f } })
            || editor.commit(Operation::move, { { 4.5, 0.0f }, { 5.25, 1.0f } }))
            return fail("group move and viewport guard");
        gui.dispatchAction(UniversalAction::copy);
        gui.useHistory(false);
        if (history.canUndo() || curve.getNumPoints() != 2 || curve.getPointTime(0) != seconds(1.5))
            return fail("single move undo");
        gui.useHistory(true);
        if (curve.getNumPoints() != 2 || curve.getPointTime(1) != seconds(2.75))
            return fail("move redo");

        gui.editMixerCurve(gain, [&](auto& c) {
            for (double t : { 0.5, 2.5, 3.0, 3.25, 3.75, 4.0, 6.0 })
                c.addPoint(seconds(t), 0.5f, 0);
        });
        editor.selectedRowsChanged(1);
        auto& gainCurve = gui.mixerAutomationParameter(gain)->getCurve();
        editor.selected = { editor.read(gainCurve, 1) };
        if (editor.editNumber(false, "7 dB") || !editor.editNumber(false, "-6.0 dB")
            || !near(mixerDisplayValue(Strip::gain, gainCurve.getPointValue(1)), -6.0))
            return fail("gain validation and decibel conversion");
        gui.useHistory(false);
        editor.cursor = 3.0;
        history.clearUndoHistory();
        gui.dispatchAction(UniversalAction::paste);
        auto& volume = gui.mixerAutomationParameter(gain)->getCurve();
        if (volume.getNumPoints() != 6 || volume.getPointTime(0) != seconds(0.5)
            || volume.getPointTime(1) != seconds(2.5) || volume.getPointTime(2) != seconds(3)
            || volume.getPointTime(3) != seconds(3.75) || volume.getPointTime(4) != seconds(4)
            || volume.getPointTime(5) != seconds(6)
            || !near(mixerDisplayValue(Strip::gain, volume.getPointValue(2)), -12)
            || !near(mixerDisplayValue(Strip::gain, volume.getPointValue(3)), 6))
            return fail("normalized paste, inclusive replacement and seconds offsets");
        gui.useHistory(false);
        if (history.canUndo() || volume.getNumPoints() != 7 || volume.getPointTime(3) != seconds(3.25))
            return fail("atomic paste undo");
        gui.useHistory(true);
        if (volume.getNumPoints() != 6 || !editor.commit(Operation::clear) || volume.getNumPoints() != 0)
            return fail("paste redo and project-wide clear");
        gui.useHistory(false);
        if (volume.getNumPoints() != 6 || volume.getPointTime(5) != seconds(6))
            return fail("clear undo restores hidden points");
        editor.selectedRowsChanged(2);
        editor.cursor = 3.0;
        gui.dispatchAction(UniversalAction::paste);
        auto& fx = gui.mixerAutomationParameter(send)->getCurve();
        if (fx.getNumPoints() != 2 || !near(mixerDisplayValue(Strip::fx1Send, fx.getPointValue(0)), -18)
            || !near(editor.nativeAt(0), 0) || !near(editor.position(0), 0))
            return fail("send midpoint and silence mapping");
        gui.dispatchAction(UniversalAction::remove);
        if (fx.getNumPoints() != 0 || !gui.timeSelection || curve.getNumPoints() != 2)
            return fail("delete isolates the displayed envelope");
        return true;
    }
