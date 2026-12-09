#!/usr/bin/env bash
set -euo pipefail
root=$(cd -- "$(dirname -- "$0")/../.." && pwd)
build=$(realpath -m -- "${1:?Specify a build directory}")
shift
rm -f "$build/SimpleDAW-tested-source-commit" "$build/SimpleDAW-test-scope.txt"
source_commit=
if [[ -e "$root/.git" ]]; then
    source_commit=$(git -C "$root" rev-parse HEAD)
    git -C "$root" diff --quiet HEAD -- CMakeLists.txt cmake src tests assets
fi
release_flags='-O1 -DNDEBUG -march=x86-64 -mtune=generic'
if [[ -z ${SIMPLEDAW_TEST_REGEX:-} || mixer_b3 =~ $SIMPLEDAW_TEST_REGEX ]]; then
    # Keep line tables for the startup trace without changing Release optimization.
    release_flags+=' -g1'
fi
cmake -S "$root" -B "$build" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON \
    -DCMAKE_C_COMPILER=gcc-12 -DCMAKE_CXX_COMPILER=g++-12 \
    "-DCMAKE_C_FLAGS_RELEASE=$release_flags" \
    "-DCMAKE_CXX_FLAGS_RELEASE=$release_flags" \
    "$@"
cmake --build "$build" --parallel "${BUILD_JOBS:-2}"
test_args=(--test-dir "$build" --output-on-failure --no-tests=error)
if [[ -n ${SIMPLEDAW_TEST_REGEX:-} ]]; then
    test_args+=(-R "$SIMPLEDAW_TEST_REGEX")
fi
if xvfb-run -a ctest "${test_args[@]}"; then
    :
else
    test_status=$?
    executable="$build/SimpleDAW_artefacts/Release/SimpleDAW"
    log="$build/Testing/Temporary/LastTest.log"
    if [[ -f "$log" && -f "$executable" ]]; then
        mapfile -t offsets < <(awk -v prefix="$executable(+" '
            /^Mixer B3 startup stop caller:$/ { stack = 1; next }
            /^Mixer B3 startup:|^<end of output>/ { stack = 0 }
            stack && index($0, prefix) == 1 {
                offset = substr($0, length(prefix) + 1)
                if (match(offset, /^0x[[:xdigit:]]+\)/))
                    print substr(offset, 1, RLENGTH - 1)
            }
        ' "$log")
        if (( ${#offsets[@]} )); then
            if command -v addr2line >/dev/null; then
                # Unwound return addresses point past the call instruction.
                for i in "${!offsets[@]}"; do
                    printf -v 'offsets[i]' '0x%x' "$((offsets[i] - 1))"
                done
                printf '\nMixer B3 startup stop caller symbolized (return offsets minus one)\n'
                addr2line -a -f -C -i -e "$executable" "${offsets[@]}" \
                    || printf 'Mixer B3 startup: addr2line could not resolve the stop trace\n' >&2
            else
                printf 'Mixer B3 startup: addr2line is unavailable\n' >&2
            fi
        fi
    fi
    exit "$test_status"
fi
printf '%s\n' "${SIMPLEDAW_TEST_REGEX:-FULL}" > "$build/SimpleDAW-test-scope.txt"
if [[ -n "$source_commit" ]]; then
    test "$(git -C "$root" rev-parse HEAD)" = "$source_commit"
    git -C "$root" diff --quiet HEAD -- CMakeLists.txt cmake src tests assets
    printf '%s\n' "$source_commit" > "$build/SimpleDAW-tested-source-commit"
fi
