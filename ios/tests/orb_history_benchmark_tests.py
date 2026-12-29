"""Synthetic report checks. No solver calls or historical performance assumptions."""
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "research"))
from orb_history_benchmark import EXPECTED_CASES, compare, compare_runs, distribution


def observation(solved, wall=5):
    combos = 8 if solved else 7
    return {
        "input": {"budgetMS": 800, "steps": 48, "beam": 512, "threads": 0, "fishCell": -1,
                  "width": 6, "height": 5, "types": list(range(6)) * 5, "flags": [0] * 30,
                  "enhancement": [0] * 30, "thornPercent": [0] * 30, "spinnerMask": 1 << 9,
                  "roster": "0", "attackFours": [0] * 5, "attackColumns": [0] * 5,
                  "phases": 6, "goals": [[0, 0, 8, 0]]},
        "status": "solved" if solved else "goals_unmet", "solved": solved, "accepted": solved,
        "valid": True, "replayed": True, "phasesChecked": 6, "steps": 2, "path": [2, 3, 4],
        "goalsMet": solved, "safe": True, "matchedGoals": int(solved), "goalHits": [combos],
        "firstWaveCombos": 6, "combos": combos, "heartOrbs": 3, "heartRecoveryUnits": 36,
        "heartGroups": 1, "heartFours": 0, "poisonErased": 0, "thornDamage": 0, "thornContacts": 0,
        "wallMS": wall, "elapsedMS": int(wall), "evaluated": 100, "deadline": False,
        "solutionTimingAvailable": True, "firstSolutionMS": 0 if solved else None,
        "lastImprovementMS": 1 if solved else None,
    }


class HistoryComparisonTests(unittest.TestCase):
    def test_classification_uses_acceptance_for_the_same_board(self):
        ok, miss = observation(True), observation(False)
        for old, new, verdict in [(ok, miss, "regressed"), (miss, ok, "improved"),
                                  (ok, ok, "retained"), (miss, miss, "still_failing"),
                                  (ok, {**ok, "accepted": False}, "regressed")]:
            with self.subTest(verdict=verdict):
                self.assertEqual(compare([ok, old], [miss, new])["verdict"], verdict)
        mixed = compare([ok, miss, ok], [ok, ok, miss])
        self.assertEqual((mixed["verdict"], mixed["improvedPairs"], mixed["regressedPairs"]), ("mixed", 1, 1))
        self.assertEqual(compare([ok, miss, ok], [ok, miss, ok])["verdict"], "intermittent")

    def test_lost_quality_is_visible_with_unchanged_acceptance(self):
        miss = observation(False)
        lower = dict(miss, combos=6, goalHits=[6])
        result = compare([miss, miss, miss], [lower, miss, lower])
        self.assertEqual(result["verdict"], "still_failing")
        self.assertEqual(result["qualityLossRounds"], {"combos": [2], "goalHits[0]": [2]})
        ok = observation(True)
        ok["input"]["roster"] = "1"
        ok.update(attackBaseline=100, attackShapeValue=6)
        weaker = dict(ok, attackBaseline=90, heartRecoveryUnits=0, heartGroups=0, heartOrbs=0)
        passed = compare([ok, ok], [ok, weaker])
        self.assertEqual(passed["verdict"], "retained")
        self.assertEqual(passed["qualityLossRounds"]["attackBaseline"], [1])
        self.assertEqual(passed["qualityLossRounds"]["heartRecoveryUnits"], [1])
        self.assertEqual(compare([ok, ok], [ok, dict(ok, attackBaseline=None)])["verdict"], "missing")

    def test_both_probes_omitting_the_same_board_is_incomplete(self):
        self.assertEqual(len(EXPECTED_CASES), 27)
        cases = {name: observation(True) for name in EXPECTED_CASES}
        del cases["Coral/B4/0.5.59-orbs/13/2000"]
        runs = [{"version": version, "cases": cases} for version in ("baseline", "candidate") for _ in range(2)]
        report = compare_runs(runs)
        self.assertEqual(report["Coral/B4/0.5.59-orbs/13/2000"]["verdict"], "missing")
        self.assertEqual(report["Coral/B4/0.5.59-orbs/13/800"]["verdict"], "retained")

    def test_warmup_and_missing_measurements_do_not_enter_distributions(self):
        warm = observation(True, 999)
        old = [warm] + [observation(True, wall) for wall in (6, 7, 8, 10, 20)]
        new = [warm] + [observation(True, wall) for wall in (4, 6, 7, 8, 23)]
        result = compare(old, new)
        self.assertEqual(result["verdict"], "retained")
        self.assertEqual(result["medianDelta"]["wallMS"], -1)
        self.assertEqual(result["p95WallDeltaMS"], 3)
        self.assertEqual(result["pairedWallDeltaMS"]["max"], 3)
        self.assertEqual(result["candidate"]["metrics"]["firstSolutionMS"]["median"], 0)
        self.assertIsNone(result["medianDelta"]["healingEstimate"])
        self.assertEqual(distribution([None, 0, None])["samples"], 1)
        self.assertEqual(distribution(range(1, 21))["p95"], 19)
        legacy = dict(warm, solutionTimingAvailable=False, firstSolutionMS=None, lastImprovementMS=None)
        prior = compare([legacy, legacy], [warm, warm])
        self.assertIsNone(prior["baseline"]["metrics"]["firstSolutionMS"])
        self.assertIsNone(prior["medianDelta"]["lastImprovementMS"])

    def test_unverified_replays_or_different_inputs_cannot_count_as_wins(self):
        ok = observation(True)
        for bad, verdict in [
            (None, "missing"), ({**ok, "firstSolutionMS": None}, "missing"),
            ({**ok, "valid": False}, "invalid"), ({**ok, "replayed": False}, "invalid"),
            ({**ok, "phasesChecked": 5}, "invalid"), ({**ok, "safe": False}, "invalid"),
            ({**ok, "goalHits": [7]}, "invalid"), ({**ok, "input": {**ok["input"], "types": []}}, "invalid"),
            ({**ok, "input": {**ok["input"], "budgetMS": 2000}}, "incomparable"),
        ]:
            with self.subTest(verdict=verdict):
                self.assertEqual(compare([ok, ok], [ok, bad])["verdict"], verdict)

    def test_exchange_wait_is_not_solution_time(self):
        sample = observation(True, 8)
        sample["input"].update(fishCell=9, budgetMS=799, remainingFrames=420)
        sample.update(lastImprovementMS=None, takeWaitFrames=314, requiredFrames=352, exchanges=[[1, 2, 5, 3], [3, 4, 5, 2]],
                      path=[4, 9, 8, 9, 14], steps=4)
        result = compare([sample, sample], [sample, sample])
        self.assertIsNone(result["candidate"]["metrics"]["lastImprovementMS"])
        self.assertEqual(result["candidate"]["metrics"]["wallMS"]["median"], 8)
        self.assertEqual(result["candidate"]["metrics"]["takeWaitFrames"]["median"], 314)
        self.assertEqual(result["medianDelta"]["requiredFrames"], 0)
        expired = dict(sample, requiredFrames=420)
        self.assertEqual(compare([sample, sample], [sample, expired])["verdict"], "invalid")


if __name__ == "__main__":
    unittest.main()
