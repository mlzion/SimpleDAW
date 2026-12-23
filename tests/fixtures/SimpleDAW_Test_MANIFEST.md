# SimpleDAW Test SoundFont Fixture

This is a compact, permanent test resource for SimpleDAW development checks on Windows and Linux. It is not an end-user SoundFont library. Keep it under `tests/fixtures`; do not include it in application distribution packages.

## Provenance

- Source: FluidR3 GM 3.1, `FluidR3_GM.sf2`, from the Debian source archive `fluid-soundfont_3.1.orig.tar.gz`.
- Source archive SHA-256: `2621acaa1c78e4abdb24bdd163230cc577e61276936d6aa6e3180582142f0343`.
- Original SF2 size: 148,398,306 bytes; SHA-256: `74594e8f4250680adf590507a306655a299935343583256f3b722c48a1bc1cb0`.
- License notice: Frank Wen's original MIT `COPYING`, preserved verbatim as `SimpleDAW_Test_LICENSE.txt`; notice SHA-256: `8ef830b65c97a976b86e34bb5fde08d99dfb1db13c4149b5b20bc837ac6c4568`.
- Curation implementation: `mlzion/DSA` `sf2_split.py`, revision `b66fc4daccbed0ffe1749a356dbb6c71efe06077`, reusing its RIFF/SF2 parsing and `select_lists()` table-rebuild logic.

## Included patches

The fixture retains the original bank and program numbers and source preset names. The seven bank 0 presets cover the programs used by SimpleDAW's SoundFont tests. All 31 FluidR3 bank 128 percussion presets are included to support percussion-category browsing.

| Bank | Program | Original preset name |
| ---: | ---: | --- |
| 0 | 0 | Yamaha Grand Piano |
| 0 | 4 | Rhodes EP |
| 0 | 36 | Slap Bass |
| 0 | 48 | Strings |
| 0 | 80 | Square Lead |
| 0 | 81 | Saw Wave |
| 0 | 82 | Calliope Lead |
| 128 | 0 | Standard |
| 128 | 1 | Standard 1 |
| 128 | 2 | Standard 2 |
| 128 | 3 | Standard 3 |
| 128 | 4 | Standard 4 |
| 128 | 5 | Standard 5 |
| 128 | 6 | Standard 6 |
| 128 | 7 | Standard 7 |
| 128 | 8 | Room |
| 128 | 9 | Room 1 |
| 128 | 10 | Room 2 |
| 128 | 11 | Room 3 |
| 128 | 12 | Room 4 |
| 128 | 13 | Room 5 |
| 128 | 14 | Room 6 |
| 128 | 15 | Room 7 |
| 128 | 16 | Power |
| 128 | 17 | Power 1 |
| 128 | 18 | Power 2 |
| 128 | 19 | Power 3 |
| 128 | 24 | Electronic |
| 128 | 25 | TR-808 |
| 128 | 32 | Jazz |
| 128 | 33 | Jazz 1 |
| 128 | 34 | Jazz 2 |
| 128 | 35 | Jazz 3 |
| 128 | 36 | Jazz 4 |
| 128 | 40 | Brush |
| 128 | 41 | Brush 1 |
| 128 | 42 | Brush 2 |
| 128 | 48 | Orchestra Kit |

Test source review covered `src/MainGui.inc`'s embedded `testSoundFont`, `tests/SoundFontCorrective.inc`, `tests/SoundFontRenderContext.cpp`, and the remaining embedded test sources. The directly referenced melodic addresses are 0/0, 0/4, 0/36, 0/48, 0/80, 0/81, and 0/82. The category check selects bank 128 (category ID 130). Program navigation exercises 0/80–0/82. No current SoundFont test requires the complete 128-program GM inventory or any alternate melodic bank. The embedded preset-enumeration check only requires the presence of 0/0; it does not assert a complete preset count.

## Extraction procedure

1. Download the source archive from `https://cdn-fastly.deb.debian.org/debian/pool/main/f/fluid-soundfont/fluid-soundfont_3.1.orig.tar.gz` and verify its SHA-256 above.
2. Extract `fluid-soundfont-3.1/FluidR3_GM.sf2` and verify its size and SHA-256 above. Preserve `fluid-soundfont-3.1/COPYING` verbatim.
3. Parse the source with DSA's `sf2_split.py`. Select bank 0 programs 0, 4, 36, 48, 80, 81 and 82, plus every preset whose source bank is 128. Sort by original bank and program.
4. Rebuild the SoundFont with DSA's `select_lists()` logic. Keep original preset names, bank/program values, zones, generators, modulators, instruments, sample references, PCM and loop geometry. Remap only internal preset/instrument/sample table indices; remove unreferenced instruments and samples. For this fixture, preserve each source preset address directly instead of applying the family-catalog program remapping used by the stock DSA catalog command.
5. Write the resulting SF2 as `SimpleDAW_Test.sf2`. A second generation from the same verified input produced an identical file byte-for-byte.

## Validation

- FluidSynth 2.4.4 loaded the fixture and enumerated exactly 38 presets with their original names and addresses.
- FluidSynth program selection succeeded for all 38 retained addresses, including all seven required bank 0 programs and all bank 128 percussion programs.
- Source-to-fixture render comparison used identical settings: 44.1 kHz, 24-bit stereo PCM, gain 0.2, reverb and chorus disabled, velocity 100. Notes were MIDI 60 for each required melodic patch and MIDI 36 for bank 128/program 0. All eight WAV PCM payloads were sample-for-sample identical to renders from the full source bank.
- The DSA parser check found 38 presets, 43 referenced instruments and 331 referenced samples. All 331 retained sample PCM payloads matched source bytes exactly; all sample lengths and loop positions relative to sample starts matched.
- Repeated fixture generation matched byte-for-byte. DSA's SF2 splitter tests passed (3 tests).
- Final fixture size: 37,560,444 bytes. SHA-256: `8feeb345af805198f148d39846347f6eb9c560f378d9182471604c9163286fb0`.
- Size reduction from the original 148,398,306-byte source: 74.69%.

## Known limits

- This fixture contains the test-required melodic patches and the complete source percussion bank, not the full FluidR3 melodic/effects inventory. Other bank 0 programs and alternate melodic bank 8 presets are absent. Current SimpleDAW SoundFont tests do not assert those patches or the complete GM inventory.
- Existing workflows still acquire the full FluidR3 source until separate workflow integration points them at this fixture. This fixture commit does not change tests, build workflows, application code, or distribution packaging.
