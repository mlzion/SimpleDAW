# MX1-B4A1 — Investigation conclusion

Disposition: defer further investigation per owner-directed diagnostic time limit. mixer_b3 remains FAIL, not waived as a pass. Owner reports normal playback and mixing on Ubuntu Studio.

Final diagnostic run: https://github.com/mlzion/SimpleDAW/actions/runs/48403012535

Hosted device and routing initialized, 100 callbacks and stream advancements, first block produced stereo peaks 0.3540/0.0885. First message dispatch stopped transport and graph. Symbolized stack identifies Tracktion TransportControl::timerCallback(), tracktion_TransportControl.cpp:1075, calling stop at line 904.

Codex source inspection of pinned Tracktion 0a5f4e6a5f53d09c89b414a44386a12df7fa1ec6 reports the timer reconciles transport playing, recording inactive and playHeadWrapper not playing. A deferred MIDI device/context rebuild is a plausible but unconfirmed trigger. Neither upstream defect nor SimpleDAW integration defect is established. Physical device changes could conditionally trigger similar behavior; no steady-state owner impact observed.

Diagnostic commits 3e4c3a08e8231c1bf92d9302f31a0d660895fced, 136b13623d09baaa2c915d0eb11ec90ae223596d and 555fde18ba1fa0584989e29c5edf74304e20f74b affect test/build tooling only. Retain original assertions. No production or dependency changes. Revisit on unexpected playback stops, especially device changes. Continue B4A2 SoundFont investigation with bounded effort. Full regression qualification remains outstanding.
