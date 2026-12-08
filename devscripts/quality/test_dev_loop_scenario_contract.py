"""Focused tests for the RL scenario assertion/result contract.

These tests do not start a game or a build. They load the dev-loop entry module
and exercise the pure assertion evaluator and scenario validator.
"""

from __future__ import annotations

import importlib.util
import json
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT))
sys.path.insert(0, str(ROOT / "devscripts"))

_spec = importlib.util.spec_from_file_location(
    "dev_loop_scenario_contract_entry", ROOT / "devscripts" / "dev-loop.py")
assert _spec and _spec.loader
_module = importlib.util.module_from_spec(_spec)
sys.modules[_spec.name] = _module
_spec.loader.exec_module(_module)


def _records(*values: float) -> list[dict]:
    return [{"event": "vehicle.test", "fields": {"value": value}}
            for value in values]


class NumericAssertionTests(unittest.TestCase):
    def evaluate(self, assertion: dict, values: list[float]):
        ok, results = _module._evaluate_assertions(
            [assertion], _records(*values), "rocket_test")
        return ok, results[0]

    def test_all_at_most_fails_on_one_violation(self) -> None:
        ok, result = self.evaluate({
            "type": "event_field_all_at_most", "event": "vehicle.test",
            "field": "value", "value": 3.0,
        }, [1.0, 5.0])
        self.assertFalse(ok)
        self.assertEqual(result["actual"]["samples"], 2)
        self.assertEqual(result["actual"]["first_failure"]["value"], 5.0)

    def test_any_at_least_passes_on_one_sample(self) -> None:
        ok, result = self.evaluate({
            "type": "event_field_any_at_least", "event": "vehicle.test",
            "field": "value", "value": 4.0,
        }, [1.0, 5.0])
        self.assertTrue(ok)
        self.assertIsNone(result["actual"]["first_failure"])

    def test_last_uses_the_last_matching_sample(self) -> None:
        ok, _ = self.evaluate({
            "type": "event_field_last_at_least", "event": "vehicle.test",
            "field": "value", "value": 4.0,
        }, [5.0, 1.0])
        self.assertFalse(ok)

    def test_between_requires_every_sample_for_all(self) -> None:
        ok, result = self.evaluate({
            "type": "event_field_all_between", "event": "vehicle.test",
            "field": "value", "minimum": 2.0, "maximum": 4.0,
        }, [1.0, 5.0])
        self.assertFalse(ok)
        self.assertEqual(result["actual"]["minimum"], 2.0)

    def test_missing_samples_fail(self) -> None:
        ok, result = self.evaluate({
            "type": "event_field_all_at_least", "event": "vehicle.test",
            "field": "value", "value": 1.0,
        }, [])
        self.assertFalse(ok)
        self.assertEqual(result["actual"]["samples"], 0)


class ScenarioValidationTests(unittest.TestCase):
    def test_rocket_scenario_rejects_legacy_ambiguous_type(self) -> None:
        scenario = {
            "id": "rocket_contract_test",
            "assertions": [{
                "type": "event_field_at_most", "event": "vehicle.landing",
                "field": "tilt_deg", "value": 3.0,
            }],
        }
        with self.assertRaisesRegex(ValueError, "legacy ambiguous"):
            _module._scenario_validate(scenario, ROOT / "scenario.json")

    def test_rocket_scenario_rejects_nonexistent_event(self) -> None:
        scenario = {
            "id": "rocket_contract_test",
            "assertions": [{
                "type": "event_absent", "event": "vehicle.rest.tilted",
            }],
        }
        with self.assertRaisesRegex(ValueError, "not emitted by source"):
            _module._scenario_validate(scenario, ROOT / "scenario.json")

    def test_valid_rocket_assertion_passes_validation(self) -> None:
        scenario = {
            "id": "rocket_contract_test",
            "assertions": [{
                "type": "event_field_all_between", "event": "vehicle.landing",
                "field": "tilt_deg", "minimum": 0.0, "maximum": 3.0,
            }],
        }
        _module._scenario_validate(scenario, ROOT / "scenario.json")

    def test_rocket_scenario_rejects_non_rl_map(self) -> None:
        scenario = {
            "id": "rocket_contract_test",
            "launch": {"map": "arena2"},
            "assertions": [{
                "type": "event_present", "event": "vehicle.landing",
            }],
        }
        with self.assertRaisesRegex(ValueError, "must use rl_arena"):
            _module._scenario_validate(scenario, ROOT / "scenario.json")



class VisibilityPolicyTests(unittest.TestCase):
    def test_missing_visibility_defaults_headless(self) -> None:
        self.assertEqual(_module._effective_visibility({}), ("headless", ""))

    def test_explicit_visible_opt_in(self) -> None:
        self.assertEqual(
            _module._effective_visibility({"visibility": "visible"}),
            ("visible", ""))

    def test_headless_is_accepted_without_a_reason(self) -> None:
        self.assertEqual(
            _module._effective_visibility({"visibility": "headless"}),
            ("headless", ""))

    def test_visible_reason_is_preserved(self) -> None:
        self.assertEqual(
            _module._effective_visibility({
                "visibility": "visible",
                "visible_reason": "inspection only",
            }),
            ("visible", "inspection only"))

    def test_scenarios_follow_headless_default(self) -> None:
        root = ROOT / "devscripts" / "scenarios"
        for path in sorted(root.glob("rocket_*.json")):
            data = json.loads(path.read_text(encoding="utf-8"))
            launch = data.get("launch") if isinstance(data.get("launch"), dict) else {}
            mode, _reason = _module._effective_visibility(launch, path.stem)
            declared = str(launch.get("visibility", "") or "").strip().lower()
            if declared == "visible":
                self.assertEqual(mode, "visible", path.name)
            else:
                self.assertEqual(
                    mode, "headless",
                    f"{path.name} must be headless unless it explicitly opts in "
                    f"with visibility=visible")


if __name__ == "__main__":
    unittest.main()
