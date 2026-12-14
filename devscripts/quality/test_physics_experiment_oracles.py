"""Focused tests for the native vehicle physics experiment oracle.

These tests do not start a game, run a scenario, or build anything. They pin the
three treatment equations to the exact scalar values in
`docs/research/physics-parity/native-physics-experiment-handoff.md` and prove
that every named fault mutation is caught by its owning check.

The oracle lives in `devscripts/physics_experiment_oracles.py`; there is one
implementation for the live report and for this test.
"""

from __future__ import annotations

import importlib.util
import math
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]

_spec = importlib.util.spec_from_file_location(
    "physics_experiment_oracles",
    ROOT / "devscripts" / "physics_experiment_oracles.py")
assert _spec and _spec.loader
oracles = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(oracles)


class SuspensionThresholdTests(unittest.TestCase):
    """Treatment A: RocketSim zeroes relVel when dot(normal, up) <= 0.1."""

    def _row(self, denom=0.05, normal_speed=-4.0):
        return {"denom": denom, "normal_speed_mps": normal_speed,
                "wheel_mass_kg": 45.0}

    def test_baseline_keeps_the_ten_x_projection(self) -> None:
        expected = oracles.suspension_expected(self._row(), oracles.ALL_OFF)
        self.assertEqual(expected["clip_inv"], 10.0)
        self.assertEqual(expected["rel_vel_mps"], -40.0)
        self.assertFalse(expected["threshold_applied"])

    def test_treatment_zeroes_the_relative_velocity(self) -> None:
        expected = oracles.suspension_expected(self._row(), oracles.ALL_ON)
        self.assertEqual(expected["clip_inv"], 10.0)
        self.assertEqual(expected["rel_vel_mps"], 0.0)
        self.assertTrue(expected["threshold_applied"])

    def test_threshold_is_strictly_greater_than_one_tenth(self) -> None:
        at_boundary = oracles.suspension_expected(
            self._row(denom=0.1), oracles.ALL_ON)
        above_boundary = oracles.suspension_expected(
            self._row(denom=0.100001), oracles.ALL_ON)
        self.assertEqual(at_boundary["rel_vel_mps"], 0.0)
        self.assertFalse(above_boundary["threshold_applied"])
        self.assertAlmostEqual(above_boundary["clip_inv"], 1.0 / 0.100001,
                               places=6)

    def test_global_impulse_cap_is_one_hundred_newton_seconds(self) -> None:
        expected = oracles.suspension_expected(self._row(), oracles.ALL_ON)
        self.assertAlmostEqual(expected["total_impulse_cap"], 100.0, places=9)

    def test_handoff_treatment_impulse_row(self) -> None:
        # Handoff A table: 7,150 N force over 1/120 s = 59.5833 N*s.
        handoff_impulse = 7150.0 * (1.0 / 120.0)
        self.assertAlmostEqual(handoff_impulse, 59.5833333333, places=9)
        damped = 59.5833333333
        self.assertLess(damped, oracles.suspension_expected(
            self._row(), oracles.ALL_ON)["total_impulse_cap"])


class HardpointCurveTests(unittest.TestCase):
    """Treatment B: curve input from the wheel-hardpoint point velocity."""

    def setUp(self) -> None:
        self.row, self.tick = oracles._curve_reference(contact=False)

    def test_handoff_hardpoint_side_speed(self) -> None:
        self.assertAlmostEqual(self.row["side_speed_mps"], 1.7851, places=6)

    def test_handoff_curve_input(self) -> None:
        expected = 1.7851 / (8.0 + 1.7851 + 1e-4)
        self.assertAlmostEqual(self.row["curve_input"], expected, places=12)
        self.assertAlmostEqual(self.row["curve_input"], 0.1824285656,
                               places=6)

    def test_contact_sample_is_the_baseline_value(self) -> None:
        contact_row, tick = oracles._curve_reference(contact=True)
        expected = oracles.friction_curve_expected(contact_row, tick)
        self.assertAlmostEqual(contact_row["side_speed_mps"], 1.0, places=9)
        self.assertAlmostEqual(expected["curve_input"],
                               1.0 / (8.0 + 1.0 + 1e-4), places=12)
        # Handoff baseline curve input for the same state.
        self.assertAlmostEqual(expected["curve_input"], 0.1111098766,
                               places=6)

    def test_hardpoint_velocity_identity(self) -> None:
        expected = oracles.friction_curve_expected(self.row, self.tick)
        self.assertLessEqual(
            oracles.max_abs_diff(expected["sample_velocity"],
                                 self.row["sample_velocity"]), 1e-12)

    def test_below_threshold_yields_zero_curve_input(self) -> None:
        self.assertEqual(oracles.curve_input_expected(0.05, 8.0), 0.0)
        self.assertGreater(oracles.curve_input_expected(0.05001, 8.0), 0.0)


class ContactEffectiveMassTests(unittest.TestCase):
    """Treatment C: bilateral denominator from the actual contact lever."""

    def _impulse(self, denominator) -> float:
        effective_mass = 1.0 / denominator
        return (-2.0 * effective_mass * 0.8 * 1.0 * oracles.BILATERAL_SCALE
                * (oracles.DEFAULT_MASS_KG / 3.0) * oracles.DT)

    def test_handoff_front_and_rear_impulses(self) -> None:
        for wheel, denominators in oracles.REFERENCE_DENOMINATORS.items():
            contact = self._impulse(denominators["contact"])
            projected = self._impulse(denominators["projected"])
            self.assertAlmostEqual(
                contact, oracles.REFERENCE_IMPULSES[wheel]["contact"],
                places=6, msg=wheel)
            self.assertAlmostEqual(
                projected, oracles.REFERENCE_IMPULSES[wheel]["projected"],
                places=6, msg=wheel)

    def test_contact_lever_raises_the_denominator(self) -> None:
        for denominators in oracles.REFERENCE_DENOMINATORS.values():
            self.assertGreater(denominators["contact"],
                               denominators["projected"])

    def test_documented_inertia_is_preserved(self) -> None:
        # The experiments must not "fix" the inertia; these are the current
        # refreshMassProperties values.
        self.assertAlmostEqual(oracles.INERTIA_KG_M2[0], 13.51696796, places=8)
        self.assertAlmostEqual(oracles.INERTIA_KG_M2[1], 75.17679459, places=7)
        self.assertAlmostEqual(oracles.INERTIA_KG_M2[2], 84.21018451, places=7)

    def test_flat_ground_reference_rebuild(self) -> None:
        row = oracles._mass_reference(contact=True)
        failures = oracles.check_mass(row, oracles.DEFAULT_MASS_KG,
                                      oracles.ALL_ON, flat_ground=True)
        self.assertEqual(failures, [])

    def test_projected_application_point_is_required(self) -> None:
        row = oracles._mass_reference(contact=True)
        row["application_point"] = list(row["contact_point"])
        failures = oracles.check_mass(row, oracles.DEFAULT_MASS_KG,
                                      oracles.ALL_ON, flat_ground=True)
        kinds = {failure[0] for failure in failures}
        self.assertIn("application_point", kinds)


class CorpusAndMutationTests(unittest.TestCase):
    def test_valid_corpus_is_clean(self) -> None:
        result = oracles.self_test(verbose=False)
        self.assertTrue(result["valid_corpus_clean"],
                        result["valid_corpus_failures"])

    def test_scalar_denominator_reference(self) -> None:
        ok, detail = oracles.scalar_denominator_check()
        self.assertTrue(ok, detail)

    def test_exactly_fifteen_named_mutations(self) -> None:
        faults = oracles.fault_corpus()
        self.assertEqual(len(faults), 15)
        for treatment in ("A", "B", "C"):
            self.assertEqual(
                sum(1 for fault in faults.values()
                    if fault["treatment"] == treatment), 5)

    def test_every_mutation_is_caught_by_its_owning_check(self) -> None:
        result = oracles.self_test(verbose=False)
        self.assertTrue(result["all_mutations_detected"])
        for row in result["mutations"]:
            self.assertTrue(row["mutation_detected"], row)
            owning = set(row["owning_checks"])
            failing = set(row["failing_checks"])
            self.assertTrue(owning & failing, row)


if __name__ == "__main__":
    unittest.main()
