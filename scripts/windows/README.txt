SimpleDAW v0.37.0 | Basic Alpha 1 | Windows 11 x64

Before starting
Install or update the Microsoft Visual C++ v14 Redistributable (x64):
https://aka.ms/vc14/vc_redist.x64.exe
No separate FluidSynth or MP3 encoder installation is needed.

Extract the entire ZIP to a writable folder. Keep the four DLLs, lame.exe
and Drum Samples beside SimpleDAW-v0.37.0.exe. Launch that executable.
There is no installer. Keep backups and use project copies for evaluation.

Audio
Choose Windows Audio (WASAPI Shared). Start at 48000 Hz and 512 samples
if supported. Try 1024 samples if playback breaks up. Windows Audio
(Low Latency Mode) is optional. DirectSound is a fallback.
Exclusive and ASIO are unavailable. Recording is mono. Stereo playback
is supported. Remote MIDI isolation has not been qualified.

External resources
Supply your own SoundFonts (SF2), external impulse responses and Windows
x64 VST3 plug-ins separately. Locate them on this PC and rescan plug-ins
as needed. Transferred projects may require manual resource relinking.

This alpha is for workflow feedback. See LICENSE, COPYRIGHT,
THIRD_PARTY_NOTICES.md, SoundFont-Licenses and LAME-3.100 for terms.
The shared DLLs are replaceable with compatible builds. The matching
source archive, BUILD.md and SOURCE-REVISIONS.txt accompany this package.
