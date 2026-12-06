# Captured cabinet comparison IRs

Bastian Karschewski / Jester Dyne Productions published the Emerald 1.0 and Brutal 1.0 packs. Their original bundled handbooks identify CC0 and explicitly allow redistribution, adaptation and commercial use. The CC0 legal text is included one directory above. These entries are byte-identical original mono 48 kHz WAVs. The existing cabinet loader uses the first 8192 samples at 48 kHz with its standard short end taper. This preserves original WAVs and does not claim full-length room equivalence.

| File | Original WAV | Capture chain | SHA-256 |
| --- | --- | --- | --- |
| emerald_01.wav | 1_Nacho_Guacamole_48.wav | 1998 Marshall 1960AX 4×12, upper-left Greenback G12-M 25 W, Shure SM57. PRE73 MKIII and Steinberg UR816C, dry studio room. | c1d0a337732ae6407b30055305e3ae579a9231b0a515b27795fb206946ef19fb |
| brutal_01.wav | 1_Cookie_Monster.wav | Modified Behringer BG412S 4×12, upper Celestion Vintage 30 and Shure SM57. Semi-live room. Publisher lists ART Pro Channel and PRE73 MKIII and the UR816C for this pack. | 48b4e8dc8bde8595f8b8153128e99debd981c30b2a427e8bf8f3db0a84f49f |
| brutal_03.wav | 3_Kitten_Slayer.wav | Same modified cabinet, upper Celestion Rockdriver Junior G12F-60 and Sennheiser e606. Publisher did not identify a per-patch preamp for Brutal. | 267d5e2e0b3fce34e00f31ddf48e7b2002462a1af2336d46dfe764976fc18070 |

The original ZIP files passed CRC validation. All 42 real WAV entries (excluding AppleDouble metadata) decoded as nonzero mono signals at 44.1 or 48 kHz. ZIP SHA-256 values were `a5b3eeea4816bf94d85182341877b42876dfa0cd6c2c570cf6761933b0c79d70` for Emerald and `299dc053f01ebd1e980459adc48f9c6b8a8c7af91917b4f946512eefdbb311ea` for Brutal. At the loader's 170.7 ms cutoff, the respective omitted energy fractions before taper are 0.00042%, 0.06375% and 0.11430% for the selected WAVs. Owners can download the complete packs using **Free Download** on each publisher page and select any extracted WAV with **Load IR**. [Emerald 1.0](https://www.jester-dyne-productions.com/emerald-ir-pack/) · [Brutal 1.0](https://www.jester-dyne-productions.com/brutal-ir-pack/)


## WF5C3 additions

The following original 48 kHz WAVs were extracted byte-for-byte from the same publisher ZIPs after rechecking both archives for CRC errors. Both are nonzero, mono PCM and use the same runtime IR window. The full WAVs are distributed under the original CC0 dedication. Tail energy is measured before the runtime taper.

| File | Original WAV | Capture chain | SHA-256 | Energy past 8192 samples |
| --- | --- | --- | --- | --- |
| emerald_04.wav | 4_Pesto_Paladin_48.wav | Marshall 1960AX 4×12, upper-left Celestion Greenback G12-M, Sennheiser e606. PRE73 MKIII / Steinberg UR816C, dry studio. | e94f11ed97831f440fc5d6b867b424c9c33daabf89fd93a0ccd00b0aa6b1e465 | 0.00057% |
| brutal_02.wav | 2_Darth_Genocider.wav | Modified Behringer BG412S 4×12, upper Eminence DV-77, Shure SM57, semi-live room. Pack lists two mic preamps without assigning each patch. | 92e702fa7cf3d9f5f8bddb9e27c5f7cbdf770c60334b1db9681dfdb1af27bdc9 | 0.01492% |
