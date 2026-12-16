"""Focused regression tests for the C14 creative verification foundation.

Pure Python/unit tests only: they do not build, start a game, run a live
scenario, or modify journals. They exercise:
- devscripts/creative-verify.py fixture matrix through dev-loop evaluator
- mutation/restoration self-test and unrelated-error guard
- convergence full/partial/diverged equations
- creative performance latency/render lifecycle verdicts
- Gate 1 pack contract validation and mutation rejection
- fault matrix validation against existing badconn presets and mutations
"""
from __future__ import annotations

import copy
import importlib.util
import json
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT))
sys.path.insert(0, str(ROOT / "devscripts"))


def _load(name: str, path: Path):
    spec = importlib.util.spec_from_file_location(name, path)
    assert spec and spec.loader
    module = importlib.util.module_from_spec(spec)
    sys.modules[name] = module
    spec.loader.exec_module(module)
    return module


CV = _load("creative_verify_tests", ROOT / "devscripts" / "creative-verify.py")
DEV_LOOP = _load("creative_verify_dev_loop_tests", ROOT / "devscripts" / "dev-loop.py")


class AssertionFixtureTests(unittest.TestCase):
    def test_fixture_matrix_covers_every_assertion_operator(self) -> None:
        report = CV.run_fixtures()
        self.assertTrue(report["passed"], report["failures"])
        operators = {case["operator"] for case in CV._fixture_cases()}
        self.assertEqual(operators, set(DEV_LOOP._SCENARIO_ASSERTION_TYPES))
        self.assertGreaterEqual(report["fixture_count"], 50)
        self.assertGreaterEqual(report["validation_count"], 8)

    def test_paired_positive_and_negative_exist_for_every_operator(self) -> None:
        cases = CV._fixture_cases()
        by_operator: dict[str, set[bool]] = {}
        for case in cases:
            by_operator.setdefault(case["operator"], set()).add(case["expected_pass"])
        for operator in DEV_LOOP._SCENARIO_ASSERTION_TYPES:
            self.assertEqual(by_operator.get(operator), {True, False}, operator)

    def test_assertion_fields_persisted_in_result(self) -> None:
        report = CV.run_fixtures()
        by_id = {item["case_id"]: item for item in report["fixtures"]}
        approx = by_id["FX-APPROX-BOUNDARY-PASS"]
        self.assertEqual(approx["assertion_id"], "FX-APPROX-ID")
        self.assertEqual(approx["tolerance"], 0.01)
        self.assertGreaterEqual(approx["matched_event_refs_count"], 1)
        self.assertFalse(approx["assertion_id_generated"])
        generated = by_id["FX-PRESENT-FAIL"]
        self.assertTrue(generated["assertion_id_generated"])

    def test_cross_event_tolerance_extension_rejects_negative_tolerance(self) -> None:
        scenario = {
            "id": "creative_verification_fixture",
            "assertions": [{
                "type": "event_fields_equal", "tolerance": -1,
                "left": {"event": "a.b", "field": "id"},
                "right": {"event": "c.d", "field": "id"},
            }],
        }
        with self.assertRaisesRegex(ValueError, "tolerance"):
            DEV_LOOP._scenario_validate(scenario, ROOT / "creative_verification_fixture.json")

    def test_duplicate_explicit_assertion_id_rejected(self) -> None:
        scenario = {
            "id": "creative_verification_fixture",
            "assertions": [{"id": "DUP", "type": "event_present", "event": "x.y"},
                           {"id": "DUP", "type": "event_absent", "event": "x.z"}],
        }
        with self.assertRaisesRegex(ValueError, "duplicates assertion id"):
            DEV_LOOP._scenario_validate(scenario, ROOT / "creative_verification_fixture.json")

    def test_payload_field_preferred_over_colliding_journal_metadata(self) -> None:
        record = {
            "event": "replay.verify.failed",
            "reason": "replay verification failed: human journal reason",
            "level": "IMPORTANT",
            "fields": {"reason": "source_hash_mismatch", "path": "x"},
        }
        self.assertEqual(DEV_LOOP._field_path(record, "reason"),
                         "source_hash_mismatch")
        self.assertEqual(DEV_LOOP._field_path(record, "fields.reason"),
                         "source_hash_mismatch")
        self.assertEqual(DEV_LOOP._field_path(record, "event"),
                         "replay.verify.failed")
        ok, results = DEV_LOOP._evaluate_assertions([{
            "id": "A-REASON", "type": "event_field_count_at_least",
            "event": "replay.verify.failed", "field": "reason",
            "equals": "source_hash_mismatch", "minimum": 1,
        }], [record], "creative_verification_fixture")
        self.assertTrue(ok, results)


class MutationSelfTestTests(unittest.TestCase):
    def test_mutations_rejected_for_expected_reason_and_restored(self) -> None:
        report = CV.run_mutations()
        self.assertTrue(report["passed"], report["failures"])
        self.assertGreaterEqual(report["mutation_count"], 10)
        for record in report["mutations"]:
            self.assertTrue(record["mutation_rejected_for_expected_reason"], record["mutation_id"])
            self.assertTrue(record["restored_original_passed"], record["mutation_id"])
            self.assertTrue(record["passed"], record["mutation_id"])
        self.assertTrue(report["guard"]["passed"])
        self.assertFalse(report["guard"]["counted_as_proof"])

    def test_mutations_leave_no_modified_fixture_files(self) -> None:
        before = CV.run_fixtures()["passed"]
        CV.run_mutations()
        self.assertTrue(CV.run_fixtures()["passed"])
        self.assertEqual(before, True)


class ConvergenceTests(unittest.TestCase):
    def test_convergence_self_test(self) -> None:
        report = CV.convergence_self_test()
        self.assertTrue(report["passed"], report["failures"])
        self.assertGreaterEqual(report["case_count"], 10)

    def test_full_requires_all_equations_and_partial_is_distinct(self) -> None:
        h = "a" * 64
        manifest = [{"asset_id": "a1", "sha256": h, "byte_size": 12, "verified": True}]
        state = {"project_id": "p", "branch_id": "main", "canonical_revision": 2,
                 "canonical_project_hash": "b" * 64, "required_asset_manifest": manifest,
                 "missing_required_operations": [], "duplicate_applied_operations": 0,
                 "project_state": "full", "placeholders": []}
        self.assertEqual(CV.evaluate_convergence(state, copy.deepcopy(state))["verdict"], "FULL_CONVERGED")
        partial = copy.deepcopy(state)
        partial["project_state"] = "partial"
        partial["required_asset_manifest"][0]["verified"] = False
        partial["placeholders"] = [{"asset_id": "a1"}]
        result = CV.evaluate_convergence(partial, copy.deepcopy(partial))
        self.assertTrue(result["passed"])
        self.assertEqual(result["verdict"], "PARTIAL_CONVERGED")
        mismatch = copy.deepcopy(state)
        mismatch["required_asset_manifest"][0]["sha256"] = "c" * 64
        result = CV.evaluate_convergence(state, mismatch)
        self.assertFalse(result["passed"])
        self.assertIn("required_asset_manifest_equal", result["failures"])

    def test_invalid_state_is_not_pass(self) -> None:
        result = CV.evaluate_convergence({}, {})
        self.assertFalse(result["passed"])
        self.assertEqual(result["verdict"], "INVALID")


class PerformanceSelfTestTests(unittest.TestCase):
    def test_perf_self_test_and_missing_metric_never_pass(self) -> None:
        report = CV.perf_self_test()
        self.assertTrue(report["passed"], report["failures"])
        events = CV._synthetic_perf_events()
        self.assertEqual(CV.evaluate_perf(events["pass"])["verdict"], "PASS")
        self.assertEqual(CV.evaluate_perf(events["fail"])["verdict"], "FAIL")
        self.assertEqual(CV.evaluate_perf(events["inconclusive"])["verdict"], "INCONCLUSIVE")
        missing = [e for e in events["pass"] if e["event"] != "creative.timeline.seek_completed"]
        self.assertEqual(CV.evaluate_perf(missing)["verdict"], "INCONCLUSIVE")
        # Completed without validated must fail even if latency samples pass.
        broken = copy.deepcopy(events["pass"])
        broken = [e for e in broken if e["event"] != "creative.render.validated"]
        result = CV.evaluate_perf(broken)
        self.assertEqual(result["verdict"], "FAIL")
        self.assertTrue(any("without validated" in x for x in result["failures"]))

    def test_perf_cli_reads_jsonl_events(self) -> None:
        events = CV._synthetic_perf_events()["pass"]
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "events.jsonl"
            path.write_text("\n".join(json.dumps(e) for e in events) + "\n", encoding="utf-8")
            out = Path(tmp) / "report.json"
            code = CV.main(["perf", "--events", str(path), "--out", str(out)])
            self.assertEqual(code, 0)
            report = json.loads(out.read_text(encoding="utf-8"))
            self.assertEqual(report["verdict"], "PASS")
            self.assertEqual(report["sources"], [str(path.resolve())])


class Gate1PackTests(unittest.TestCase):
    def test_gate1_pack_is_valid_contract_not_claimed(self) -> None:
        report = CV.validate_gate1_pack()
        self.assertTrue(report["passed"], report["failures"])
        self.assertEqual(report["scenario_count"], 23)
        self.assertFalse(report["gate1_claimed"])
        self.assertEqual(report["status"], "contract_only_not_executed")
        self.assertEqual(set(report["evidence_statuses"].values()), {"not_executed"})

    def test_gate1_pack_mutations_rejected(self) -> None:
        pack = json.loads(CV.GATE1_PACK_DEFAULT.read_text(encoding="utf-8"))
        with tempfile.TemporaryDirectory() as tmp:
            tmpdir = Path(tmp)
            def check(mutated: dict) -> bool:
                path = tmpdir / "pack.json"
                path.write_text(json.dumps(mutated), encoding="utf-8")
                return CV.validate_gate1_pack(path)["passed"]
            self.assertTrue(check(copy.deepcopy(pack)))
            claimed = copy.deepcopy(pack); claimed["gate1_claimed"] = True
            self.assertFalse(check(claimed))
            missing = copy.deepcopy(pack); missing["scenarios"] = missing["scenarios"][:-1]
            self.assertFalse(check(missing))
            bad_assertion = copy.deepcopy(pack)
            bad_assertion["scenarios"][0]["assertions"].append("A-NOT-IN-LEDGER")
            self.assertFalse(check(bad_assertion))
            uncovered = copy.deepcopy(pack)
            uncovered["scenarios"][0]["prompt_steps"] = []
            self.assertFalse(check(uncovered))


class FaultMatrixTests(unittest.TestCase):
    def test_fault_matrix_reuses_badconn_and_covers_all_modes(self) -> None:
        report = CV.validate_fault_matrix()
        self.assertTrue(report["passed"], report["failures"])
        self.assertEqual(report["mode_count"], 14)
        self.assertGreaterEqual(report["existing_badconn_count"], 4)
        for mode in ("latency", "loss", "reorder", "blackout"):
            self.assertTrue(report["badconn_available_modes"].get(mode), mode)

    def test_fault_matrix_mutations_rejected(self) -> None:
        matrix = json.loads(CV.FAULT_MATRIX_DEFAULT.read_text(encoding="utf-8"))
        with tempfile.TemporaryDirectory() as tmp:
            tmpdir = Path(tmp)
            def check(mutated: dict) -> bool:
                path = tmpdir / "matrix.json"
                path.write_text(json.dumps(mutated), encoding="utf-8")
                return CV.validate_fault_matrix(path)["passed"]
            self.assertTrue(check(copy.deepcopy(matrix)))
            missing = copy.deepcopy(matrix); missing["modes"] = missing["modes"][:-1]
            self.assertFalse(check(missing))
            false_existing = copy.deepcopy(matrix)
            false_existing["modes"][0]["implementation"] = "existing_badconn"
            false_existing["modes"][0]["badconn_modes"] = ["duplicate_nonexistent"]
            self.assertFalse(check(false_existing))
            bad_assertion = copy.deepcopy(matrix)
            bad_assertion["modes"][0]["assertions"].append("A-NOT-IN-LEDGER")
            self.assertFalse(check(bad_assertion))


class CliAllTests(unittest.TestCase):
    def test_cli_all_passes_and_writes_report(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            out = Path(tmp) / "creative-verification-report.json"
            code = CV.main(["all", "--out", str(out)])
            self.assertEqual(code, 0)
            report = json.loads(out.read_text(encoding="utf-8"))
            self.assertTrue(report["passed"])
            self.assertTrue(report["fixtures"]["passed"])
            self.assertTrue(report["mutations"]["passed"])
            self.assertTrue(report["convergence"]["passed"])
            self.assertTrue(report["performance"]["passed"])
            self.assertTrue(report["gate1_pack"]["passed"])
            self.assertTrue(report["fault_matrix"]["passed"])
            self.assertFalse(report["gate1_pack"]["gate1_claimed"])


if __name__ == "__main__":
    unittest.main()
