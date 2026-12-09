# v0.26.7 — MX1 approved implementation plan

Owner approved routing and operational rules. Start from merged MX0 main; preserve frozen 4OSC. Existing MX0 qualification exceptions remain open (see MX0-Closure.md).

## Architecture
Use pinned Tracktion 3.2.0 native AuxSendPlugin/AuxReturnPlugin, two independent post-effects, post-fader, post-pan sends. A protected native VolumeAndPanPlugin after both sends gates direct Master output (unity or silence), without changing track output destination. TrackOutput destination changes invoke restartPlayback; setOutputToNone is absent in this revision. Verify true silence, unity including pan law, smoothing and uninterrupted playback; do not assume runtime success. Keep routing components separate from user effects and existing fader/pan lookup. FX1/FX2 return only to existing Master. No feedback routes.

## Approved behavior
Master Send button defaults ON; FX1/FX2 default OFF, range minus infinity to +6 dB. Track mute silences all outgoing signals; existing FX tails decay naturally. Source solo includes its FX returns; bus solo auditions bus with necessary sources retained; bus mute silences its return. Drum Master has ordinary sends; child drum lanes continue through Drum Master. Existing projects retain original sound. Multi-selection follows existing mixer behavior. Track meters remain useful with direct Master OFF. Send parameters compatible with future automation.

## Batches
B1 routing foundation; B2 mixer sends and Track Inspector synchronization; B3 permanent Bus Inspector with Master/FX1/FX2 selectors, existing EQ/effects/meters and slide-up editors, remove pinned strips; B4 persistence, undo, export, performance, regression and owner acceptance. No pre-fader option, extra buses, parent/child tracks, sidechains, automation editor or cosmetic cleanup.

## B1 Codex assignment
Work only on v0.26.7-mx1. Read AGENTS.md and this plan. Implement minimal native audio routing foundation, not GUI controls or Bus Inspector. Reuse existing engine and application architecture. Protect internal plugins from user effects manipulation and preserve existing fader/pan identification and meter behavior. Add focused automated checks for default unchanged routing, independent FX sends, exclusive FX routing, both FX returns, true silence and unity on direct path, post-fader/pan behavior, live switching without transport restart, mute/solo and tails, Drum Master routing and basic save/reopen. Report any unsupported behavior or blocker rather than inventing an engine patch or broad redesign. Keep existing MX0 qualification failures separate; do not claim full regression. Linux only. Follow current verification/publication policy; ChatGPT coordinates hosted builds and artifact delivery. Do not merge, publish release, start B2 or run unrelated broad work. Report changed files, commit, tests actually run and remaining risks. Version target 0.26.7; coordinate version metadata with phase integration.
