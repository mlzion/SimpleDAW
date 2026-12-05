# WF5C6A standalone pedal comparison

This Linux research harness builds only JUCE DSP, the named BYOD stage headers and the unchanged native effect/amp processors extracted from the exact WF5C5 application commit by the build script. It uses no application build target, servicing plugin, downloaded binary or new production dependency. Clone the following pinned repositories into a fresh scratch directory. The project checkout must have the specified WF5C5 commit in its Git history.

```sh
work=$(mktemp -d)
fetch() {
    git init -q "$work/$2"
    git -C "$work/$2" fetch --depth 1 "https://github.com/$1.git" "$3"
    git -C "$work/$2" checkout --detach FETCH_HEAD
}
fetch juce-framework/JUCE juce 19edd538429c93d277bf95b55aaa7e3eb545f951
fetch Chowdhury-DSP/BYOD BYOD 1cf22b6ac802b9dc33cfc9f8dd6af5b3c3e40bc9
fetch Chowdhury-DSP/chowdsp_wdf wdf-pin 7a3c85e47346af7765c23c8855b032f6c0bcdedb
fetch Chowdhury-DSP/math_approx math-pin 0c68d4d17242d707ba07fa7f1901692b7ed72d58
research/wf5c6a/build.sh "$work"
LD_PRELOAD="$work/audit.so" research/wf5c6a/matrix.sh "$work/stomp" > "$work/timing.csv"
```

For the audio and response comparison additionally use Python 3 with NumPy/SciPy and FFmpeg. The dry guitar sources are original recorded Fender FSBS Direct notes, bridge pickup. The bass source is Andrea Biasior's picked Yamaha RBX E. Both are published by FreePats under CC0. Preserve the stated pins, exact note selection, and file checksums.

```sh
fetch freepats/electric-guitar-FSBS-direct di 4c1d54601836c3e1a262b0bb0f3dea0c0a881ad3
fetch freepats/electric-bass-YR bass 8dcb7ea9116f417273ef8c030d15e7b3aa654301
mkdir "$work/fixtures"
for note in E2_s1_01 E2_s1_soft_01 A2_s2_01 D3_s3_01 G3_s4_01 B3_s5_01; do
    cp "$work/di/samples/bridge/$note.wav" "$work/fixtures/"
done
cp "$work/bass/samples/pick/E.flac" "$work/fixtures/bass-E.flac"
ffmpeg -loglevel error -i "$work/fixtures/bass-E.flac" -ar 48000 -ac 1 -c:a pcm_s24le "$work/fixtures/bass-E.wav"
(cd "$work/fixtures" && sha256sum -c "$OLDPWD/research/wf5c6a/fixture-sha256.txt")
python3 research/wf5c6a/audition.py "$work/stomp" "$work/fixtures" "$PWD/assets/CabinetIR" "$work/audio"
```

`timing.csv`, `response.csv` and `audio-matches.csv` document the measured run. A waveform listening group shares the same DI, amp, cabinet, control positions and active-window RMS. Compare files within a group. Reference sources used and applicable terms follow. The download contains comparison renders, dry excerpts/arrangements and measurements. Fetch source recordings from their publisher to reproduce the full original input bytes.

- FreePats FSBS direct guitar and Andrea Biasior Yamaha RBX bass (CC0). [Guitar](https://github.com/freepats/electric-guitar-FSBS-direct/tree/4c1d54601836c3e1a262b0bb0f3dea0c0a881ad3) · [Bass](https://github.com/freepats/electric-bass-YR/tree/8dcb7ea9116f417273ef8c030d15e7b3aa654301)
- The downstream modeled 1×12 and Marshall 1960AX Greenback Emerald 01 are existing rights-cleared SimpleDAW assets. [Modeled cabinet provenance](../../assets/CabinetIR/PROVENANCE.md) · [Captured cabinet provenance](../../assets/CabinetIR/captured/PROVENANCE.md)
- The pipeline references BYOD GPLv3 source fetched at build time. No BYOD binaries or upstream circuit/source files are bundled. See the [source and license audit](../../docs/research/wf5c6a-classic-stomp-boxes.md#source-and-license-audit).
