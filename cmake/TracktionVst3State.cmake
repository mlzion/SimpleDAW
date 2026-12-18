# VST3 snapshots belong to the plugin tree carried by structural Undo/Redo.
# Writing a snapshot must not create an action, especially during history replay.
set(parameters_header "model/automation/tracktion_AutomatableEditItem.h")
set(parameters_source "model/automation/tracktion_AutomatableEditItem.cpp")
simpledaw_patch_midi("${parameters_header}" [=[
    void saveChangedParametersToState();]=] [=[
    void saveChangedParametersToState (juce::UndoManager*);]=])
simpledaw_patch_midi("${parameters_source}" [=[
    saveChangedParametersToState();]=] [=[
    saveChangedParametersToState (&edit.getUndoManager());]=])
simpledaw_patch_midi("${parameters_source}" [=[
void AutomatableEditItem::saveChangedParametersToState()]=] [=[
void AutomatableEditItem::saveChangedParametersToState (juce::UndoManager* um)]=])
simpledaw_patch_midi("${parameters_source}" [=[
    stream.flush();
    auto um = &edit.getUndoManager();

    if (stream.getDataSize() > 0)]=] [=[
    stream.flush();

    if (stream.getDataSize() > 0)]=])

set(plugin_header "plugins/tracktion_Plugin.h")
set(plugin_source "plugins/tracktion_Plugin.cpp")
simpledaw_patch_midi("${plugin_header}" [=[
    virtual void flushPluginStateToValueTree() override;]=] [=[
    virtual void flushPluginStateToValueTree() override;
    void flushPluginStateToValueTree (juce::UndoManager*);]=])
simpledaw_patch_midi("${plugin_source}" [=[
    AutomatableEditItem::flushPluginStateToValueTree();

    if (windowState->lastWindowBounds && ! windowState->lastWindowBounds->isEmpty())
    {
        auto um = getUndoManager();]=] [=[
    flushPluginStateToValueTree (getUndoManager());
}

void Plugin::flushPluginStateToValueTree (juce::UndoManager* um)
{
    saveChangedParametersToState (um);

    if (windowState->lastWindowBounds && ! windowState->lastWindowBounds->isEmpty())
    {]=])

set(external_header "plugins/external/tracktion_ExternalPlugin.h")
set(external_source "plugins/external/tracktion_ExternalPlugin.cpp")
simpledaw_patch_midi("${external_header}" [=[
    void flushBusesLayoutToValueTree();]=] [=[
    void flushBusesLayoutToValueTree();
    void flushBusesLayoutToValueTree (juce::UndoManager*);]=])
simpledaw_patch_midi("${external_source}" [=[
    Plugin::flushPluginStateToValueTree();

    auto* um = getUndoManager();]=] [=[
    auto* um = isVST3() ? nullptr : getUndoManager();
    Plugin::flushPluginStateToValueTree (um);]=])
simpledaw_patch_midi("${external_source}" [=[
        saveChangedParametersToState();]=] [=[
        saveChangedParametersToState (um);]=])
simpledaw_patch_midi("${external_source}" [=[
        flushBusesLayoutToValueTree();
    }
}

void ExternalPlugin::flushBusesLayoutToValueTree()
{
    const juce::ScopedValueSetter<bool> svs (isFlushingLayoutToState, true);

    // Save buses layout
    if (auto ap = getAudioPluginInstance())
    {
        auto* um = getUndoManager();

        auto mb]=] [=[
        flushBusesLayoutToValueTree (um);
    }
}

void ExternalPlugin::flushBusesLayoutToValueTree()
{
    flushBusesLayoutToValueTree (getUndoManager());
}

void ExternalPlugin::flushBusesLayoutToValueTree (juce::UndoManager* um)
{
    const juce::ScopedValueSetter<bool> svs (isFlushingLayoutToState, true);

    // Save buses layout
    if (auto ap = getAudioPluginInstance())
    {
        auto mb]=])

simpledaw_patch_midi("plugins/tracktion_PluginList.cpp" [=[
    void objectRemoved (Plugin*) override {}]=] [=[
    void objectRemoved (Plugin* plugin) override
    {
        // This is a tree detach, including Undo/Redo, and the list still holds
        // the processor alive. Order changes and list destruction skip this hook.
        if (auto* external = dynamic_cast<ExternalPlugin*> (plugin);
            external && external->isVST3() && external->getAudioPluginInstance())
        {
            external->hideWindowForShutdown();
            external->flushPluginStateToValueTree();
        }
    }]=])
