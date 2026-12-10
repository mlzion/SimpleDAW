# v0.26.8 — TU1 Chromatic Tuner

Owner approved phase scope, 2026-12-09. Category: Recording Utilities. Baseline: main after MX1. Automation AU1 v0.26.9 deferred until next week.

## Requirements
- Global menu-bar Tuner button opens a floating non-modal window, not an insert effect.
- Stopped transport only; disable and dim during playback, recording and count-in. Starting transport closes tuner and stops analysis. Stopping does not reopen it.
- Read-only live pre-effects input from an armed audio track; automatically select sole armed audio track, offer selection when multiple. No routing, monitoring or recording changes. Clear display if no valid signal or source.
- Large note and octave, frequency, cents scale -50 to +50, bright green center when in tune, yellow/red off-center, signal level and adjustable A440 reference.
- Single-note chromatic detection. Targets: 25–1400 Hz, ±1 cent stable tones, ±2 cents green zone, 20–30 Hz display refresh, response under 200 ms. Targets subject to verification.
- Analyze outside real-time audio callback; no analysis when closed. Reuse suitable permissively licensed C++ DSP if verified; preserve attribution. No new external dependencies preferred. No polyphonic detection, pitch correction or alternate tuning libraries. Mute while tuning not approved; excluded.

## Stages
- TU1-A: specification and source/license selection (ChatGPT).
- TU1-B: narrowly scoped implementation (Codex).
- TU1-C: Linux build and owner acceptance. Automated checks limited to pitch accuracy and technical regressions; owner tests normal recording and tuning workflow.
- TU1-D: documentation, merge and closure after owner acceptance (ChatGPT).

No implementation or build authorized by this planning commit. Source selection and input tap inspection remain outstanding.
