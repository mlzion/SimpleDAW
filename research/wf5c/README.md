# WF5C isolated amplifier and cabinet probes

These scripts are independent of the production project. They compile unmodified Airwindows DSP from a caller-provided source directory and generate synthetic plucks, settled tones and a cabinet FFT-length proxy. The shim supplies only the legacy symbols needed by the offline probe. Upstream source and cabinet WAVs are not included here. The tracked WAVs are newly generated level-matched synthetic test outputs, with no third-party performance recording.

Use Airwindows revision `3db867bb543dc19a334e77736873a3010e7ffa97`. Copy each of `FireAmp LeadAmp MidAmp GrindAmp BassAmp Tube Drive BassDrive`'s `.h`, `.cpp` and `Proc.cpp` from its `plugins/WinVST/<name>` folder into one temporary source directory. Use the `resources/irs` directory from Nave revision `f1d1279d64983e1788b39126bd58ce29b6a67846`. The analysis script verifies all nine IR hashes before processing.

```sh
research/wf5c/run.sh /path/to/airwindows-files /tmp/wf5c-probe
python3 research/wf5c/analyse.py /tmp/wf5c-probe /path/to/Nave/resources/irs /tmp/wf5c-results
```

CPU readings depend on the host. The FFT proxy allocates NumPy arrays and is an offline oracle. The Airwindows comparison uses the complete upstream processors with their default controls and original speaker coloration where present. See the [research report](../../docs/research/wf5c-amplifier-research.md) for the measurement boundaries, rights and proposed next gate.
