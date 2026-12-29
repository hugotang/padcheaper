"""Compare two already-built orb_history_probe executables, one board and budget at a time.

For the manual Windows build/test workflow set BASELINE and ORB_HISTORY_REPORT.
The probes must use the same fixture sources and each revision's own solver and models.
"""
import argparse
from collections import Counter
import hashlib
import json
import math
from pathlib import Path
import platform
import statistics
import subprocess


VERSIONS = ("baseline", "candidate")
# Keep the inventory independent of probe output. Both builds could skip the
# same board or budget and still produce two identical lists of observations.
EXPECTED_CASES = {
    "thorn-spinners/original", "thorn-spinners/relabeled", "thorn-spinners/rotated",
    "4P/total-8C", "4P/18-wood", "4P/16-fire", "7829/B1/light-column",
    "7843/B4/G10", "7843/B4/G12", "7843/B5/G19", "Coral/B15/retry",
}
for budget in (800, 2000):
    EXPECTED_CASES.update(f"Coral/B4/0.5.{version}-orbs/{turn}/{budget}" for version in (57, 59) for turn in (12, 13))
    EXPECTED_CASES.update(f"Coral/B5/0.5.{version}-orbs/{budget}" for version in (50, 52, 54, 58))

TIMINGS = ("wallMS", "elapsedMS", "firstSolutionMS", "lastImprovementMS")
QUALITY = ("matchedGoals", "firstWaveCombos", "combos", "attackBaseline", "attackShapeValue",
           "heartGroups", "heartFours", "heartOrbs", "heartRecoveryUnits", "healingEstimate")
HAZARDS = ("poisonErased", "thornDamage", "thornContacts")
METRICS = TIMINGS + QUALITY + HAZARDS + ("steps", "evaluated", "takeWaitFrames", "requiredFrames")


def distribution(values):
    values = sorted(v for v in values if v is not None)
    if not values:
        return None
    return {"samples": len(values), "median": statistics.median(values),
            "p95": values[math.ceil(len(values) * .95) - 1], "min": values[0], "max": values[-1]}


def summarize(rows):
    metrics = {key: distribution(row.get(key) for row in rows) for key in METRICS}
    for index in range(len(rows[0]["input"]["goals"])):
        metrics[f"goalHits[{index}]"] = distribution(row["goalHits"][index] for row in rows if row["replayed"])
    return {"solved": sum(row["solved"] for row in rows), "accepted": sum(row["accepted"] for row in rows),
            "replayed": sum(row["replayed"] for row in rows), "deadlines": sum(row["deadline"] for row in rows),
            "statuses": dict(Counter(row["status"] for row in rows)), "metrics": metrics}


def timing_error(row):
    request = row["input"]
    multi = request["fishCell"] >= 0
    if row["wallMS"] < 0 or row["elapsedMS"] < 0:
        return "invalid"
    if multi and row["replayed"]:
        if request.get("remainingFrames") is None or any(row.get(k) is None for k in (
                "exchanges", "takeWaitFrames", "requiredFrames")):
            return "missing"
        if not 0 <= row["takeWaitFrames"] < row["requiredFrames"] < request["remainingFrames"]:
            return "invalid"
    first = row.get("firstSolutionMS")
    last = row.get("lastImprovementMS")
    if not row["solved"] or not row["solutionTimingAvailable"]:
        return None if first is None and last is None else "invalid"
    if first is None or (not multi and last is None):
        return "missing"
    if first < 0 or (last is not None and (multi or last < first)):
        return "invalid"
    return None


def evidence_error(row):
    if not row or any(row.get(k) is None for k in ("input", "status", "valid", "replayed", "solved",
                                                  "accepted", "phasesChecked", "wallMS", "elapsedMS", "evaluated",
                                                  "deadline", "path", "solutionTimingAvailable")):
        return "missing"
    request = row["input"]
    board_fields = ("types", "flags", "enhancement", "thornPercent")
    if any(request.get(k) is None for k in board_fields + (
            "width", "height", "spinnerMask", "budgetMS", "steps", "beam", "threads", "fishCell", "phases", "goals",
            "roster", "attackFours", "attackColumns")):
        return "missing"
    cells = request["width"] * request["height"]
    if (not request["goals"] or not cells or any(len(request[k]) != cells for k in board_fields)
            or any(len(goal) != 4 for goal in request["goals"]) or request["phases"] != (6 if request["spinnerMask"] else 1)):
        return "invalid"
    if not row["valid"] or (row["accepted"] and not row["solved"]):
        return "invalid"
    error = timing_error(row)
    if error:
        return error
    if not row["replayed"]:
        empty = not row["path"] and not row["solved"] and not row["phasesChecked"]
        return None if row["status"] == "no_route" and empty else "invalid"
    if any(row.get(k) is None for k in HAZARDS + ("goalHits", "matchedGoals", "goalsMet", "safe", "steps",
            "firstWaveCombos", "combos", "heartGroups", "heartFours", "heartOrbs", "heartRecoveryUnits")):
        return "missing"
    if request["roster"] != "0" and row.get("attackBaseline") is None:
        return "missing"
    attack = request["roster"] != "0" or any(request["attackFours"]) or any(request["attackColumns"])
    if attack and row.get("attackShapeValue") is None:
        return "missing"
    matched = sum(hits >= goal[2] for hits, goal in zip(row["goalHits"], request["goals"]))
    status = "solved" if row["goalsMet"] else "goals_unmet"
    if not row["safe"]:
        status = "unsafe"
    if (row["phasesChecked"] != request["phases"] or len(row["goalHits"]) != len(request["goals"])
            or not 1 <= row["steps"] <= request["steps"] or row["steps"] + 1 != len(row["path"])
            or row["matchedGoals"] != matched or (row["goalsMet"] and matched != len(request["goals"]))
            or row["status"] != status or row["solved"] != (status == "solved")):
        return "invalid"
    return None


def quality_losses(before, after):
    """Expose individual tradeoffs even when both routes pass or both miss."""
    if not before["replayed"]:
        return []
    if not after["replayed"]:
        return ["replayed"]
    losses = [name for name in ("safe",) + QUALITY if before.get(name) is not None
              and after.get(name) is not None and after[name] < before[name]]
    losses.extend(name for name in HAZARDS if after[name] > before[name])
    for index, goal in enumerate(before["input"]["goals"]):
        if after["goalHits"][index] < min(before["goalHits"][index], goal[2]):
            losses.append(f"goalHits[{index}]")
    return losses


def compare(baseline, candidate):
    """Both lists contain the warmup at index zero, then paired measurements."""
    if len(baseline) != len(candidate) or len(baseline) < 2:
        return {"verdict": "missing"}
    request = None
    for version, rows in zip(VERSIONS, (baseline, candidate)):
        for repeat, row in enumerate(rows):
            error = evidence_error(row)
            if not error and request is not None and row["input"] != request:
                error = "incomparable"
            if error:
                return {"verdict": error, "version": version, "repeat": repeat}
            request = row["input"]

    before, after = baseline[1:], candidate[1:]
    old, new = summarize(before), summarize(after)
    improved = sum(not a["accepted"] and b["accepted"] for a, b in zip(before, after))
    regressed = sum(a["accepted"] and not b["accepted"] for a, b in zip(before, after))
    if improved and regressed:
        verdict = "mixed"
    elif improved:
        verdict = "improved"
    elif regressed:
        verdict = "regressed"
    elif not new["accepted"]:
        verdict = "still_failing"
    elif new["accepted"] == len(after):
        verdict = "retained"
    else:
        verdict = "intermittent"
    deltas = {}
    for metric, left in old["metrics"].items():
        right = new["metrics"][metric]
        deltas[metric] = right["median"] - left["median"] if left and right else None
    losses = {}
    for repeat, (prior, current) in enumerate(zip(before, after), 1):
        for field in quality_losses(prior, current):
            losses.setdefault(field, []).append(repeat)
    return {"verdict": verdict, "improvedPairs": improved, "regressedPairs": regressed,
            "baseline": old, "candidate": new, "medianDelta": deltas, "qualityLossRounds": losses,
            "p95WallDeltaMS": new["metrics"]["wallMS"]["p95"] - old["metrics"]["wallMS"]["p95"],
            "pairedWallDeltaMS": distribution(b["wallMS"] - a["wallMS"] for a, b in zip(before, after))}


def compare_runs(runs):
    names = EXPECTED_CASES.union(*(run["cases"] for run in runs))
    results = {}
    for name in sorted(names):
        rows = {version: [run["cases"].get(name) for run in runs if run["version"] == version]
                for version in VERSIONS}
        results[name] = compare(**rows)
    return results


def read_probe(binary):
    process = subprocess.run([str(binary.resolve())], text=True, encoding="utf-8",
                             capture_output=True, check=True, timeout=90)
    cases = {}
    for line in process.stdout.splitlines():
        if not line.strip():
            continue
        row = json.loads(line)
        name = row.pop("case")
        if name in cases:
            raise ValueError(f"Duplicate case {name} from {binary}")
        cases[name] = row
    return cases


def sha256(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for version in VERSIONS:
        parser.add_argument(f"--{version}", type=Path, required=True)
        parser.add_argument(f"--{version}-commit", required=True)
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("--repeats", type=int, default=5)
    args = parser.parse_args()
    if args.output.exists() or args.repeats < 1:
        parser.error("Choose a new output file and a positive repeat count")
    paths = {version: getattr(args, version) for version in VERSIONS}
    sources = ("research/orb_history_benchmark.py", "research/orb_history_probe.cpp",
               "research/coral_b4_fixtures.h", "research/coral_b5_fixtures.h",
               "tests/orb_history_fixtures.h", "tests/orb_seeded_board.h", "tests/orb_color_oracle.h")
    root = Path(__file__).resolve().parents[1]
    report = {
        "schema": 1, "platform": platform.platform(), "deviceVerified": False,
        "repeats": args.repeats, "warmup": 1,
        "method": "Repeat 0 warms each version. Alternate process order. Wall time covers solve only. P95 uses nearest rank.",
        "acceptance": "Safe replay across all phases plus fixture-specific first-wave, attack or exchange requirements.",
        "qualityLossRounds": "Measured pairs with less goal progress, Combo, attack or healing, increased hazards or a lost replay.",
        "commits": {version: getattr(args, version + "_commit") for version in VERSIONS},
        "binarySHA256": {version: sha256(path) for version, path in paths.items()},
        "sourceSHA256": {name: sha256(root / name) for name in sources},
        "runs": [],
    }
    for repeat in range(args.repeats + 1):
        order = VERSIONS if repeat % 2 else VERSIONS[::-1]
        for version in order:
            print(f"{version} {repeat}/{args.repeats}", flush=True)
            report["runs"].append({"version": version, "repeat": repeat, "cases": read_probe(paths[version])})
    report["cases"] = compare_runs(report["runs"])
    for name, result in report["cases"].items():
        line = f"{name} {result['verdict']}"
        for version in VERSIONS:
            if version in result:
                summary = result[version]
                timing = summary["metrics"]["wallMS"]
                line += (f"  {version} {summary['accepted']}/{args.repeats}"
                         f"  median/p95 {timing['median']:.3f}/{timing['p95']:.3f} ms")
        if result.get("qualityLossRounds"):
            line += "  losses " + ", ".join(result["qualityLossRounds"])
        print(line)
    counts = Counter(entry["verdict"] for entry in report["cases"].values())
    report["counts"] = dict(counts)
    with args.output.open("x", encoding="utf-8") as stream:
        json.dump(report, stream, ensure_ascii=False, allow_nan=False, indent=2)
        stream.write("\n")
    if any(counts[error] for error in ("invalid", "missing", "incomparable")):
        raise SystemExit(f"Incomplete comparison. See {args.output}")


if __name__ == "__main__":
    main()
