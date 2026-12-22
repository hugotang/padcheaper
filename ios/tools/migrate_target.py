#!/usr/bin/env python3
"""Offline semi-automatic PAD iOS target migration tool.

Reads an old and new decrypted arm64 PAD Mach-O executable plus the five
source manifests in ios/targets/*-<from-version>.json and produces:
  - A detailed JSON migration report (metadata diff, function mapping with
    confidence & monotonicity check, guard mapping, global/data RVA votes,
    struct-offset diff with segmented shift detection, and a human-review list)
  - Optional draft manifests (*-<to-version>.json) written into --out-dir
    (never overwriting ios/targets/ unless explicitly requested).

Requires only the Python 3 standard library. Uses Mach-O LC_FUNCTION_STARTS
directly, with optional IDA functions.json override if supplied.

Example:
  python3 -I ios/tools/migrate_target.py \\
    --old-binary build/ios-address-23.6.1/23.6.1/pad \\
    --new-binary build/ios-address-23.7.0/23.7.0/pad \\
    --from-version 23.6.1 --to-version 23.7.0 --to-build 108626 \\
    --out-dir build/migrate-test-23.7.0 --emit-drafts
"""
import argparse
import bisect
from collections import Counter, defaultdict
import copy
import hashlib
import json
from pathlib import Path
import struct
import sys

ROOT = Path(__file__).resolve().parents[2]
TOOLS_DIR = ROOT / "ios/tools"
if str(TOOLS_DIR) not in sys.path:
    sys.path.insert(0, str(TOOLS_DIR))
import check_target_consistency as consistency  # noqa: E402

BASE_VA = 0x100000000
KINDS = ("pad", "battle", "orbs", "stage", "four")


def to_int(value):
    return int(value, 0) if isinstance(value, str) else int(value)


def parse_macho(binary: bytes):
    """Parse 64-bit arm64 Mach-O segments, UUID, cryptid, and LC_FUNCTION_STARTS."""
    if len(binary) < 32:
        raise ValueError("Mach-O file too short")
    magic, cputype, cpusubtype, filetype, ncmds, _sizeofcmds, _flags, _ = struct.unpack_from(
        "<IIIIIIII", binary, 0
    )
    if magic != 0xFEEDFACF:
        raise ValueError(f"Unsupported Mach-O magic {hex(magic)} (expected 0xfeedfacf)")

    off = 32
    segments = {}
    text_section = None
    uuid_str = None
    cryptid = None
    func_starts_cmd = None
    min_os = None

    for _ in range(ncmds):
        cmd, cmdsize = struct.unpack_from("<II", binary, off)
        if cmd == 0x19:  # LC_SEGMENT_64
            name = binary[off + 8 : off + 24].split(b"\0", 1)[0].decode("ascii", errors="replace")
            vmaddr, vmsize, fileoff, filesize, _maxprot, _initprot, nsects, _sflags = struct.unpack_from(
                "<QQQQIIII", binary, off + 24
            )
            segments[name] = {
                "vmaddr": vmaddr,
                "vmsize": vmsize,
                "fileoff": fileoff,
                "filesize": filesize,
            }
            if name == "__TEXT":
                sect_off = off + 72
                for _s in range(nsects):
                    sname = binary[sect_off : sect_off + 16].split(b"\0", 1)[0].decode("ascii", errors="replace")
                    s_addr, s_size, s_foff = struct.unpack_from("<QQI", binary, sect_off + 32)
                    if sname == "__text":
                        text_section = {"va": s_addr, "size": s_size, "fileoff": s_foff}
                    sect_off += 80
        elif cmd == 0x1B:  # LC_UUID
            u = binary[off + 8 : off + 24].hex().upper()
            uuid_str = f"{u[0:8]}-{u[8:12]}-{u[12:16]}-{u[16:20]}-{u[20:32]}"
        elif cmd == 0x26:  # LC_FUNCTION_STARTS
            dataoff, datasize = struct.unpack_from("<II", binary, off + 8)
            func_starts_cmd = (dataoff, datasize)
        elif cmd == 0x2C:  # LC_ENCRYPTION_INFO_64
            _coff, _csize, cryptid = struct.unpack_from("<III", binary, off + 8)
        elif cmd == 0x32:  # LC_BUILD_VERSION
            _platform, minos_raw, _sdk = struct.unpack_from("<III", binary, off + 8)
            min_os = f"{(minos_raw >> 16) & 0xFFFF}.{(minos_raw >> 8) & 0xFF}"
        off += cmdsize

    if "__TEXT" not in segments:
        raise ValueError("Mach-O missing __TEXT segment")
    text_seg = segments["__TEXT"]
    text_end_va = (
        text_section["va"] + text_section["size"]
        if text_section
        else text_seg["vmaddr"] + text_seg["vmsize"]
    )

    # Decode ULEB128 LC_FUNCTION_STARTS into contiguous function intervals.
    starts_va = []
    if func_starts_cmd is not None:
        p, end = func_starts_cmd[0], func_starts_cmd[0] + func_starts_cmd[1]
        cur = text_seg["vmaddr"]
        while p < end:
            val, shift = 0, 0
            while p < end:
                b = binary[p]
                p += 1
                val |= (b & 0x7F) << shift
                shift += 7
                if not (b & 0x80):
                    break
            if val == 0:
                break
            cur += val
            if cur < text_end_va:
                starts_va.append(cur)

    funcs = []
    for i, start in enumerate(starts_va):
        end = starts_va[i + 1] if i + 1 < len(starts_va) else text_end_va
        if end > start:
            funcs.append({"start": start, "end": end, "bytes": end - start, "chunks": [[start, end]]})

    return {
        "cputype": cputype,
        "cpusubtype": cpusubtype,
        "filetype": filetype,
        "uuid": uuid_str,
        "cryptid": cryptid if cryptid is not None else 0,
        "min_os": min_os or "15.0",
        "size_bytes": len(binary),
        "sha256": hashlib.sha256(binary).hexdigest(),
        "segments": segments,
        "text_section": text_section,
        "functions": funcs,
    }


def read_va(macho, binary: bytes, va: int, size: int) -> bytes:
    for seg in macho["segments"].values():
        delta = va - seg["vmaddr"]
        if 0 <= delta <= seg["filesize"] and size <= seg["filesize"] - delta:
            foff = seg["fileoff"] + delta
            return binary[foff : foff + size]
    raise ValueError(f"VA {hex(va)}+{hex(size)} is not file-backed")


def normalize_word(w: int):
    """Return (pc_masked, imm_masked) for an ARM64 instruction word."""
    if (w & 0x1F000000) == 0x10000000:  # ADR / ADRP
        m = w & 0x9F00001F
        return m, m
    if (w & 0x7C000000) == 0x14000000:  # B / BL
        m = w & 0xFC000000
        return m, m
    if (w & 0x3B000000) == 0x18000000:  # LDR literal
        m = w & 0xFF00001F
        return m, m
    if (w & 0xFF000010) == 0x54000000:  # B.cond
        return w, (w & 0xFF00001F)
    if (w & 0x7E000000) == 0x34000000:  # CBZ / CBNZ
        return w, (w & 0xFF00001F)
    if (w & 0x7E000000) == 0x36000000:  # TBZ / TBNZ
        return w, (w & 0xFFF8001F)
    if (w & 0x1F800000) == 0x11000000:  # ADD / SUB immediate
        return w, (w & 0xFF8003FF)
    if (w & 0x3B000000) == 0x39000000:  # LDR / STR unsigned immediate
        return w, (w & 0xFFC003FF)
    if (w & 0x1F800000) == 0x12800000:  # MOVZ / MOVK / MOVN
        return w, (w & 0xFFE0001F)
    return w, w


def compute_func_sigs(macho, binary: bytes, funcs):
    """Compute pc_hash, adrp_hash, and imm_hash for every function."""
    sigs = []
    text_seg = macho["segments"]["__TEXT"]
    t_vm, t_foff, t_fsize = text_seg["vmaddr"], text_seg["fileoff"], text_seg["filesize"]
    for idx, f in enumerate(funcs):
        pc_buf = bytearray()
        adrp_buf = bytearray()
        imm_buf = bytearray()
        adrp_regs = set()
        for s, e in f["chunks"]:
            delta = s - t_vm
            length = e - s
            if delta < 0 or delta + length > t_fsize:
                raw = read_va(macho, binary, s, length)
            else:
                raw = binary[t_foff + delta : t_foff + delta + length]
            n = len(raw) // 4
            words = struct.unpack(f"<{n}I", raw[: n * 4])
            for w in words:
                pw, iw = normalize_word(w)
                aw = pw
                if (w & 0x9F000000) == 0x90000000:  # ADRP
                    adrp_regs.add(w & 0x1F)
                elif (w & 0x7C000000) == 0x14000000:  # B / BL
                    if w & 0x80000000:
                        adrp_regs = {r for r in adrp_regs if 19 <= r <= 28}
                elif (w & 0x7F800000) == 0x11000000:  # ADD imm
                    rn = (w >> 5) & 0x1F
                    rd = w & 0x1F
                    if rn in adrp_regs:
                        aw = w & 0xFF8003FF
                        if rd == rn:
                            adrp_regs.discard(rn)
                    else:
                        adrp_regs.discard(rd)
                elif (w & 0x3B000000) == 0x39000000:  # LDR/STR unsigned imm
                    rn = (w >> 5) & 0x1F
                    rt = w & 0x1F
                    if rn in adrp_regs:
                        aw = w & 0xFFC003FF
                    if (w & 0x04000000) == 0 and ((w >> 22) & 3) != 0:
                        adrp_regs.discard(rt)
                pc_buf.extend(struct.pack("<I", pw))
                adrp_buf.extend(struct.pack("<I", aw))
                imm_buf.extend(struct.pack("<I", iw))
        sigs.append({
            "idx": idx,
            "start": f["start"],
            "end": f["end"],
            "bytes": f["bytes"],
            "pc_hash": hashlib.sha256(pc_buf).hexdigest(),
            "adrp_hash": hashlib.sha256(adrp_buf).hexdigest(),
            "imm_hash": hashlib.sha256(imm_buf).hexdigest(),
        })
    return sigs


def func_imm_words(macho, binary: bytes, f):
    words = []
    for s, e in f["chunks"]:
        raw = read_va(macho, binary, s, e - s)
        n = len(raw) // 4
        for w in struct.unpack(f"<{n}I", raw[: n * 4]):
            words.append(normalize_word(w)[1])
    return words


def build_func_index(funcs):
    intervals = sorted((s, e, i) for i, f in enumerate(funcs) for s, e in f["chunks"])
    starts = [x[0] for x in intervals]
    return intervals, starts


def find_owner_idx(intervals, starts, va: int):
    pos = bisect.bisect_right(starts, va)
    for i in range(pos - 1, -1, -1):
        s, e, idx = intervals[i]
        if s <= va < e:
            return idx
        if va - s > 0x100000:
            break
    return None


def match_functions(old_macho, old_bin, new_macho, new_bin, target_old_func_indices):
    """Multi-tier function matcher: unique pc/adrp/imm hash -> bracketed disambiguation -> shingle fallback."""
    old_funcs = old_macho["functions"]
    new_funcs = new_macho["functions"]
    old_sigs = compute_func_sigs(old_macho, old_bin, old_funcs)
    new_sigs = compute_func_sigs(new_macho, new_bin, new_funcs)

    by_pc = defaultdict(list)
    by_adrp = defaultdict(list)
    by_imm = defaultdict(list)
    for ns in new_sigs:
        by_pc[ns["pc_hash"]].append(ns)
        by_adrp[ns["adrp_hash"]].append(ns)
        by_imm[ns["imm_hash"]].append(ns)

    # Build global monotonic anchor backbone from unique pc_hash matches using LIS
    old_by_pc = defaultdict(list)
    for osig in old_sigs:
        old_by_pc[osig["pc_hash"]].append(osig)
    raw_anchors = []
    for h, olist in old_by_pc.items():
        nlist = by_pc.get(h)
        if len(olist) == 1 and nlist and len(nlist) == 1:
            # Skip tiny stubs (<= 16 bytes) that can collide across unrelated sections
            if olist[0]["bytes"] >= 24:
                raw_anchors.append((olist[0]["start"], nlist[0]["start"]))
    raw_anchors.sort()

    # Exact O(N log N) Longest Increasing Subsequence on new_va so one outlier never corrupts anchors
    tails = []
    tail_idx = []
    parent = [-1] * len(raw_anchors)
    for idx_a, (_ova, nva) in enumerate(raw_anchors):
        pos = bisect.bisect_left(tails, nva)
        if pos == len(tails):
            tails.append(nva)
            tail_idx.append(idx_a)
        else:
            tails[pos] = nva
            tail_idx[pos] = idx_a
        if pos > 0:
            parent[idx_a] = tail_idx[pos - 1]
    clean_anchors = []
    cur = tail_idx[-1] if tail_idx else -1
    while cur != -1:
        clean_anchors.append(raw_anchors[cur])
        cur = parent[cur]
    clean_anchors.reverse()
    anchor_old = [a[0] for a in clean_anchors]

    def bracket(old_va):
        pos = bisect.bisect_right(anchor_old, old_va)
        lo = clean_anchors[pos - 1][1] if pos > 0 else BASE_VA
        hi = clean_anchors[pos][1] if pos < len(clean_anchors) else BASE_VA + new_macho["segments"]["__TEXT"]["vmsize"]
        if pos > 0:
            est_delta = clean_anchors[pos - 1][1] - clean_anchors[pos - 1][0]
        elif clean_anchors:
            est_delta = clean_anchors[0][1] - clean_anchors[0][0]
        else:
            est_delta = 0
        return lo, hi, old_va + est_delta

    fmap = {}
    for oidx in sorted(target_old_func_indices):
        osig = old_sigs[oidx]
        ova = osig["start"]
        lo, hi, est_va = bracket(ova)
        matched = None

        for tier_name, table, key in (
            ("pc_hash", by_pc, osig["pc_hash"]),
            ("adrp_hash", by_adrp, osig["adrp_hash"]),
            ("imm_hash", by_imm, osig["imm_hash"]),
        ):
            cands = table.get(key, [])
            if not cands:
                continue
            in_bracket = [c for c in cands if lo <= c["start"] <= hi]
            if len(in_bracket) == 1:
                matched = (in_bracket[0], tier_name, 1.0)
                break
            if len(in_bracket) > 1:
                in_bracket.sort(key=lambda c: abs(c["start"] - est_va))
                matched = (in_bracket[0], f"{tier_name}_bracketed", 0.95)
                break
            # Only accept an out-of-bracket unique match if it's near the estimated VA
            if len(cands) == 1 and abs(cands[0]["start"] - est_va) <= 0x20000:
                matched = (cands[0], f"{tier_name}_near", 0.98)
                break

        if matched is None:
            # 4-gram Jaccard shingle search inside bracket window (falling back to +/- 0x40000)
            ow = func_imm_words(old_macho, old_bin, old_funcs[oidx])
            shingle_k = 4 if len(ow) >= 4 else max(1, len(ow))
            osh = {tuple(ow[i : i + shingle_k]) for i in range(len(ow) - shingle_k + 1)}
            search_lo = max(BASE_VA, lo - 0x2000)
            search_hi = hi + 0x2000
            if search_hi - search_lo > 0x80000:
                search_lo = max(BASE_VA, est_va - 0x40000)
                search_hi = est_va + 0x40000
            best = None
            best_score = -1.0
            second_score = -1.0
            for ns in new_sigs:
                if not (search_lo <= ns["start"] <= search_hi):
                    continue
                if ns["bytes"] < max(4, int(osig["bytes"] * 0.4)) or ns["bytes"] > max(256, int(osig["bytes"] * 2.5)):
                    continue
                nw = func_imm_words(new_macho, new_bin, new_funcs[ns["idx"]])
                if len(nw) < shingle_k:
                    continue
                nsh = {tuple(nw[i : i + shingle_k]) for i in range(len(nw) - shingle_k + 1)}
                inter = len(osh & nsh)
                union = len(osh | nsh)
                score = inter / union if union else 0.0
                if score > best_score or (score == best_score and best and abs(ns["start"] - est_va) < abs(best["start"] - est_va)):
                    if score > best_score:
                        second_score = best_score
                    best_score = score
                    best = ns
                elif score > second_score:
                    second_score = score
            if best is not None:
                matched = (best, f"shingle(2nd={second_score:.2f})", best_score)

        if matched is not None:
            ns, method, conf = matched
            fmap[ova] = {
                "old_va": hex(ova),
                "new_va": hex(ns["start"]),
                "old_rva": hex(ova - BASE_VA),
                "new_rva": hex(ns["start"] - BASE_VA),
                "old_bytes": osig["bytes"],
                "new_bytes": ns["bytes"],
                "old_idx": oidx,
                "new_idx": ns["idx"],
                "method": method,
                "confidence": round(conf, 4),
            }
        else:
            fmap[ova] = {
                "old_va": hex(ova),
                "new_va": None,
                "old_rva": hex(ova - BASE_VA),
                "new_rva": None,
                "old_bytes": osig["bytes"],
                "new_bytes": 0,
                "old_idx": oidx,
                "new_idx": None,
                "method": "unmatched",
                "confidence": 0.0,
            }

    return fmap


def map_guard_window(old_macho, old_bin, old_f, new_macho, new_bin, new_f, old_va, length):
    """Map [old_va, old_va+length) inside old_f to its exact corresponding VA inside new_f.

    Note: a 64-byte guard window can legally extend past the end of a short function
    (for example a 16-byte or 48-byte function whose 64-byte guard overlaps into the
    following function). We therefore allow reading up to `length` bytes starting at
    any aligned instruction offset inside `new_f`, bounded by `__TEXT` file size.
    """
    old_off = old_va - old_f["start"]
    ob = read_va(old_macho, old_bin, old_va, length)
    n = length // 4
    ow = [normalize_word(w)[1] for w in struct.unpack(f"<{n}I", ob)]

    text_seg = new_macho["segments"]["__TEXT"]
    text_end_va = text_seg["vmaddr"] + text_seg["filesize"]

    if old_f["bytes"] == new_f["bytes"] and new_f["start"] + old_off + length <= text_end_va:
        new_va = new_f["start"] + old_off
        nb = read_va(new_macho, new_bin, new_va, length)
        nw = [normalize_word(w)[1] for w in struct.unpack(f"<{n}I", nb)]
        if ow == nw:
            return new_va, 1.0, "same_size_exact"

    best_va = None
    best_score = -1.0
    best_dist = 10**9
    second_score = -1.0
    for s, e in new_f["chunks"]:
        # Extend read past chunk end by (length - 4) bytes so short functions (< 64B) can still match
        read_end = min(text_end_va, e + length - 4)
        if read_end - s < length:
            continue
        raw = read_va(new_macho, new_bin, s, read_end - s)
        total = len(raw) // 4
        nw_all = [normalize_word(w)[1] for w in struct.unpack(f"<{total}I", raw[: total * 4])]
        # Candidate starting positions must lie within [s, e)
        max_start_idx = min((e - s) // 4, total - n + 1)
        for i in range(max_start_idx):
            matches = sum(1 for a, b in zip(ow, nw_all[i : i + n]) if a == b)
            sc = matches / n
            cand_va = s + i * 4
            dist = abs((cand_va - new_f["start"]) - old_off)
            if sc > best_score or (sc == best_score and dist < best_dist):
                if sc > best_score:
                    second_score = best_score
                best_score = sc
                best_va = cand_va
                best_dist = dist
            elif sc > second_score:
                second_score = sc
    return best_va, best_score, f"slide(sc={best_score:.2f},2nd={second_score:.2f})"


def decode_adrp_refs(macho, binary: bytes, func):
    """Decode (offset_in_func, target_va, kind) pairs from ADRP+ADD / ADRP+LDR/STR."""
    refs = []
    for s, e in func["chunks"]:
        raw = read_va(macho, binary, s, e - s)
        n = len(raw) // 4
        words = struct.unpack(f"<{n}I", raw[: n * 4])
        adrp_val = {}
        for i, w in enumerate(words):
            pc = s + i * 4
            if (w & 0x9F000000) == 0x90000000:  # ADRP
                immlo = (w >> 29) & 3
                immhi = (w >> 5) & 0x7FFFF
                imm = (immhi << 2) | immlo
                if imm & (1 << 20):
                    imm -= 1 << 21
                adrp_val[w & 0x1F] = (pc & ~0xFFF) + (imm << 12)
            elif (w & 0x7F800000) == 0x11000000:  # ADD imm
                rn = (w >> 5) & 0x1F
                rd = w & 0x1F
                sh = (w >> 22) & 1
                imm = ((w >> 10) & 0xFFF) << (12 if sh else 0)
                if rn in adrp_val:
                    refs.append((pc - func["start"], adrp_val[rn] + imm, "ADD"))
                    if rd == rn:
                        adrp_val.pop(rn, None)
                else:
                    adrp_val.pop(rd, None)
            elif (w & 0x3B000000) == 0x39000000:  # LDR/STR unsigned imm
                rn = (w >> 5) & 0x1F
                rt = w & 0x1F
                scale = (w >> 30) & 3
                if (w & 0x04000000) and ((w >> 22) & 3) >= 2:
                    scale = 4
                imm = ((w >> 10) & 0xFFF) << scale
                if rn in adrp_val:
                    refs.append((pc - func["start"], adrp_val[rn] + imm, "MEM"))
                if (w & 0x04000000) == 0 and ((w >> 22) & 3) != 0:
                    adrp_val.pop(rt, None)
            elif (w & 0xFC000000) == 0x94000000:  # BL
                for r in list(adrp_val.keys()):
                    if r < 19 or r > 28:
                        adrp_val.pop(r, None)
    return refs


def extract_large_constants(words):
    """Extract (insn_idx, reg, value) for constants loaded by MOVZ+MOVK or ADD hi<<12 + ADD lo."""
    consts = {}
    reg_val = {}
    for i, w in enumerate(words):
        if (w & 0x7F800000) == 0x52800000:  # MOVZ
            rd = w & 0x1F
            hw = (w >> 21) & 3
            imm = ((w >> 5) & 0xFFFF) << (16 * hw)
            reg_val[rd] = imm
            consts[i] = (rd, imm)
        elif (w & 0x7F800000) == 0x72800000:  # MOVK
            rd = w & 0x1F
            hw = (w >> 21) & 3
            imm = ((w >> 5) & 0xFFFF) << (16 * hw)
            if rd in reg_val:
                val = (reg_val[rd] & ~(0xFFFF << (16 * hw))) | imm
                reg_val[rd] = val
                consts[i] = (rd, val)
        elif (w & 0x7F800000) == 0x11000000:  # ADD imm
            rd = w & 0x1F
            rn = (w >> 5) & 0x1F
            sh = (w >> 22) & 1
            imm = ((w >> 10) & 0xFFF) << (12 if sh else 0)
            if sh == 1:
                reg_val[rd] = imm
            elif rn in reg_val and reg_val[rn] >= 0x1000 and (reg_val[rn] & 0xFFF) == 0:
                val = reg_val[rn] + imm
                reg_val[rd] = val
                consts[i] = (rd, val)
            else:
                reg_val.pop(rd, None)
    return consts


def collect_manifest_inventory(manifests, old_text_limit):
    """Collect (code_rvas, data_rvas, offsets) from the 5 source manifests."""
    code_rvas = {}
    data_rvas = {}
    offsets = {}

    pad = manifests["pad"]
    for key in ("save_object", "game_main", "scene_table"):
        val = to_int(pad["globals"][key]["rva"])
        data_rvas[f"pad.globals.{key}"] = val
    for entry in pad["globals"].get("save_fields", []):
        if isinstance(entry, dict) and "save_offset" in entry:
            offsets[f"pad.save_fields.{entry['name']}"] = to_int(entry["save_offset"])
    for key, raw in pad.get("runtime_fields", {}).items():
        val = to_int(raw)
        if key.endswith("RVA"):
            (code_rvas if val < old_text_limit else data_rvas)[f"pad.runtime_fields.{key}"] = val
        elif key.endswith("Offset"):
            offsets[f"pad.runtime_fields.{key}"] = val
    for key, raw in pad.get("music_playback", {}).get("symbols", {}).items():
        val = to_int(raw)
        if key.endswith("RVA"):
            (code_rvas if val < old_text_limit else data_rvas)[f"pad.music_playback.{key}"] = val
        elif key.endswith("Offset"):
            offsets[f"pad.music_playback.{key}"] = val
    for func in pad.get("functions", []):
        if isinstance(func, dict) and "rva" in func and "role" in func:
            code_rvas[f"pad.functions.{func['role']}"] = to_int(func["rva"])

    for kind in ("battle", "orbs"):
        for key, raw in manifests[kind].get("fields", {}).items():
            val = to_int(raw)
            if key.endswith("RVA") or key.endswith("Address"):
                (code_rvas if val < old_text_limit else data_rvas)[f"{kind}.fields.{key}"] = val
            elif key.endswith(("Offset", "Stride")):
                offsets[f"{kind}.fields.{key}"] = val

    for kind in ("stage", "four"):
        for key, raw in manifests[kind].get("symbols", {}).items():
            val = to_int(raw)
            if key.endswith("RVA"):
                (code_rvas if val < old_text_limit else data_rvas)[f"{kind}.symbols.{key}"] = val
            elif key.endswith(("Offset", "Stride")):
                offsets[f"{kind}.symbols.{key}"] = val

    return code_rvas, data_rvas, offsets


def format_hex(val: int) -> str:
    return f"0x{val:x}"


def apply_draft_updates(manifests, old_ver, to_ver, to_build, new_macho, guard_map, data_map, offset_map, code_map):
    """Return updated copies of the 5 manifests using verified mappings."""
    drafts = copy.deepcopy(manifests)
    new_tid = f"jp.gungho.pad-ios-{to_ver}-{to_build}"
    new_text_size = new_macho["segments"]["__TEXT"]["vmsize"]

    # Update pad manifest identity
    drafts["pad"]["target_id"] = new_tid
    pt = drafts["pad"]["target"]
    pt["marketing_version"] = to_ver
    pt["ios_build"] = str(to_build)
    pt["uuid"] = new_macho["uuid"]
    pt["cryptid"] = new_macho["cryptid"]
    pt["original_executable_sha256"] = new_macho["sha256"]
    pt["original_executable_size_bytes"] = new_macho["size_bytes"]
    pt["text_segment_size"] = format_hex(new_text_size)

    for kind in ("battle", "orbs", "stage", "four"):
        if "target_id" in drafts[kind]:
            drafts[kind]["target_id"] = new_tid
        if "target" in drafts[kind] and isinstance(drafts[kind]["target"], str):
            drafts[kind]["target"] = new_tid

    # Update all guards in-place across all 5 manifests
    def patch_guards(obj):
        if isinstance(obj, dict):
            hex_key = "bytes" if "bytes" in obj else "bytes_hex" if "bytes_hex" in obj else None
            if "rva" in obj and hex_key is not None:
                old_rva = to_int(obj["rva"])
                ginfo = guard_map.get(old_rva)
                if ginfo and ginfo["new_rva"] is not None:
                    nrva = ginfo["new_rva"]
                    obj["rva"] = format_hex(nrva)
                    if "va" in obj:
                        obj["va"] = format_hex(BASE_VA + nrva)
                    obj[hex_key] = ginfo["new_bytes_hex"]
                    if "sha256" in obj:
                        obj["sha256"] = ginfo["new_sha256"]
            else:
                for v in obj.values():
                    patch_guards(v)
        elif isinstance(obj, list):
            for item in obj:
                patch_guards(item)

    for kind in KINDS:
        patch_guards(drafts[kind])

    # Update pad globals/save_fields/runtime_fields/music_playback/functions
    pad = drafts["pad"]
    for key in ("save_object", "game_main", "scene_table"):
        nrva = data_map.get(f"pad.globals.{key}")
        if nrva is not None:
            pad["globals"][key]["rva"] = format_hex(nrva)
            if "va" in pad["globals"][key]:
                pad["globals"][key]["va"] = format_hex(BASE_VA + nrva)
    save_va = to_int(pad["globals"]["save_object"]["va"])
    for entry in pad["globals"].get("save_fields", []):
        if isinstance(entry, dict) and "save_offset" in entry:
            noff = offset_map.get(f"pad.save_fields.{entry['name']}")
            if noff is not None:
                entry["save_offset"] = format_hex(noff) if isinstance(entry["save_offset"], str) else noff
            cur_off = to_int(entry["save_offset"])
            entry["va"] = format_hex(save_va + cur_off)
            entry["rva"] = format_hex((save_va + cur_off) - BASE_VA)
    for key, raw in list(pad.get("runtime_fields", {}).items()):
        fq = f"pad.runtime_fields.{key}"
        val = code_map.get(fq)
        if val is None:
            val = data_map.get(fq)
        if val is None:
            val = offset_map.get(fq)
        if val is not None:
            pad["runtime_fields"][key] = format_hex(val) if isinstance(raw, str) else val
    for key, raw in list(pad.get("music_playback", {}).get("symbols", {}).items()):
        fq = f"pad.music_playback.{key}"
        val = code_map.get(fq)
        if val is None:
            val = data_map.get(fq)
        if val is None:
            val = offset_map.get(fq)
        if val is not None:
            pad["music_playback"]["symbols"][key] = format_hex(val) if isinstance(raw, str) else val
    for func in pad.get("functions", []):
        if isinstance(func, dict) and "role" in func and "rva" in func:
            nrva = code_map.get(f"pad.functions.{func['role']}")
            if nrva is not None:
                func["rva"] = format_hex(nrva)
                if "va" in func:
                    func["va"] = format_hex(BASE_VA + nrva)

    for kind in ("battle", "orbs"):
        fields = drafts[kind].get("fields", {})
        for key in list(fields.keys()):
            fq = f"{kind}.fields.{key}"
            val = code_map.get(fq)
            if val is None:
                val = data_map.get(fq)
            if val is None:
                val = offset_map.get(fq)
            if val is not None:
                fields[key] = format_hex(val) if isinstance(fields[key], str) else val
        if kind == "battle" and "input" in drafts[kind]:
            if "PHBattleInputRVA" in fields:
                drafts[kind]["input"]["manager_pointer_rva"] = fields["PHBattleInputRVA"]
            if "PHBattleDragPointerOffset" in fields:
                drafts[kind]["input"]["drag_pointer_impl_offset"] = fields["PHBattleDragPointerOffset"]

    for kind in ("stage", "four"):
        symbols = drafts[kind].get("symbols", {})
        for key in list(symbols.keys()):
            fq = f"{kind}.symbols.{key}"
            val = code_map.get(fq)
            if val is None:
                val = data_map.get(fq)
            if val is None:
                val = offset_map.get(fq)
            if val is not None:
                symbols[key] = format_hex(val) if isinstance(symbols[key], str) else val

    return drafts


def migrate(old_bin_path: Path, new_bin_path: Path, from_version: str, to_version: str, to_build: str, targets_dir: Path):
    old_bin = old_bin_path.read_bytes()
    new_bin = new_bin_path.read_bytes()
    old_macho = parse_macho(old_bin)
    new_macho = parse_macho(new_bin)
    old_text_limit = old_macho["segments"]["__TEXT"]["vmsize"]

    manifests = {}
    for kind in KINDS:
        p = targets_dir / f"{kind}-{from_version}.json"
        if not p.is_file():
            raise FileNotFoundError(f"Source manifest not found: {p}")
        manifests[kind] = json.loads(p.read_text(encoding="utf-8"))

    # 1. Gather all guards and symbol RVAs/offsets from the 5 source manifests
    raw_guards = []
    for kind in KINDS:
        for pfx, entry in consistency.collect_json_guards(manifests[kind]):
            old_rva = to_int(entry["rva"])
            hex_str = entry.get("bytes") or entry.get("bytes_hex")
            raw_guards.append((kind, pfx, old_rva, len(bytes.fromhex(hex_str))))

    code_rvas, data_rvas, offsets = collect_manifest_inventory(manifests, old_text_limit)

    old_intervals, old_starts = build_func_index(old_macho["functions"])
    needed_func_indices = set()
    guard_owner = {}
    for _kind, _pfx, old_rva, _length in raw_guards:
        oidx = find_owner_idx(old_intervals, old_starts, BASE_VA + old_rva)
        if oidx is not None:
            needed_func_indices.add(oidx)
            guard_owner[old_rva] = oidx
    code_owner = {}
    for fq, old_rva in code_rvas.items():
        oidx = find_owner_idx(old_intervals, old_starts, BASE_VA + old_rva)
        if oidx is not None:
            needed_func_indices.add(oidx)
            code_owner[fq] = oidx

    # Also find functions referencing any target data RVA (or nearby base within -0x100..+0) across the old binary
    target_data_vas = {BASE_VA + rva for rva in data_rvas.values()}
    sorted_target_data = sorted(target_data_vas)
    data_ref_funcs = defaultdict(list)
    for oidx, func in enumerate(old_macho["functions"]):
        refs = decode_adrp_refs(old_macho, old_bin, func)
        for _off, tva, _k in refs:
            if tva in target_data_vas:
                data_ref_funcs[tva].append(oidx)
            else:
                # Catch base-pointer ADRP+ADD refs where target_va is a small field offset (+1..+0x20)
                pos = bisect.bisect_right(sorted_target_data, tva)
                if pos < len(sorted_target_data) and 0 < sorted_target_data[pos] - tva <= 0x40:
                    data_ref_funcs[sorted_target_data[pos]].append(oidx)
    # Include up to 8 referencing functions per data symbol for strong voting
    for tva, fidxs in data_ref_funcs.items():
        for oidx in fidxs[:8]:
            needed_func_indices.add(oidx)

    # 2. Match functions and check monotonicity
    fmap = match_functions(old_macho, old_bin, new_macho, new_bin, needed_func_indices)
    ordered_mapped = sorted(
        (ova, int(info["new_va"], 16), info)
        for ova, info in fmap.items()
        if info["new_va"] is not None
    )
    non_monotonic = []
    for i in range(1, len(ordered_mapped)):
        if ordered_mapped[i][1] <= ordered_mapped[i - 1][1]:
            non_monotonic.append({
                "prev_old": hex(ordered_mapped[i - 1][0]),
                "prev_new": hex(ordered_mapped[i - 1][1]),
                "curr_old": hex(ordered_mapped[i][0]),
                "curr_new": hex(ordered_mapped[i][1]),
            })

    # 3. Map every unique guard window & sample new bytes
    guard_map = {}
    low_conf_guards = []
    for _kind, _pfx, old_rva, length in raw_guards:
        if old_rva in guard_map:
            continue
        oidx = guard_owner.get(old_rva)
        if oidx is None:
            guard_map[old_rva] = {"new_rva": None, "score": 0.0, "method": "no_owner_func"}
            low_conf_guards.append({"old_rva": hex(old_rva), "reason": "no_owner_func"})
            continue
        old_f = old_macho["functions"][oidx]
        finfo = fmap.get(old_f["start"])
        if not finfo or finfo["new_idx"] is None:
            guard_map[old_rva] = {"new_rva": None, "score": 0.0, "method": "unmatched_func"}
            low_conf_guards.append({"old_rva": hex(old_rva), "reason": "unmatched_func"})
            continue
        new_f = new_macho["functions"][finfo["new_idx"]]
        new_va, score, method = map_guard_window(
            old_macho, old_bin, old_f, new_macho, new_bin, new_f, BASE_VA + old_rva, length
        )
        if new_va is None:
            guard_map[old_rva] = {"new_rva": None, "score": 0.0, "method": method}
            low_conf_guards.append({"old_rva": hex(old_rva), "reason": method})
            continue
        new_bytes = read_va(new_macho, new_bin, new_va, length)
        guard_map[old_rva] = {
            "old_rva": hex(old_rva),
            "new_rva": new_va - BASE_VA,
            "score": round(score, 4),
            "method": method,
            "new_bytes_hex": new_bytes.hex(),
            "new_sha256": hashlib.sha256(new_bytes).hexdigest(),
        }
        old_off = BASE_VA + old_rva - old_f["start"]
        new_off = new_va - new_f["start"]
        if score < 0.99 or (old_f["bytes"] != new_f["bytes"] and old_off != new_off):
            low_conf_guards.append({
                "old_rva": hex(old_rva),
                "new_rva": hex(new_va - BASE_VA),
                "score": round(score, 4),
                "method": method,
                "offset_changed": old_off != new_off,
                "func_size_changed": old_f["bytes"] != new_f["bytes"],
            })

    # 4. Map code symbol RVAs (either via guard_map or via owning function offset)
    code_map = {}
    unresolved_code = []
    for fq, old_rva in code_rvas.items():
        if old_rva in guard_map and guard_map[old_rva]["new_rva"] is not None:
            code_map[fq] = guard_map[old_rva]["new_rva"]
            continue
        oidx = code_owner.get(fq)
        if oidx is not None:
            old_f = old_macho["functions"][oidx]
            finfo = fmap.get(old_f["start"])
            if finfo and finfo["new_idx"] is not None:
                new_f = new_macho["functions"][finfo["new_idx"]]
                if old_rva + BASE_VA == old_f["start"]:
                    code_map[fq] = new_f["start"] - BASE_VA
                    continue
        unresolved_code.append({"symbol": fq, "old_rva": hex(old_rva)})

    # 5. Resolve global/data RVAs via ADRP+ADD/MEM correspondence across mapped functions
    data_votes = defaultdict(Counter)
    for ova, nva, finfo in ordered_mapped:
        if finfo["confidence"] < 0.7:
            continue
        orefs = decode_adrp_refs(old_macho, old_bin, old_macho["functions"][finfo["old_idx"]])
        nrefs = decode_adrp_refs(new_macho, new_bin, new_macho["functions"][finfo["new_idx"]])
        if finfo["old_bytes"] == finfo["new_bytes"]:
            omap = {off: (tva, k) for off, tva, k in orefs}
            nmap = {off: (tva, k) for off, tva, k in nrefs}
            for off, (otva, ok) in omap.items():
                if off not in nmap or nmap[off][1] != ok:
                    continue
                ntva = nmap[off][0]
                if otva in target_data_vas:
                    data_votes[otva][ntva] += 2
                else:
                    pos = bisect.bisect_right(sorted_target_data, otva)
                    if pos < len(sorted_target_data) and 0 < sorted_target_data[pos] - otva <= 0x40:
                        field_off = sorted_target_data[pos] - otva
                        data_votes[sorted_target_data[pos]][ntva + field_off] += 1
        elif len(orefs) == len(nrefs):
            for (_oo, otva, ok), (_no, ntva, nk) in zip(orefs, nrefs):
                if ok != nk:
                    continue
                if otva in target_data_vas:
                    data_votes[otva][ntva] += 1
                else:
                    pos = bisect.bisect_right(sorted_target_data, otva)
                    if pos < len(sorted_target_data) and 0 < sorted_target_data[pos] - otva <= 0x40:
                        field_off = sorted_target_data[pos] - otva
                        data_votes[sorted_target_data[pos]][ntva + field_off] += 1

    data_map = {}
    data_report = {}
    unresolved_data = []
    for fq, old_rva in sorted(data_rvas.items()):
        otva = BASE_VA + old_rva
        votes = data_votes.get(otva)
        if votes:
            (best_nva, best_cnt), *rest = votes.most_common(3)
            nrva = best_nva - BASE_VA
            data_map[fq] = nrva
            ambiguous = bool(rest and rest[0][1] >= best_cnt)
            data_report[fq] = {
                "old_rva": hex(old_rva),
                "new_rva": hex(nrva),
                "delta": hex(nrva - old_rva),
                "votes": best_cnt,
                "ambiguous": ambiguous,
            }
            if ambiguous:
                unresolved_data.append({"symbol": fq, "old_rva": hex(old_rva), "reason": "ambiguous_votes"})
        else:
            unresolved_data.append({"symbol": fq, "old_rva": hex(old_rva), "reason": "no_votes"})

    # 6. Diff large struct offsets (>= 0x1000) across matched same-size functions to surface shifts
    offset_votes = defaultdict(Counter)
    target_large_offsets = {v for v in offsets.values() if v >= 0x1000}
    for ova, nva, finfo in ordered_mapped:
        if finfo["confidence"] < 0.9 or finfo["old_bytes"] != finfo["new_bytes"]:
            continue
        old_f = old_macho["functions"][finfo["old_idx"]]
        new_f = new_macho["functions"][finfo["new_idx"]]
        oraw = read_va(old_macho, old_bin, old_f["start"], old_f["bytes"])
        nraw = read_va(new_macho, new_bin, new_f["start"], new_f["bytes"])
        n = min(len(oraw), len(nraw)) // 4
        oc = extract_large_constants(struct.unpack(f"<{n}I", oraw[: n * 4]))
        nc = extract_large_constants(struct.unpack(f"<{n}I", nraw[: n * 4]))
        for i, (oreg, oval) in oc.items():
            if oval in target_large_offsets and i in nc and nc[i][0] == oreg:
                nval = nc[i][1]
                if abs(nval - oval) <= 0x20000:
                    offset_votes[oval][nval] += 1

    offset_map = {}
    offset_report = {}
    review_offsets = []
    for fq, old_val in sorted(offsets.items()):
        if old_val < 0x1000:
            # Small intra-struct offsets (< 4KB) require IDA verification when a stride changes.
            offset_report[fq] = {"old": hex(old_val), "status": "small_offset_manual_check"}
            continue
        votes = offset_votes.get(old_val)
        if votes:
            (best_val, best_cnt), *rest = votes.most_common(3)
            delta = best_val - old_val
            ambiguous = bool(rest and rest[0][1] * 2 >= best_cnt)
            offset_map[fq] = best_val
            offset_report[fq] = {
                "old": hex(old_val),
                "new": hex(best_val),
                "delta": delta,
                "votes": best_cnt,
                "ambiguous": ambiguous,
            }
            if ambiguous:
                review_offsets.append({"symbol": fq, "old": hex(old_val), "candidates": [(hex(v), c) for v, c in votes.most_common(3)]})
        else:
            offset_report[fq] = {"old": hex(old_val), "status": "no_votes"}
            review_offsets.append({"symbol": fq, "old": hex(old_val), "reason": "no_votes"})

    # 7. Compile summary & review checklist
    low_conf_funcs = [info for info in fmap.values() if info["confidence"] < 0.99]
    report = {
        "from_version": from_version,
        "to_version": to_version,
        "to_build": str(to_build),
        "old_binary": {
            "uuid": old_macho["uuid"],
            "sha256": old_macho["sha256"],
            "size_bytes": old_macho["size_bytes"],
            "text_segment_size": format_hex(old_macho["segments"]["__TEXT"]["vmsize"]),
            "function_count": len(old_macho["functions"]),
        },
        "new_binary": {
            "uuid": new_macho["uuid"],
            "sha256": new_macho["sha256"],
            "size_bytes": new_macho["size_bytes"],
            "text_segment_size": format_hex(new_macho["segments"]["__TEXT"]["vmsize"]),
            "function_count": len(new_macho["functions"]),
        },
        "summary": {
            "functions_total": len(fmap),
            "functions_matched": len(ordered_mapped),
            "functions_low_confidence": len(low_conf_funcs),
            "functions_non_monotonic": len(non_monotonic),
            "guards_total_unique": len(guard_map),
            "guards_mapped": sum(1 for g in guard_map.values() if g["new_rva"] is not None),
            "guards_low_confidence": len(low_conf_guards),
            "code_symbols_mapped": len(code_map),
            "code_symbols_unresolved": len(unresolved_code),
            "data_symbols_mapped": len(data_map),
            "data_symbols_unresolved": len(unresolved_data),
            "large_offsets_mapped": len(offset_map),
            "large_offsets_review": len(review_offsets),
        },
        "manual_review_required": {
            "non_monotonic_functions": non_monotonic,
            "low_confidence_functions": low_conf_funcs,
            "low_confidence_guards": low_conf_guards,
            "unresolved_code_symbols": unresolved_code,
            "unresolved_data_symbols": unresolved_data,
            "review_offsets": review_offsets,
        },
        "data_symbols": data_report,
        "offsets": offset_report,
    }

    drafts = apply_draft_updates(
        manifests, from_version, to_version, to_build, new_macho, guard_map, data_map, offset_map, code_map
    )
    return report, drafts


def main():
    parser = argparse.ArgumentParser(description="Semi-automatic offline PAD iOS target migration tool.")
    parser.add_argument("--old-binary", type=Path, required=True, help="Decrypted arm64 Mach-O for --from-version")
    parser.add_argument("--new-binary", type=Path, required=True, help="Decrypted arm64 Mach-O for --to-version")
    parser.add_argument("--from-version", required=True, help="Source version in ios/targets/ (e.g. 23.7.0)")
    parser.add_argument("--to-version", required=True, help="Target version string (e.g. 23.8.0)")
    parser.add_argument("--to-build", required=True, help="Target iOS CFBundleVersion build number")
    parser.add_argument("--targets-dir", type=Path, default=ROOT / "ios/targets", help="Directory containing source manifests")
    parser.add_argument("--out-dir", type=Path, required=True, help="Output directory for report and optional draft JSONs")
    parser.add_argument("--emit-drafts", action="store_true", help="Write draft *-<to-version>.json manifests into --out-dir")
    args = parser.parse_args()

    report, drafts = migrate(
        args.old_binary, args.new_binary, args.from_version, args.to_version, args.to_build, args.targets_dir
    )
    args.out_dir.mkdir(parents=True, exist_ok=True)
    report_path = args.out_dir / f"migration-report-{args.from_version}-to-{args.to_version}.json"
    report_path.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")

    if args.emit_drafts:
        for kind, data in drafts.items():
            out_path = args.out_dir / f"{kind}-{args.to_version}.json"
            out_path.write_text(json.dumps(data, indent=2) + "\n", encoding="utf-8")

    s = report["summary"]
    print(f"Migration {args.from_version} -> {args.to_version} ({args.to_build}) report: {report_path}")
    print(
        f"  Functions: {s['functions_matched']}/{s['functions_total']} matched "
        f"({s['functions_low_confidence']} low-conf, {s['functions_non_monotonic']} non-monotonic)"
    )
    print(
        f"  Guards:    {s['guards_mapped']}/{s['guards_total_unique']} unique mapped "
        f"({s['guards_low_confidence']} low-conf)"
    )
    print(
        f"  Symbols:   code {s['code_symbols_mapped']} ({s['code_symbols_unresolved']} unresolved), "
        f"data {s['data_symbols_mapped']} ({s['data_symbols_unresolved']} unresolved), "
        f"large offsets {s['large_offsets_mapped']} ({s['large_offsets_review']} review)"
    )


if __name__ == "__main__":
    main()
