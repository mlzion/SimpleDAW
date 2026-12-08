# SimpleDAW v0.26.5 B2R1 Linux owner acceptance

The candidate is ready for owner and design review. Record the Linux distribution, display scale, audio device and MIDI controller beside the result.

- Source commit `9424dbc9e6395fa101b63a411b44d56d5b445546` on `v0.26.5-4osc`. An independent Git fetch and remote ref lookup confirmed the commit. All 367 archived SimpleDAW source files matched its content and executable permissions. The archive identifies the pinned JUCE, Tracktion and FluidSynth dependencies.
- Linux run #27 compiled the application, passed 30 of 30 CTest cases in 88.15 seconds, validated 28 panel screenshots at 1920 × 1080 and passed the packaged AppImage smoke test. The runner had 4 logical CPUs and 15 GiB RAM. [Workflow evidence](https://github.com/mlzion/SimpleDAW/actions/runs/47959559535)
- The automated durable publication step failed because Git requires `-c key=value` syntax. The uploaded Actions ZIP was recovered and published unchanged. A fresh download matched its bytes and SHA-256. [Download ZIP](https://raw.githubusercontent.com/mlzion/SimpleDAW/a706595a700aad63283f94ed17e50ab907d9b46a/SimpleDAW-v0.26.5-B2R1-Linux-x86_64-owner-review.zip)

| File | SHA-256 |
| --- | --- |
| Owner ZIP | `c65a606aac4eca1072e2512330d96cd22ca840b27b8901f1427216bd8ccbbe94` |
| AppImage | `ea48428193eddd32ad9d493c827fc96277af3d8f986aae804c7074908e672ec1` |
| Source archive | `5b5c7cfd6fedcccbd1ba6c845e8517f9bc3868e03f9d46c137c072dc63b5b16b` |

## Owner checks

- [ ] Verify the SHA-256 values, launch the AppImage and confirm the correct version.
- [ ] Review all panels and the audio and modulation diagram with the Inspector shown, hidden and resized. Confirm each block highlights and shows the intended controls. Verify track title updates and Zoom minus.
- [ ] Edit each oscillator and both LFOs independently, change destinations, switch panels while playing and confirm the saved parameter values and routes. Check undo, redo, save and reopen.
- [ ] Review the audition overlay against the SoundFont convention. The captures show unused space to the right of the keys and parts of the context panel around the overlay. Check note release, sustain, pitch, modulation and expression using real input. Confirm audition notes stay out of recordings.
- [ ] Check stereo output, independent clipping latches and clipping reset from each panel. Switch between versioned and legacy tracks and close the editor.
- [ ] Record owner/design acceptance for the exact source commit above. Keep PR #55 draft and unmerged until the owner authorizes the next step.

The hosted CC11 check now verifies silence at 0 and restored audio at 127 on the same held note before the clipping fixture. Both assertions pass with the application and B1/B1Q DSP and MIDI code unchanged. The old failing log combined both conditions, so it cannot establish which failed in run #26.
