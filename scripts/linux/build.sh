#!/usr/bin/env bash
set -euo pipefail
root=$(cd -- "$(dirname -- "$0")/../.." && pwd)
build=$(realpath -m -- "${1:?Specify a build directory}")
shift
rm -f "$build/SimpleDAW-tested-source-commit" "$build/SimpleDAW-test-scope.txt" \
    "$build/SimpleDAW-evaluation-source-commit" "$build/CTest.xml" "$build/Qualification.txt"
source_commit=
if [[ -e "$root/.git" ]]; then
    source_commit=$(git -C "$root" rev-parse HEAD)
    git -C "$root" diff --quiet HEAD -- CMakeLists.txt cmake src tests assets
fi
release_flags='-O1 -DNDEBUG -march=x86-64 -mtune=generic'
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
status=0
xvfb-run -a ctest "${test_args[@]}" --output-junit "$build/CTest.xml" || status=$?
printf '%s\n' "${SIMPLEDAW_TEST_REGEX:-FULL}" > "$build/SimpleDAW-test-scope.txt"
# Fail closed on an empty selection, missing results or a harness failure.
python3 - "$build/CTest.xml" "$status" "${SIMPLEDAW_LEVEL:-}" <<'PYTHON' | tee "$build/Qualification.txt"
import sys
import xml.etree.ElementTree as ET

cases = ET.parse(sys.argv[1]).findall(".//testcase")
failed, skipped = [], []
for case in cases:
    if case.find("failure") is not None or case.find("error") is not None:
        failed.append(case.attrib["name"])
    elif case.find("skipped") is not None:
        skipped.append(case.attrib["name"])
    elif case.get("status") != "run":
        sys.exit("Incomplete CTest result for " + case.attrib["name"])
if not cases or int(sys.argv[2]) != (8 if failed else 0):
    sys.exit("CTest did not complete normally")
print("PASS", len(cases) - len(failed) - len(skipped))
print("FAIL", len(failed), *failed)
print("SKIP", len(skipped), *skipped)
if sys.argv[3] == "2":
    print("UNQUALIFIED EVALUATION ONLY")
print("REGRESSION INCOMPLETE" if failed or skipped else "SELECTED TESTS PASSED")
PYTHON
stamp=SimpleDAW-tested-source-commit
if grep -qx 'REGRESSION INCOMPLETE' "$build/Qualification.txt"; then
    [[ ${SIMPLEDAW_LEVEL:-} == 2 ]] || exit 1
    stamp=SimpleDAW-evaluation-source-commit
fi
if [[ -n "$source_commit" ]]; then
    test "$(git -C "$root" rev-parse HEAD)" = "$source_commit"
    git -C "$root" diff --quiet HEAD -- CMakeLists.txt cmake src tests assets
    printf '%s\n' "$source_commit" > "$build/$stamp"
fi
