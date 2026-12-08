// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

    static constexpr std::array<const char*, 7> presetCategories {
        "Bass", "Leads", "Pads", "Keys", "Plucked", "Brass and Strings", "Atmospheric"
    };
    static constexpr std::array<const char*, 8> presetProperties {
        "waveShape1", "waveShape2", "waveShape3", "waveShape4",
        "simpleDawFourOscPhaseMask", "simpleDawFourOscWheel", "simpleDawFourOscBendRange", "simpleDawFourOscRoutes"
    };
    static constexpr std::array<int, 8> presetPropertyDefaults {1, 0, 0, 0, 0, 0, 2, 0};
    static constexpr const char* selectedPresetKey = "simpleDawFourOscPresetId";
    static constexpr const char* selectedNameKey = "simpleDawFourOscPresetName";

    ju::ValueTree capturePreset(Synth& source)
    {
        ju::ValueTree patch("PATCH");
        for (const auto& id : presetParameters)
            if (auto parameter = source.getAutomatableParameterByID(id))
                patch.setProperty(id, parameter->getCurrentExplicitValue(), nullptr);
        for (size_t i = 4; i < presetProperties.size() - 1; ++i)
            patch.setProperty(presetProperties[i], source.state.getProperty(presetProperties[i], presetPropertyDefaults[i]), nullptr);
        patch.setProperty(presetProperties.back(), int(simpledaw::fourOsc::encodeRoutes(source.getRoutes())), nullptr);
        for (size_t i = 0; i < 4; ++i)
            patch.setProperty(presetProperties[i], source.oscParams[int(i)]->waveShapeValue.get(), nullptr);
        patch.setProperty("filterType", source.filterTypeValue.get(), nullptr);
        patch.setProperty("filterSlope", source.filterSlopeValue.get(), nullptr);
        patch.setProperty("voiceMode", source.voiceModeValue.get(), nullptr);
        return patch;
    }

    void selectPresetIdentity(const ju::ValueTree& patch)
    {
        synth.state.setProperty(selectedPresetKey, patch.getProperty("id"), synth.getUndoManager());
        synth.state.setProperty(selectedNameKey, patch.getProperty("name"), synth.getUndoManager());
    }

    void applyPreset(const ju::ValueTree& patch)
    {
        beginEdit("Load 4OSC preset");
        for (const auto& id : presetParameters)
        {
            if (!patch.hasProperty(id)) continue;
            if (auto parameter = synth.getAutomatableParameterByID(id))
            {
                const auto previous = parameter->getCurrentExplicitValue();
                const auto value = float(patch.getProperty(id));
                if (!std::isfinite(value)) continue;
                const auto next = parameter->getValueRange().clipValue(value);
                if (next != previous)
                {
                    if (auto* undo = synth.getUndoManager())
                        undo->perform(new ParameterEdit(synth.edit, synth.itemID, id, previous, next));
                    else
                        parameter->setParameter(next, ju::sendNotificationSync);
                }
            }
        }
        for (int i = 0; i < 4; ++i)
            synth.oscParams[i]->waveShapeValue = ju::jlimit(0, 5, int(patch.getProperty(presetProperties[size_t(i)], 0)));
        synth.filterTypeValue = ju::jlimit(0, 4, int(patch.getProperty("filterType", 0)));
        synth.filterSlopeValue = int(patch.getProperty("filterSlope", 12)) == 24 ? 24 : 12;
        synth.voiceModeValue = int(patch.getProperty("voiceMode", 2)) == 1 ? 1 : 2;
        const auto phase = int(patch.getProperty(presetProperties[4], 0));
        for (int i = 0; i < 4; ++i)
            synth.setFreeRunningPhase(i, (phase & (1 << i)) != 0);
        synth.setWheelAssignment(simpledaw::fourOsc::WheelAssignment(
            ju::jlimit(0, 3, int(patch.getProperty(presetProperties[5], 0)))));
        synth.setPitchBendRange(int(patch.getProperty(presetProperties[6], 2)));
        synth.setRoutes(simpledaw::fourOsc::decodeRoutes(uint32_t(int(patch.getProperty(presetProperties[7], 0)))));
        selectPresetIdentity(patch);
        refresh();
    }

    void initialisePresets()
    {
        if (auto plugin = synth.edit.getPluginCache().createNewPlugin(Synth::createVersionedState()))
        {
            const auto initial = capturePreset(static_cast<Synth&>(*plugin));
            const auto addFactory = [this, &initial](const char* id, const char* name, int category, int wave, int octave) {
                auto patch = initial.createCopy();
                patch.setProperty("id", id, nullptr);
                patch.setProperty("name", name, nullptr);
                patch.setProperty("category", category, nullptr);
                patch.setProperty(presetProperties[0], wave, nullptr);
                patch.setProperty(synth.oscParams[0]->octave->paramID, octave, nullptr);
                factoryPresets.addChild(patch, -1, nullptr);
            };
            addFactory("factory.initial", "Init", -1, int(initial[presetProperties[0]]), 0);
            addFactory("factory.testBass", "Sine Bass (test)", 0, 1, -1);
            addFactory("factory.testLead", "Saw Lead (test)", 1, 3, 0);
        }
        readPresetLibrary();
        presetCategory.setComponentID("four-osc-preset-category");
        presetChoice.setComponentID("four-osc-preset-choice");
        presetActions.setComponentID("four-osc-preset-actions");
        for (auto* control : std::array<ju::Component*, 3>{&presetCategory, &presetChoice, &presetActions})
            addAndMakeVisible(control);
        presetCategory.addItem("All categories", 1);
        for (size_t i = 0; i < presetCategories.size(); ++i)
            presetCategory.addItem(presetCategories[i], int(i) + 2);
        presetCategory.addSeparator();
        presetCategory.addItem("Favorites", 9);
        presetCategory.setSelectedId(1, ju::dontSendNotification);
        presetCategory.onChange = [this] { refreshPresetChoices(); };
        presetChoice.onChange = [this] {
            const int index = presetChoice.getSelectedId() - 1;
            if (ju::isPositiveAndBelow(index, int(visiblePresets.size())))
                applyPreset(visiblePresets[size_t(index)]);
        };
        presetActions.onClick = [this] { showPresetActions(); };
        refreshPresetChoices();
    }

    void readPresetLibrary()
    {
        const auto xml = ju::XmlDocument::parse(presetFile);
        presetLibrary = xml && xml->hasTagName("FOUR_OSC_PRESETS")
            ? ju::ValueTree::fromXml(*xml) : ju::ValueTree("FOUR_OSC_PRESETS");
    }

    bool writePresetLibrary(const ju::ValueTree& next)
    {
        const auto xml = next.createXml();
        if (presetFile.getParentDirectory().createDirectory().failed() || !xml || !xml->writeTo(presetFile))
        {
            presetNotice("Could not write the 4OSC preset library.");
            return false;
        }
        presetLibrary = next;
        return true;
    }

    static ju::ValueTree namedPreset(const ju::ValueTree& library, const ju::String& id)
    {
        if (id.isEmpty()) return {};
        const auto entry = library.getChildWithProperty("id", id);
        return entry.hasType("PATCH") ? entry : ju::ValueTree{};
    }

    bool isFavorite(const ju::String& id) const
    {
        return presetLibrary.getChildWithProperty("favoriteId", id).isValid();
    }

    ju::String currentPresetId() const { return synth.state.getProperty(selectedPresetKey, "factory.initial").toString(); }

    void refreshPresetChoices()
    {
        displayedPresetId = currentPresetId();
        const auto filter = presetCategory.getSelectedId();
        presetChoice.clear(ju::dontSendNotification);
        visiblePresets.clear();
        int selection = 0;
        const auto append = [&](const ju::ValueTree& library, const char* heading) {
            bool hasHeading = false;
            for (const auto& patch : library)
            {
                if (!patch.hasType("PATCH")) continue;
                const auto id = patch.getProperty("id").toString();
                if (filter == 9 ? !isFavorite(id) : filter > 1 && int(patch["category"]) != filter - 2) continue;
                if (!hasHeading) presetChoice.addSectionHeading(heading);
                hasHeading = true;
                visiblePresets.push_back(patch);
                const int item = int(visiblePresets.size());
                presetChoice.addItem(patch["name"].toString(), item);
                if (id == displayedPresetId) selection = item;
            }
        };
        append(factoryPresets, "Factory presets");
        append(presetLibrary, "User presets");
        const auto name = synth.state.getProperty(selectedNameKey, displayedPresetId.isEmpty() ? "Custom" : "Init").toString();
        presetChoice.setTextWhenNothingSelected(name);
        presetChoice.setTooltip("Current preset: " + name);
        presetChoice.setSelectedId(selection, ju::dontSendNotification);
        if (selection == 0) presetChoice.setText({}, ju::dontSendNotification);
    }

    void presetNotice(const ju::String& message)
    {
        ju::AlertWindow::showMessageBoxAsync(ju::MessageBoxIconType::WarningIcon, "4OSC presets", message, "OK", this);
    }

    void showPresetActions()
    {
        const auto id = currentPresetId();
        readPresetLibrary();
        const bool user = namedPreset(presetLibrary, id).isValid();
        const bool favorite = isFavorite(id);
        const bool canFavorite = user || namedPreset(factoryPresets, id).isValid();
        ju::PopupMenu menu;
        menu.addItem(1, "Save user preset", user);
        menu.addItem(2, "Save As…");
        menu.addItem(3, "Delete user preset…", user);
        menu.addSeparator();
        menu.addItem(4, favorite ? "Remove from favorites" : "Add to favorites", canFavorite);
        const ju::Component::SafePointer<FourOscEditor> safe(this);
        menu.showMenuAsync(ju::PopupMenu::Options().withTargetComponent(presetActions), [safe, id](int action) {
            if (!safe || safe->currentPresetId() != id) return;
            if (action == 1) safe->savePreset(id, {});
            if (action == 2) safe->promptPresetName();
            if (action == 3) safe->confirmPresetDeletion(id);
            if (action == 4) safe->togglePresetFavorite(id);
        });
    }

    void savePreset(const ju::String& id, const ju::String& newName)
    {
        readPresetLibrary();
        if (id.isNotEmpty() && !namedPreset(presetLibrary, id).isValid()) return;
        auto next = presetLibrary.createCopy();
        const auto existing = namedPreset(next, id);
        auto patch = capturePreset(synth);
        if (existing.isValid())
        {
            for (const auto* key : {"id", "name", "category"})
                patch.setProperty(key, existing.getProperty(key), nullptr);
            next.removeChild(existing, nullptr);
        }
        else
        {
            const auto duplicate = [&](const ju::ValueTree& library) {
                for (const auto& entry : library)
                    if (entry["name"].toString().equalsIgnoreCase(newName)) return true;
                return false;
            };
            if (newName.isEmpty() || newName.length() > 48 || duplicate(factoryPresets) || duplicate(next))
            {
                presetNotice("Enter a unique preset name of 1–48 characters.");
                return;
            }
            patch.setProperty("id", ju::Uuid().toString(), nullptr);
            patch.setProperty("name", newName, nullptr);
            const int filter = presetCategory.getSelectedId();
            int category = filter >= 2 && filter <= 8 ? filter - 2 : -1;
            if (category < 0)
            {
                auto source = namedPreset(presetLibrary, currentPresetId());
                if (!source.isValid()) source = namedPreset(factoryPresets, currentPresetId());
                category = int(source.getProperty("category", -1));
            }
            patch.setProperty("category", category, nullptr);
        }
        next.addChild(patch, -1, nullptr);
        if (!writePresetLibrary(next)) return;
        beginEdit("Save 4OSC preset");
        selectPresetIdentity(patch);
        if (presetCategory.getSelectedId() == 9 && !isFavorite(currentPresetId()))
            presetCategory.setSelectedId(1, ju::dontSendNotification);
        refreshPresetChoices();
    }

    void promptPresetName()
    {
        auto* dialog = new ju::AlertWindow("Save 4OSC preset as", "Enter a new preset name.",
            ju::MessageBoxIconType::NoIcon, this);
        dialog->addTextEditor("name", {}, "Name");
        dialog->addButton("Save", 1, ju::KeyPress(ju::KeyPress::returnKey));
        dialog->addButton("Cancel", 0, ju::KeyPress(ju::KeyPress::escapeKey));
        const ju::Component::SafePointer<FourOscEditor> safe(this);
        dialog->enterModalState(true, ju::ModalCallbackFunction::create([safe, dialog](int result) {
            if (safe && result == 1) safe->savePreset({}, dialog->getTextEditorContents("name").trim());
        }), true);
    }

    void confirmPresetDeletion(const ju::String& id)
    {
        const auto patch = namedPreset(presetLibrary, id);
        if (!patch.isValid()) return;
        auto* dialog = new ju::AlertWindow("Delete 4OSC preset", "Permanently delete “" + patch["name"].toString() + "”?",
            ju::MessageBoxIconType::WarningIcon, this);
        dialog->addButton("Delete", 1);
        dialog->addButton("Cancel", 0, ju::KeyPress(ju::KeyPress::escapeKey));
        const ju::Component::SafePointer<FourOscEditor> safe(this);
        dialog->enterModalState(true, ju::ModalCallbackFunction::create([safe, id](int result) {
            if (safe && result == 1) safe->deletePreset(id);
        }), true);
    }

    void deletePreset(const ju::String& id)
    {
        readPresetLibrary();
        auto next = presetLibrary.createCopy();
        const auto patch = namedPreset(next, id);
        if (!patch.isValid()) return;
        next.removeChild(patch, nullptr);
        if (auto favorite = next.getChildWithProperty("favoriteId", id); favorite.isValid())
            next.removeChild(favorite, nullptr);
        if (!writePresetLibrary(next)) return;
        if (currentPresetId() == id)
        {
            synth.state.setProperty(selectedPresetKey, "", nullptr);
            synth.state.setProperty(selectedNameKey, "Custom", nullptr);
        }
        refreshPresetChoices();
    }

    void togglePresetFavorite(const ju::String& id)
    {
        readPresetLibrary();
        if (!namedPreset(presetLibrary, id).isValid() && !namedPreset(factoryPresets, id).isValid()) return;
        auto next = presetLibrary.createCopy();
        if (auto favorite = next.getChildWithProperty("favoriteId", id); favorite.isValid())
            next.removeChild(favorite, nullptr);
        else
        {
            ju::ValueTree favoriteEntry("FAVORITE");
            favoriteEntry.setProperty("favoriteId", id, nullptr);
            next.addChild(favoriteEntry, -1, nullptr);
        }
        if (writePresetLibrary(next)) refreshPresetChoices();
    }

    std::set<ju::String> presetParameters;
    ju::File presetFile;
    ju::ValueTree factoryPresets {"FACTORY"}, presetLibrary {"FOUR_OSC_PRESETS"};
    ju::String displayedPresetId;
    std::vector<ju::ValueTree> visiblePresets;
    ju::ComboBox presetCategory, presetChoice;
    ju::TextButton presetActions {"Preset ▾"};
