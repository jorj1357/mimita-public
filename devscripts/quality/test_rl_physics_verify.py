import importlib.util
from pathlib import Path
import unittest

import numpy as np

ROOT = Path(__file__).resolve().parents[2]
SPEC = importlib.util.spec_from_file_location(
    "rl_fullstate_verify", ROOT / "devscripts" / "rl-fullstate-verify.py")
VERIFY = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(VERIFY)


def make_case(ticks=2, ncars=1):
    bodies = ncars + 1
    truth = np.zeros((ticks, bodies, 18), dtype=np.float64)
    sim = np.zeros((ticks, bodies, 18), dtype=np.float32)
    for t in range(ticks):
        for b in range(bodies):
            truth[t, b, 0:3] = [1.0 + t * 0.1, 2.0, 3.0]
            truth[t, b, 3:6] = [0.5, 0.0, 0.0]
            truth[t, b, 6:9] = [0.0, 0.1, 0.0]
            truth[t, b, 9:18] = [1, 0, 0, 0, 1, 0, 0, 0, 1]
            sim[t, b, 0:3] = truth[t, b, 0:3] * 50.0
            sim[t, b, 3:6] = truth[t, b, 3:6] * 50.0
            sim[t, b, 6:9] = truth[t, b, 6:9]
            sim[t, b, 9:18] = [1, 0, 0, 0, 1, 0, 0, 0, 1]
    return sim, truth


class VerificationComparisonTest(unittest.TestCase):
    def test_clean_comparison_has_no_divergence(self):
        sim, truth = make_case()
        result = VERIFY.compare_segment(sim, truth, 1, 2)
        self.assertIsNone(result["first_divergence"])
        self.assertEqual(result["passed_checks"], result["total_checks"])

    def test_first_divergent_field_and_tick_are_reported(self):
        sim, truth = make_case()
        sim[1, 1, 0] += 0.002  # smallest visible nonzero field change
        result = VERIFY.compare_segment(sim, truth, 1, 2)
        first = result["first_divergence"]
        self.assertIsNotNone(first)
        self.assertEqual(first["tick"], 2)
        self.assertEqual(first["body"], "ball")
        self.assertEqual(first["field"], "pos.x")
        self.assertEqual(first["tolerance"], 0.0)

    def test_zero_tolerance_rejects_one_ulp(self):
        sim, truth = make_case()
        bits = np.frombuffer(np.float32(sim[0, 0, 0]).tobytes(),
                             dtype=np.uint32)[0]
        sim[0, 0, 0] = np.frombuffer(
            np.uint32(bits + 1).tobytes(), dtype=np.float32)[0]
        result = VERIFY.compare_segment(sim, truth, 1, 1)
        self.assertIsNotNone(result["first_divergence"])
        self.assertEqual(result["first_divergence"]["field"], "pos.x")
        self.assertNotEqual(result["first_divergence"]["actual_bits"],
                            result["first_divergence"]["expected_bits"])

    def test_orientation_axis_swap_is_detected(self):
        sim, truth = make_case()
        sim[0, 0, 9:18] = [0, 1, 0, 1, 0, 0, 0, 0, 1]
        result = VERIFY.compare_segment(sim, truth, 1, 1)
        self.assertIsNotNone(result["first_divergence"])
        self.assertEqual(result["first_divergence"]["field"], "rot.m00")

    def test_no_truth_snapping_code_path(self):
        text = (ROOT / "devscripts" / "rl-fullstate-verify.py").read_text(
            encoding="utf-8")
        self.assertIn("no per-tick snapping", text)
        self.assertNotIn("sim[k, b, 0:3] = truth", text)
        self.assertNotIn("truth[k]", text.split("def compare_segment")[1])


if __name__ == "__main__":
    unittest.main()
