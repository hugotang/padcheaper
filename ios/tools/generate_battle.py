#!/usr/bin/env python3
"""Emit the battle descriptor; reject incomplete fingerprints and invalid RVAs."""
import hashlib
import json
from pathlib import Path
import re


def generate(manifest):
    if manifest["schema"] != 1 or manifest["target_id"] != "jp.gungho.pad-ios-23.6.1-107553":
        raise ValueError("Unsupported battle target")
    if manifest["gate"] != {"entry_categories": "all-except-multiplayer", "source_modes_default": [0], "multiplayer_modes_default": [0],
                            "write_scope": "single-player-only", "excluded_entry_modes": [7, 10, 11], "multiplayer_override": False,
                            "multiplayer_latch": "until-battle-exit", "unsupported_banked_multiplayer": [1, 4], "supported_banked_multiplayer": [],
                            "runtime_configuration": "battle", "player_input_phase": 2,
                            "automatic_entry_phase": 0, "automatic_entry_window": "fresh-wave-zero-intro"}:
        raise ValueError("Battle gate differs from the reviewed prototype")
    if manifest["input"] != {
        "manager_pointer_rva": "0x2ac7858", "slots_per_bank": 5, "record_bytes": 264,
        "frame_bank_offset": 1320, "snapshot_bytes": 2642, "event_bytes_offset": 213,
        "frame_tracking_offset": 219, "raw_deferred_tap_offset": 220, "raw_touch_pointer_offset": 248,
        "raw_count_offset": 2640, "frame_count_offset": 2641, "drag_pointer_impl_offset": "0x988b8"
    } or manifest["fields"]["PHBattleInputRVA"] != manifest["input"]["manager_pointer_rva"] or \
            manifest["fields"]["PHBattleDragPointerOffset"] != manifest["input"]["drag_pointer_impl_offset"]:
        raise ValueError("Input layout differs from the reviewed native handlers")
    lines = ["// Generated from ios/targets/battle-23.6.1.json. Do not edit.", "#pragma once",
             "#include <stdint.h>", "#include <stddef.h>"]
    member_layout = {
        "PHBattleBaseIDOffset": 0x5b0, "PHBattleAssistIDOffset": 0x5b2,
        "PHBattleEffectiveAssistOffset": 0x59e, "PHBattleAssistStateOffset": 0x1d8,
        "PHBattleDungeonMemberFlagsOffset": 0x21,
        "PHBattleDungeonTypeOffset": 0x24, "PHBattleMemberExperienceOffset": 0xe8,
        "PHBattleCatalogExperienceOffset": 0x48, "PHBattleCatalogExperienceCurveOffset": 0x4c,
        "PHBattleFormOffset": 0x118, "PHBattleTempIDOffset": 0xf8, "PHBattleTempTurnsOffset": 0x108,
    }
    if any(int(manifest["fields"].get(name, "0"), 0) != offset for name, offset in member_layout.items()):
        raise ValueError("Member source/effective layout differs from PAD 23.6.1")
    for name, value in manifest["fields"].items():
        if not re.fullmatch(r"PHBattle[A-Za-z0-9]+", name):
            raise ValueError("Invalid field name")
        number = int(value, 0)
        if not 0 < number < 0x3000000:
            raise ValueError(f"Invalid field {name}")
        lines.append(f"static const uintptr_t {name} = 0x{number:x}u;")
    required = {"PHBattleSet16RVA", "PHBattleRebuildMemberRVA", "PHBattleRefreshTeamRVA",
                "PHBattleDigestRVA", "PHBattleMaxChargeRVA", "PHBattleRadiusRVA", "PHBattleDecode32RVA",
                "PHBattleSet32RVA", "PHBattleDismissDialogRVA", "PHBattleWaitTimerRVA",
                "PHBattleSetByteRVA", "PHBattleAllocateRVA", "PHBattleReleaseRVA",
                "PHBattleTeamAwakeningRVA", "PHBattleTeamLatentRVA", "PHBattleCurrentBadgeRVA",
                "PHBattleBadgeBoostRVA", "PHBattleAdvanceTeamRVA", "PHBattleAdvanceMemberRVA", "PHBattleMemberHasSkillRVA",
                "PHBattleTeamSizeRVA", "PHBattleSoloRulesRVA", "PHBattleSharedHelperRVA", "PHBattleSharedLeaderRVA",
                "PHBattleSwitchTeamRVA", "PHBattleMaximumHPRVA", "PHBattleAdjustHPRVA",
                "PHBattleScriptCompileGuardRVA", "PHBattleScriptDispatchGuardRVA",
                "PHBattleScriptPartyGuardRVA", "PHBattleAllocatorLayoutGuardRVA",
                "PHBattleAssistBuildGuardRVA", "PHBattleAssistCopyGuardRVA", "PHBattleAssistInitGuardRVA",
                "PHBattleAssistDisableGuardRVA", "PHBattleSpecialLevelRuleGuardRVA", "PHBattleDungeonTypeGuardRVA",
                "PHBattleSpecialLevelBranchGuardRVA", "PHBattleSpecialLevelRebuildGuardRVA",
                "PHBattleMemberExperienceGuardRVA", "PHBattleExperienceLevelGuardRVA", "PHBattleExperienceThresholdGuardRVA"}
    guards = manifest["guards"]
    if len(guards) != len(required) or {g["name"] for g in guards} != required:
        raise ValueError("Incomplete or duplicate battle call guards")
    for guard in guards:
        rva = int(guard["rva"], 0)
        if int(guard["va"], 0) - 0x100000000 != rva or not 0x4000 <= rva < 0x1110000:
            raise ValueError("Invalid call RVA")
        raw = bytes.fromhex(guard["bytes"])
        if len(raw) != guard["length"] or len(raw) != 64 or hashlib.sha256(raw).hexdigest() != guard["sha256"]:
            raise ValueError("Invalid call fingerprint")
        lines.append(f"static const uintptr_t {guard['name']} = 0x{rva:x}u;")
    lines += ["typedef struct { uintptr_t rva; uint8_t bytes[64]; } PHBattleTextGuard;",
              "static const PHBattleTextGuard PHBattleTextGuards[] = {"]
    for guard in guards:
        raw = bytes.fromhex(guard["bytes"])
        lines.append("    {0x%xu, {%s}}," % (int(guard["rva"], 0), ", ".join(f"0x{x:02x}" for x in raw)))
    lines += ["};", "static const size_t PHBattleTextGuardCount = sizeof(PHBattleTextGuards) / sizeof(PHBattleTextGuards[0]);"]
    return "\n".join(lines) + "\n"


if __name__ == "__main__":
    manifest = json.loads(Path("ios/targets/battle-23.6.1.json").read_text(encoding="utf-8"))
    output = Path("ios/generated/PHBattleGenerated.h")
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text(generate(manifest), encoding="utf-8", newline="\n")
    print(f"Generated {output}")
