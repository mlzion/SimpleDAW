# WF3B hosted renderer measurements

[CSV results](hosted-renderer.csv) use the production SoundFontRenderContext with FluidSynth 2.4.4 on hosted Debian Linux x86-64. The matrix covers 44.1, 48 and 96 kHz, 64, 128, 256 and 512 frames, and 1, 4, 8, 16 and 24 simultaneous SoundFont tracks. Each row is a fresh process and 700 rendered blocks. It starts and releases four notes per track with sustain, uses alternating GM programs with different voicing demands, and tests panic and zero remaining voices afterward. The measured operation is the renderer call. These measurements exclude Tracktion graph scheduling, the device and the GUI. Ubuntu build activity shared the hosted machine during measurement.

At 48 kHz and 128 frames the 24-track configuration used 167,356 KiB RSS during playback, within 8 KiB of the one-track run, and released to 11,980 KiB after context destruction. In each process loading the same path twice yielded the same library identifier and one loaded bank. The one-track and 24-track P99 times were 96 µs and 1,075 µs within a nominal 2,667 µs block. The matrix recorded 202 deadline misses in 42,000 blocks. The 24-track configuration saturated the 256-voice synth limit. Device xruns and real-world scheduling remain physical qualification items.

Reproduce with the installed FluidSynth development package and the exact auditioned FluidR3 GM file. Run one process per rate, buffer size and track count.

```bash
c++ -std=c++20 -O2 -Isrc src/SoundFontRenderContext.cpp \
  research/wf3b/measure-renderer.cpp $(pkg-config --cflags --libs fluidsynth) -o measure-renderer
./measure-renderer /path/to/FluidR3_GM.sf2 48000 128 24
```

The [idle repeat](hosted-renderer-idle-repeat.csv) reproduced overruns without a concurrent build or regression suite. At 96 kHz with 64 frames and 24 tracks, 11 of 700 blocks exceeded the 667 µs budget. At 48 kHz with 128 frames and 24 tracks, one of 700 blocks exceeded the 2,667 µs budget by about 1.7 µs. The 44.1 kHz repeats at 64 and 512 frames completed within budget. The peak counter can exceed the configured 256-voice pool as voices are being retired.

A hosted 24-track renderer probe at 48 kHz and 128 frames intercepted zero malloc, calloc, realloc, aligned_alloc, free and pthread_mutex_lock calls across 700 render blocks. Tracktion graph scheduling, the normal MIDI input graph, concurrent graph replacement and the audio device were outside this interception. A lower overrun count in the idle repeat does not establish the cause of every overrun or qualify device timing.
