// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

bool MainGui::testEffectsEditor(te::Engine& engine)
{
    auto dir = ju::File::getSpecialLocation(ju::File::tempDirectory)
        .getNonexistentChildFile("SimpleDAW-effects-editor", {});
    if (dir.createDirectory().failed())
        return false;
    const ju::ScopeGuard cleanup { [&] { dir.deleteRecursively(); } };
    const auto check = [](bool passed, const char* step) {
        if (!passed)
            std::fprintf(stderr, "Effects Editor: %s\n", step);
        return passed;
    };
    const auto near = [](double a, double b) { return std::abs(a - b) < 0.0001; };
    MeterReading level;
    level.update(2, 0.04f);
    level.update(-30, 0.04f);
    if (!check(level.overload && near(level.peak, 2) && level.level < 2,
               "level ballistics retain overload and peak across quieter frames"))
        return false;
    level.resetPeak();
    if (!check(!level.overload && near(level.peak, -60), "meter click reset state"))
        return false;
    ParameterSlider scaling;
    scaling.setParameterScale(20, 20000, ParameterSlider::Scale::logarithmic);
    if (!check(near(scaling.proportionOfLengthToValue(0.5), std::sqrt(400000.0)),
               "frequency slider uses logarithmic position"))
        return false;
    scaling.setParameterScale(-10, 24, ParameterSlider::Scale::bipolar);
    if (!check(near(scaling.proportionOfLengthToValue(0.5), 0)
            && near(scaling.valueToProportionOfLength(12), 0.75), "bipolar slider centers zero"))
        return false;
    const auto file = dir.getChildFile("test.tracktionedit");
    MainGui gui(engine, dir.getChildFile("gui.settings"));
    gui.setProject(te::createEmptyEdit(engine, file), file);
    if (!gui.ensureTestArrangementTracks(2))
        return false;
    auto* first = gui.trackAt(0);
    auto* second = gui.trackAt(1);
    const auto firstID = first->itemID;
    const auto secondID = second->itemID;
    if (!check(insertBuiltIn<te::ReverbPlugin>(*first) && insertBuiltIn<te::ReverbPlugin>(*first)
            && insertBuiltIn<te::CompressorPlugin>(*first) && insertBuiltIn<te::ReverbPlugin>(*second),
               "create native fixtures through the project's insertion path"))
        return false;

    auto* compressor = dynamic_cast<te::CompressorPlugin*>(first->pluginList[0]);
    auto* reverb = dynamic_cast<te::ReverbPlugin*>(first->pluginList[1]);
    auto* sibling = dynamic_cast<te::ReverbPlugin*>(first->pluginList[2]);
    auto* other = dynamic_cast<te::ReverbPlugin*>(second->pluginList[0]);
    if (!check(compressor && reverb && sibling && other, "fixture order"))
        return false;

    const auto compressorID = compressor->itemID;
    const auto reverbID = reverb->itemID;
    const auto siblingID = sibling->itemID;
    const auto otherID = other->itemID;
    auto& editor = gui.effectsEditor;
    const auto control = [&editor](const ju::String& id) -> EffectsEditor::Control& {
        return **std::find_if(editor.controls.begin(), editor.controls.end(),
            [id](const auto& candidate) { return id == candidate->definition.id; });
    };
    const auto adjust = [&](const ju::String& id, double value) {
        control(id).slider.setValue(value, ju::sendNotificationSync);
    };

    reverb->setRoomSize(0.25f);
    reverb->setWet(0.2f);
    reverb->setDry(0.75f);
    gui.actionSelection.selectTrack(firstID);
    if (!check(!editor.isOpen() && !gui.openEffectsEditor(secondID, reverbID), "initial state and mismatched IDs")
        || !check(gui.openEffectsEditor(firstID, reverbID) && editor.controls.size() == 6,
                  "open native Reverb by identity")
        || !check(near(control("room size").slider.getValue(), 0.25)
            && near(control("wet level").slider.getValue(), 0.2)
            && near(control("dry level").slider.getValue(), 0.75)
            && editor.title.getText().contains(first->getName()), "show saved values and track name")
        || !check(gui.activeEditingArea() == EditingArea::window && !gui.canDispatch(UniversalAction::remove)
            && gui.actionSelection.singleTrack() == firstID && editor.isVisible(), "effect editor owns Universal Actions"))
        return false;

    {
        const ju::ScopedValueSetter<bool> transition(gui.recordingTransition, true);
        const bool enabled = reverb->isEnabled();
        adjust("room size", 0.8);
        editor.bypass.onClick();
        if (!check(!editor.applyPreset(editor.presets.front()) && reverb->isEnabled() == enabled
                && near(reverb->getRoomSize(), 0.25), "reject effect callbacks during recording transition"))
            return false;
    }
    editor.refresh();
    if (!check(editor.applyPreset(editor.presets.front()) && near(reverb->getDamp(), 0.6)
            && near(reverb->getDry(), 0.5), "complete factory preset"))
        return false;
    auto& sizeReadout = control("room size").value;
    sizeReadout.setText("72.5%", ju::sendNotification);
    if (!check(near(reverb->getRoomSize(), 0.725) && editor.presetBox.getText().endsWith(" *"),
               "typed percentage changes the native value and marks the preset modified"))
        return false;
    sizeReadout.setText("NaN%", ju::sendNotification);
    if (!check(near(reverb->getRoomSize(), 0.725) && sizeReadout.getText() == "72.5%",
               "invalid input restores the formatted value"))
        return false;
    gui.useHistory(false);
    gui.useHistory(false);
    if (!check(near(reverb->getRoomSize(), 0.25) && near(reverb->getDamp(), 0.5)
            && near(reverb->getWet(), 0.2) && near(reverb->getDry(), 0.75),
               "one Undo restores all preset parameters after undoing the later edit"))
        return false;
    if (!check(editor.saveCurrentPreset("Reusable room") && !editor.saveCurrentPreset("Small Room")
            && !editor.saveCurrentPreset("reusable room"), "user save and duplicate/factory protection"))
        return false;

    gui.actionSelection.selectTrack(secondID);
    gui.actionSelection.requestedArea = EditingArea::inspector;
    gui.updateControls();
    adjust("room size", 0.8);
    gui.useHistory(false);
    if (!check(near(control("room size").slider.getValue(), 0.25), "Undo refreshes the native slider"))
        return false;
    gui.useHistory(true);
    adjust("wet level", 0.0);
    adjust("dry level", 0.5);
    if (!check(near(reverb->getRoomSize(), 0.8) && near(reverb->getWet(), 0.0) && near(reverb->getDry(), 0.5)
            && near(sibling->getRoomSize(), 0.3) && near(other->getRoomSize(), 0.3),
               "Inspector selection leaves editor bound to the original instance"))
        return false;

    // selectTrack takes an arrangement row. The edit also contains hidden FX returns.
    const auto secondRow = gui.visibleTracks().indexOf(second);
    if (!check(secondRow >= 0, "second fixture has an arrangement row"))
        return false;
    gui.selectTrack(secondRow);
    if (!check(gui.actionSelection.singleTrack() == secondID && !editor.isOpen(),
               "selecting another track closes the editor")
        || !check(gui.openEffectsEditor(firstID, reverbID), "open the previous effect again"))
        return false;
    const auto now = ju::Time::getCurrentTime();
    const auto click = [&](ju::Component& component) {
        return ju::MouseEvent(ju::Desktop::getInstance().getMainMouseSource(), {},
            ju::ModifierKeys::leftButtonModifier, 0, 0, 0, 0, 0, &component, &component,
            now, {}, now, 1, false);
    };
    gui.mouseDown(click(editor.bypass));
    if (!check(editor.isOpen(), "interacting inside the editor keeps it open"))
        return false;
    gui.mouseDown(click(gui.inspectorName));
    if (!check(!editor.isOpen(), "unrelated Inspector control closes the editor")
        || !check(gui.openEffectsEditor(firstID, reverbID), "reopen after an unrelated control"))
        return false;

    gui.actionSelection.selectTrack(firstID);
    gui.updateControls();
    auto& chain = first->pluginList;
    chain.state.moveChild(chain.state.indexOf(reverb->state), chain.state.indexOf(sibling->state),
                          &gui.edit->getUndoManager());
    reverb->setEnabled(false);
    gui.updateControls();
    adjust("damping", 0.35);
    adjust("wet level", 0.4);
    adjust("dry level", 0.0);
    if (!check(editor.bypass.getButtonText() == "BYPASSED" && editor.title.getText().contains("Reverb 2")
            && near(reverb->getDamp(), 0.35) && near(reverb->getWet(), 0.4) && near(reverb->getDry(), 0.0)
            && near(sibling->getDamp(), 0.5), "reorder, bypass readout, and native Wet/Dry endpoints"))
        return false;

    const auto rowColour = [&](int row) {
        ju::Image image(ju::Image::RGB, 190, 32, true);
        {
            // Finish the Direct2D frame before reading the image's pixels.
            ju::Graphics graphics(image);
            gui.inspectorEffectsModel.paintListBoxItem(row, graphics, 190, 32, true);
        }
        return image.getPixelAt(185, 15);
    };
    const auto visibleEffects = audioInserts(first);
    const int reverbRow = static_cast<int>(std::distance(visibleEffects.begin(),
        std::find(visibleEffects.begin(), visibleEffects.end(), reverb)));
    if (!check(editor.bypass.getToggleState()
            && EffectsEditor::bypassFlashColour(0) != EffectsEditor::bypassFlashColour(800)
            && EffectsEditor::bypassFlashColour(0) == EffectsEditor::bypassFlashColour(1600),
               "CB1 bypass uses a periodic yellow pulse")
        || !check(gui.actionTrack() == first && reverbRow < static_cast<int>(visibleEffects.size())
            && rowColour(reverbRow) == MainGui::InspectorEffectsModel::rowBackground(false),
               "CB1 paints a gray Inspector row for the bypassed effect"))
        return false;
    reverb->setEnabled(true);
    gui.updateControls();
    if (!check(editor.bypass.getButtonText() == "ACTIVE" && !editor.bypass.getToggleState()
            && !editor.bypass.isColourSpecified(ju::TextButton::buttonOnColourId)
            && rowColour(reverbRow) == MainGui::InspectorEffectsModel::rowBackground(true),
               "CB1 bypass restoration clears flash and restores Inspector row"))
        return false;
    reverb->setEnabled(false);
    if (!check(gui.openEffectsEditor(firstID, compressorID) && editor.controls.size() == 5,
               "rebind to native Compressor using the same panel"))
        return false;

    adjust("threshold", 0.1);
    adjust("ratio", control("ratio").slider.getMaximum());
    adjust("attack", 4);
    adjust("release", 180);
    adjust("output gain", 6);
    if (!check(near(compressor->getThreshold(), 0.1) && near(compressor->getRatio(), 0.0)
            && near(compressor->attackMs.getCurrentValue(), 4)
            && near(compressor->releaseMs.getCurrentValue(), 180)
            && near(compressor->outputDb.getCurrentValue(), 6)
            && control("attack").value.getText() == "4.0 ms", "Compressor adjustment and readout"))
        return false;
    editor.closeButton.onClick();
    if (!check(!editor.isOpen() && !editor.isVisible() && compressor->isEnabled()
            && near(compressor->getThreshold(), 0.1), "close control leaves effect state intact"))
        return false;
    gui.useHistory(false);
    if (!check(near(compressor->outputDb.getCurrentValue(), 0), "Undo updates a closed native effect"))
        return false;
    gui.useHistory(true);
    if (!check(near(compressor->outputDb.getCurrentValue(), 6) && gui.save(),
               "Redo restores the value before normal project save"))
        return false;

    gui.setProject(te::loadEditFromFile(engine, file), file);
    first = gui.trackForID(firstID);
    if (!check(first && first->pluginList[0]->itemID == compressorID
            && first->pluginList[1]->itemID == siblingID && first->pluginList[2]->itemID == reverbID,
               "saved processing order and IDs")
        || !check(gui.openEffectsEditor(firstID, compressorID) && near(control("attack").slider.getValue(), 4)
            && near(control("release").slider.getValue(), 180) && near(control("output gain").slider.getValue(), 6),
                  "reopen saved Compressor values")
        || !check(gui.openEffectsEditor(firstID, reverbID) && editor.bypass.getButtonText() == "BYPASSED"
            && near(control("room size").slider.getValue(), 0.8) && near(control("damping").slider.getValue(), 0.35)
            && near(control("wet level").slider.getValue(), 0.4) && near(control("dry level").slider.getValue(), 0.0),
                  "reopen saved Reverb values and bypass")
        || !check(editor.presetBox.getText() == "Reusable room *"
            && std::any_of(editor.presets.begin(), editor.presets.end(), [](const auto& preset) {
                return preset["name"].toString() == "Reusable room";
            }), "preset provenance and user library survive project replacement"))
        return false;

    first->pluginList[2]->deleteFromParent();
    adjust("room size", 0.1); // A late slider event cannot write after deletion.
    gui.updateControls();
    if (!check(!editor.isOpen() && !editor.isVisible(), "deleted effect invalidates editor")
        || !check(gui.openEffectsEditor(firstID, siblingID) && near(control("room size").slider.getValue(), 0.3)
            && gui.openEffectsEditor(secondID, otherID) && near(control("room size").slider.getValue(), 0.3),
                  "other instances retain independent saved values"))
        return false;

    gui.edit->deleteTrack(gui.trackForID(secondID));
    gui.updateControls();
    if (!check(!editor.isOpen(), "deleted track invalidates editor")
        || !check(gui.openEffectsEditor(firstID, siblingID), "open surviving plugin")
        || !check(gui.save(), "save with editor open"))
        return false;
    gui.setProject(te::loadEditFromFile(engine, file), file);
    if (!check(!editor.isOpen() && !editor.isVisible(), "project replacement clears binding even with the same IDs"))
        return false;
    return true;
}
