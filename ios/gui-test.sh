#!/usr/bin/env bash
set -euxo pipefail

repo_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$repo_dir"
gui_scope="${PH_GUI_SCOPE:-full}"
case "$gui_scope" in full|stage) ;; *) echo "Unsupported GUI scope: $gui_scope" >&2; exit 1 ;; esac
build_dir="$repo_dir/build/ios-ui-tests"
app_dir="$build_dir/OverlayProbe.app"
mkdir -p "$app_dir/Frameworks"
cp ios/templates/ishida-uryu-gamewith-574233/team-plan.json "$app_dir/team-plan.json"
cp ios/templates/eight-player-thanks-2026/activity-profile.json "$app_dir/eight-activity.json"
cp ios/templates/coral-fixed-gamewith-585607/fixed-plan.json "$app_dir/coral-fixed-plan.json"
python3 ios/tools/release_metadata.py header
python3 ios/tools/generate_target.py
python3 ios/tools/generate_battle.py
python3 ios/tools/generate_orbs.py
python3 ios/tools/generate_stage.py
python3 ios/tools/generate_four.py
python3 ios/tools/generate_editor.py
python3 ios/tools/generate_leaders.py
sdk_path="$(xcrun --sdk iphonesimulator --show-sdk-path)"
sdk_version="$(xcrun --sdk iphonesimulator --show-sdk-version)"
clang_path="$(xcrun --sdk iphonesimulator --find clang)"
architecture="$(uname -m)"
run_limited() {
    local timeout_seconds="$1"
    shift
    python3 - "$timeout_seconds" "$@" <<'PY'
import subprocess
import sys
try:
    result = subprocess.run(sys.argv[2:], timeout=int(sys.argv[1]))
except subprocess.TimeoutExpired:
    raise SystemExit("Simulator command timed out: " + " ".join(sys.argv[2:]))
raise SystemExit(result.returncode)
PY
}

for native in PHBattleNative PHTimer PHMusic PHOrbNative PHOrbSession PHStageNative PHStageSession PHFourNative PHFourSession; do
"$clang_path" -arch "$architecture" -isysroot "$sdk_path" -mios-simulator-version-min=16.0 \
    -std=c++17 -fobjc-arc -fblocks -fexceptions -O2 -Wall -Wextra -Werror \
    -Wno-unused-parameter -Wno-unused-const-variable -Iios/src -Iios/generated \
    -c "ios/src/$native.mm" -o "$build_dir/$native.o"
done

"$clang_path" -arch "$architecture" -isysroot "$sdk_path" -mios-simulator-version-min=16.0 \
    -std=c++17 -O2 -Wall -Wextra -Werror -Iios/src -c ios/src/PHOrbSolver.cpp -o "$build_dir/PHOrbSolver.o"

"$clang_path" -arch "$architecture" -isysroot "$sdk_path" -mios-simulator-version-min=16.0 \
    -std=gnu11 -fobjc-arc -fblocks -O2 -Wall -Wextra -Werror \
    -Wno-unused-parameter -Wno-unused-const-variable -dynamiclib \
    -install_name @rpath/PADCheaperTest.dylib -Iios/src -Iios/generated \
    ios/src/PHCodec.m ios/src/PHSaveState.m ios/src/PHDeckPersistence.m ios/src/PHUnlockRestoration.m ios/src/PHMemory.m ios/src/PHIdentity.m ios/src/PHConfiguration.m \
    ios/src/PHTarget.m ios/src/PHOverlay.m ios/src/PHStageController.m ios/src/PHRuntime.m ios/src/PHFormationController.m ios/src/PHFormationModel.m ios/src/PHBCTexture.c \
    ios/src/PHInputModel.c ios/src/PHBattleModel.c ios/src/PHBattlePreset.c ios/src/PHBattleSession.m ios/src/PHBadgeModel.c ios/src/PHBadges.m \
    ios/src/PHTimerModel.c ios/src/PHOrbModel.c ios/src/PHOrbController.m ios/src/PHOrbPlanning.m ios/src/PHOrbRules.m ios/src/PHOrbRuleEditor.m ios/src/PHOrbRecoveryEditor.m ios/src/PHOrbProfiles.m ios/src/PHOrbEight.m ios/src/PHOrbProfileEditor.m ios/src/PHOrbDungeonReport.m \
    "$build_dir/PHOrbNative.o" "$build_dir/PHOrbSession.o" "$build_dir/PHOrbSolver.o" \
    "$build_dir/PHBattleNative.o" "$build_dir/PHTimer.o" "$build_dir/PHMusic.o" "$build_dir/PHStageNative.o" "$build_dir/PHStageSession.o" \
    "$build_dir/PHFourNative.o" "$build_dir/PHFourSession.o" -lc++ -lz \
    -framework Foundation -framework CoreFoundation -framework UIKit -framework CoreGraphics -framework QuartzCore -framework WebKit -framework UniformTypeIdentifiers \
    -o "$app_dir/Frameworks/PADCheaperTest.dylib"
"$clang_path" -arch "$architecture" -isysroot "$sdk_path" -mios-simulator-version-min=16.0 \
    -std=gnu11 -fobjc-arc -fblocks -Wall -Wextra -Werror -Wno-unused-parameter \
    -Iios/src -Iios/generated ios/tests/overlay_probe.m -framework Foundation -framework UIKit -framework CoreGraphics -framework WebKit -o "$app_dir/OverlayProbe"

python3 - "$app_dir" "$gui_scope" <<'PY'
from pathlib import Path
import json
import plistlib
import sys

app = Path(sys.argv[1])
current = json.loads(Path('ios/targets/current.json').read_text(encoding='utf-8'))
target = json.loads(Path(f"ios/targets/pad-{current['version']}.json").read_text(encoding='utf-8'))['target']
info = {
    "CFBundleIdentifier": target['bundle_id'],
    "CFBundleName": "PADCheaper GUI Probe",
    "CFBundleExecutable": "OverlayProbe",
    "CFBundlePackageType": "APPL",
    "CFBundleShortVersionString": target['marketing_version'],
    "CFBundleVersion": target['ios_build'],
    "MinimumOSVersion": "16.0",
    "LSRequiresIPhoneOS": True,
    "PHProbeScope": sys.argv[2],
    "UIDeviceFamily": [1, 2],
    "UILaunchScreen": {},
    "UISupportedInterfaceOrientations": ["UIInterfaceOrientationPortrait", "UIInterfaceOrientationLandscapeLeft", "UIInterfaceOrientationLandscapeRight"],
    "UIApplicationSceneManifest": {
        "UIApplicationSupportsMultipleScenes": False,
        "UISceneConfigurations": {"UIWindowSceneSessionRoleApplication": [{
            "UISceneConfigurationName": "Default", "UISceneDelegateClassName": "PHProbeSceneDelegate",
        }]},
    },
}
(app / "Info.plist").write_bytes(plistlib.dumps(info))
PY
codesign --force --sign - --timestamp=none "$app_dir/Frameworks/PADCheaperTest.dylib"
codesign --force --sign - --timestamp=none "$app_dir"

runtime_id="$(xcrun simctl list runtimes --json | python3 -c '
import json, sys
def version(value):
    parts = tuple(map(int, value.split(".")))
    return parts + (0,) * (3 - len(parts))
sdk = version(sys.argv[1])
available = [r for r in json.load(sys.stdin)["runtimes"] if r.get("isAvailable") and r["identifier"].startswith("com.apple.CoreSimulator.SimRuntime.iOS-") and version(r["version"]) <= sdk]
if not available:
    raise SystemExit("No available iOS Simulator runtime compatible with SDK " + sys.argv[1])
available.sort(key=lambda r: version(r["version"]))
print(available[-1]["identifier"])
' "$sdk_version")"
device_type="$(xcrun simctl list --json | python3 -c '
import json, sys
inventory = json.load(sys.stdin)
phones = [t for t in inventory["devicetypes"] if t.get("productFamily") == "iPhone"]
preferred = [t for t in phones if t["name"] in ("iPhone 17", "iPhone 16", "iPhone 15")]
print((preferred or phones)[-1]["identifier"])
')"
device_id="$(run_limited 90 xcrun simctl create 'PADCheaper GUI probe' "$device_type" "$runtime_id")"
cleanup() {
    run_limited 30 xcrun simctl shutdown "$device_id" >/dev/null 2>&1 || true
    run_limited 30 xcrun simctl delete "$device_id" >/dev/null 2>&1 || true
}
trap cleanup EXIT
run_limited 90 xcrun simctl boot "$device_id"
# Fresh hosted runners (especially Intel) can spend over three minutes migrating simulator data.
run_limited 420 xcrun simctl bootstatus "$device_id" -b
# Cold simulator SpringBoard can take nearly a minute to accept status_bar overrides.
run_limited 120 xcrun simctl status_bar "$device_id" override --time '9:41' --batteryState charged --batteryLevel 100 || \
    echo "Warning: simctl status_bar override failed or timed out; continuing." >&2
run_probe() {
    local probe_app="$1" bundle_id="$2" prefix="$3" install_mode="${4:-install}"
    if [ "$install_mode" != skip-install ]; then
        # First install on a freshly booted simulator took ~45s even on ARM64
        # (CI #311) and timed out at 45s on Intel (CI #324) while installd settles.
        if ! run_limited 180 xcrun simctl install "$device_id" "$probe_app"; then
            run_limited 120 xcrun simctl install "$device_id" "$probe_app"
        fi
    fi
    local container_dir report_path phase portrait_done=0 landscape_done=0
    container_dir="$(run_limited 45 xcrun simctl get_app_container "$device_id" "$bundle_id" data)"
    report_path="$container_dir/Documents/overlay-probe.json"
    if ! run_limited 120 xcrun simctl launch "$device_id" "$bundle_id"; then
        # Cold simulator launch can outlive the client command. Keep a running
        # probe if it already produced evidence; otherwise retry launch once.
        if [ ! -f "$report_path" ]; then
            run_limited 90 xcrun simctl launch "$device_id" "$bundle_id"
        fi
    fi
    # Allow the probe's bounded target-discovery wait plus layout/rotation checks.
    for attempt in $(seq 1 240); do
        if [ -f "$report_path" ]; then
            phase="$(python3 -c 'import json,sys; print(json.load(open(sys.argv[1]))["phase"])' "$report_path")"
            if [ "$phase" = portrait ] && [ "$portrait_done" = 0 ]; then
                cp "$container_dir/Documents/$prefix-portrait.png" "$build_dir/"
                portrait_done=1
            fi
            if [ "$phase" = landscape ] && [ "$landscape_done" = 0 ]; then
                cp "$container_dir/Documents/$prefix-landscape.png" "$build_dir/"
                landscape_done=1
            fi
            if [ "$phase" = done ]; then
                cp "$report_path" "$build_dir/$prefix-probe.json"
                cp "$container_dir/Library/Application Support/PADHelper/status.json" "$build_dir/$prefix-status.json"
                cp "$container_dir"/Documents/*.png "$build_dir/"
                python3 - "$report_path" "$gui_scope" <<'PY'
import json
import sys
report = json.load(open(sys.argv[1]))
if not report["success"] or report.get('scope') != sys.argv[2]:
    raise SystemExit("Overlay probe failed:\n" + "\n".join(report["failures"]))
print("Simulator overlay probe passed; scope=" + sys.argv[2])
PY
                run_limited 45 xcrun simctl terminate "$device_id" "$bundle_id"
                return 0
            fi
        fi
        sleep 1
    done
    if [ -f "$report_path" ]; then
        cp "$report_path" "$build_dir/$prefix-probe.json"
        cat "$report_path"
    fi
    return 1
}

if [ "$gui_scope" = full ]; then
    run_probe "$app_dir" jp.gungho.pad overlay
fi

restart_probe() {
    local probe_app="$1" bundle_id="$2" prefix="$3" container_dir
    container_dir="$(run_limited 45 xcrun simctl get_app_container "$device_id" "$bundle_id" data)"
    python3 - "$container_dir" <<'PY'
from pathlib import Path
import sys

container = Path(sys.argv[1])
root = container / "Library/Application Support/PADHelper"
(root / "formation-restart.json").write_bytes((root / "formations.json").read_bytes())
(container / "Documents/overlay-probe.json").unlink()
PY
    run_probe "$probe_app" "$bundle_id" "$prefix-restart" skip-install
}

if [ "$gui_scope" = full ]; then
    restart_probe "$app_dir" jp.gungho.pad overlay
fi

# PAD itself uses the legacy AppDelegate window. A second install also models
# LC's rewritten bundle ID, while still exercising the exact same runtime.
legacy_app="$build_dir/LegacyProbe.app"
cp -R "$app_dir" "$legacy_app"
python3 - "$legacy_app" <<'PY'
from pathlib import Path
import plistlib
import sys

app = Path(sys.argv[1])
info = plistlib.loads((app / "Info.plist").read_bytes())
info.pop("UIApplicationSceneManifest")
info["CFBundleIdentifier"] = "com.example.PADCheaperLegacyProbe"
info["CFBundleName"] = "PADCheaper legacy window probe"
info["PHProbeLegacy"] = True
(app / "Info.plist").write_bytes(plistlib.dumps(info))
(app / "LCAppInfo.plist").write_bytes(plistlib.dumps({
    "doUseLCBundleId": True, "LCOrignalBundleIdentifier": "jp.gungho.pad",
}))
PY
codesign --force --sign - --timestamp=none "$legacy_app"
run_probe "$legacy_app" com.example.PADCheaperLegacyProbe legacy
if [ "$gui_scope" = full ]; then
    restart_probe "$legacy_app" com.example.PADCheaperLegacyProbe legacy
fi
