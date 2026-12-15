"""Focused checks for the RocketGPU Gate-2 regression suite contract.

The live numerical and networking proof is the `rocket_rocketgpu_regressions_v1`
scenario run through the root dev-loop with MIMITA_RL_PHYSICS_BACKEND=rocketgpu.
These tests validate the durable manifest/assertion contract without starting a
game or building.
"""

from __future__ import annotations

import json
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SCENARIO = ROOT / "devscripts" / "scenarios" / "rocket_rocketgpu_regressions_v1.json"
SUITE = ROOT / "devscripts" / "scenarios" / "suites" / "rl_rocketgpu_regressions_v1.json"


class RocketGpuRegressionContractTests(unittest.TestCase):
    def test_scenario_and_suite_identity(self) -> None:
        scenario = json.loads(SCENARIO.read_text(encoding="utf-8"))
        suite = json.loads(SUITE.read_text(encoding="utf-8"))
        self.assertEqual(scenario["id"], "rocket_rocketgpu_regressions_v1")
        self.assertEqual(suite["id"], "rl_rocketgpu_regressions_v1")
        self.assertEqual(suite["map"], "rl_arena")
        self.assertEqual(
            [entry["id"] for entry in suite["scenarios"]],
            [scenario["id"]],
        )

    def test_probe_asserts_all_three_fixes(self) -> None:
        scenario = json.loads(SCENARIO.read_text(encoding="utf-8"))
        assertions = scenario["assertions"]
        fields = {
            a.get("field")
            for a in assertions
            if a.get("type") == "event_field_equals"
            and a.get("event") == "vehicle.physics.backend.regression_probe"
        }
        self.assertTrue(
            {"ok", "mapping_ok", "input_directions_ok", "infinite_boost_ok"}
            <= fields
        )
        events = {a.get("event") for a in assertions}
        self.assertIn("vehicle.infboost", events)
        self.assertIn("arena.ball.soft_correct", events)
        self.assertIn("vehicle.pose.server_error", events)
        self.assertIn("vehicle.physics.backend.ownership_conflict", events)
        commands = [step.get("command") for step in scenario["steps"]]
        self.assertIn("rl_regression_probe", commands)
        self.assertIn("va_infboost", commands)

    def test_scenario_covers_every_reported_input_channel(self) -> None:
        source = (ROOT / "src" / "vehicles" / "rocketsim-backend.cpp").read_text(
            encoding="utf-8"
        )
        for case in (
            "throttle_forward",
            "reverse",
            "steer_right",
            "steer_left",
            "pitch_down_w",
            "pitch_up_s",
            "yaw_right",
            "yaw_left",
            "roll_right",
            "roll_left",
            "air_roll_right",
            "air_roll_left",
            "jump",
            "boost_normal",
            "handbrake",
        ):
            self.assertIn(f'"{case}"', source, case)

    def test_kbm_and_gamepad_bindings_cover_all_input_actions(self) -> None:
        import re

        kbm_text = (
            ROOT / "config" / "vehicle-profiles" / "rl_soccar_freeplay.json"
        ).read_text(encoding="utf-8")
        kbm = json.loads(re.sub(r"//[^\n]*", "", kbm_text))["bindings"]
        pad_text = (ROOT / "config" / "input" / "gamepad.json").read_text(
            encoding="utf-8"
        )
        pad = json.loads(re.sub(r"//[^\n]*", "", pad_text))["bindings"]
        for action in ("throttle", "brake", "steerLeft", "steerRight",
                       "boost", "jump", "powerslideAirRoll",
                       "airRollLeft", "airRollRight"):
            self.assertIn(action, kbm, f"KBM binding missing {action}")
        for action in ("throttle", "brake", "steer", "pitch", "jump",
                       "boost", "powerslide", "airRollLeft", "airRollRight"):
            self.assertIn(action, pad, f"gamepad binding missing {action}")


if __name__ == "__main__":
    unittest.main()
