# SimpleDAW v0.26.4 · WF5C American Clean and cabinet pilot

The owner accepted WF5B closeout and WF5C research in draft PR #40. Production authorization covers American Clean and the common cabinet processor. WF5B application `0b459513e44e72f372efd93b1191e6000560cf3b` remains the accepted baseline pending this live review. [Research and model targets](../research/wf5c-amplifier-research.md)

## Pilot behavior

- American Clean uses frequency-selective input voicing, restrained asymmetric preamp saturation, a three-band tone stack and envelope-dependent power-stage softening. The editor uses Input −24 to +12 dB (0), Drive 0–18 dB (4), Bass/Mid/Treble 0–10 (5/4/6), Bright Off/On (Off) and Output −24 to +12 dB (−6).
- The nine audited CC0 IRs are embedded and identified by their Modelled names. Modelled 1×12 Combo Cone is the default. Stereo WAVs map left to left and right to right, and mono kernels are applied independently to the existing channels. Mono input uses the left kernel of a stereo WAV.
- User WAVs are limited to 32 MiB, mono or stereo and 8–384 kHz. Imports preserve the original WAV in `Samples/CabinetIR` under a project-relative content-derived ID. Processing uses up to 8192 frames at 48 kHz or the equivalent 170.7 ms at other rates. A truncated IR gets a 5 ms end taper and a visible notice. JUCE resamples processing data to the active rate. No automatic peak boost is applied, exceptional IR levels are attenuated, and leading silence is retained. Save As copies existing referenced IRs into the new project.
- Cabinet bypass crosses to the amp output with a 20 ms ramp. Cabinet changes prepare a complete JUCE kernel off the audio thread, publish it to a block-boundary mailbox and crossfade over 25 ms. The cabinet uses JUCE zero algorithmic latency. The amp reports oversampling latency to Tracktion.
- Factory presets recall the default cabinet. App-wide user presets include the cabinet ID, display name and bypass. User preset WAVs are copied next to the existing GUI settings in `Preset Cabinet Media/Samples/CabinetIR`. Back up that folder with the settings file. Recall into another project copies the WAV into project media. A missing file keeps the saved selection, passes the amp output through and exposes Relink IR. Project settings are independent of the user preset store.

## Owner checklist

| ID | Live retest |
| --- | --- |
| A01 | Insert American Clean on an audio track. Verify seven controls, ranges, defaults, numerical editing, reset and Undo/Redo. |
| A02 | Audition low- and high-output pickups at matched levels. Check clean headroom, a gentle nonlinear transition and responsiveness to different picking strengths. |
| A03 | Audition Bass/Mid/Treble and Bright across contrasting time and frequency material. |
| A04 | Select all nine Modelled cabinets. Verify Modelled 1×12 defaults and that selecting a cabinet during playback maintains stable output. |
| A05 | Load mono and stereo user WAVs at a different project rate. Verify channel routing, missing/invalid-file response and long-file notice. |
| A06 | Bypass only the cabinet, then bypass the insert. Check level, transition, meter, overload and click-reset behavior. |
| A07 | Save and reopen with the original WAV source unavailable. Move or delete the managed copy, verify dry-cab indication, then relink. Save As and repeat. |
| A08 | Save a user preset with a user cabinet. Recall it in another project, verify matching values and media, and Undo it in one step. Verify factory preset name protection. |
| A09 | Reorder and copy/paste the insert in a mixed chain. Verify it occupies one slot, track settings persist, and offline export reproduces the chosen cabinet. |
| A10 | Check TC1 loop/punch/count-in, existing effects, Inspector and timeline. Verify playing response on a physical audio device at 64 and 128 frames. |

The other four amplifier models, standalone cabinet insert, Airwindows extraction and stomp box comparison, Delay Sync, Gate Hold, WF3, optional effects, Windows qualification and production ySFX remain deferred. The hosted TC1 count-in discrepancy remains monitored. External VST3 development follows WF5C.
