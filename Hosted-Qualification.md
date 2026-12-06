# WF3B hosted qualification

Hosted-Renderer.csv covers 60 headless cases using the production renderer and FluidSynth 2.4.4. The 42,000 blocks had 202 deadline misses during concurrent build activity. At 48 kHz and 128 samples, the 24-track active RSS was 167,356 KiB, 8 KiB above a one-track run. The renderer loaded one bank and released its memory at teardown.

Quiet-Renderer.csv repeats six cases with no compile or CTest running. It still includes 11 misses out of 700 blocks at 96 kHz and 64 frames with 24 tracks, and 1 out of 700 at 48 kHz and 128 frames. The latter exceeded the block budget by about 1.7 microseconds. These are hosted renderer timings. The peak counter can exceed the configured 256-voice pool while voices are retired.

A separate 700-block, 24-track hosted probe at 48 kHz and 128 frames observed zero intercepted glibc allocation, free and mutex-lock calls during renderer calls. It covered malloc, calloc, realloc, aligned_alloc, free and pthread_mutex_lock, excluding Tracktion and the device callback. The environment had no physical audio interface. Mixed-project callback load, device xruns, instrument-specific pressure/modulator response and audible switching under device load remain open.

The intermittent hosted count-in discrepancy remains open.
