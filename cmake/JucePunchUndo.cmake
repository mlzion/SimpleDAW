# Engine Stop and the edit timer can both request transaction boundaries
# between passes. Hold only this edit's manager until the punch session ends.
function(patch_punch_undo extension before after)
    set(path "${juce_SOURCE_DIR}/modules/juce_data_structures/undomanager/juce_UndoManager.${extension}")
    file(READ "${path}" source)
    string(REPLACE "\r\n" "\n" source "${source}")
    string(FIND "${source}" "${after}" applied)
    if(applied EQUAL -1)
        string(FIND "${source}" "${before}" anchor)
        if(anchor EQUAL -1)
            message(FATAL_ERROR "Punch history requires the pinned JUCE UndoManager")
        endif()
        string(REPLACE "${before}" "${after}" source "${source}")
        file(WRITE "${path}" "${source}")
    endif()
endfunction()

patch_punch_undo(h "    void beginNewTransaction();" [=[    void beginNewTransaction();
    void holdPunchTransaction (bool hold) noexcept { punchTransaction = hold; }]=])
patch_punch_undo(h "    String newTransactionName;" [=[    String newTransactionName;
    bool punchTransaction = false;]=])
patch_punch_undo(cpp "    newTransaction = true;" [=[    if (punchTransaction)
        return;

    newTransaction = true;]=])
