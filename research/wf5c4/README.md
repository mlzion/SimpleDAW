# WF5C4 headless NAM and native amplifier probe

This directory is independent of the application build. Use the accepted source tree at `8f4e78546ba4e22ce4b2eba45ad18e05fe22a881` or the WF5C4 research branch with matching native DSP headers. The build compiles the official NAM core with the pinned JUCE DSP modules and directly includes the two accepted native cores. It builds no plug-in, app or trainer. Run the following from the repository root on Linux with GCC 12, CMake, Ninja and Git. Python NumPy and SciPy are required only for the audio fixture tools.

```sh
scratch=$(mktemp -d)
git clone -b v0.6.0 --depth 1 --recurse-submodules https://github.com/sdatkinson/NeuralAmpModelerCore "$scratch/nam"
git clone https://github.com/juce-framework/JUCE "$scratch/juce"
git -C "$scratch/juce" checkout 19edd538429c93d277bf95b55aaa7e3eb545f951
git -C "$scratch/nam" rev-parse HEAD
cmake -S research/wf5c4 -B "$scratch/build" -G Ninja \
  -DNAM_ROOT="$scratch/nam" -DJUCE_ROOT="$scratch/juce" -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_C_COMPILER=gcc-12 -DCMAKE_CXX_COMPILER=g++-12 \
  -DCMAKE_CXX_FLAGS_RELEASE="-O3 -DNDEBUG -march=x86-64 -mtune=generic"
cmake --build "$scratch/build" -j2
gcc-12 -shared -O2 -fPIC tests/Wf5cRealtimeProbe.c -ldl -o "$scratch/audit.so"
LD_PRELOAD="$scratch/audit.so" research/wf5c4/matrix.sh \
  "$scratch/build/wf5c4" "$scratch/nam/example_models" "$scratch/fast.csv"
```

Core tag commit `0b3d3c97b0859a3a8c92a8628c4dd89a25eb5842`. The pinned official fixtures and their SHA-256 values follow. Model files and audio are fetched from upstream by the reproducer and are excluded from the research package. The coefficient data and solver are unchanged. The standalone build qualifies one alias in a generated copy of the pinned AudioDSPTools resampler header for GCC and supplies the two iPlug constants expected by that header. The engine itself has no patch. `WF5C4_FAST=OFF` is available for further research.

| Fixture | SHA-256 |
| --- | --- |
| A2.nam | 2d2d744516dc0197737a2c5001010429692d4cb20d72b08264781de626fcf4ca |
| wavenet_a1_standard.nam | ceb53469a19ce278e2235da982ae676cb8d5451a8de22a7ecc7a2617d07224d1 |
| example_audio/input.wav | 1be6b004d1f0a4da882d4bc216ce7c94cedcf99673059b47a885b432e06c01d6 |

For the offline repeat/switch probe, write the 48 kHz mono example input as little-endian float32. The example is signed PCM and needs division by the signed full-scale power of two. Prefix 128 zero frames and append 128 plus enough zeros to round up to a multiple of 128. Write to `$scratch/sample.f32`, then run:

```sh
python3 - "$scratch" <<'PY'
from pathlib import Path
import sys
import numpy as np
from scipy.io import wavfile
root = Path(sys.argv[1])
rate, data = wavfile.read(root / 'nam/example_audio/input.wav')
assert rate == 48000 and data.ndim == 1 and data.dtype.kind == 'i'
scaled = data.astype(np.float64) / (1 << (data.dtype.itemsize * 8 - 1))
np.pad(scaled, (128, (-len(data)) % 128 + 128)).astype('<f4').tofile(root / 'sample.f32')
PY
research/wf5c4/verify-render.sh "$scratch/build/wf5c4" "$scratch/nam/example_models" "$scratch"
python3 research/wf5c4/verify-render.py "$scratch" assets/CabinetIR/captured/emerald_01.wav
```

For a listening test, supply your own rights-cleared, recorded mono 48 kHz DI and a known amp-only capture to `audition.py`. The tool uses one cabinet, corrects the native Plexi's four samples of latency, checks determinism and reports active level matching. Set `--nam-input-db` from the difference between interface and model calibration. It defaults to 0 dB for unknown calibration. Use `--compare-lite` only with a slimmable A2 container, or `--kind a1` for an older capture. The level match uses active RMS and a common headroom adjustment. For a formal assessment, verify the renders with an integrated loudness meter and randomize presentation.

The published TONE3000 listening results were recalculated as follows. Use commit `ea1e9c52f2807dfe213b40e1bec6ca13bb8f71f8`, credited to TONE3000, CC BY 4.0. The research package includes derived summaries only.

```sh
git clone https://github.com/tone-3000/a2-mushra-data "$scratch/listening"
git -C "$scratch/listening" checkout ea1e9c52f2807dfe213b40e1bec6ca13bb8f71f8
python3 research/wf5c4/listening.py "$scratch/listening/data/a2-mushra-data.csv"
```
