#!/usr/bin/env bash
set -euo pipefail

repo_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$repo_dir"
build_dir="${BUILD_DIR:-$repo_dir/build/ios}"
mkdir -p "$build_dir" ios/generated
python3 ios/tools/release_metadata.py header
python3 ios/tools/generate_target.py
python3 ios/tools/generate_battle.py
python3 ios/tools/generate_orbs.py
python3 ios/tools/generate_stage.py
python3 ios/tools/generate_four.py
python3 ios/tools/generate_editor.py
python3 ios/tools/generate_leaders.py

sdk_path="$(xcrun --sdk iphoneos --show-sdk-path)"
clang_path="$(xcrun --sdk iphoneos --find clang)"
min_version="${IPHONEOS_DEPLOYMENT_TARGET:-$(python3 ios/tools/release_metadata.py minimum-ios)}"
cpp_flags=(-std=c++17 -O2 -Wall -Wextra -Werror -Iios/src)
native_libs=(-lc++ -lz)
if [ "${PH_ORB_RUST_SHADOW:-0}" = 1 ]; then
    # Keep Cargo's intermediate files outside the packaged dylib directory.
    rust_dir="$repo_dir/build/orb-rust"
    SDKROOT="$sdk_path" IPHONEOS_DEPLOYMENT_TARGET="$min_version" cargo build --frozen --release \
        --manifest-path ios/src/orb-rust/Cargo.toml --target-dir "$rust_dir" --target aarch64-apple-ios
    cpp_flags+=(-DPH_ORB_RUST_SHADOW=1)
    native_libs+=("$rust_dir/aarch64-apple-ios/release/libph_orb_sim.a" -liconv -framework Security)
fi

for native in PHBattleNative PHTimer PHMusic PHOrbNative PHOrbSession PHStageNative PHStageSession PHFourNative PHFourSession; do
"$clang_path" -arch arm64 -isysroot "$sdk_path" \
    "-miphoneos-version-min=$min_version" "${cpp_flags[@]}" -fobjc-arc -fblocks -fexceptions \
    -Wno-unused-parameter -Wno-unused-const-variable -Iios/generated -c "ios/src/$native.mm" -o "$build_dir/$native.o"
done

"$clang_path" -arch arm64 -isysroot "$sdk_path" "-miphoneos-version-min=$min_version" \
    "${cpp_flags[@]}" -c ios/src/PHOrbSolver.cpp -o "$build_dir/PHOrbSolver.o"

"$clang_path" -arch arm64 -isysroot "$sdk_path" \
    "-miphoneos-version-min=$min_version" -std=gnu11 -fobjc-arc -fblocks \
    -O2 -Wall -Wextra -Werror -Wno-unused-parameter -Wno-unused-const-variable \
    -dynamiclib -install_name @rpath/PADCheaper.dylib \
    -Iios/src -Iios/generated \
    ios/src/PHCodec.m ios/src/PHSaveState.m ios/src/PHDeckPersistence.m ios/src/PHUnlockRestoration.m ios/src/PHMemory.m ios/src/PHIdentity.m ios/src/PHConfiguration.m \
    ios/src/PHTarget.m ios/src/PHOverlay.m ios/src/PHStageController.m ios/src/PHRuntime.m ios/src/PHFormationController.m ios/src/PHFormationModel.m ios/src/PHBCTexture.c \
    ios/src/PHInputModel.c ios/src/PHBattleModel.c ios/src/PHBattlePreset.c ios/src/PHBattleSession.m ios/src/PHBadgeModel.c ios/src/PHBadges.m \
    ios/src/PHTimerModel.c ios/src/PHOrbModel.c ios/src/PHOrbController.m ios/src/PHOrbPlanning.m ios/src/PHOrbRules.m ios/src/PHOrbRuleEditor.m ios/src/PHOrbRecoveryEditor.m ios/src/PHOrbProfiles.m ios/src/PHOrbEight.m ios/src/PHOrbProfileEditor.m ios/src/PHOrbDungeonReport.m \
    "$build_dir/PHOrbNative.o" "$build_dir/PHOrbSession.o" "$build_dir/PHOrbSolver.o" \
    "$build_dir/PHBattleNative.o" "$build_dir/PHTimer.o" "$build_dir/PHMusic.o" "$build_dir/PHStageNative.o" "$build_dir/PHStageSession.o" \
    "$build_dir/PHFourNative.o" "$build_dir/PHFourSession.o" "${native_libs[@]}" \
    -framework Foundation -framework CoreFoundation -framework UIKit -framework CoreGraphics -framework QuartzCore -framework WebKit -framework UniformTypeIdentifiers \
    -Wl,-dead_strip -o "$build_dir/PADCheaper.dylib"

# This ad-hoc signature is for artifact integrity, not an iPhone install identity.
# LiveContainer must sign the dylib using its configured device certificate.
codesign --force --sign - --timestamp=none "$build_dir/PADCheaper.dylib"
codesign --verify --strict "$build_dir/PADCheaper.dylib"
xcrun --sdk iphoneos lipo "$build_dir/PADCheaper.dylib" -verify_arch arm64

cp ios/config.example.json "$build_dir/config.example.json"
cp ios/README.md "$build_dir/README.md"
cp ios/CHANGELOG.md "$build_dir/CHANGELOG.md"
cp ios/docs/feasibility.md "$build_dir/feasibility.md"
cp ios/docs/runtime.md "$build_dir/runtime.md"
cp ios/docs/device-testing.md "$build_dir/device-testing.md"
cp ios/docs/monster-replacement.md "$build_dir/monster-replacement.md"
cp ios/docs/badge-timer.md "$build_dir/badge-timer.md"
cp ios/docs/battle-input.md "$build_dir/battle-input.md"
cp ios/docs/team-presets.md "$build_dir/team-presets.md"
cp ios/docs/formation.md "$build_dir/formation.md"
cp ios/docs/formation-badges.md ios/docs/formation-badges-native.md "$build_dir/"
# Every release note ships; new versions need no build.sh edit.
cp ios/docs/release-*.md "$build_dir/"
cp ios/docs/team-model.md ios/docs/team-dungeon.md "$build_dir/"
cp ios/docs/catalog-update-2026-11-20.md "$build_dir/"
cp ios/docs/catalog-update-2026-11-28.md "$build_dir/"
cp ios/docs/orb-eight-player-design.md "$build_dir/"
cp ios/docs/eight-player-b5-followup.md "$build_dir/"
cp ios/docs/eight-player-0522-review.md "$build_dir/"
cp ios/docs/eight-player-0523-review.md "$build_dir/"
cp ios/docs/three-player-entry.md "$build_dir/three-player-entry.md"
cp ios/docs/entry-derived-state.md "$build_dir/entry-derived-state.md"
cp ios/docs/auto-orb-feasibility.md "$build_dir/auto-orb-feasibility.md"
cp ios/docs/auto-orbs.md "$build_dir/auto-orbs.md"
cp ios/docs/orb-goals.md "$build_dir/orb-goals.md"
cp ios/docs/orb-automation.md "$build_dir/orb-automation.md"
cp ios/docs/orb-strategies.md "$build_dir/orb-strategies.md"
cp ios/docs/orb-survival.md "$build_dir/orb-survival.md"
cp ios/docs/orb-recovery.md "$build_dir/orb-recovery.md"
cp ios/docs/orb-effects.md "$build_dir/orb-effects.md"
cp ios/docs/orb-shape-search.md "$build_dir/orb-shape-search.md"
cp ios/docs/orb-skill-selection.md "$build_dir/orb-skill-selection.md"
cp ios/docs/scripted-team-restore.md "$build_dir/scripted-team-restore.md"
cp ios/docs/dungeon-report.md "$build_dir/dungeon-report.md"
cp ios/docs/enemy-countermeasures.md "$build_dir/enemy-countermeasures.md"
cp ios/docs/combo-bonus.md "$build_dir/combo-bonus.md"
cp ios/docs/orb-0563-source-fixes.md "$build_dir/orb-0563-source-fixes.md"
cp ios/docs/orb-multiplayer-once.md ios/docs/orb-0511-log-analysis.md "$build_dir/"
cp ios/docs/orb-spinner-thorn-search.md "$build_dir/orb-spinner-thorn-search.md"
cp ios/docs/opening-resize-music.md "$build_dir/opening-resize-music.md"
cp ios/docs/persistence-music-sharing.md "$build_dir/persistence-music-sharing.md"
cp ios/docs/autocombo-review.md "$build_dir/autocombo-review.md"
cp ios/docs/ad-revival.md "$build_dir/ad-revival.md"
cp ios/docs/clear-dungeon-audit.md "$build_dir/clear-dungeon-audit.md"
cp ios/docs/solver-research-2026-10-30.md "$build_dir/solver-research-2026-10-30.md"
cp ios/docs/solver-colors-2026-11-06.md ios/docs/solver-shapes-2026-11-06.md ios/docs/solver-shape-recovery-2026-11-06.md "$build_dir/"
cp ios/docs/solver-fishing-2026-11-06.md ios/docs/data-update-investigation-2026-11-06.md "$build_dir/"
cp ios/docs/solver-assist-fishing-2026-11-06.md ios/docs/formation-profile-persistence-2026-11-06.md "$build_dir/"
cp ios/docs/solver-native-fishing-2026-11-07.md ios/docs/solver-route-review-2026-11-07.md "$build_dir/"
cp ios/docs/solver-colors-spinner-2026-11-07.md ios/docs/solver-native-rules-2026-11-07.md "$build_dir/"
cp ios/docs/solver-cascade-shapes.md "$build_dir/"
cp ios/docs/solver-four-spinners-2026-11-07.md ios/docs/solver-single-spinner-2026-11-07.md "$build_dir/"
cp ios/docs/orb-monochrome-pattern.md "$build_dir/"
cp ios/docs/solver-beam-crash-2026-11-07.md "$build_dir/"
cp ios/docs/solver-policy-cache-2026-11-11.md "$build_dir/"
cp ios/docs/orb-assist-charge-2026-11-12.md "$build_dir/"
cp ios/docs/orb-assist-overcharge-2026-11-12.md "$build_dir/"
cp ios/docs/orb-thorn-fishing-2026-11-15.md ios/docs/orb-combo-badge-2026-11-15.md ios/docs/combo-bonus.md "$build_dir/"
cp ios/docs/release-0.5.48.md "$build_dir/"
cp ios/docs/release-0.5.60.md "$build_dir/"
cp ios/docs/team-plan-config.md "$build_dir/team-plan-config.md"
cp ios/docs/magnard-start-2026-11-20.md "$build_dir/"
cp ios/docs/coral-plan-review-2026-11-19.md "$build_dir/"
mkdir -p "$build_dir/templates"
cp -R ios/templates/ishida-uryu-gamewith-574233 "$build_dir/templates/"
cp -R ios/templates/halloween-ciel-gamewith-579537 "$build_dir/templates/"
cp -R ios/templates/himmel-gamewith-545672 "$build_dir/templates/"
cp -R ios/templates/magnard-gamewith-589197 "$build_dir/templates/"
cp -R ios/templates/maomao-gamewith-584352 "$build_dir/templates/"
cp -R ios/templates/mami-gamewith-565705 "$build_dir/templates/"
cp -R ios/templates/naruto-gamewith-596944 "$build_dir/templates/"
cp -R ios/templates/coral-fixed-gamewith-585607 "$build_dir/templates/"
cp -R ios/templates/eight-player-thanks-2026 "$build_dir/templates/"
cp ios/docs/uryu-byakuya-0.5.2.md "$build_dir/uryu-byakuya-0.5.2.md"
cp ios/docs/development.md "$build_dir/development.md"
cp ios/docs/stage-progression.md "$build_dir/"
cp ios/docs/stage-teams.md "$build_dir/"
target_version="$(python3 ios/tools/target_config.py version)"
for hist_ver in $(python3 -c 'import json; print(" ".join(json.load(open("ios/targets/current.json", encoding="utf-8"))["historical_versions"]))'); do
    if [ -f "ios/docs/address-update-${hist_ver}.md" ]; then
        cp "ios/docs/address-update-${hist_ver}.md" "$build_dir/address-update-${hist_ver}.md"
    fi
done
if [ -f "ios/docs/address-update-${target_version}.md" ]; then
    cp "ios/docs/address-update-${target_version}.md" "$build_dir/address-update-${target_version}.md"
fi
cp ios/docs/member-state.md ios/docs/auto-session-state.md ios/docs/diagnostics-release.md "$build_dir/"
cp ios/docs/enemy-aware-automation.md "$build_dir/enemy-aware-automation.md"
cp ios/docs/battle-observation.md "$build_dir/battle-observation.md"
cp ios/docs/enemy-action-observation.md "$build_dir/enemy-action-observation.md"
cp ios/docs/enemy-selector-analysis.md "$build_dir/enemy-selector-analysis.md"
cp ios/docs/enemy-dispatch-analysis.md "$build_dir/enemy-dispatch-analysis.md"
cp ios/docs/enemy-damage-analysis.md "$build_dir/enemy-damage-analysis.md"
cp ios/docs/assist-recovery.md "$build_dir/assist-recovery.md"
cp ios/docs/unmatchable-recovery.md "$build_dir/unmatchable-recovery.md"
cp ios/docs/team-turn-planning.md "$build_dir/team-turn-planning.md"
cp ios/docs/member-attack-planning.md "$build_dir/member-attack-planning.md"
cp ios/docs/master-rainbow.md "$build_dir/"
cp ios/docs/four-player-auto.md "$build_dir/"
cp ios/docs/solver-search-replay.md "$build_dir/solver-search-replay.md"
cp ios/docs/coral-b4-2026-11-19.md "$build_dir/coral-b4-2026-11-19.md"
cp ios/docs/coral-b4-2026-11-20.md "$build_dir/"
cp ios/docs/coral-b5-2026-11-20.md "$build_dir/coral-b5-2026-11-20.md"
cp "ios/targets/orbs-${target_version}.json" "$build_dir/orb-target.json"
cp "ios/targets/stage-${target_version}.json" "$build_dir/stage-target.json"
cp "ios/targets/four-${target_version}.json" "$build_dir/four-target.json"
mkdir -p "$build_dir/third_party/pazusoba"
cp ios/third_party/pazusoba/LICENSE ios/third_party/pazusoba/NOTICE.md "$build_dir/third_party/pazusoba/"
mkdir -p "$build_dir/third_party/PADDashFormation" "$build_dir/editor-source/assets"
cp ios/editor/assets/awoken.png ios/editor/assets/latent.png ios/editor/assets/badge.png ios/editor/assets/card-frame.png ios/editor/assets/NOTICE.md ios/editor/assets/PADDashFormation-LICENSE "$build_dir/third_party/PADDashFormation/"
cp ios/editor/*.js ios/editor/*.json ios/editor/editor.html "$build_dir/editor-source/"
cp ios/editor/assets/* "$build_dir/editor-source/assets/"
cp ios/tools/generate_editor.py ios/tools/target_config.py ios/tools/update_editor_catalog.py ios/tools/update_team_catalog.py ios/tools/editor_supplement.py "$build_dir/editor-source/"
mkdir -p "$build_dir/data/editor-supplement"
cp ios/data/editor-supplement/*.json "$build_dir/data/editor-supplement/"
mkdir -p "$build_dir/tools"
cp -R ios/tools/solver-replay "$build_dir/tools/"
cp ios/tools/compare_team_dungeon.js "$build_dir/tools/"
cp ios/tools/generate_coral_fixed_plan.py "$build_dir/tools/"
cp ios/tools/verify_coral_first_waves.py "$build_dir/tools/"
cp ios/editor/dungeon-guides.json "$build_dir/dungeon-guides.json"
mkdir -p "$build_dir/research"
cp ios/research/four-player-auto-20261205.json "$build_dir/research/"
cp ios/research/four-player-auto-route-20261205.json "$build_dir/research/"
cp ios/research/four-player-auto-loading-20261205.json "$build_dir/research/"
cp ios/research/four-player-draft-20261206.json "$build_dir/research/"
cp ios/research/four-player-stop-20261207.json "$build_dir/research/"
cp ios/research/four-player-recovery-20261207.json "$build_dir/research/"
cp ios/research/four-player-handoff-20261207.json "$build_dir/research/"
cp ios/research/four-player-combo-revival-20261207.json "$build_dir/research/"
cp ios/research/four-player-recovery-fixes-20261208.json "$build_dir/research/"
cp ios/research/four-player-healing-20261208.json "$build_dir/research/"
cp ios/research/four-player-long-match-20261208.json "$build_dir/research/"
cp ios/research/four-player-dain-hearts-20261209.json "$build_dir/research/"
cp ios/research/device-regressions-20261206.json "$build_dir/research/"
cp ios/research/master-rainbow-20261206.json "$build_dir/research/"
cp ios/research/orb-cascade-shapes-20261205.json ios/research/orb-cascade-shapes-board-20261205.json "$build_dir/research/"
cp ios/research/attack-shapes-20261205.json "$build_dir/research/"
cp ios/research/stage-progression-20261128.json "$build_dir/research/"
cp ios/research/stage-progression-followup-20261128.json "$build_dir/research/"
cp ios/research/stage-entry-20261129.json "$build_dir/research/"
cp ios/research/stage-clear-tips-20261129.json "$build_dir/research/"
cp ios/research/stage-result-sale-20261129.json ios/research/stage-teams-20261129.json "$build_dir/research/"
cp ios/research/stage-sale-preservation-20261129.json "$build_dir/research/"
cp ios/research/stage-breath-followup-20261129.json "$build_dir/research/"
cp ios/research/stage-result-animations-20261129.json "$build_dir/research/"
cp ios/research/stage-light-result-20261129.json "$build_dir/research/"
cp ios/research/stage-resume-special-level-20261129.json "$build_dir/research/"
cp ios/research/address-update-23.6.1.json ios/research/orb-combo-badge-20261115.json "$build_dir/research/"
cp ios/research/fixed-plan-23.6.1.json ios/research/coral-fixed-variants-20261117.json "$build_dir/research/"
cp ios/research/coral-b2-unmatchable-20261119.json ios/research/unmatchable-recovery-20261119.json "$build_dir/research/"
cp ios/research/coral-b4-20261119.json "$build_dir/research/"
cp ios/research/coral-b4-20261120.json ios/research/coral_b4_fixtures.h ios/research/coral_b4_six_fours_probe.cpp "$build_dir/research/"
cp ios/research/coral-b5-20261120.json ios/research/coral_b5_fixtures.h ios/research/coral_b5_six_fours_probe.cpp "$build_dir/research/"
cp ios/research/coral_b2_unmatchable_probe.cpp "$build_dir/research/"
cp ios/research/orb-shape-simulation-20261106.json ios/research/orb-shape-results-20261106.json ios/research/orb-shape-recovery-results-20261106.json ios/research/orb-shape-holdout-20261106.json "$build_dir/research/"
cp ios/research/orb_shape_simulation.cpp ios/research/orb_shape_simulation.py ios/research/orb_shape_hint_audit.cpp "$build_dir/research/"
cp ios/research/orb_timed_fishing_probe.cpp "$build_dir/research/"
cp ios/research/orb_history_probe.cpp ios/research/orb_history_benchmark.py "$build_dir/research/"
cp ios/research/orb-multifishing-native-20261107.json ios/research/solver-fishing-gap-20261107.json ios/research/solver-route-review-20261107.json "$build_dir/research/"
cp ios/research/solver-colors-spinner-20261107.json ios/research/solver-native-rules-20261107.json "$build_dir/research/"
cp ios/research/solver-four-spinners-20261107.json ios/research/solver-single-spinner-20261107.json "$build_dir/research/"
cp ios/research/badge-catalog-20261107.json ios/research/formation-badges-20261107.json "$build_dir/research/"
cp ios/research/solo-team-model-20261101.json "$build_dir/research/"
cp ios/research/catalog-refresh-20261128.json "$build_dir/research/"
cp ios/research/magnard-combo-20261127.json "$build_dir/research/"
cp ios/research/assist-recovery-turn-20261201.json "$build_dir/research/"
cp ios/research/healing-planning-20261201.json "$build_dir/research/"
cp ios/research/attack-planning-20261204.json "$build_dir/research/"
cp ios/research/eight-player-cup-20261102.json "$build_dir/research/"
cp ios/research/orb-auto-readiness-stop-20261102.json "$build_dir/research/"
cp ios/research/solver-beam-crash-20261107.json "$build_dir/research/"
cp ios/research/orb-eight-skill-resume-20261102.json "$build_dir/research/"
cp ios/research/team-skill-dungeon-20261101.json "$build_dir/research/"
cp ios/research/orb-enemy-selector-20261101.json ios/research/orb-enemy-dispatch-20261101.json ios/research/orb-enemy-damage-20261101.json "$build_dir/research/"
cp ios/research/pazusoba_probe.cpp ios/research/pazusoba_benchmark.py ios/research/pazusoba-results.json "$build_dir/research/"
cp ios/research/orb-shape-0407.json "$build_dir/research/"
cp ios/research/orb_multi_cache_probe.cpp ios/research/orb_shape_policy_probe.cpp ios/research/orb_shape_cost_probe.cpp ios/research/orb_square_policy_probe.cpp "$build_dir/research/"
cp ios/research/solver-policy-cache-20261111.json ios/research/solver-square-recovery-20261111.json "$build_dir/research/"
cp ios/research/orb_shape_probe.cpp ios/research/orb_shape_benchmark.py ios/research/orb-shape-results.json "$build_dir/research/"
cp ios/research/orb-spinner-20261030.json ios/research/orb-shape-results-057.json "$build_dir/research/"
cp ios/research/orb_thorn_probe.cpp ios/research/orb_thorn_benchmark.py ios/research/orb-thorn-results-058.json "$build_dir/research/"
cp ios/research/orb-shape-thorn-20261030.json ios/research/orb-shape-thorn-feasibility-0510.json ios/research/orb-shape-thorn-results-0510.json ios/research/orb-shape-results-0510.json "$build_dir/research/"
cp ios/research/orb_recorded_shape_probe.cpp ios/research/orb_recorded_shape_benchmark.py ios/research/orb_lowhp_reachability_probe.cpp ios/research/orb_dense_heart_probe.cpp "$build_dir/research/"
cp ios/research/orb-poison-20261030.json ios/research/orb-poison-results-0511.json ios/research/orb_poison_probe.cpp ios/research/orb_poison_benchmark.py "$build_dir/research/"
cp ios/research/orb-multiplayer-20261031.json ios/research/halloween-ciel-579537-native.json "$build_dir/research/"
cp ios/research/orb-multiplayer-leaders-20261031.json ios/research/orb-multiplayer-next-board-20261031.json "$build_dir/research/"
cp ios/research/orb-multiplayer-leader-capacity-20261031.json "$build_dir/research/"
cp ios/research/orb-multiplayer-peer-exit-20261031.json "$build_dir/research/"
cp ios/research/orb-multiplayer-entry-20261031.json "$build_dir/research/"
cp ios/research/orb-multiplayer-solo-20261031.json ios/research/orb-spinner-search-20261031.json ios/research/orb_spinner_search_benchmark.py "$build_dir/research/"
cp ios/research/orb-dense-spinner-20261031.json "$build_dir/research/"
cp ios/research/orb-opening-read-20261101.json ios/research/orb-battle-observation-20261101.json "$build_dir/research/"
cp ios/research/orb-assist-recovery-20261101.json "$build_dir/research/"
cp ios/research/orb-assist-charge-20261112.json "$build_dir/research/"
cp ios/research/orb-enemy-actions-20261101.json "$build_dir/research/"
cp ios/data/fixed-leader-skills.json "$build_dir/research/"
cp ios/research/orb-0511-log-analysis-20261030.json ios/research/orb-0511-logs-20261030.json ios/research/orb_0511_log_analysis.py "$build_dir/research/"
cp "ios/targets/battle-${target_version}.json" "$build_dir/battle-target.json"
cp "ios/targets/pad-${target_version}.json" "$build_dir/target.json"
# Historical notes retain their original evidence; never redirect their links
# to the newly selected binary's descriptor.
mkdir -p "$build_dir/targets"
cp ios/targets/current.json "$build_dir/targets/"
for hist_ver in $(python3 -c "import json; print(' '.join(json.load(open('ios/targets/current.json'))['historical_versions']))"); do
    for kind in pad battle orbs stage four; do
        [ -f "ios/targets/${kind}-${hist_ver}.json" ] && cp "ios/targets/${kind}-${hist_ver}.json" "$build_dir/targets/"
    done
done
cp LICENSE "$build_dir/LICENSE"

rm "$build_dir/PHBattleNative.o" "$build_dir/PHTimer.o" "$build_dir/PHMusic.o" "$build_dir/PHOrbNative.o" "$build_dir/PHOrbSession.o" "$build_dir/PHOrbSolver.o" "$build_dir/PHStageNative.o" "$build_dir/PHStageSession.o" "$build_dir/PHFourNative.o" "$build_dir/PHFourSession.o"

python3 ios/tools/release_metadata.py finalize "$build_dir" --minimum-ios "$min_version"
