#!/usr/bin/env python3
"""Static consistency checker for PAD iOS target manifests, generated headers,
source/test references, and optional Mach-O binary byte-for-byte verification.

Usage:
  python3 ios/tools/check_target_consistency.py
  python3 ios/tools/check_target_consistency.py --require-generated
  python3 -I ios/tools/check_target_consistency.py --binary build/ios-address-23.7.0/23.7.0/pad
"""
import argparse
import hashlib
import json
from pathlib import Path
import re
import struct
import sys

ROOT = Path(__file__).resolve().parents[2]
TOOLS_DIR = ROOT / "ios/tools"
if str(TOOLS_DIR) not in sys.path:
    sys.path.insert(0, str(TOOLS_DIR))
import target_config  # noqa: E402

KINDS = ("pad", "battle", "orbs", "stage", "four")
GENERATED_HEADERS = {
    "pad": "PHTargetGenerated.h",
    "battle": "PHBattleGenerated.h",
    "orbs": "PHOrbGenerated.h",
    "stage": "PHStageGenerated.h",
    "four": "PHFourGenerated.h",
}
REMOVED_GUARD_HEADERS = (
    "PHOrbAttackGuards.h",
    "PHOrbEnemyTurnGuards.h",
    "PHOrbFixedNativeGuards.h",
    "PHOrbFourGuards.h",
    "PHOrbFourRevivalGuards.h",
    "PHOrbHealingGuards.h",
    "PHOrbMasterGuards.h",
)
# Non-generated C/C++ constants whose names match the PH*Offset/Size/Key pattern.
NON_GENERATED_SYMBOLS = {
    "PHBattleAssistDescriptorSize",
    "PHBattleProfileSize",
    "PHOrbDungeonRecordKey",
}
VERSION_DECOUPLED_TOOLS = (
    "ios/build.sh",
    "ios/gui-test.sh",
    "ios/tools/generate_target.py",
    "ios/tools/generate_battle.py",
    "ios/tools/generate_orbs.py",
    "ios/tools/generate_stage.py",
    "ios/tools/generate_four.py",
    "ios/tools/generate_editor.py",
    "ios/tools/release_metadata.py",
)

PAD_FIELD_SYMBOL_MAP = {
    "save_fields": {
        "player_id": "PHPlayerIDOffset",
        "primary_decks": "PHPrimaryDecksOffset",
        "secondary_decks": "PHSecondaryDecksOffset",
        "primary_count": "PHPrimaryCountOffset",
        "secondary_count": "PHSecondaryCountOffset",
        "max_decks": "PHMaxDecksOffset",
        "skin_owned_bitmap": "PHSkinOwnedOffset",
        "bgm_owned_bitmap": "PHBGMOwnedOffset",
        "entry_count": "PHEntryCountOffset",
        "entry_pointer": "PHEntryPointerOffset",
        "edit_dirty": "PHEditDirtyOffset",
        "badge_table": "PHBadgeTableOffset",
        "badge_end": "PHBadgeEndOffset",
        "badge_count": "PHBadgeCountOffset",
        "badge_owned_bitmap": "PHBadgeOwnedOffset",
        "music_descriptor": "PHMusicDescriptorOffset",
        "music_string_object": "PHMusicStringObjectOffset",
        "music_selected_deck": "PHMusicSelectedDeckOffset",
        "music_clear_buckets": "PHMusicClearBucketsOffset",
        "music_clear_records": "PHMusicClearRecordsOffset",
        "api_context_pointer": "PHAPIContextPointerOffset",
    },
    "runtime_fields": {
        "timer_impl": "PHTimerImplOffset",
        "timer_flags": "PHTimerFlagsOffset",
        "timer_pending": "PHTimerPendingOffset",
        "timer_dialog": "PHTimerDialogOffset",
        "timer_hold": "PHTimerHoldOffset",
        "timer_scene_id": "PHTimerSceneIDOffset",
        "api_active_request": "PHAPIActiveRequestOffset",
        "api_error": "PHAPIErrorOffset",
        "music_boss_wave": "PHMusicBossWaveOffset",
        "music_effect": "PHMusicEffectOffset",
        "music_override": "PHMusicOverrideOffset",
        "music_target": "PHMusicTargetOffset",
    },
}


def integer(value):
    return int(value, 0) if isinstance(value, str) else int(value)


def collect_json_guards(obj, prefix=""):
    """Collect all {rva, bytes|bytes_hex} guard dicts in deterministic order."""
    out = []
    if isinstance(obj, dict):
        if "rva" in obj and ("bytes" in obj or "bytes_hex" in obj):
            out.append((prefix, obj))
        else:
            for k, v in obj.items():
                out.extend(collect_json_guards(v, f"{prefix}.{k}" if prefix else k))
    elif isinstance(obj, list):
        for i, item in enumerate(obj):
            out.extend(collect_json_guards(item, f"{prefix}[{i}]"))
    return out


def collect_manifest_symbols(manifests):
    """Derive the complete set of generated scalar C symbols from the 5 JSON manifests."""
    symbols = {
        "PHTargetID",
        "PHTargetBundleID",
        "PHTargetVersion",
        "PHTargetBuild",
        "PHTargetUUIDString",
        "PHTargetUUID",
        "PHTargetTextSize",
        "PHCompatibleDataTargets",
        "PHCompatibleDataTargetCount",
        "PHSaveRVA",
        "PHGameMainRVA",
        "PHSceneTableRVA",
        "PHNetworkStateRVA",
        "PHNetworkPhaseRVA",
        "PHSaveDecksRequestID",
        "PHMusicSetRVA",
        "PHMusicRefreshRVA",
        "PHMusicAudioRVA",
        "PHDrawFrameRVA",
        "PHRestoreBackgroundRVA",
    }
    pad = manifests["pad"]
    for section, mapping in PAD_FIELD_SYMBOL_MAP.items():
        container = pad["globals"].get(section) if section == "save_fields" else pad.get(section)
        if isinstance(container, dict):
            for k, sym in mapping.items():
                if k in container:
                    symbols.add(sym)

    for kind in ("battle", "orbs"):
        data = manifests[kind]
        for key in data.get("fields", {}):
            symbols.add(key)
        for key in data.get("functions", {}):
            symbols.add(key)
        for key in data.get("constants", {}):
            symbols.add(key)
        for guard in data.get("guards", []):
            name = guard.get("name")
            if isinstance(name, str) and name.startswith(("PHBattle", "PHOrb")):
                symbols.add(name)

    # Extra symbols generated by generate_orbs.py
    if "PHOrbFourRevivalSerialRVA" in manifests["orbs"].get("fields", {}):
        symbols.add("FourRevivalSerialRVA")
    if "PHOrbFourRevivalSerialKey" in manifests["orbs"].get("fields", {}):
        symbols.add("FourRevivalSerialKey")

    for kind in ("stage", "four"):
        for key in manifests[kind].get("symbols", {}):
            symbols.add(key)

    return symbols


def parse_macho_header(binary: bytes):
    if len(binary) < 32:
        raise ValueError("Mach-O binary is too small")
    magic, cputype, cpusubtype, filetype, ncmds, sizeofcmds, _flags, _ = struct.unpack_from("<IIIIIIII", binary, 0)
    if magic != 0xFEEDFACF:
        raise ValueError(f"Expected 64-bit little-endian Mach-O (0xfeedfacf), got {hex(magic)}")
    off = 32
    segments = {}
    uuid_str = None
    cryptid = None
    for _ in range(ncmds):
        cmd, cmdsize = struct.unpack_from("<II", binary, off)
        if cmd == 0x19:  # LC_SEGMENT_64
            name = binary[off + 8 : off + 24].split(b"\0", 1)[0].decode("ascii", errors="replace")
            vmaddr, vmsize, fileoff, filesize = struct.unpack_from("<QQQQ", binary, off + 24)
            segments[name] = {
                "vmaddr": vmaddr,
                "vmsize": vmsize,
                "fileoff": fileoff,
                "filesize": filesize,
            }
        elif cmd == 0x1B:  # LC_UUID
            u = binary[off + 8 : off + 24].hex().upper()
            uuid_str = f"{u[0:8]}-{u[8:12]}-{u[12:16]}-{u[16:20]}-{u[20:32]}"
        elif cmd == 0x2C:  # LC_ENCRYPTION_INFO_64
            _cryptoff, _cryptsize, cryptid = struct.unpack_from("<III", binary, off + 8)
        off += cmdsize
    return {
        "cputype": cputype,
        "cpusubtype": cpusubtype,
        "filetype": filetype,
        "segments": segments,
        "uuid": uuid_str,
        "cryptid": cryptid,
    }


def check_consistency(root: Path = ROOT, binary_path: Path = None, require_generated: bool = False):
    errors = []
    stats = {}

    # 1. Validate current.json and manifests
    current = target_config.load_current()
    ver = current["version"]
    target_id = current["target_id"]
    compatible = current["compatible_data_targets"]
    historical = current["historical_versions"]

    manifests = {}
    for kind in KINDS:
        path = root / f"ios/targets/{kind}-{ver}.json"
        if not path.is_file():
            errors.append(f"Missing active manifest: {path.relative_to(root)}")
            continue
        manifests[kind] = json.loads(path.read_text(encoding="utf-8"))

    if len(manifests) != len(KINDS):
        return errors, stats

    pad = manifests["pad"]
    pad_target = pad["target"]
    text_limit = target_config.pad_text_limit(pad)
    expected_id = f"{pad_target['bundle_id']}-ios-{pad_target['marketing_version']}-{pad_target['ios_build']}"
    if expected_id != target_id:
        errors.append(f"current.json target_id ({target_id}) != pad-{ver}.json ({expected_id})")
    if pad_target["marketing_version"] != ver:
        errors.append(f"current.json version ({ver}) != pad-{ver}.json ({pad_target['marketing_version']})")

    for kind in ("battle", "orbs", "stage", "four"):
        m_tid = manifests[kind].get("target_id") or manifests[kind].get("target")
        if isinstance(m_tid, str) and m_tid != target_id:
            errors.append(f"{kind}-{ver}.json target_id ({m_tid}) != current.json ({target_id})")

    for hist in historical:
        hp = root / f"ios/targets/pad-{hist}.json"
        if not hp.is_file():
            errors.append(f"Historical pad manifest listed in current.json is missing: {hp.relative_to(root)}")

    # 2. Check ios/release.json agreement
    release = json.loads((root / "ios/release.json").read_text(encoding="utf-8"))
    game_target_desc = release.get("features", {}).get("game_target", "")
    expected_ver_build = f"{ver}/{pad_target['ios_build']}"
    if expected_ver_build not in game_target_desc:
        errors.append(
            f"ios/release.json features.game_target does not contain active '{expected_ver_build}'"
        )

    # 3. Validate every guard entry across all 5 JSON manifests
    all_json_guards = []
    for kind in KINDS:
        entries = collect_json_guards(manifests[kind])
        seen_by_group = {}
        for pfx, entry in entries:
            group = re.sub(r"\[\d+\]$", "", pfx)
            rva = integer(entry["rva"])
            hex_str = entry.get("bytes") or entry.get("bytes_hex")
            try:
                raw = bytes.fromhex(hex_str)
            except ValueError as exc:
                errors.append(f"Invalid hex in {kind}-{ver}.json {pfx}: {exc}")
                continue
            declared_len = entry.get("length")
            if declared_len is not None and int(declared_len) != len(raw):
                errors.append(f"Guard length mismatch in {kind}-{ver}.json {pfx}: declared {declared_len}, got {len(raw)}")
            if rva < 0x4000 or rva + len(raw) > text_limit:
                errors.append(f"Guard RVA out of __TEXT [0x4000, {hex(text_limit)}): {kind}-{ver}.json {pfx} @ {hex(rva)}")
            if "sha256" in entry:
                actual_sha = hashlib.sha256(raw).hexdigest()
                if actual_sha != entry["sha256"]:
                    errors.append(f"Guard SHA-256 mismatch in {kind}-{ver}.json {pfx} @ {hex(rva)}")
            # Reject duplicate names within a named guard list, or duplicate RVAs within an unnamed guard array.
            entry_name = entry.get("name")
            if entry_name:
                seen = seen_by_group.setdefault((group, "name"), set())
                if entry_name in seen:
                    errors.append(f"Duplicate guard name {entry_name} in {kind}-{ver}.json group {group}")
                seen.add(entry_name)
                # Two named guards at the same RVA must agree on bytes.
                rva_bytes = seen_by_group.setdefault((group, "rva_bytes"), {})
                if rva in rva_bytes and rva_bytes[rva] != raw:
                    errors.append(f"Conflicting bytes at shared RVA {hex(rva)} in {kind}-{ver}.json group {group}")
                rva_bytes[rva] = raw
            else:
                seen = seen_by_group.setdefault((group, "rva"), set())
                if rva in seen:
                    errors.append(f"Duplicate guard RVA {hex(rva)} in {kind}-{ver}.json group {group}")
                seen.add(rva)
            all_json_guards.append((kind, pfx, rva, raw))
    stats["json_guards"] = len(all_json_guards)

    # 4. Static hygiene checks across src/, tests/, tools/
    for hdr in REMOVED_GUARD_HEADERS:
        if (root / "ios/src" / hdr).exists():
            errors.append(f"Obsolete standalone guard header still exists: ios/src/{hdr}")

    removed_inc_pat = re.compile(r'#\s*include\s+"(' + "|".join(re.escape(h) for h in REMOVED_GUARD_HEADERS) + r')"')
    text_size_lit_pat = re.compile(r"\b0x111[0c]000u?\b", re.IGNORECASE)
    target_id_lit_pat = re.compile(r'"jp\.gungho\.pad-ios-\d+\.\d+\.\d+-\d+"')
    sym_ref_pat = re.compile(r"\b(PH(?:Target|Battle|Orb|Stage|Four)[A-Za-z0-9_]*(?:RVA|Offset|Size|Key|Stride)|PHTargetTextSize)\b")

    defined_symbols = collect_manifest_symbols(manifests)
    stats["manifest_symbols"] = len(defined_symbols)

    for folder_rel in ("ios/src", "ios/tests"):
        folder = root / folder_rel
        for path in sorted(folder.rglob("*")):
            if path.suffix not in (".h", ".c", ".m", ".mm", ".cpp", ".inc"):
                continue
            text = path.read_text(encoding="utf-8")
            rel = path.relative_to(root).as_posix()
            for m in removed_inc_pat.finditer(text):
                errors.append(f"Removed guard header included in {rel}: {m.group(1)}")
            # Strip line comments before checking for raw literals/symbol refs
            code_lines = []
            for line in text.splitlines():
                code_lines.append(re.sub(r"//.*$", "", line))
            code_only = "\n".join(code_lines)
            if text_size_lit_pat.search(code_only):
                errors.append(f"Hardcoded __TEXT segment size literal in {rel} (use PHTargetTextSize)")
            if folder_rel == "ios/src" and target_id_lit_pat.search(code_only):
                errors.append(f"Hardcoded target_id string in {rel} (use PHTargetID / PHCompatibleDataTargets)")
            for m in sym_ref_pat.finditer(code_only):
                sym = m.group(1)
                if sym not in defined_symbols and sym not in NON_GENERATED_SYMBOLS:
                    errors.append(f"Unresolved generated symbol {sym} referenced in {rel}")

    # Verify version-decoupled build/generator scripts don't hardcode active or historical versions
    # (excluding historical research archive paths like ios/research/*-23.6.1.json).
    ver_pat = re.compile(r"\b(?:" + "|".join(re.escape(v) for v in [ver] + historical) + r")\b")
    for rel in VERSION_DECOUPLED_TOOLS:
        path = root / rel
        if not path.is_file():
            errors.append(f"Missing expected tool/script: {rel}")
            continue
        code_lines = []
        for line in path.read_text(encoding="utf-8").splitlines():
            stripped = line.lstrip()
            if stripped.startswith("#"):
                continue
            cleaned = re.sub(r"ios/research/[^\s\"']+", "", line)
            code_lines.append(cleaned)
        code_only = "\n".join(code_lines)
        if ver_pat.search(code_only):
            errors.append(f"Hardcoded PAD version number found in {rel} (read from ios/targets/current.json instead)")

    # 5. Generated headers check (when present on disk, or always if --require-generated)
    gen_dir = root / "ios/generated"
    guard_hdr_pat = re.compile(
        r'\{(?:"[^"]*",\s*)?(0x[0-9a-fA-F]+)u?,\s*(?:(\d+)u?,\s*)?\{((?:0x[0-9a-fA-F]+,\s*)*0x[0-9a-fA-F]+)\}\}'
    )
    all_hdr_guards = []
    present_headers = 0
    for kind, hdr_name in GENERATED_HEADERS.items():
        hdr_path = gen_dir / hdr_name
        if not hdr_path.is_file():
            if require_generated:
                errors.append(f"Missing generated header: ios/generated/{hdr_name}")
            continue
        present_headers += 1
        hdr_text = hdr_path.read_text(encoding="utf-8")
        expected_json_count = len(collect_json_guards(manifests[kind]))
        hdr_guards = []
        for m in guard_hdr_pat.finditer(hdr_text):
            rva = int(m.group(1), 16)
            raw = bytes(int(tok.strip(), 16) for tok in m.group(3).split(","))
            length = int(m.group(2)) if m.group(2) else len(raw)
            if length != len(raw):
                errors.append(f"Header guard length mismatch in {hdr_name} @ {hex(rva)}")
            hdr_guards.append((hdr_name, rva, raw))
        if len(hdr_guards) != expected_json_count:
            errors.append(
                f"Stale generated header {hdr_name}: has {len(hdr_guards)} guards, "
                f"manifest {kind}-{ver}.json has {expected_json_count}"
            )
        all_hdr_guards.extend(hdr_guards)

        if kind == "pad":
            for expected_snippet in (
                f'PHTargetID[] = "{target_id}"',
                f'PHTargetVersion[] = "{ver}"',
                f'PHTargetBuild[] = "{pad_target["ios_build"]}"',
                f"PHTargetTextSize = {hex(text_limit)}u",
            ):
                if expected_snippet not in hdr_text:
                    errors.append(f"Stale PHTargetGenerated.h: missing '{expected_snippet}'")
            for tid in compatible:
                if f'"{tid}"' not in hdr_text:
                    errors.append(f"Stale PHTargetGenerated.h: missing compatible target '{tid}'")

    rel_hdr = gen_dir / "PHReleaseGenerated.h"
    if rel_hdr.is_file():
        rel_text = rel_hdr.read_text(encoding="utf-8")
        expected_dylib = release["dylib_version"]
        if f'@"{expected_dylib}"' not in rel_text:
            errors.append(f"Stale PHReleaseGenerated.h: does not match release.json dylib_version '{expected_dylib}'")
    elif require_generated:
        errors.append("Missing generated header: ios/generated/PHReleaseGenerated.h")

    stats["checked_generated_headers"] = present_headers
    stats["header_guards"] = len(all_hdr_guards)

    # 6. Optional Mach-O binary verification (all JSON + header guards byte-for-byte)
    if binary_path is not None:
        binary = binary_path.read_bytes()
        sha = hashlib.sha256(binary).hexdigest()
        if sha != pad_target["original_executable_sha256"]:
            errors.append(
                f"Binary SHA-256 mismatch: binary={sha}, pad-{ver}.json={pad_target['original_executable_sha256']}"
            )
        if len(binary) != int(pad_target["original_executable_size_bytes"]):
            errors.append(
                f"Binary size mismatch: binary={len(binary)}, pad-{ver}.json={pad_target['original_executable_size_bytes']}"
            )
        macho = parse_macho_header(binary)
        if macho["uuid"] != pad_target["uuid"]:
            errors.append(f"Mach-O UUID mismatch: binary={macho['uuid']}, pad-{ver}.json={pad_target['uuid']}")
        if macho["cryptid"] not in (None, 0):
            errors.append(f"Mach-O binary is encrypted (cryptid={macho['cryptid']})")
        text_seg = macho["segments"].get("__TEXT")
        if not text_seg or text_seg["vmsize"] != text_limit:
            actual_sz = hex(text_seg["vmsize"]) if text_seg else "missing"
            errors.append(f"Mach-O __TEXT size mismatch: binary={actual_sz}, pad-{ver}.json={hex(text_limit)}")

        fileoff = text_seg["fileoff"] if text_seg else 0
        json_mismatches = 0
        for kind, pfx, rva, expected in all_json_guards:
            actual = binary[fileoff + rva : fileoff + rva + len(expected)]
            if actual != expected:
                json_mismatches += 1
                if json_mismatches <= 20:
                    errors.append(f"Binary guard mismatch in {kind}-{ver}.json {pfx} @ {hex(rva)}")
        if json_mismatches > 20:
            errors.append(f"... and {json_mismatches - 20} more JSON guard mismatches")

        hdr_mismatches = 0
        for hdr_name, rva, expected in all_hdr_guards:
            actual = binary[fileoff + rva : fileoff + rva + len(expected)]
            if actual != expected:
                hdr_mismatches += 1
                if hdr_mismatches <= 20:
                    errors.append(f"Binary guard mismatch in ios/generated/{hdr_name} @ {hex(rva)}")
        if hdr_mismatches > 20:
            errors.append(f"... and {hdr_mismatches - 20} more header guard mismatches")

        stats["binary_json_mismatches"] = json_mismatches
        stats["binary_header_mismatches"] = hdr_mismatches

    return errors, stats


def main():
    parser = argparse.ArgumentParser(description="Check PAD iOS target consistency and optionally verify a Mach-O binary.")
    parser.add_argument("--binary", type=Path, help="Optional decrypted arm64 PAD Mach-O executable to verify byte-for-byte.")
    parser.add_argument("--require-generated", action="store_true", help="Fail if ios/generated/PH*Generated.h files are missing.")
    args = parser.parse_args()

    errors, stats = check_consistency(ROOT, binary_path=args.binary, require_generated=args.require_generated)
    if errors:
        for err in errors:
            print(f"ERROR: {err}", file=sys.stderr)
        print(f"Target consistency check FAILED ({len(errors)} error(s)).", file=sys.stderr)
        raise SystemExit(1)

    summary = (
        f"Target consistency OK: {stats.get('json_guards', 0)} JSON guards, "
        f"{stats.get('manifest_symbols', 0)} manifest symbols, "
        f"{stats.get('checked_generated_headers', 0)}/5 generated headers checked"
    )
    if args.binary is not None:
        summary += (
            f"; binary verified (0 JSON mismatches, "
            f"{stats.get('header_guards', 0)} header guards / 0 mismatches)"
        )
    print(summary)


if __name__ == "__main__":
    main()
