// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

    static bool testDrumGrid(te::Engine& engine)
    {
        const auto check = [](bool ok, const char* message) {
            if (!ok)
                std::fprintf(stderr, "Drum grid: %s\n", message);
            return ok;
        };
        const ju::TemporaryFile editFile(".tracktionedit"), settings(".settings");
        MainGui gui(engine, settings.getFile());
        auto project = te::createEmptyEdit(engine, editFile.getFile());
        auto* master = drumMaster::provision(*project, true);
        if (!master)
            return false;
        gui.setProject(std::move(project), editFile.getFile());
        gui.setTimelineSnap(1);
        gui.selectTrack(0);
        if (!check(gui.insertMidi(1), "one-bar insertion"))
            return false;
        gui.updateControls();
        auto* first = dynamic_cast<te::MidiClip*>(gui.selectedClip());
        if (!check(first && !gui.drumEditor.isVisible(), "insertion selects without opening the editor"))
            return false;
        gui.openDrumEditor(*first);
        auto model = gui.makeDrumEditor(*first);
        const DrumPattern oneBar(*first, model);
        constexpr DrumStep kick { 36, 0 };
        if (!check(oneBar.count() == 16 && !DrumPattern(*first, model).toggle({ 36, 16 }),
                   "4/4 pattern has sixteen bounded steps"))
            return false;
        const auto pattern = [&] { return DrumPattern(*first, model); };
        if (!check(pattern().toggle(kick) && pattern().toggleSubdivision(kick, 2, 64),
                   "insert a subdivided kick"))
            return false;
        const auto split = pattern().hits(kick);
        if (!check(split.size() == 2 && split[0].velocity == DrumPattern::defaultVelocity
                   && split[1].velocity == split[0].velocity
                   && std::abs(split[1].start - split[0].start - 0.125) < 1.0e-8
                   && std::abs(split[0].length - DrumPattern::subdivision) < 1.0e-8,
                   "subdivision preserves parent velocity and shortens the original hit"))
            return false;
        if (!check(pattern().velocity({ kick }, -10), "change step velocity"))
            return false;
        const auto adjusted = model.notes();
        if (!check(adjusted.size() == 2 && adjusted[0].velocity == 90 && adjusted[1].velocity == 90,
                   "velocity changes every subdivision"))
            return false;
        gui.useHistory(false);
        if (!check(model.notes() == split, "one Undo restores both hits"))
            return false;
        gui.useHistory(true);
        if (!check(model.notes() == adjusted && pattern().remove({ kick }) && model.notes().empty(),
                   "Redo and grouped deletion"))
            return false;
        gui.useHistory(false);
        const auto id = first->itemID;
        if (!gui.save())
            return false;
        auto reopened = te::loadEditFromFile(engine, editFile.getFile());
        auto* saved = reopened ? dynamic_cast<te::MidiClip*>(te::findClipForID(*reopened, id)) : nullptr;
        if (!saved)
            return false;
        const auto notes = MidiNoteEditor(*saved).notes();
        if (!check(notes.size() == 2 && notes[0].pitch == 36 && notes[1].velocity == 90
                   && std::abs(notes[1].start - 0.125) < 1.0e-8, "subdivided MIDI survives reopen"))
            return false;
        gui.closeDrumEditor();
        gui.edit->tempoSequence.getTimeSigAt(te::TimePosition{}).setStringTimeSig("7/8");
        gui.selectTrack(0);
        gui.editCursor = gui.barTime(2);
        if (!check(gui.insertMidi(1), "one bar of 7/8 inserts"))
            return false;
        auto* odd = dynamic_cast<te::MidiClip*>(gui.selectedClip());
        if (!odd)
            return false;
        auto oddEditor = gui.makeDrumEditor(*odd);
        return check(DrumPattern(*odd, oddEditor).count() == 14, "7/8 has fourteen sixteenth-note steps");
    }
