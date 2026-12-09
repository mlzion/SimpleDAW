# MX1-B3 owner acceptance

Accepted source: 0dc125cf9a6e1e6ab7f8fd08f1c5c4cef5ed26d0. Level 2 run 48383226733: compilation, 7/7 targeted tests, packaging and smoke passed. Artifact 16325211796. AppImage version v0.26.7.

Owner evaluation: 18 PASS, 0 FAIL, 0 UNVERIFIED.

- R01 — Application title displays v0.26.7 — PASS
- R02 — Track Inspector obsolete controls removed — PASS
- R03 — Copy/Apply Settings buttons side by side — PASS
- R04 — Thicker volume and pan sliders — PASS
- R05 — Independent stereo meters — PASS
- R06 — Permanent Inspector in Mixer mode — PASS
- R07 — Dedicated bus strips removed — PASS
- R08 — Master, FX1 and FX2 selectors — PASS
- R09 — Inspector width adjustment and scrolling — PASS
- R10 — Bus volume, pan and mute — PASS
- R11 — Bus EQ and Effects Editors — PASS
- R12 — Bus Copy/Apply Settings — PASS
- R13 — FX solo and restoration of normal mix — PASS
- R14 — All buses process regardless of selection — PASS
- R15 — Arrangement mode restores Track Inspector — PASS
- R16 — Track Master Send and FX sends remain functional — PASS
- R17 — Playback continuity while switching bus selection — PASS
- R18 — Overall layout and usability — PASS

B3 accepted. Outstanding B4 qualifications: mixer_b3 failed hosted transport/output assertion in run 48379939442 and was excluded from owner build; root cause unresolved. WF2 filter matched no registered test; runtime verification pending. Carry forward MX0 SoundFont patch activation failure and full regression, persistence/undo/export/performance and release verification. No merge or final release authorized by this acceptance.
