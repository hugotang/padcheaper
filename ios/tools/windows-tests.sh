#!/usr/bin/env bash
# Windows (MSYS2 mingw-w64) regression for the platform-independent C/C++
# parts: orb model, solver and the 8P inventory model. Objective-C sources
# still require macOS (ios/test.sh) or the manual GitHub Actions workflow.
#
#   bash ios/tools/windows-tests.sh            # build and run
#   BASELINE=<commit> bash ios/tools/windows-tests.sh
#       also builds the solver, its included sources and its tests from
#       <commit> and prints a summary diff, so a performance change can be
#       compared without mixing headers or model layouts from two revisions.
#   BASELINE=<commit> ORB_HISTORY_REPORT=<new.json> bash ios/tools/windows-tests.sh
#       additionally compare the same historical fixtures and per-board budgets.
set -euo pipefail
if [ -n "${ORB_HISTORY_REPORT:-}" ]; then
    : "${BASELINE:?Set BASELINE to the reference revision for ORB_HISTORY_REPORT}"
fi

repo_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cd "$repo_dir"
if [[ -d /c/msys64/mingw64/bin ]]; then
    export PATH="/c/msys64/mingw64/bin:$PATH"
fi
build_dir="${BUILD_DIR:-$repo_dir/build/win-tests}"
mkdir -p "$build_dir"

python3 ios/tools/check_target_consistency.py
python3 ios/tests/target_consistency_tests.py

for model in PHOrbModel PHBattleModel PHInputModel; do
    gcc -std=gnu11 -O2 -Wall -Wextra -Werror -Iios/src -c "ios/src/$model.c" -o "$build_dir/$model.o"
done
gcc -std=gnu11 -Wall -Wextra -Werror -Iios/src ios/tests/orb_eight_model_tests.c -o "$build_dir/orb-eight-model-tests.exe"
"$build_dir/orb-eight-model-tests.exe"
g++ -std=c++17 -O2 -Wall -Wextra -Werror -Iios/src ios/tests/native_catalog_decoder_tests.cpp "$build_dir/PHBattleModel.o" "$build_dir/PHInputModel.o" -o "$build_dir/native-catalog-decoder-tests.exe"
"$build_dir/native-catalog-decoder-tests.exe"
gcc -std=gnu11 -O2 -Wall -Wextra -Werror -Iios/src ios/src/PHBCTexture.c ios/tests/bc_texture_tests.c -lz -o "$build_dir/bc-texture-tests.exe"
"$build_dir/bc-texture-tests.exe"

solver_objects() {
    local root="$1" out="$2"
    for model in PHOrbModel PHBattleModel PHInputModel; do
        gcc -std=gnu11 -O2 -Wall -Wextra -Werror "-I$root/src" -c "$root/src/$model.c" -o "$out-$model.o"
    done
    g++ -std=c++17 -O2 -Wall -Wextra -Werror "-I$root/src" -c "$root/src/PHOrbSolver.cpp" -o "$out.o"
}
solver_tests() {
    local root="$1" out="$2"
    g++ -std=c++17 -O2 -Wall -Wextra -Werror "-I$root/src" "$root/tests/orb_solver_tests.cpp" "$out.o" \
        "$out-PHOrbModel.o" "$out-PHBattleModel.o" "$out-PHInputModel.o" -o "$out.exe"
    "$out.exe" > "$out.log" 2>&1 || { cat "$out.log"; return 1; }
    tail -1 "$out.log"
}

# Compare before solver assertions so a lost historical route still has a report.
solver_objects ios "$build_dir/solver"
if [ -n "${BASELINE:-}" ]; then
    # The solver includes PHOrb*.inc/.h and the tests include their own .inc
    # files; one file from the baseline would mix two revisions.
    baseline_commit="$(git rev-parse --verify "$BASELINE^{commit}")"
    baseline_dir="$(mktemp -d "$build_dir/baseline.XXXXXX")"
    git archive "$baseline_commit" ios/src ios/tests ios/research | tar -x -C "$baseline_dir"
    solver_objects "$baseline_dir/ios" "$build_dir/solver-baseline"
    if [ -n "${ORB_HISTORY_REPORT:-}" ]; then
        # Use one set of test inputs and independent checks with each solver's
        # own public headers and the objects already built above.
        history_probe() {
            local root="$1" out="$2"
            g++ -std=c++17 -O2 -Wall -Wextra -Werror "-I$root/src" ios/research/orb_history_probe.cpp \
                "$out.o" "$out-PHOrbModel.o" "$out-PHBattleModel.o" "$out-PHInputModel.o" -o "$out-history.exe"
        }
        history_probe "$baseline_dir/ios" "$build_dir/solver-baseline"
        history_probe ios "$build_dir/solver"
        python3 -B ios/tests/orb_history_benchmark_tests.py
        python3 -B ios/research/orb_history_benchmark.py \
            --baseline "$build_dir/solver-baseline-history.exe" --baseline-commit "$baseline_commit" \
            --candidate "$build_dir/solver-history.exe" --candidate-commit "$(git describe --always --dirty --abbrev=40)" \
            --output "$ORB_HISTORY_REPORT"
    fi
fi

solver_tests ios "$build_dir/solver"
python ios/tools/verify_assist_recovery.py "$build_dir/solver.log"

# Private scoring contract: the test includes the solver implementation so
# alternate hints can be checked without exporting implementation details.
g++ -std=c++17 -O2 -Wall -Wextra -Werror -Iios/src ios/tests/orb_shape_guidance_tests.cpp \
    "$build_dir/PHOrbModel.o" "$build_dir/PHBattleModel.o" "$build_dir/PHInputModel.o" -o "$build_dir/shape-guidance-tests.exe"
"$build_dir/shape-guidance-tests.exe"

# Public PHOrbSolve API-validity smoke test; macOS ios/test.sh runs the same
# file under ASan/UBSan. MinGW has no sanitizer runtime, so this is plain -O2.
g++ -std=c++17 -O2 -Wall -Wextra -Werror -Iios/src ios/tests/orb_solve_sanitized_tests.cpp "$build_dir/solver.o" \
    "$build_dir/PHOrbModel.o" "$build_dir/PHBattleModel.o" "$build_dir/PHInputModel.o" -o "$build_dir/solve-smoke-tests.exe"
"$build_dir/solve-smoke-tests.exe" > "$build_dir/solve-smoke-tests.log" 2>&1 || { cat "$build_dir/solve-smoke-tests.log"; exit 1; }
tail -1 "$build_dir/solve-smoke-tests.log"

if [ -n "${BASELINE:-}" ]; then
    solver_tests "$baseline_dir/ios" "$build_dir/solver-baseline"
    echo "Route summary differences versus $BASELINE (timing lines are expected to differ):"
    summary_status=0
    diff <(grep -E 'fixture|status=' "$build_dir/solver-baseline.log" | sed -E 's/(ms=|, )[0-9]+ ms|elapsed=[0-9]+ ms|ms=[0-9]+//g') \
         <(grep -E 'fixture|status=' "$build_dir/solver.log" | sed -E 's/(ms=|, )[0-9]+ ms|elapsed=[0-9]+ ms|ms=[0-9]+//g') \
        || summary_status=$?
    if [ "$summary_status" -eq 0 ]; then
        echo "identical printed summaries (not a full path comparison)"
    elif [ "$summary_status" -eq 1 ]; then
        echo "summary differences shown above; both regression suites passed"
    else
        exit "$summary_status"
    fi
fi

BUILD_DIR="$build_dir" bash ios/tools/test-coral-b4.sh
BUILD_DIR="$build_dir" bash ios/tools/test-coral-b5.sh
