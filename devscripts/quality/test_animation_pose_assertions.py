"""Positive and negative fixtures for the animation pose/arm smoothness events.

These tests never start a game or a build. They load the dev-loop entry module and
exercise the pure scenario assertion evaluator against synthetic journal records for
the events added for issue-7c963343e9bf:

  anim.pose.step.check, anim.pose.snap, anim.pose.tick_pair,
  anim.pose.tick_pair_mismatch, anim.pose.interpolation.sampled,
  anim.pose.interpolation.disabled, anim.pose.previous_stale,
  anim.arm.oscillation, anim.arm.snap, anim.arm.target_stale

Each fixture states the failure mode it guards: missing event, reordered event, wrong
actor identity, setup-only sample, exact boundary, and an absent detector that must not
be read as a pass.
"""

from __future__ import annotations

import importlib.util
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT))
sys.path.insert(0, str(ROOT / "devscripts"))

_spec = importlib.util.spec_from_file_location(
    "dev_loop_animation_fixture_entry", ROOT / "devscripts" / "dev-loop.py")
assert _spec and _spec.loader
_module = importlib.util.module_from_spec(_spec)
sys.modules[_spec.name] = _module
_spec.loader.exec_module(_module)


def record(name: str, offset: int, fields: dict, journal: str = "client-01") -> dict:
    return {
        "event": name,
        "fields": fields,
        "_journal_ref": {
            "journal_path": journal,
            "byte_start": offset,
            "byte_end": offset + 10,
            "run_id": "animation-fixture",
            "instance_id": "client-01",
            "event_id": name,
            "event": name,
            "tick": offset,
        },
    }


def step_check(offset: int, actor: str = "local", max_step: float = 0.02,
               budget: float = 0.05, speed: float = 1.0) -> dict:
    return record("anim.pose.step.check", offset, {
        "actor": actor,
        "actor_class": "local_player",
        "pose_tick": offset,
        "max_step_m": max_step,
        "budget_m": budget,
        "speed_mps": speed,
        "parts": 18,
        "sample_domain": "fixed_tick",
    })


class CoverageFixtures(unittest.TestCase):
    """A missing sample must fail, never count as a zero-violation pass."""

    def evaluate(self, assertions, records, boundaries=None):
        return _module._evaluate_assertions(list(assertions), records,
                                            "animation_smoothness_fixture",
                                            boundaries)

    def test_step_check_present_passes(self) -> None:
        ok, results = self.evaluate(
            [{"id": "A-POSE-STEP-PRESENT", "type": "event_present",
              "event": "anim.pose.step.check"}], [step_check(10)])
        self.assertTrue(ok)
        self.assertEqual(results[0]["assertion_id"], "A-POSE-STEP-PRESENT")

    def test_missing_step_check_fails(self) -> None:
        ok, _ = self.evaluate(
            [{"type": "event_present", "event": "anim.pose.step.check"}], [])
        self.assertFalse(ok)

    def test_absent_detector_alone_is_not_a_pass(self) -> None:
        # `event_absent` on an empty journal is vacuously true. The suite must pair
        # it with a coverage assertion, which is why the scenario carries both.
        ok_alone, _ = self.evaluate(
            [{"type": "event_absent", "event": "anim.pose.snap"}], [])
        self.assertTrue(ok_alone)
        ok_paired, _ = self.evaluate(
            [{"type": "event_absent", "event": "anim.pose.snap"},
             {"type": "event_present", "event": "anim.pose.step.check"}], [])
        self.assertFalse(ok_paired)

    def test_snap_present_fails_the_absence_assertion(self) -> None:
        records = [step_check(10),
                   record("anim.pose.snap", 11, {
                       "actor": "local", "part": "head", "step_m": 0.42,
                       "budget_m": 0.05, "reason": "step_over_budget"})]
        ok, _ = self.evaluate(
            [{"type": "event_absent", "event": "anim.pose.snap"}], records)
        self.assertFalse(ok)


class BoundaryFixtures(unittest.TestCase):
    def evaluate(self, assertions, records):
        return _module._evaluate_assertions(list(assertions), records,
                                            "animation_smoothness_fixture")

    def test_step_exactly_at_budget_passes(self) -> None:
        ok, _ = self.evaluate(
            [{"type": "event_field_all_at_most", "event": "anim.pose.step.check",
              "field": "max_step_m", "value": 0.05}],
            [step_check(10, max_step=0.05, budget=0.05)])
        self.assertTrue(ok)

    def test_step_just_outside_budget_fails(self) -> None:
        ok, _ = self.evaluate(
            [{"type": "event_field_all_at_most", "event": "anim.pose.step.check",
              "field": "max_step_m", "value": 0.05}],
            [step_check(10, max_step=0.0501, budget=0.05)])
        self.assertFalse(ok)

    def test_tick_pair_lag_within_declared_stride_passes(self) -> None:
        ok, _ = self.evaluate(
            [{"type": "event_field_all_at_most", "event": "anim.pose.tick_pair",
              "field": "lag_ticks", "value": 2}],
            [record("anim.pose.tick_pair", 10, {
                "actor": "npc-1", "root_tick": 500, "pose_tick": 498,
                "lag_ticks": 2, "declared_stride_ticks": 2, "same_pair": True})])
        self.assertTrue(ok)

    def test_tick_pair_beyond_declared_stride_fails(self) -> None:
        ok, _ = self.evaluate(
            [{"type": "event_field_all_at_most", "event": "anim.pose.tick_pair",
              "field": "lag_ticks", "value": 2}],
            [record("anim.pose.tick_pair", 10, {
                "actor": "npc-1", "root_tick": 500, "pose_tick": 496,
                "lag_ticks": 4, "declared_stride_ticks": 2, "same_pair": False})])
        self.assertFalse(ok)


class IdentityAndOrderFixtures(unittest.TestCase):
    def evaluate(self, assertions, records, boundaries=None):
        return _module._evaluate_assertions(list(assertions), records,
                                            "animation_smoothness_fixture",
                                            boundaries)

    def test_wrong_actor_identity_fails(self) -> None:
        ok, _ = self.evaluate(
            [{"type": "event_field_equals", "event": "anim.pose.step.check",
              "field": "actor", "value": "npc-1"}], [step_check(10, actor="local")])
        self.assertFalse(ok)

    def test_setup_only_sample_is_excluded(self) -> None:
        setup = step_check(1)
        ok, _ = self.evaluate(
            [{"type": "event_present", "event": "anim.pose.step.check",
              "scope": "experiment"}], [setup], {"client-01": 10})
        self.assertFalse(ok)

    def test_reordered_tick_pair_and_mismatch_fails_sequence(self) -> None:
        mismatched = record("anim.pose.tick_pair_mismatch", 20, {
            "actor": "npc-1", "root_tick": 500, "pose_tick": 496,
            "lag_ticks": 4})
        sampled = record("anim.pose.tick_pair", 21, {
            "actor": "npc-1", "root_tick": 500, "pose_tick": 500,
            "lag_ticks": 0, "same_pair": True})
        sequence = {"type": "event_sequence", "events": [
            {"event": "anim.pose.tick_pair"},
            {"event": "anim.pose.tick_pair_mismatch"}]}
        # Journal order is the byte offset, so a mismatch record that precedes the
        # tick-pair sample cannot satisfy the required order.
        ok, _ = self.evaluate([sequence], [mismatched, sampled])
        self.assertFalse(ok)
        ordered_sample = record("anim.pose.tick_pair", 20, {
            "actor": "npc-1", "root_tick": 500, "pose_tick": 500,
            "lag_ticks": 0, "same_pair": True})
        ordered_mismatch = record("anim.pose.tick_pair_mismatch", 21, {
            "actor": "npc-1", "root_tick": 500, "pose_tick": 496,
            "lag_ticks": 4})
        ok, _ = self.evaluate([sequence], [ordered_sample, ordered_mismatch])
        self.assertTrue(ok)

    def test_interpolation_sample_requires_alpha_progress(self) -> None:
        # A pinned alpha is the disabled-interpolation symptom; the sample exposes it
        # so a scenario can assert the field instead of trusting the event name.
        ok, _ = self.evaluate(
            [{"type": "event_field_all_at_most",
              "event": "anim.pose.interpolation.sampled",
              "field": "alpha", "value": 0.999}],
            [record("anim.pose.interpolation.sampled", 10, {
                "actor": "local", "alpha": 1.0, "alpha_pinned": True,
                "interpolation_enabled": True, "has_previous": True,
                "parts_interpolated": 18})])
        self.assertFalse(ok)


if __name__ == "__main__":
    unittest.main()
