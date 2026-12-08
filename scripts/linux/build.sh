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
cmake -S "$root" -B "$build" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON \
    -DCMAKE_C_COMPILER=gcc-12 -DCMAKE_CXX_COMPILER=g++-12 \
    '-DCMAKE_C_FLAGS_RELEASE=-O1 -DNDEBUG -march=x86-64 -mtune=generic' \
    '-DCMAKE_CXX_FLAGS_RELEASE=-O1 -DNDEBUG -march=x86-64 -mtune=generic' \
    "$@"
cmake --build "$build" --parallel "${BUILD_JOBS:-2}"
test_args=(--test-dir "$build" --output-on-failure --no-tests=error)
if [[ -n ${SIMPLEDAW_TEST_REGEX:-} ]]; then
    test_args+=(-R "$SIMPLEDAW_TEST_REGEX")
fi
xvfb-run -a ctest "${test_args[@]}"
printf '%s\n' "${SIMPLEDAW_TEST_REGEX:-FULL}" > "$build/SimpleDAW-test-scope.txt"
if [[ -n "$source_commit" ]]; then
    test "$(git -C "$root" rev-parse HEAD)" = "$source_commit"
    git -C "$root" diff --quiet HEAD -- CMakeLists.txt cmake src tests assets
    printf '%s\n' "$source_commit" > "$build/SimpleDAW-tested-source-commit"
fi
