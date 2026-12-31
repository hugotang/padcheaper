#!/usr/bin/env bash
set -euo pipefail

repo_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$repo_dir"
build_dir="${BUILD_DIR:-$repo_dir/build/ios-tests}"
mkdir -p "$build_dir"
sdk_path="$(xcrun --sdk macosx --show-sdk-path)"
clang_path="$(xcrun --sdk macosx --find clang)"
python3 ios/tools/release_metadata.py header
python3 ios/tools/generate_target.py
python3 ios/tools/generate_battle.py
python3 ios/tools/generate_orbs.py
python3 ios/tools/generate_stage.py
python3 ios/tools/generate_four.py
python3 ios/tools/generate_editor.py
python3 ios/tools/generate_leaders.py
python3 ios/tools/check_target_consistency.py --require-generated
python3 ios/tests/target_consistency_tests.py
python3 ios/tests/release_metadata_tests.py
python3 ios/tests/package_coverage_tests.py
python3 ios/tests/gui_simulator_tests.py
python3 ios/tests/leader_catalog_tests.py
python3 ios/tests/editor_supplement_tests.py
node ios/tests/formation_tests.js
node ios/tests/catalog_update_tests.js
node ios/tests/team_model_tests.js
node ios/tests/team_dungeon_tests.js
node ios/tests/solver_replay_tests.js

"$clang_path" -isysroot "$sdk_path" -std=gnu11 -Wall -Wextra -Werror -Iios/src \
    ios/src/PHInputModel.c ios/tests/input_model_tests.c -o "$build_dir/input-model-tests"
"$build_dir/input-model-tests"

"$clang_path" -isysroot "$sdk_path" -std=gnu11 -fobjc-arc -fblocks -Wall -Wextra -Werror \
    -Wno-unused-const-variable -Iios/src -Iios/generated \
    ios/src/PHInputModel.c ios/tests/input_runtime_tests.m -framework Foundation -o "$build_dir/input-runtime-tests"
"$build_dir/input-runtime-tests"

"$clang_path" -isysroot "$sdk_path" -std=gnu11 -Wall -Wextra -Werror -Iios/src \
    ios/src/PHInputModel.c ios/src/PHBattleModel.c ios/tests/battle_model_tests.c -o "$build_dir/battle-model-tests"
"$build_dir/battle-model-tests"

"$clang_path" -isysroot "$sdk_path" -std=gnu11 -Wall -Wextra -Werror -Iios/src \
    ios/src/PHInputModel.c ios/src/PHBattleModel.c ios/src/PHBattlePreset.c ios/tests/battle_preset_tests.c -o "$build_dir/battle-preset-tests"
"$build_dir/battle-preset-tests"

for model in PHInputModel PHBattleModel PHBattlePreset PHOrbModel; do
    "$clang_path" -isysroot "$sdk_path" -std=gnu11 -O2 -Wall -Wextra -Werror -Iios/src \
        -c "ios/src/$model.c" -o "$build_dir/$model.o"
done
"$clang_path" -isysroot "$sdk_path" -std=c++17 -O2 -Wall -Wextra -Werror -Iios/src \
    ios/tests/native_catalog_decoder_tests.cpp "$build_dir/PHBattleModel.o" "$build_dir/PHInputModel.o" -lc++ -o "$build_dir/native-catalog-decoder-tests"
"$build_dir/native-catalog-decoder-tests"

"$clang_path" -isysroot "$sdk_path" -std=gnu11 -O2 -Wall -Wextra -Werror -Iios/src \
    ios/src/PHBCTexture.c ios/tests/bc_texture_tests.c -lz -o "$build_dir/bc-texture-tests"
"$build_dir/bc-texture-tests"
"$clang_path" -isysroot "$sdk_path" -std=gnu11 -fobjc-arc -fblocks -Wall -Wextra -Werror -Iios/src -Iios/generated \
    -c ios/src/PHOrbPlanning.m -o "$build_dir/PHOrbPlanning.o"
"$clang_path" -isysroot "$sdk_path" -std=gnu11 -fobjc-arc -fblocks -Wall -Wextra -Werror -Iios/src \
    -c ios/src/PHOrbRules.m -o "$build_dir/PHOrbRules.o"
"$clang_path" -isysroot "$sdk_path" -std=gnu11 -fobjc-arc -fblocks -Wall -Wextra -Werror -Iios/src -Iios/generated \
    -c ios/src/PHOrbProfiles.m -o "$build_dir/PHOrbProfiles.o"
"$clang_path" -isysroot "$sdk_path" -std=gnu11 -fobjc-arc -fblocks -Wall -Wextra -Werror -Iios/src \
    -c ios/src/PHOrbEight.m -o "$build_dir/PHOrbEight.o"
"$clang_path" -isysroot "$sdk_path" -std=gnu11 -fobjc-arc -fblocks -Wall -Wextra -Werror -Iios/src \
    -c ios/src/PHOrbDungeonReport.m -o "$build_dir/PHOrbDungeonReport.o"
"$clang_path" -isysroot "$sdk_path" -std=gnu11 -fobjc-arc -fblocks -Wall -Wextra -Werror -Iios/src \
    -c ios/src/PHFormationModel.m -o "$build_dir/PHFormationModel.o"
"$clang_path" -isysroot "$sdk_path" -std=gnu11 -fobjc-arc -fblocks -Wall -Wextra -Werror -Iios/src \
    ios/tests/orb_rules_tests.m "$build_dir/PHOrbRules.o" "$build_dir/PHOrbModel.o" "$build_dir/PHBattleModel.o" "$build_dir/PHInputModel.o" \
    -framework Foundation -framework CoreFoundation -o "$build_dir/orb-rules-tests"
"$build_dir/orb-rules-tests"
"$clang_path" -isysroot "$sdk_path" -std=gnu11 -fobjc-arc -fblocks -Wall -Wextra -Werror -Iios/src -Iios/generated \
    ios/tests/orb_profiles_tests.m "$build_dir/PHOrbProfiles.o" "$build_dir/PHOrbEight.o" "$build_dir/PHFormationModel.o" "$build_dir/PHBattlePreset.o" "$build_dir/PHOrbRules.o" "$build_dir/PHOrbPlanning.o" \
    "$build_dir/PHOrbModel.o" "$build_dir/PHBattleModel.o" "$build_dir/PHInputModel.o" \
    -framework Foundation -framework CoreFoundation -o "$build_dir/orb-profiles-tests"
"$build_dir/orb-profiles-tests"
"$clang_path" -isysroot "$sdk_path" -std=gnu11 -fobjc-arc -fblocks -Wall -Wextra -Werror -Iios/src -Iios/generated \
    ios/tests/orb_planning_tests.m "$build_dir/PHOrbPlanning.o" "$build_dir/PHOrbModel.o" \
    "$build_dir/PHBattleModel.o" "$build_dir/PHInputModel.o" -framework Foundation -framework CoreFoundation -o "$build_dir/orb-planning-tests"
"$build_dir/orb-planning-tests"
# Keep the new navigation compilation and fixtures ahead of the longer
# solver/Session matrix so SDK or native-bridge failures surface promptly.
"$clang_path" -isysroot "$sdk_path" -std=c++17 -fobjc-arc -fblocks -fexceptions \
    -Wall -Wextra -Werror -Wno-unused-parameter -Iios/src -Iios/generated \
    ios/src/PHStageSession.mm ios/tests/stage_session_tests.mm \
    "$build_dir/PHOrbProfiles.o" "$build_dir/PHOrbPlanning.o" "$build_dir/PHOrbRules.o" "$build_dir/PHOrbEight.o" \
    "$build_dir/PHFormationModel.o" "$build_dir/PHBattlePreset.o" "$build_dir/PHOrbModel.o" \
    "$build_dir/PHBattleModel.o" "$build_dir/PHInputModel.o" -lc++ -framework Foundation -framework CoreFoundation -o "$build_dir/stage-session-tests"
"$build_dir/stage-session-tests"
"$clang_path" -isysroot "$sdk_path" -std=c++17 -fobjc-arc -fblocks -fexceptions \
    -Wall -Wextra -Werror -Wno-unused-parameter -Iios/src -Iios/generated \
    ios/src/PHFourSession.mm ios/tests/four_session_tests.mm \
    "$build_dir/PHOrbModel.o" "$build_dir/PHBattleModel.o" "$build_dir/PHInputModel.o" \
    -lc++ -framework Foundation -framework CoreFoundation -o "$build_dir/four-session-tests"
"$build_dir/four-session-tests"
"$clang_path" -isysroot "$sdk_path" -std=c++17 -fobjc-arc -fblocks -fexceptions \
    -Wall -Wextra -Werror -Wno-unused-parameter -Wno-unused-const-variable -Iios/src -Iios/generated \
    ios/tests/four_native_tests.mm "$build_dir/PHInputModel.o" "$build_dir/PHBattleModel.o" \
    -lc++ -framework Foundation -framework CoreFoundation -o "$build_dir/four-native-tests"
"$build_dir/four-native-tests"
"$clang_path" -isysroot "$sdk_path" -std=c++17 -fobjc-arc -fblocks -fexceptions \
    -Wall -Wextra -Werror -Wno-unused-parameter -Wno-unused-const-variable -Iios/src -Iios/generated \
    ios/tests/stage_native_tests.mm "$build_dir/PHInputModel.o" "$build_dir/PHBattleModel.o" \
    -lc++ -framework Foundation -framework CoreFoundation -o "$build_dir/stage-native-tests"
"$clang_path" -isysroot "$sdk_path" -std=gnu11 -fobjc-arc -fblocks -Wall -Wextra -Werror -Iios/src \
    ios/src/PHInputModel.c ios/src/PHBattleModel.c ios/src/PHBattleSession.m ios/tests/battle_session_tests.m \
    -framework Foundation -o "$build_dir/battle-session-tests"
"$build_dir/stage-native-tests"
"$clang_path" -isysroot "$sdk_path" -std=c++17 -O2 -Wall -Wextra -Werror -Iios/src \
    -c ios/src/PHOrbSolver.cpp -o "$build_dir/PHOrbSolver.o"
if [ "${PH_ORB_RUST_SHADOW:-0}" = 1 ]; then
    SDKROOT="$sdk_path" cargo build --frozen --release --manifest-path ios/src/orb-rust/Cargo.toml \
        --target-dir "$build_dir/orb-rust"
    rust_libs=("$build_dir/orb-rust/release/libph_orb_sim.a" -liconv -framework Security)
    rust_cpp_flags=(-isysroot "$sdk_path" -std=c++17 -O2 -Wall -Wextra -Werror -Iios/src)
    "$clang_path" "${rust_cpp_flags[@]}" ios/tests/orb_rust_simulation_tests.cpp \
        "$build_dir/PHOrbModel.o" "$build_dir/PHBattleModel.o" "$build_dir/PHInputModel.o" \
        "${rust_libs[@]}" -lc++ -framework Foundation -framework CoreFoundation -o "$build_dir/orb-rust-tests"
    "$build_dir/orb-rust-tests"
    # Exercise the same worker -> diagnostic path as the experimental dylib.
    "$clang_path" "${rust_cpp_flags[@]}" -DPH_ORB_RUST_SHADOW=1 -c ios/src/PHOrbSolver.cpp \
        -o "$build_dir/PHOrbSolver.rust.o"
fi
"$clang_path" -isysroot "$sdk_path" -std=c++17 -O2 -Wall -Wextra -Werror -Iios/src \
    ios/tests/orb_solver_tests.cpp "$build_dir/PHOrbSolver.o" "$build_dir/PHOrbModel.o" \
    "$build_dir/PHBattleModel.o" "$build_dir/PHInputModel.o" -lc++ -o "$build_dir/orb-solver-tests"
"$build_dir/orb-solver-tests" | tee "$build_dir/orb-solver-tests.log"
python3 ios/tools/verify_assist_recovery.py "$build_dir/orb-solver-tests.log"
"$clang_path" -isysroot "$sdk_path" -std=c++17 -O2 -Wall -Wextra -Werror -Iios/src \
    ios/tests/orb_shape_guidance_tests.cpp "$build_dir/PHOrbModel.o" \
    "$build_dir/PHBattleModel.o" "$build_dir/PHInputModel.o" -lc++ -o "$build_dir/orb-shape-guidance-tests"
"$build_dir/orb-shape-guidance-tests"
# Detect invalid bucket reads/writes at their source, before allocator damage
# surfaces in SelectBeam cleanup. This runs only with the explicit test suite.
sanitizer_flags=(-O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer)
for model in PHOrbModel PHBattleModel PHInputModel; do
    "$clang_path" -isysroot "$sdk_path" -std=gnu11 -Wall -Wextra -Werror -Iios/src \
        "${sanitizer_flags[@]}" -c "ios/src/$model.c" -o "$build_dir/$model.sanitized.o"
done
"$clang_path" -isysroot "$sdk_path" -std=c++17 -Wall -Wextra -Werror -Iios/src \
    "${sanitizer_flags[@]}" ios/tests/orb_shape_guidance_tests.cpp \
    "$build_dir/PHOrbModel.sanitized.o" "$build_dir/PHBattleModel.sanitized.o" \
    "$build_dir/PHInputModel.sanitized.o" -lc++ -o "$build_dir/orb-shape-guidance-sanitized-tests"
"$build_dir/orb-shape-guidance-sanitized-tests"
# Public PHOrbSolve entry under the same sanitizers: API validity only,
# because sanitizer slowdown changes time-budgeted search quality.
"$clang_path" -isysroot "$sdk_path" -std=c++17 -Wall -Wextra -Werror -Iios/src \
    "${sanitizer_flags[@]}" -c ios/src/PHOrbSolver.cpp -o "$build_dir/PHOrbSolver.sanitized.o"
"$clang_path" -isysroot "$sdk_path" -std=c++17 -Wall -Wextra -Werror -Iios/src \
    "${sanitizer_flags[@]}" ios/tests/orb_solve_sanitized_tests.cpp "$build_dir/PHOrbSolver.sanitized.o" \
    "$build_dir/PHOrbModel.sanitized.o" "$build_dir/PHBattleModel.sanitized.o" \
    "$build_dir/PHInputModel.sanitized.o" -lc++ -o "$build_dir/orb-solve-sanitized-tests"
"$build_dir/orb-solve-sanitized-tests"
# Compile and run B5 early so toolchain/API failures surface immediately.
# Preserve a search miss while the native/Session suites run, then fail the
# whole test step at the end. A failed acceptance still cannot build a dylib.
coral_b5_status=0
BUILD_DIR="$build_dir" CORAL_SOLVER_OBJECT="$build_dir/PHOrbSolver.o" \
    CORAL_CXX="$(xcrun --sdk macosx --find clang++)" bash ios/tools/test-coral-b5.sh || coral_b5_status=$?
if [ "$coral_b5_status" -ne 0 ] && [ "$coral_b5_status" -ne 2 ]; then
    exit "$coral_b5_status"
fi
"$clang_path" -isysroot "$sdk_path" -std=c++17 -O2 -Wall -Wextra -Werror -Iios/src \
    ios/research/orb_timed_fishing_probe.cpp "$build_dir/PHOrbSolver.o" "$build_dir/PHOrbModel.o" \
    "$build_dir/PHBattleModel.o" "$build_dir/PHInputModel.o" -lc++ -o "$build_dir/orb-timed-fishing-probe"
# Report actual conditional search results; no solution is a measured limit,
# not a successful route. The probe fails for invalid API or replay results.
"$build_dir/orb-timed-fishing-probe" | tee "$build_dir/orb-timed-fishing-probe.log"
# B4 ordinary search is a release gate. Retain an acceptance miss until the
# remaining diagnostics finish, then fail before the dylib build.
coral_b4_status=0
BUILD_DIR="$build_dir" CORAL_SOLVER_OBJECT="$build_dir/PHOrbSolver.o" \
    CORAL_CXX="$(xcrun --sdk macosx --find clang++)" bash ios/tools/test-coral-b4.sh || coral_b4_status=$?
if [ "$coral_b4_status" -ne 0 ] && [ "$coral_b4_status" -ne 2 ]; then
    exit "$coral_b4_status"
fi
# Conditional fishing remains diagnostic; ordinary acceptance must succeed
# without fishing, clock changes or extra turns.
for mode in single multi; do
    probe_status=0
    "$build_dir/coral-b4-probe" "--$mode" > "$build_dir/coral-b4-$mode.jsonl" || probe_status=$?
    cat "$build_dir/coral-b4-$mode.jsonl"
    if [ "$probe_status" -eq 2 ]; then
        echo "B4 conditional fishing not solved ($mode); this is not ordinary search acceptance."
    elif [ "$probe_status" -ne 0 ]; then
        exit "$probe_status"
    else
        echo "B4 recorded route acceptance passed ($mode); device remains unverified."
    fi
done
"$clang_path" -isysroot "$sdk_path" -std=c++17 -fobjc-arc -fblocks -fexceptions \
    -Wall -Wextra -Werror -Wno-unused-parameter -Wno-unused-const-variable -Iios/src -Iios/generated \
    ios/tests/orb_native_tests.mm "$build_dir/PHOrbModel.o" "$build_dir/PHBattleModel.o" "$build_dir/PHInputModel.o" \
    -lc++ -framework Foundation -framework CoreFoundation -o "$build_dir/orb-native-tests"
"$build_dir/orb-native-tests"
run_orb_session_tests() {
    local binary="$build_dir/$1"
    shift
    "$clang_path" -isysroot "$sdk_path" -std=c++17 -fobjc-arc -fblocks -fexceptions \
        -Wall -Wextra -Werror -Wno-unused-parameter -Iios/src -Iios/generated \
        ios/src/PHOrbSession.mm ios/src/PHFourSession.mm ios/tests/orb_session_tests.mm \
        "$build_dir/PHOrbDungeonReport.o" "$build_dir/PHOrbPlanning.o" "$build_dir/PHOrbRules.o" \
        "$build_dir/PHOrbProfiles.o" "$build_dir/PHOrbEight.o" "$build_dir/PHFormationModel.o" \
        "$build_dir/PHBattlePreset.o" "$@" "$build_dir/PHOrbModel.o" "$build_dir/PHBattleModel.o" \
        "$build_dir/PHInputModel.o" -lc++ -framework Foundation -framework CoreFoundation -o "$binary"
    "$binary"
}
run_orb_session_tests orb-session-tests "$build_dir/PHOrbSolver.o"
if [ "${PH_ORB_RUST_SHADOW:-0}" = 1 ]; then
    run_orb_session_tests orb-session-rust-tests -DPH_ORB_RUST_SHADOW=1 "$build_dir/PHOrbSolver.rust.o" "${rust_libs[@]}"
fi
"$clang_path" -isysroot "$sdk_path" -std=c++17 -fobjc-arc -fblocks -fexceptions \
    -Wall -Wextra -Werror -Wno-unused-parameter -Wno-unused-const-variable -Iios/src -Iios/generated \
    ios/tests/battle_native_tests.mm "$build_dir/PHInputModel.o" "$build_dir/PHBattleModel.o" "$build_dir/PHBattlePreset.o" \
    -lc++ -framework Foundation -o "$build_dir/battle-native-tests"
"$build_dir/battle-native-tests"

"$clang_path" -isysroot "$sdk_path" -std=gnu11 -fobjc-arc -fblocks -Wall -Wextra -Werror -Iios/src \
    ios/src/PHInputModel.c ios/src/PHBattleModel.c ios/src/PHBattlePreset.c ios/src/PHFormationModel.m ios/tests/formation_model_tests.m \
    -framework Foundation -framework CoreFoundation -o "$build_dir/formation-model-tests"
"$build_dir/formation-model-tests"

"$clang_path" -isysroot "$sdk_path" -std=gnu11 -Wall -Wextra -Werror -Iios/src \
    ios/src/PHBadgeModel.c ios/tests/badge_model_tests.c -o "$build_dir/badge-model-tests"
"$build_dir/badge-model-tests"

"$clang_path" -isysroot "$sdk_path" -std=gnu11 -fobjc-arc -fblocks -Wall -Wextra -Werror \
    -Wno-unused-const-variable -Iios/src -Iios/generated \
    ios/src/PHBadgeModel.c ios/src/PHInputModel.c ios/src/PHBattleModel.c ios/src/PHBadges.m ios/tests/badge_runtime_tests.m \
    -framework Foundation -o "$build_dir/badge-runtime-tests"
"$build_dir/badge-runtime-tests"

"$clang_path" -isysroot "$sdk_path" -std=gnu11 -Wall -Wextra -Werror -Iios/src \
    ios/src/PHInputModel.c ios/src/PHTimerModel.c ios/tests/timer_model_tests.c -o "$build_dir/timer-model-tests"
"$build_dir/timer-model-tests"

# Pure C 8P inventory model; the same file builds with any C11 compiler.
"$clang_path" -isysroot "$sdk_path" -std=gnu11 -Wall -Wextra -Werror -Iios/src \
    ios/tests/orb_eight_model_tests.c -o "$build_dir/orb-eight-model-tests"
"$build_dir/orb-eight-model-tests"

"$build_dir/battle-session-tests"
"$clang_path" -isysroot "$sdk_path" -std=gnu11 -fobjc-arc -fblocks \
    -Wall -Wextra -Werror -Iios/src \
    ios/src/PHCodec.m ios/tests/codec_tests.m \
    -framework Foundation -framework CoreFoundation \
    -o "$build_dir/codec-tests"
"$build_dir/codec-tests"

"$clang_path" -isysroot "$sdk_path" -std=gnu11 -fobjc-arc -fblocks \
    -Wall -Wextra -Werror -Iios/src -Iios/generated \
    ios/src/PHIdentity.m ios/src/PHConfiguration.m ios/tests/configuration_tests.m \
    "$build_dir/PHOrbPlanning.o" "$build_dir/PHOrbRules.o" "$build_dir/PHOrbProfiles.o" "$build_dir/PHOrbEight.o" "$build_dir/PHFormationModel.o" "$build_dir/PHBattlePreset.o" "$build_dir/PHOrbModel.o" "$build_dir/PHBattleModel.o" "$build_dir/PHInputModel.o" \
    -framework Foundation -framework CoreFoundation \
    -o "$build_dir/configuration-tests"
"$build_dir/configuration-tests"

"$clang_path" -isysroot "$sdk_path" -std=gnu11 -fobjc-arc -fblocks \
    -Wall -Wextra -Werror -Iios/src \
    ios/src/PHSaveState.m ios/tests/save_state_tests.m \
    -framework Foundation \
    -o "$build_dir/save-state-tests"
"$build_dir/save-state-tests"

"$clang_path" -isysroot "$sdk_path" -std=gnu11 -fobjc-arc -fblocks -Wall -Wextra -Werror \
    -Wno-unused-const-variable -Iios/src -Iios/generated \
    ios/src/PHCodec.m ios/src/PHBadgeModel.c ios/src/PHDeckPersistence.m ios/tests/deck_persistence_tests.m \
    -framework Foundation -framework CoreFoundation -o "$build_dir/deck-persistence-tests"
"$build_dir/deck-persistence-tests"

"$clang_path" -isysroot "$sdk_path" -std=gnu11 -fobjc-arc -fblocks -Wall -Wextra -Werror -Iios/src \
    ios/src/PHUnlockRestoration.m ios/tests/unlock_restoration_tests.m \
    -framework Foundation -o "$build_dir/unlock-restoration-tests"
"$build_dir/unlock-restoration-tests"

"$clang_path" -isysroot "$sdk_path" -std=c++17 -fobjc-arc -fblocks -fexceptions -Wall -Wextra -Werror \
    -Wno-unused-const-variable -Iios/src -Iios/generated \
    ios/tests/music_tests.mm "$build_dir/PHBattleModel.o" "$build_dir/PHInputModel.o" \
    -lc++ -framework Foundation -o "$build_dir/music-tests"
"$build_dir/music-tests"

# The early acceptance probe may have missed a route; retain that failure
# after every native/Session result without permitting build/package.
if [ "$coral_b4_status" -ne 0 ]; then exit "$coral_b4_status"; fi
exit "$coral_b5_status"
