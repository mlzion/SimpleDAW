// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only

    static bool testExternalPluginWindows(te::Engine& engine)
    {
        // Use an in-memory editor so ownership can be checked without a vendor binary.
        struct Processor final : ju::AudioProcessorGraph
        {
            struct Editor final : ju::AudioProcessorEditor
            {
                explicit Editor(Processor& owner) : AudioProcessorEditor(owner)
                {
                    setSize(320, 180);
                    setResizable(true, false);
                    setResizeLimits(260, 160, 460, 360);
                }
                ~Editor() override { processor.editorBeingDeleted(this); }
            };

            bool hasEditor() const override { return true; }
            ju::AudioProcessorEditor* createEditor() override { return new Editor(*this); }
        };

        const auto check = [](bool valid, const char* message) {
            if (!valid)
                std::fprintf(stderr, "External plugin window regression failed: %s\n", message);
            return valid;
        };
        const auto dir = ju::File::getSpecialLocation(ju::File::tempDirectory)
            .getNonexistentChildFile("SimpleDAW-external-windows", {});
        if (dir.createDirectory().failed())
            return false;
        const ju::ScopeGuard cleanup { [&] { dir.deleteRecursively(); } };

        Processor firstProcessor, secondProcessor;
        MainGui gui(engine, dir.getChildFile("gui.settings"));
        const auto project = dir.getChildFile("windows.tracktionedit");
        gui.setProject(te::createEmptyEdit(engine, project), project);
        if (!check(gui.edit != nullptr, "prepare the project"))
            return false;

        auto& edit = *gui.edit;
        auto track = edit.insertNewAudioTrack(te::TrackInsertPoint::getEndOfTracks(edit), nullptr);
        auto secondTrack = edit.insertNewAudioTrack(te::TrackInsertPoint::getEndOfTracks(edit), nullptr);
        if (!check(track && secondTrack, "add tracks"))
            return false;
        track->state.setProperty(trackTypeProperty, "Audio", nullptr);
        secondTrack->state.setProperty(trackTypeProperty, "Audio", nullptr);
        track->setName("First");
        auto makeEffect = [&edit](te::PluginList& chain) {
            auto plugin = edit.getPluginCache().createNewPlugin(te::CompressorPlugin::xmlTypeName,
                te::PluginManager::createBuiltInPluginDescription<te::CompressorPlugin>(false));
            return plugin ? chain.insertPlugin(plugin->state, 0) : te::Plugin::Ptr{};
        };
        auto first = makeEffect(track->pluginList);
        auto second = makeEffect(edit.getMasterPluginList());
        if (!check(first && second, "insert track and Master effects"))
            return false;

        auto& firstWindow = *first->windowState;
        auto& secondWindow = *second->windowState;
        ju::AudioProcessorGraph withoutEditor;
        if (!check(!ExternalPluginWindow::create(firstWindow, withoutEditor), "processor without a vendor editor"))
            return false;
        firstWindow.pluginWindow = ExternalPluginWindow::create(firstWindow, firstProcessor);
        secondWindow.pluginWindow = ExternalPluginWindow::create(secondWindow, secondProcessor);
        first->showWindowExplicitly();
        second->showWindowExplicitly();
        auto* window = dynamic_cast<ju::DocumentWindow*>(firstWindow.pluginWindow.get());
        auto* editor = firstProcessor.getActiveEditor();
        if (!check(window && editor && window->getContentComponent() == editor && editor->getWidth() == 320
                   && editor->getHeight() == 180 && window->isResizable(), "preferred and resizable content"))
            return false;
        auto* masterWindow = secondWindow.pluginWindow.get();
        if (!check(firstWindow.isWindowShowing() && secondWindow.isWindowShowing() && window != masterWindow
                   && window->getPeer() && masterWindow->getPeer() && window->getPeer() != masterWindow->getPeer(),
                   "independent floating windows"))
            return false;
        const auto separator = " " + ju::String::charToString(0x2014) + " ";
        const auto checkTitle = [&](const ju::Component& component, const ju::String& expected) {
            if (component.getName() == expected)
                return true;
            std::fprintf(stderr, "External plugin window title: expected [%s], got [%s]\n",
                         expected.toRawUTF8(), component.getName().toRawUTF8());
            return false;
        };
        if (!checkTitle(*window, "First" + separator + first->getName())
            || !checkTitle(*masterWindow, "Master" + separator + second->getName()))
            return false;
        first->showWindowExplicitly();
        if (!check(firstWindow.pluginWindow.get() == window && !ExternalPluginWindow::create(firstWindow, firstProcessor),
                   "only one owner for the active editor"))
            return false;
        const auto borderWidth = window->getWidth() - editor->getWidth();
        const auto borderHeight = window->getHeight() - editor->getHeight();
        auto bounds = window->getBounds().withSize(120 + borderWidth, 90 + borderHeight);
        window->getConstrainer()->checkBounds(bounds, window->getBounds(), {}, false, false, true, true);
        if (!check(bounds.getWidth() == 260 + borderWidth && bounds.getHeight() == 160 + borderHeight,
                   "window constraints use editor content dimensions"))
            return false;

        track->setName("Renamed");
        auto parent = track->state.getParent();
        parent.moveChild(parent.indexOf(track->state), parent.indexOf(secondTrack->state), nullptr);
        if (!check(firstWindow.pluginWindow.get() == window && firstProcessor.getActiveEditor() == editor,
                   "rename and reorder preserve the instance")
            || !checkTitle(*window, "Renamed" + separator + first->getName()))
            return false;
        window->closeButtonPressed();
        if (!check(!firstWindow.pluginWindow && !firstProcessor.getActiveEditor()
                   && track->pluginList.contains(first.get()) && first->isEnabled() && secondWindow.isWindowShowing(),
                   "closing releases only the editor"))
            return false;

        auto& undo = edit.getUndoManager();
        undo.beginNewTransaction("Detach fixture track");
        parent.removeChild(track->state, &undo);
        undo.beginNewTransaction();
        if (!check(undo.undo(), "restore track through history"))
            return false;
        firstWindow.pluginWindow = ExternalPluginWindow::create(firstWindow, firstProcessor);
        first->showWindowExplicitly();
        if (!check(firstWindow.isWindowShowing() && undo.redo() && !firstWindow.pluginWindow
                   && !firstProcessor.getActiveEditor() && secondWindow.isWindowShowing(),
                   "history detachment closes the affected window"))
            return false;

        ju::PluginDescription unavailable;
        unavailable.name = "Unavailable VST3 fixture";
        unavailable.pluginFormatName = "VST3";
        unavailable.fileOrIdentifier = dir.getChildFile("Unavailable.vst3").getFullPathName();
        unavailable.uniqueId = 212;
        {
            auto missing = secondTrack->pluginList.insertPlugin(te::ExternalPlugin::create(engine, unavailable), 0);
            if (!check(missing && !gui.openEffectsEditor(secondTrack->itemID, missing->itemID)
                       && gui.status.getText().contains("Original editor is unavailable")
                       && secondTrack->pluginList.contains(missing.get()), "unavailable editor reports status and retains the effect"))
                return false;
        }

        // Release Tracktion references before replacing the project. Its cache
        // still owns the live Master insert and must close that editor.
        first = nullptr;
        second = nullptr;
        track = nullptr;
        secondTrack = nullptr;
        const auto replacement = dir.getChildFile("replacement.tracktionedit");
        gui.setProject(te::createEmptyEdit(engine, replacement), replacement);
        return check(!firstProcessor.getActiveEditor() && !secondProcessor.getActiveEditor(),
                     "project replacement releases remaining editors");
    }
