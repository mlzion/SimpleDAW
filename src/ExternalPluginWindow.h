// SPDX-FileCopyrightText: 2026 the SimpleDAW contributors
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

class ExternalPluginWindow final : public ju::DocumentWindow, private ju::ValueTree::Listener
{
public:
    static std::unique_ptr<ju::Component> create(te::Plugin::WindowState& window, ju::AudioProcessor& processor)
    {
        // createEditorIfNeeded returns the existing editor if another owner has one.
        if (processor.getActiveEditor())
            return {};
        std::unique_ptr<ju::AudioProcessorEditor> editor;
        try
        {
            editor.reset(processor.createEditorIfNeeded());
        }
        catch (...)
        {
            // A vendor exception during editor creation leaves the processor hosted.
            return {};
        }
        if (!editor || editor->getWidth() <= 0 || editor->getHeight() <= 0)
            return {};
        return std::make_unique<ExternalPluginWindow>(window, std::move(editor));
    }

    ExternalPluginWindow(te::Plugin::WindowState& window, std::unique_ptr<ju::AudioProcessorEditor> editor)
        : DocumentWindow({}, ju::Colours::black, closeButton, false),
          state(window), pluginTree(window.plugin.state), pluginName(window.plugin.getName())
    {
        if (const auto* track = window.plugin.getOwnerTrack(); track && !track->isMasterTrack())
            ownerTrack = track->state;
        updateTitle();

        setResizable(editor->isResizable(), false);
        setContentOwned(editor.release(), true);
        setConstrainer(&editorBounds);
        const auto& displays = ju::Desktop::getInstance().getDisplays();
        if (displays.getPrimaryDisplay())
        {
            auto position = state.choosePositionForPluginWindow();
            if (const auto* display = displays.getDisplayForPoint(position))
            {
                const auto area = display->userArea;
                position.x = ju::jlimit(area.getX(), ju::jmax(area.getX(), area.getRight() - getWidth()), position.x);
                position.y = ju::jlimit(area.getY(), ju::jmax(area.getY(), area.getBottom() - getHeight()), position.y);
            }
            setTopLeftPosition(position);
        }
        addToDesktop();

        pluginTree.addListener(this);
        if (ownerTrack.isValid())
            ownerTrack.addListener(this);
    }

    ~ExternalPluginWindow() override
    {
        if (ownerTrack.isValid())
            ownerTrack.removeListener(this);
        pluginTree.removeListener(this);
        clearContentComponent();
        removeFromDesktop();
        setConstrainer(nullptr);
    }

    void closeButtonPressed() override { state.closeWindowExplicitly(); }

private:
    // Translate outer window bounds to editor content bounds before applying
    // the JUCE VST3 editor's own IPlugView size constraints.
    struct EditorBounds final : ju::BorderedComponentBoundsConstrainer
    {
        explicit EditorBounds(ExternalPluginWindow& window) : owner(window) {}

        ju::ComponentBoundsConstrainer* getWrappedConstrainer() const override
        {
            auto* editor = static_cast<ju::AudioProcessorEditor*>(owner.getContentComponent());
            return editor ? editor->getConstrainer() : nullptr;
        }

        ju::BorderSize<int> getAdditionalBorder() const override { return owner.getContentComponentBorder(); }

        ExternalPluginWindow& owner;
    };

    void updateTitle()
    {
        const auto name = ownerTrack.isValid() ? ownerTrack.getProperty(te::IDs::name).toString() : ju::String("Master");
        setName(name + ju::String::fromUTF8(" — ") + pluginName);
    }

    void valueTreePropertyChanged(ju::ValueTree& tree, const ju::Identifier& property) override
    {
        if (tree == ownerTrack && property == te::IDs::name)
            updateTitle();
    }

    void valueTreeParentChanged(ju::ValueTree& tree) override
    {
        // JUCE propagates ancestor detachment to descendants. This covers
        // history removing a track even while the plugin cache retains it.
        if (tree == pluginTree && !pluginTree.isAChildOf(state.edit.state))
            state.hideWindowForShutdown();
    }

    te::Plugin::WindowState& state;
    ju::ValueTree pluginTree, ownerTrack;
    const ju::String pluginName;
    EditorBounds editorBounds { *this };
};
