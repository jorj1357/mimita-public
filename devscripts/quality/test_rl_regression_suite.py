"""Focused tests for the Rocket League regression suite and comparator.

These tests do not start a game, run a scenario, or build anything. They
validate the suite manifest and exercise the pure collection, classification,
and baseline-recording helpers in `devscripts/rl-regression.py`.
"""

from __future__ import annotations

import importlib.util
import json
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SUITE = ROOT / "devscripts" / "scenarios" / "suites" / "rl_gold_baseline_v1.json"

_spec = importlib.util.spec_from_file_location(
    "rl_regression_entry", ROOT / "devscripts" / "rl-regression.py")
assert _spec and _spec.loader
_module = importlib.util.module_from_spec(_spec)
sys.modules[_spec.name] = _module
_spec.loader.exec_module(_module)


def _result_file(root: Path, run_id: str, scenario_id: str, verdict: str,
                 build_id: str = "build-a", generation: int = 100) -> Path:
    path = root / run_id / "scenario-results" / f"{scenario_id}-request.json"
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps({
        "test_id": scenario_id,
        "result": verdict,
        "run_id": run_id,
        "build_id": build_id,
        "game_generation": generation,
    }), encoding="utf-8")
    return path


class ClassifyTests(unittest.TestCase):
    def test_pass_to_fail_is_regression(self) -> None:
        self.assertEqual(_module.classify("PASS", "FAIL"), "REGRESSION")

    def test_pass_to_inconclusive_is_regression(self) -> None:
        self.assertEqual(_module.classify("PASS", "INCONCLUSIVE"), "REGRESSION")

    def test_fail_to_pass_is_improved(self) -> None:
        self.assertEqual(_module.classify("FAIL", "PASS"), "IMPROVED")

    def test_fail_to_fail_is_unchanged(self) -> None:
        self.assertEqual(_module.classify("FAIL", "FAIL"), "UNCHANGED")

    def test_missing_current_result(self) -> None:
        self.assertEqual(_module.classify("PASS", None), "MISSING")

    def test_unstable_never_regresses(self) -> None:
        self.assertEqual(_module.classify("UNSTABLE", "FAIL"), "UNSTABLE")
        self.assertEqual(_module.classify("UNSTABLE", "PASS"), "UNSTABLE")

    def test_no_baseline(self) -> None:
        self.assertEqual(_module.classify(None, "PASS"), "NO-BASELINE")


class SuiteManifestTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.suite = json.loads(SUITE.read_text(encoding="utf-8"))

    def test_schema_and_identity(self) -> None:
        self.assertEqual(self.suite["schema_version"], 1)
        self.assertEqual(self.suite["id"], "rl_gold_baseline_v1")
        self.assertEqual(self.suite["map"], "rl_arena")

    def test_unique_existing_rocket_scenarios(self) -> None:
        ids = [entry["id"] for entry in self.suite["scenarios"]]
        self.assertEqual(len(ids), len(set(ids)))
        self.assertGreaterEqual(len(ids), 10)
        for scenario_id in ids:
            self.assertTrue(scenario_id.startswith("rocket_"), scenario_id)
            self.assertTrue((ROOT / "devscripts" / "scenarios" / f"{scenario_id}.json").is_file(),
                            scenario_id)

    def test_every_scenario_targets_rl_arena(self) -> None:
        for entry in self.suite["scenarios"]:
            scenario = json.loads(
                (ROOT / "devscripts" / "scenarios" / f"{entry['id']}.json").read_text(encoding="utf-8"))
            self.assertEqual(scenario["launch"].get("map", "rl_arena"), "rl_arena", entry["id"])

    def test_behaviors_are_grouped(self) -> None:
        behaviors = {entry["behavior"] for entry in self.suite["scenarios"]}
        self.assertEqual(behaviors, {"air-control", "ground-and-landing",
                                     "wall-and-ceiling", "ball", "settling",
                                     "camera", "controls", "practice", "rules",
                                     "performance"})


class CollectTests(unittest.TestCase):
    def setUp(self) -> None:
        self._old_logs = _module.LOGS
        self._tmp = tempfile.TemporaryDirectory()
        self.root = Path(self._tmp.name)
        _module.LOGS = self.root

    def tearDown(self) -> None:
        _module.LOGS = self._old_logs
        self._tmp.cleanup()

    def test_latest_run_wins_and_incomplete_is_skipped(self) -> None:
        _result_file(self.root, "20261206_100000", "rocket_test_v1", "FAIL")
        _result_file(self.root, "20261206_110000", "rocket_test_v1", "PASS")
        incomplete = self.root / "20261206_120000" / "scenario-results" / "rocket_test_v1-request.json"
        incomplete.parent.mkdir(parents=True)
        incomplete.write_text(json.dumps({"test_id": "rocket_test_v1", "result": ""}),
                              encoding="utf-8")
        latest = _module.collect_latest({"rocket_test_v1"})
        self.assertEqual(latest["rocket_test_v1"]["result"], "PASS")
        self.assertEqual(latest["rocket_test_v1"]["run_id"], "20261206_110000")

    def test_unrelated_scenario_is_ignored(self) -> None:
        _result_file(self.root, "20261206_100000", "rocket_other_v1", "PASS")
        self.assertEqual(_module.collect_latest({"rocket_test_v1"}), {})

    def test_same_build_pass_and_fail_records_unstable(self) -> None:
        _result_file(self.root, "20261206_100000", "rocket_test_v1", "FAIL", build_id="build-a")
        _result_file(self.root, "20261206_110000", "rocket_test_v1", "PASS", build_id="build-a")
        suite = {"id": "test_suite", "scenarios": [{"id": "rocket_test_v1"}]}
        out = self.root / "baseline.json"
        baseline = _module.record_baseline(suite, _module.collect_latest({"rocket_test_v1"}),
                                          out, "test")
        self.assertEqual(baseline["results"]["rocket_test_v1"]["result"], "UNSTABLE")
        self.assertEqual(json.loads(out.read_text(encoding="utf-8"))["results"]
                         ["rocket_test_v1"]["observed_result"], "PASS")

    def test_single_verdict_is_recorded_as_is(self) -> None:
        _result_file(self.root, "20261206_100000", "rocket_test_v1", "PASS", build_id="build-a")
        suite = {"id": "test_suite", "scenarios": [{"id": "rocket_test_v1"}]}
        baseline = _module.record_baseline(suite, _module.collect_latest({"rocket_test_v1"}),
                                          self.root / "baseline.json", "test")
        self.assertEqual(baseline["results"]["rocket_test_v1"]["result"], "PASS")


if __name__ == "__main__":
    unittest.main()
