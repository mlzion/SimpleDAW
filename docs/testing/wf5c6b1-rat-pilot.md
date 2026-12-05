# SimpleDAW v0.26.4 · WF5C6B1 RAT-style distortion pilot

## Accepted starting point

The owner accepted WF5C5 application `47641b9516a3550e0e7bed20e159a62391f55534`. M01–M10 passed. All six new modulation effects were rated Good and useful. The owner requested no corrective build. The original artifacts and checksums remain in the WF5C5 acceptance record. [WF5C5 acceptance](wf5c5-modulation.md)

The owner auditioned WF5C6A and found the differences from the current pedals subtle. Only the RAT-style contender proceeds to live evaluation. The Micro Amp, BD-2, TS808, DS-1, Big Muff, Fuzz Face, Dyna Comp and CS-3 remain on hold. [Research and original benchmark bundle](../research/wf5c6a-classic-stomp-boxes.md)

## Production implementation and source audit

RAT-Style Distortion is a separate insert with stable type `simpleDawRatStyleV1`. Existing Hard Distortion and the other accepted drive pedals retain their own DSP and stored parameters. The new insert shares the accepted editor, meters, overload reset, bypass, presets, Undo/Redo and copy/paste. All five native amplifiers remain available.

The auditable BYOD wave digital model retains an input coupling stage, coupled frequency-dependent feedback branches, the finite-gain op-amp and a diode shunt clipper. The production wrapper adds the same post-clipping RC approximation and 15 Hz DC rejection used in WF5C6A. The Filter's 1.5–101.5 kΩ sweep across a 3.3 nF model darkens the sound as its value increases. A fixed −12 dB scale precedes the user Volume trim. This represents an adjustable circuit-informed approximation. Pickup loading, component tolerances and every hardware revision remain outside the model.

| Control | Range | Default |
| --- | --- | --- |
| Distortion | 0–10 | 4 |
| Filter | 0–10, clockwise darker | 4 |
| Volume | −24 to +12 dB | −3 dB |

Factory presets are Tight Crunch, Classic Distortion and Dark Sustain. Gain, Filter and Volume transitions are smoothed over 25 ms. Each channel runs an independent circuit at 2× using JUCE's polyphase IIR oversampler with integer latency. Tracktion receives the reported latency. Oversampling memory is allocated in preparation and bias settles there. Transport reset clears oversampling history and retains the settled circuit state.

The production license audit covers BYOD's GPL v3 grant, BSD-3-Clause for both pinned header libraries and the retained MIT notice for Wright Omega. GNU GPL v3 and AGPL v3 section 13 permits the combination with separate component terms preserved. The circuit header is extracted with local includes and ownership adaptations. No upstream plug-in host, GUI, manufacturer assets or comparison audio ships with the production pilot. The original acceptance ZIP contains the notices, pins and license texts.

## Verification

The automated pilot uses `--wf5c6b1-test` for repeated mono and stereo processing at 44.1, 48 and 96 kHz, different block sizes, parameter extremes, latency reporting, export, bypass, presets, history and reloaded inserts. Hosted callback timing and instrumented results are recorded with the delivered package. The timing measures offline callback work. Physical interface performance, monitoring response and subjective tone await live acceptance.

## Owner acceptance checklist

| ID | Live check |
| --- | --- |
| R01 | Play at low, medium and high Distortion with matched output levels. Confirm the three settings give useful and distinct sounds. |
| R02 | Increase Filter with a sustained chord. Confirm the sound becomes darker and the travel is musically useful. |
| R03 | Vary pick attack and guitar volume at a fixed Distortion setting. Listen for useful cleanup and responsive breakup. |
| R04 | Test sustained notes, open and dense chords, and palm-muted playing. Rate sustain, definition and noise. |
| R05 | Compare RAT, Hard Distortion and the other native gain pedals with matched loudness and the same DI, amp and cabinet. Note whether the difference is musically worthwhile, especially at low gain. |
| R06 | Repeat through American Clean and British Plexi with fixed captured cabinets. Use the Marshall 1960AX on Plexi where appropriate. |
| R07 | Audition the three factory presets. Save a user preset, test modified indication, undo/redo, and reopen the project. Confirm it restores the actual parameter values. |
| R08 | Verify effect bypass and meter/overload behavior. Copy, paste, reorder and remove the insert. Confirm a comparison project retains its original drive algorithms. |
| R09 | Monitor through an actual interface at the preferred sample rate and buffer size. Check physical response and stability, then compare playback with export. Record interface, settings, load and any glitches. |
| R10 | Record an overall tonal verdict and whether further pedal work should proceed. |

Owner approval includes a tonal judgment. The eight other targets remain on hold during this pilot.

## Final owner acceptance — R01–R10 PASS

The owner accepted application `95f3420c7c0ac55c043f542da295f6d71fbba132` on all ten live checks. Retain RAT-Style Distortion. The owner heard no significant tonal improvement over existing distortions and deferred all remaining classic stomp-box development. WF5C6B1 is closed.

The original build record reports 24/24 Linux tests and passing software ALSA output and duplex. The packaged X11 count-in probe remains monitored. It expected 751 callbacks and observed 752 and 753 in the first two runs. Preserve the full test records from the original package. The closeout independently verified its ZIP, AppImage and corresponding-source checksums.

| Artifact | SHA-256 |
| --- | --- |
| RAT pilot ZIP | `c2692f2d2501b8edd106f0f82508b45682b1af345f4a4cafd34950dc0bd77217` |
| AppImage | `067fb564d3289958170235b5811bbd03686101e47f5ee1fc74cca96933870c7c` |
| Source tarball | `d24fae50ed4fc0001916fd6d93a778496ed89796d9ce3c26fea2c93ab8e6906a` |

Publication of the original feature branch and draft PR is owner-authorized. The corresponding-source archive identifies the application commit, but the GitHub repository does not expose its Git object and this workspace had no original checkout. Its feature-branch publication remains pending recovery of that commit and its history. [Verified acceptance ZIP](https://raw.githubusercontent.com/mlzion/SimpleDAW/120d96b986e777e621c5e3e90173750da6b3affe/SimpleDAW-v0.26.4-Linux-x86_64-WF5C6B1-RAT-Pilot.zip)
