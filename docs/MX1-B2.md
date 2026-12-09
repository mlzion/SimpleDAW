# MX1-B2 — Mixer send controls

B1 internal verification passed at d62400c (run 48305765791); B1R1 passed at 973741508bc86eb7bc965fc8fe564843f09240c1 (run 48308638588), Level 1, mx1_b1, 1/1. Live playback and audible continuity remain unverified. MX0 hosted mixer and SoundFont qualifications remain open. B1R1 uses exclusive FX bus audition; UI deferred to B3.

## Owner-approved B2 scope
- Activate existing FX1/FX2 send sliders using B1 routing API; range silence to +6 dB.
- Add Master Send toggle above FX sliders, same height as each FX slider, consistent spacing, green enabled/dim disabled. Shorten vertical fader and stereo meters equally to accommodate added row; retain strip width and overall height.
- Add equivalent controls to normal Track Inspector, synchronized immediately with Mixer. Preserve existing selection and multi-selection conventions; include Drum Master, not child lanes.
- Default Master on, FX sends silent. Preserve existing routing, fader/pan/meter bindings, mute/solo, persistence and undo conventions. Protect internal routing stages from effects editing.
- Retain existing bus strips for B2; permanent Mixer-mode Bus Inspector and FX bus solo UI are B3. No unrelated cosmetics or engine changes.
- Add focused B2 automated tests for controls, synchronization, selection, defaults and routing bindings. Preserve mx1_b1.
- Commit and push; report SHA, changes, test names and limitations. No compilation or hosted workflow without separate authorization. ChatGPT coordinates Level 2 owner evaluation after implementation, including practical routing and continuity checks. No merge or release.
