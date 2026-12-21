# Engine Stop and the edit timer can both request transaction boundaries
# between passes. Hold only this edit's manager until the punch session ends.
set(undo "${juce_SOURCE_DIR}/modules/juce_data_structures/undomanager/juce_UndoManager")
simpledaw_patch_source("${undo}.h" "    void beginNewTransaction();" [=[    void beginNewTransaction();
    void holdPunchTransaction (bool hold) noexcept { punchTransaction = hold; }]=])
simpledaw_patch_source("${undo}.h" "    String newTransactionName;" [=[    String newTransactionName;
    bool punchTransaction = false;]=])
simpledaw_patch_source("${undo}.cpp" "    newTransaction = true;" [=[    if (punchTransaction)
        return;

    newTransaction = true;]=])

# Read the entire next transaction, including Redo. Keep JUCE's private
# action classes inside the module and expose no mutable history containers.
simpledaw_patch_source("${undo}.h" "    bool canUndo() const;" [=[    bool canUndo() const;
    bool transactionMatches (bool redo, const std::function<bool (const UndoableAction&)>&) const;]=])
simpledaw_patch_source("${undo}.cpp" "bool UndoManager::canUndo() const" [=[bool UndoManager::transactionMatches (bool redo, const std::function<bool (const UndoableAction&)>& accepts) const
{
    auto* set = redo ? getNextSet() : getCurrentSet();
    if (set == nullptr || set->actions.isEmpty())
        return false;
    for (auto* action : set->actions)
        if (! accepts (*action))
            return false;
    return true;
}

bool UndoManager::canUndo() const]=])

set(tree "${juce_SOURCE_DIR}/modules/juce_data_structures/values/juce_ValueTree")
simpledaw_patch_source("${tree}.h" "    bool isValid() const noexcept" [=[    static ValueTree describeAction (const UndoableAction&, Identifier& property, ValueTree& child);
    bool isValid() const noexcept]=])
foreach(action SetPropertyAction AddOrRemoveChildAction)
    simpledaw_patch_source("${tree}.cpp" "        JUCE_DECLARE_NON_COPYABLE (${action})"
        "        friend class ValueTree;\n        JUCE_DECLARE_NON_COPYABLE (${action})")
endforeach()
simpledaw_patch_source("${tree}.cpp" "ValueTree::ValueTree (const Identifier& type)  :" [=[ValueTree ValueTree::describeAction (const UndoableAction& action, Identifier& property, ValueTree& child)
{
    if (auto* change = dynamic_cast<const SharedObject::SetPropertyAction*> (&action))
    {
        property = change->name;
        return ValueTree (change->target);
    }
    if (auto* change = dynamic_cast<const SharedObject::AddOrRemoveChildAction*> (&action))
    {
        child = ValueTree (change->child);
        return ValueTree (change->target);
    }
    return {};
}

ValueTree::ValueTree (const Identifier& type)  :]=])
