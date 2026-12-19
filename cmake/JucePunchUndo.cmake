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
