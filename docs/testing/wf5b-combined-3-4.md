# SimpleDAW v0.26.4 · WF5B Combined Batch 3/4

The owner passed 14/14 Batch 2 checks on Linux commit `cf1933aefd0775cabdb643c21767d4240890e85b`. The seven approved native effects are delivered in one combined acceptance cycle. [Batch 2 acceptance](wf5b-batch2.md)

## Preset library

The GUI stores user presets in the JUCE properties file under the XML-valued `parameterPresetsV1` property. The inner document is a `SimpleDAWPresets` ValueTree with stable effect type, preset identifier, display name and numeric parameter entries. Project files store actual effect parameter values and retain them independently of the settings file.

| Platform | Settings file |
| --- | --- |
| Linux | `$HOME/.SimpleDAW/SimpleDAW.settings`, as resolved by the application's pinned JUCE options. |
| Windows | `%APPDATA%\SimpleDAW\SimpleDAW.settings`, using JUCE's per-user roaming application-data folder. This path is verified from the pinned Windows implementation. |

Back up `SimpleDAW.settings` with the app closed to preserve all GUI preferences and the user presets. The preset property can be copied on its own between compatible settings files by preserving the entire XML property entry, including escaping, with both apps closed. This keeps platform-specific directories and other preferences on the destination system. The format contains IDs and numeric values for these effects. No presets refer to a filesystem asset. Store location, key and schema are version independent within this release series. Presets require the destination build to support the referenced effect and its parameter IDs.

A configurable folder is feasible through an alternate backing file for the existing store. Migration, selection of a writable folder, failure recovery and concurrent settings writes need separate design. This build keeps the existing path and format.

## Owner checklist

| ID | Live retest |
| --- | --- |
| C01 | Add all seven new effects on audio or instrument tracks. Confirm short labels, expected units, direct entry and default reset. Verify the eight-insert limit. |
| C02 | Delay. Try short and long times, stereo material, 95% feedback and live time changes. Verify decay, crossfade and bypass. |
| C03 | Chorus. Try low and high rate, both feedback polarities and centre-delay changes while playing. Verify mono and stereo use. |
| C04 | Clean Boost. Check unity at 0 dB and increasing gain with clean input below overload. |
| C05 | Compare Soft, Mid-Boost, Hard and Fuzz at matched output level. Check mid emphasis, harder clipping, fuzz bias, DC behavior and stability at scale endpoints. |
| C06 | For representative effects verify presets, modified indicator, Undo/Redo, bypass and meters. Save a user preset and load it from another project. |
| C07 | Copy/paste an effect, reorder a chain, save and reopen, and compare export. Test independent settings on copies. |
| C08 | Check the five previously accepted effects, Inspector and timeline behavior. |
| C09 | Check TC1 loop starts, punch start and count-in. The intermittent hosted callback-count discrepancy remains a monitored qualification item. |

Combined live acceptance and further authorization are pending. Gate Hold, WF3, remaining optional effects, amplifiers and external VST3 work remain deferred.
