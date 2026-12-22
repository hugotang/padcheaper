#!/usr/bin/env python3
"""Shared single-source-of-truth helper for the active PAD target manifest."""
import json
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[2]
TARGETS_DIR = ROOT / "ios/targets"
CURRENT_PATH = TARGETS_DIR / "current.json"


def integer(value):
    return int(value, 0) if isinstance(value, str) else value


def load_current():
    data = json.loads(CURRENT_PATH.read_text(encoding="utf-8"))
    if data.get("schema") != 1:
        raise ValueError("Unsupported current.json schema")
    version = data.get("version")
    target_id = data.get("target_id")
    compatible = data.get("compatible_data_targets")
    historical = data.get("historical_versions")
    if not isinstance(version, str) or not re.fullmatch(r"\d+\.\d+\.\d+", version):
        raise ValueError(f"Invalid current version: {version}")
    if not isinstance(target_id, str) or not target_id.startswith("jp.gungho.pad-ios-"):
        raise ValueError(f"Invalid current target_id: {target_id}")
    if not isinstance(compatible, list) or not compatible or compatible[0] != target_id:
        raise ValueError("compatible_data_targets must start with target_id")
    if len(set(compatible)) != len(compatible) or any(
            not isinstance(t, str) or not re.fullmatch(r"jp\.gungho\.pad-ios-\d+\.\d+\.\d+-\d+", t)
            for t in compatible):
        raise ValueError("Invalid compatible_data_targets entries")
    if not isinstance(historical, list) or any(
            not isinstance(v, str) or not re.fullmatch(r"\d+\.\d+\.\d+", v) or v == version
            for v in historical):
        raise ValueError("Invalid historical_versions entries")
    return data


def manifest_path(kind, version=None):
    ver = version or load_current()["version"]
    return TARGETS_DIR / f"{kind}-{ver}.json"


def load_pad_manifest(version=None):
    return json.loads(manifest_path("pad", version).read_text(encoding="utf-8"))


def pad_text_limit(pad_manifest=None):
    manifest = pad_manifest or load_pad_manifest()
    text_size = integer(manifest["target"]["text_segment_size"])
    if not 0x100000 <= text_size <= 0x4000000 or (text_size & 0x3fff):
        raise ValueError(f"Invalid __TEXT segment size: {hex(text_size)}")
    return text_size


def main():
    current = load_current()
    cmd = sys.argv[1] if len(sys.argv) > 1 else "version"
    if cmd == "version":
        print(current["version"])
    elif cmd == "target-id":
        print(current["target_id"])
    elif cmd == "pad-manifest":
        print(manifest_path("pad", current["version"]).relative_to(ROOT).as_posix())
    else:
        raise SystemExit(f"Unknown command: {cmd}")


if __name__ == "__main__":
    main()
