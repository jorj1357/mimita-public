#!/usr/bin/env python3
"""Tests for the client 240 FPS ratchet wrapper."""

from __future__ import annotations

import importlib.util
from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[2]
MODULE_PATH = ROOT / "devscripts" / "client-240-ratchet.py"
SPEC = importlib.util.spec_from_file_location("client_240_ratchet", MODULE_PATH)
RATCHET = importlib.util.module_from_spec(SPEC)
assert SPEC.loader is not None
SPEC.loader.exec_module(RATCHET)


def report(*, status: str = "PASS", samples: int = 14400, over: int = 0,
           p50: float = 4.0, p95: float = 4.1, p99: float = 4.15,
           p99_99: float = 4.16, maximum: float = 4.166) -> dict:
    return {
        "status": status,
        "numbers": {"min_frame_samples": 14400},
        "display_hz": [144],
        "visible_240": False,
        "client": {
            "sample_count": samples,
            "over_budget_count": over,
            "p50_frame_ms": p50,
            "p95_frame_ms": p95,
            "p99_frame_ms": p99,
            "p99_99_frame_ms": p99_99,
            "max_frame_ms": maximum,
        },
        "failures": [],
        "incomplete": [],
    }


def baseline(*, scene: str = "payload-mimita-pipes-24",
             p50: float = 4.0, p95: float = 4.1, p99: float = 4.15,
             p99_99: float = 4.16, maximum: float = 4.166,
             over: int = 0) -> dict:
    return {
        "scene": scene,
        "metrics": {
            "p50_frame_ms": p50,
            "p95_frame_ms": p95,
            "p99_frame_ms": p99,
            "p99_99_frame_ms": p99_99,
            "max_frame_ms": maximum,
            "over_budget_count": over,
        },
    }


class Client240RatchetTests(unittest.TestCase):
    def compare(self, report_data: dict, baseline_data: dict | None,
                scene: str = "payload-mimita-pipes-24") -> dict:
        return RATCHET.compare(report_data, baseline_data, scene,
                               0.05, 2.0)

    def test_render_240_requires_zero_over_budget_and_samples(self) -> None:
        self.assertTrue(self.compare(report(), None)["render_240"])
        self.assertFalse(self.compare(report(over=1), None)["render_240"])
        self.assertFalse(self.compare(report(samples=100), None)["render_240"])

    def test_regression_beyond_tolerance_fails(self) -> None:
        result = self.compare(report(p50=4.3), baseline())
        self.assertTrue(result["regressions"])
        self.assertIn("p50_frame_ms", result["regressions"][0])
        self.assertFalse(result["improved"])

    def test_small_noise_within_tolerance_is_not_a_regression(self) -> None:
        result = self.compare(report(p50=4.02), baseline())
        self.assertEqual(result["regressions"], [])

    def test_improvement_is_flagged(self) -> None:
        result = self.compare(report(p50=3.8, p95=3.9, p99=3.95,
                                     p99_99=3.99, maximum=4.0), baseline())
        self.assertEqual(result["regressions"], [])
        self.assertTrue(result["improved"])

    def test_scene_mismatch_is_a_regression(self) -> None:
        result = self.compare(report(), baseline(scene="horde-99"))
        self.assertTrue(result["regressions"])
        self.assertIn("scene", result["regressions"][0])

    def test_no_baseline_passes_through(self) -> None:
        result = self.compare(report(), None)
        self.assertTrue(result["improved"])
        self.assertFalse(result["baseline_present"])


if __name__ == "__main__":
    unittest.main()
