# WF2 interface cleanup

WF2 covers W08–W16 on the accepted WF1B CB1 baseline. The approved musical editor mouse standard and W03 focus conventions remain in force. [WF1B acceptance](../testing/wf1b.md#wf1b-cb1-acceptance-closeout)

| ID | Interface rule |
| --- | --- |
| W08 | Arm tracks through the Track List and Track Inspector. Remove ARM Audio and ARM MIDI from the menus. |
| W09 | Settings contains Audio and MIDI Devices, Audio Monitoring Report and Enable Drum Master. The last item retains the existing checked state and stopped-state guard. |
| W10 | Menu order is File, Edit, Insert, Settings, Help. Help retains About SimpleDAW. |
| W11 | Track Inspector Add Effect offers Reverb, Compressor, Load VST3 and, for ordinary MIDI tracks, Add MIDI Synth. A track can have one instrument. Instruments precede effects. Audio effects retain the eight-insert limit and insertion position before built-in EQ and fader. |
| W12 | Reverb is available through Track Inspector Add Effect. Existing plugin state and effect order remain compatible. |
| W13 | Side-by-side + Audio and + MIDI under TRACKS share the Insert menu track creation commands and the 24 ordinary-track limit. |
| W14 | Add below the lowest selected track or selected clip parent. A drum reference resolves to the complete Drum Master subtree. With an empty selection, add at the end. Focus the new track and clear clip selection. |
| W15 | The workspace MIN/MAX control occupies the far-left bottom segment at Track List width. The Track Inspector’s per-track height control remains available. |
| W16 | Double-click an eligible slider track or thumb to reset its model parameter. Existing drag, text-entry, linked-clip and transport behavior remain in force. |

Add Effect uses the existing Four Oscillator synth and Tracktion VST3 loader. The accepted baseline has no application-owned SoundFont chooser or persistence path. Plugin-owned state continues to use the existing project serialization. Third-party VST3 runtime qualification remains open.

## Parameter reset inventory

| Control | Reset | Transport |
| --- | --- | --- |
| Track volume | 0 dB | Stopped or playback |
| Track pan | Centre | Stopped or playback |
| Clip gain | 0 dB | Stopped or playback |
| Clip fade in and fade out | 0 seconds each | Stopped, unlooped audio clip |
| Track EQ low, mid and high gains | 0 dB each | Stopped or playback |
| MIDI Clip Inspector transpose | 0 semitones | Stopped or playback |
| MIDI Clip Inspector velocity | 100% multiplier, zero change | Stopped or playback |
| Reverb room size, damping, width | 30%, 50%, 100% | Existing native Effects Editor playback guard |
| Reverb wet, dry and freeze | Wet unity gain (stored as 1/3), dry gain 0.5 (about −6.02 dB), freeze off | Existing native Effects Editor playback guard |
| Compressor threshold, ratio | −6 dB, 2:1 (stored reciprocal 0.5) | Existing native Effects Editor playback guard |
| Compressor attack, release and output gain | 100 ms, 100 ms, 0 dB | Existing native Effects Editor playback guard |

Native effect controls use Tracktion’s parameter defaults and existing value conversions. Reset uses the same parameter mutation and history as a normal adjustment. An isolated slider click waits through the double-click interval. A drag starts at the movement threshold. A double-click commits the default without applying the first click position. Pending slider clicks are cancelled when the selected parameter context changes or that control becomes unavailable.

Musical notes and hits, their event-level velocity controls, velocity bars, timeline/ruler, BPM, time signature, transport and third-party editors retain existing interactions. The loop count keeps its text edit double-click. Toggle and choice controls retain their existing click behavior.
