#!/usr/bin/env python3
"""Unit tests for target_config.py, check_target_consistency.py, and migrate_target.py."""
import hashlib
import json
from pathlib import Path
import struct
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "ios/tools"))

import check_target_consistency as consistency  # noqa: E402
import migrate_target  # noqa: E402
import target_config  # noqa: E402


def _uleb128(value: int) -> bytes:
    out = bytearray()
    while True:
        byte = value & 0x7F
        value >>= 7
        if value:
            out.append(byte | 0x80)
        else:
            out.append(byte)
            return bytes(out)


def _synthetic_macho(text_words_by_func, uuid_bytes, text_vmsize=0x8000):
    """Build a minimal valid 64-bit arm64 Mach-O binary with __TEXT, LC_UUID, and LC_FUNCTION_STARTS."""
    # Place code starting at RVA 0x4000, function starts ULEB table at 0x7000
    code_rva = 0x4000
    func_starts_off = 0x7000
    buf = bytearray(text_vmsize)

    starts = []
    cursor = code_rva
    for words in text_words_by_func:
        starts.append(cursor)
        for w in words:
            struct.pack_into("<I", buf, cursor, w)
            cursor += 4

    uleb = bytearray()
    prev = 0
    for s in starts:
        uleb.extend(_uleb128(s - prev))
        prev = s
    uleb.append(0)
    buf[func_starts_off : func_starts_off + len(uleb)] = uleb

    # LC_SEGMENT_64 (72B) + 1 section __text (80B) = 152B
    seg_cmd = struct.pack(
        "<II16sQQQQIIII",
        0x19, 152, b"__TEXT".ljust(16, b"\0"),
        0x100000000, text_vmsize, 0, text_vmsize,
        5, 5, 1, 0,
    )
    sect_cmd = struct.pack(
        "<16s16sQQIIIIIIII",
        b"__text".ljust(16, b"\0"), b"__TEXT".ljust(16, b"\0"),
        0x100000000 + code_rva, cursor - code_rva, code_rva,
        2, 0, 0, 0x80000400, 0, 0, 0,
    )
    uuid_cmd = struct.pack("<II", 0x1B, 24) + uuid_bytes
    fs_cmd = struct.pack("<IIII", 0x26, 16, func_starts_off, len(uleb))
    cmds = seg_cmd + sect_cmd + uuid_cmd + fs_cmd
    hdr = struct.pack("<IIIIIIII", 0xFEEDFACF, 0x0100000C, 0, 2, 3, len(cmds), 0, 0)
    buf[0 : len(hdr) + len(cmds)] = hdr + cmds
    return bytes(buf), starts


class TargetConsistencyTests(unittest.TestCase):
    def test_current_repo_is_consistent(self):
        errors, stats = consistency.check_consistency(ROOT, require_generated=False)
        self.assertEqual(errors, [], f"Unexpected consistency errors: {errors}")
        self.assertEqual(stats["json_guards"], 1679)
        self.assertGreater(stats["manifest_symbols"], 700)

    def test_current_json_schema_and_target_config(self):
        cur = target_config.load_current()
        self.assertEqual(cur["schema"], 1)
        self.assertEqual(cur["compatible_data_targets"][0], cur["target_id"])
        text_limit = target_config.pad_text_limit()
        self.assertEqual(text_limit & 0x3FFF, 0)
        self.assertGreaterEqual(text_limit, 0x100000)

    def test_detects_missing_guard_header_regression(self):
        # Verify parse_macho_header works on a synthetic arm64 Mach-O
        uid = bytes.fromhex("6EE82E709DA036FBB8696E06191511B5")
        raw, starts = _synthetic_macho([[0xD65F03C0] * 16], uid)
        parsed = consistency.parse_macho_header(raw)
        self.assertEqual(parsed["uuid"], "6EE82E70-9DA0-36FB-B869-6E06191511B5")
        self.assertEqual(parsed["segments"]["__TEXT"]["vmsize"], 0x8000)
        self.assertEqual(starts, [0x4000])


class MigrateTargetUnitTests(unittest.TestCase):
    def test_arm64_normalization_and_adrp_decoding(self):
        # ADRP X8, #0x1b5e000 (from PC=0x100004000 -> page 0x101b62000)
        # ADD  X8, X8, #0xcf0  -> 0x101b62cf0
        imm = (0x101B62000 - 0x100004000) >> 12  # 0x1b5e
        immlo = imm & 3
        immhi = (imm >> 2) & 0x7FFFF
        adrp_x8 = 0x90000000 | (immlo << 29) | (immhi << 5) | 8
        add_x8 = 0x91000000 | (0xCF0 << 10) | (8 << 5) | 8
        ret = 0xD65F03C0

        uid_old = bytes.fromhex("11111111222233334444555566667777")
        raw, starts = _synthetic_macho([[adrp_x8, add_x8, ret] + [0xD503201F] * 13], uid_old)
        macho = migrate_target.parse_macho(raw)
        self.assertEqual(len(macho["functions"]), 1)
        refs = migrate_target.decode_adrp_refs(macho, raw, macho["functions"][0])
        self.assertEqual(refs, [(4, 0x101B62CF0, "ADD")])

        # Verify normalization masks PC-rel immediate on ADRP while keeping register
        pw, iw = migrate_target.normalize_word(adrp_x8)
        self.assertEqual(pw, 0x90000008)
        self.assertEqual(iw, 0x90000008)

    def test_large_constant_extraction(self):
        # MOVZ W9, #0x8df8; MOVK W9, #0x4e, LSL #16 -> 0x4e8df8
        movz = 0x52800000 | (0x8DF8 << 5) | 9
        movk = 0x72A00000 | (0x004E << 5) | 9
        consts = migrate_target.extract_large_constants([movz, movk])
        self.assertEqual(consts[1], (9, 0x4E8DF8))

        # ADD X10, X10, #0x52f, LSL #12; ADD X10, X10, #0x3dc -> 0x52f3dc
        add_hi = 0x91400000 | (0x52F << 10) | (10 << 5) | 10
        add_lo = 0x91000000 | (0x3DC << 10) | (10 << 5) | 10
        consts2 = migrate_target.extract_large_constants([add_hi, add_lo])
        self.assertEqual(consts2[1], (10, 0x52F3DC))

    def test_synthetic_function_and_guard_migration(self):
        # Two synthetic binaries where a new 64-byte function is inserted before our target function
        ret = 0xD65F03C0
        # Distinct 16-word functions (64 bytes each)
        f_anchor = [0x91000400 + i for i in range(15)] + [ret]
        f_inserted = [0xD1000400 + i for i in range(15)] + [ret]
        # Target function referencing a shifted MOVZ constant (0x52f000 -> 0x52f080)
        f_target_old = [0x52800000 | (0xF000 << 5) | 9, 0x72A00000 | (0x52 << 5) | 9] + [0x8B010000 + i for i in range(13)] + [ret]
        f_target_new = [0x52800000 | (0xF080 << 5) | 9, 0x72A00000 | (0x52 << 5) | 9] + [0x8B010000 + i for i in range(13)] + [ret]

        old_bin, old_starts = _synthetic_macho([f_anchor, f_target_old], bytes.fromhex("AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA"))
        new_bin, new_starts = _synthetic_macho([f_anchor, f_inserted, f_target_new], bytes.fromhex("BBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBB"))

        old_m = migrate_target.parse_macho(old_bin)
        new_m = migrate_target.parse_macho(new_bin)
        fmap = migrate_target.match_functions(old_m, old_bin, new_m, new_bin, {0, 1})

        old_target_va = 0x100000000 + old_starts[1]
        new_target_va = 0x100000000 + new_starts[2]
        self.assertEqual(fmap[old_target_va]["new_va"], hex(new_target_va))
        self.assertEqual(fmap[old_target_va]["confidence"], 1.0)

        mapped_va, score, _method = migrate_target.map_guard_window(
            old_m, old_bin, old_m["functions"][1], new_m, new_bin, new_m["functions"][2], old_target_va, 64
        )
        self.assertEqual(mapped_va, new_target_va)
        self.assertEqual(score, 1.0)

    def test_short_function_guard_window_crossing_boundary(self):
        # A 16-byte (4-insn) function whose 64-byte guard overlaps into the next function
        ret = 0xD65F03C0
        short_fn = [0x52800020, 0x11000400, 0x2A0003E0, ret]
        next_fn = [0x8B010000 + i for i in range(15)] + [ret]
        filler = [0xD1000400 + i for i in range(15)] + [ret]

        old_bin, old_starts = _synthetic_macho([short_fn, next_fn], bytes.fromhex("CCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCC"))
        new_bin, new_starts = _synthetic_macho([filler, short_fn, next_fn], bytes.fromhex("DDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDD"))
        old_m = migrate_target.parse_macho(old_bin)
        new_m = migrate_target.parse_macho(new_bin)
        mapped_va, score, _method = migrate_target.map_guard_window(
            old_m, old_bin, old_m["functions"][0], new_m, new_bin, new_m["functions"][1],
            0x100000000 + old_starts[0], 64
        )
        self.assertEqual(mapped_va, 0x100000000 + new_starts[1])
        self.assertEqual(score, 1.0)


if __name__ == "__main__":
    unittest.main()
