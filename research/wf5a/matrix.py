"""Run each configuration in a fresh process so PSS is attributable to that run."""
import itertools
import pathlib
import subprocess
import sys

HEADER = (
    "mode,count,rate,frames,channels,topology,state,blocks,voices,mean_us,p95_us,"
    "p99_us,max_us,p99_deadline_pct,deadline_misses,process_cpu_us,baseline_pss_kib,"
    "config_pss_kib,prepared_pss_kib,processed_pss_kib,load_compile_us,init_us,"
    "destroy_us,pdc_samples,peak,max_step,max_error,first_signal_frame"
)

if __name__ == "__main__":
    binary = sys.argv[1]
    gain = pathlib.Path(__file__).with_name("gain.jsfx")
    print(HEADER, flush=True)
    for mode, count, rate, frames, channels, topology, state in itertools.product(
        ("native", "script", "mixed"), (1, 8, 32, 96, 192), (44100, 48000),
        (64, 128, 256, 512), (1, 2), ("serial", "tracks"), ("active", "bypass", "adjust")
    ):
        subprocess.run(
            [binary, mode, str(gain), *map(str, (count, rate, frames, channels)),
             topology, state, "128", "0"], check=True
        )
