#!/usr/bin/env bash
set -euo pipefail
root=$(cd -- "$(dirname -- "$0")/../.." && pwd)
work=$1
mkdir -p "$work/generated"
python3 - "$root" "$work/generated" <<'PY'
from pathlib import Path
import subprocess
import sys

root, output = map(Path, sys.argv[1:])
def source(path):
    return subprocess.check_output(
        ['git', '-C', root, 'show', '47641b9516a3550e0e7bed20e159a62391f55534:' + path], text=True)
lib = source('src/LibraryEffects.h')
a = lib.index('enum Kind ')
b = lib.index('\n}\n#include "ModulationDSP.h"', a)
c = lib.index('class BoostProcessor')
d = lib.index('template<Kind kind>\nclass Insert', c)
(output / 'native_pedals.h').write_text('namespace libraryFx {\n' + lib[a:b] + '\n' + lib[c:d] + '}\n')
amp = source('src/AmericanClean.h')
a = amp.index('using Block')
b = amp.index('class Insert', a)
(output / 'native_clean.h').write_text('namespace americanClean {\n' + amp[a:b] + '}\n')
(output / 'native_plexi.h').write_text(source('src/NativePlexi.h'))
PY

includes=(-I"$work/juce/modules")
flags=(-std=c++20 -O3 -DNDEBUG -march=x86-64 -mtune=generic
    -DJUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1 -DJUCE_USE_CURL=0 -DJUCE_WEB_BROWSER=0
    -DJUCE_USE_FLAC=0 -DJUCE_USE_OGGVORBIS=0)
compile_module() {
    local module=$1 file=$2
    if [[ ! -f "$work/$file.o" ]]; then
        "${CXX:-g++}" "${flags[@]}" "${includes[@]}" -c "$work/juce/modules/$module/$file.cpp" -o "$work/$file.o"
    fi
}
compile_module juce_core juce_core &
core=$!
compile_module juce_audio_basics juce_audio_basics &
basics=$!
wait "$core"
wait "$basics"
compile_module juce_dsp juce_dsp &
dsp=$!
compile_module juce_audio_formats juce_audio_formats &
formats=$!
wait "$dsp"
wait "$formats"
compile_module juce_core juce_core_CompilationTime
"${CXX:-g++}" "${flags[@]}" "${includes[@]}" -I"$work/generated" -I"$root/research/wf5c6a" -I"$work/BYOD/src" \
    -I"$work/wdf-pin/include" -I"$work/math-pin/include" \
    "$root/research/wf5c6a/compare.cpp" "$work"/juce*.o -ldl -lrt -pthread -o "$work/stomp"
"${CC:-gcc}" -shared -O2 -fPIC "$root/tests/Wf5cRealtimeProbe.c" -ldl -o "$work/audit.so"
