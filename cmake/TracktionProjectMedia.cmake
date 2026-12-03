# Keep the engine's existing capture, filename numbering, and take handling.
# Managed projects constrain the recording destination to Audio.
simpledaw_patch_midi("playback/devices/tracktion_WaveInputDevice.cpp" [=[
        do
        {
            recordedFile = juce::File (expandPatterns (ed, filenameMask, track, take++)
                                         + format.getFileExtensions()[0]);
        } while (recordedFile.exists());]=] [=[
        if (static_cast<bool> (ed.state.getProperty ("simpleDawManagedProject", false)))
        {
            const auto projectFile = ed.editFileRetriever ? ed.editFileRetriever() : juce::File{};
            auto directory = projectFile.getParentDirectory().getChildFile ("Audio");
            if (projectFile == juce::File{} || ! directory.isDirectory())
                return TRANS("The project's Audio folder is unavailable");

            const auto name = track ? juce::File::createLegalFileName (track->getName()) : juce::String ("Recording");
            filenameMask = directory.getChildFile (name + "_%take%").getFullPathName();
        }

        do
        {
            recordedFile = juce::File (expandPatterns (ed, filenameMask, track, take++)
                                         + format.getFileExtensions()[0]);
        } while (recordedFile.exists());]=])

# Serialize portable separators for relative paths produced by Windows.
simpledaw_patch_midi("model/edit/tracktion_SourceFileReference.cpp" [=[
        if (edit.editFileRetriever && edit.filePathResolver)
            return newFile.getRelativePathFrom (edit.editFileRetriever());]=] [=[
        if (edit.editFileRetriever && edit.filePathResolver)
        {
            auto path = newFile.getRelativePathFrom (edit.editFileRetriever());
           #if JUCE_WINDOWS
            path = path.replaceCharacter ('\\', '/');
           #endif
            return path;
        }]=])
