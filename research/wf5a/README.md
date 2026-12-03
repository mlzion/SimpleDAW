# WF5A DSP research harness

This Linux x64 harness is built independently of SimpleDAW. See the [WF5A report](../../docs/research/wf5a-runtime-qualification.md) for interpretation and the revision ledger. Run from this directory with Git, CMake, GCC and Python 3. Put the runtime and build files under a separate working directory.

```sh
git clone https://github.com/JoepVanlier/ysfx.git /tmp/ysfx-wf5a
git -C /tmp/ysfx-wf5a checkout 5c3452fee62583aa3d1b7e877d0c758c4024af89
git -C /tmp/ysfx-wf5a submodule update --init thirdparty/dr_libs
cmake -S /tmp/ysfx-wf5a -B /tmp/ysfx-wf5a-build \
  -DCMAKE_POLICY_VERSION_MINIMUM=3.15 -DCMAKE_BUILD_TYPE=Release \
  -DYSFX_PLUGIN=OFF -DYSFX_GFX=OFF -DYSFX_TESTS=OFF -DYSFX_TOOLS=OFF \
  -DYSFX_PORTABLE=OFF -DYSFX_DEEP_STRIP=OFF
cmake --build /tmp/ysfx-wf5a-build --parallel
g++ -std=c++17 -O3 -Wall -Wextra -I/tmp/ysfx-wf5a/include bench.cpp \
  /tmp/ysfx-wf5a-build/libysfx.a -pthread -o /tmp/bench-wf5a
python3 matrix.py /tmp/bench-wf5a > /tmp/wf5a-gain.csv
/tmp/bench-wf5a probe /path/to/approved.jsfx 1 48000 128 2 serial active 300 0
```

For the portable build, use a separate CMake build directory with `YSFX_PORTABLE=ON`. For allocation probes, add `-DWF5A_COUNT_ALLOCATIONS -Wl,--wrap=malloc,--wrap=calloc,--wrap=realloc` to the compiler invocation. This counts the wrapped calls in static objects during the processing region, including the first block. Allocations internal to shared libraries, OS mappings, locks and file reads are outside that counter.

`matrix.py` is the CSV schema and gain sweep driver. `mixed` uses 75% native gain when counts divide by four. Supply the compressor as the primary script and put Tale's tube amp in `WF5A_ALTERNATE_SCRIPT` to alternate the scripted slots. `probe` measures a single script with its defaults until told otherwise. `WF5A_DATA_ROOT` sets the resource path, `WF5A_SLIDER19` selects a Plexi cabinet index, `WF5A_SKIP_STATE=1` skips the pre-run state round trip, and `WF5A_READ_VAR` prints the named script variable after processing. Supply an impulse WAV under `BostoneIR` to reproduce the cabinet probe. The test file used 160 mono PCM16 frames at 44.1 kHz with samples 0 and 159 equal to 0.5 and 0.25.

`instrument` is a Tale-specific fixture. Use a local copy at the pinned Tale revision with two header lines added before the existing output pins, `in_pin:Left` and `in_pin:Right`. The bench supplies zero input. It selects Poly mode, submits note on/off messages at a quarter-block offset, checks the first audible frame and verifies the active oscillator cap and the late release. Use 400 blocks for the recorded tests. The original source remains in its upstream repository.

To run the original sine-voice calibration, set `WF5A_POLYPHONY_FIXTURE=1` and pass `polyphony.jsfx` to `instrument` mode. Try 1, 8, 16, 32 and 64 notes with 400 blocks.

For reference WAV input, convert a rights-cleared file to interleaved native-endian float32 with a matching rate and channel count. On Linux x64, for example, `ffmpeg -i input.wav -ar 48000 -ac 2 -f f32le /tmp/wf5a-reference.f32`. Set `WF5A_REFERENCE_F32=/tmp/wf5a-reference.f32` and pass the matching format to the bench. It loops the input and reports signal checks and performance. Instrument mode uses silence and MIDI.

CSV results contain generated-signal measurements only. Each process tests one configuration. Track mode sums independent branches on one thread. The CSV's CPU field measures process CPU time including stimulus generation and checks. The processing timer measures the chain separately. The test environment has no audio device.
