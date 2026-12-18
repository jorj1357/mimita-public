"""Focused tests for the post-GUI dashboard launch check's evidence rules."""

from __future__ import annotations

import importlib.util
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]

_SPEC = importlib.util.spec_from_file_location(
    "check_dashboard_launch", ROOT / "devscripts" / "check-dashboard-launch.py")
check = importlib.util.module_from_spec(_SPEC)
assert _SPEC.loader is not None
_SPEC.loader.exec_module(check)

BUILD = "2026-12-06T18:38:57.817489Z:825327c9cfaa6fd69260dc740c1542e06f8aff06247156275352d2b51563a916"


def good_stages() -> list[dict]:
    names = (list(check.REQUIRED_STAGES) + list(check.SERVER_START_STAGES)
             + list(check.CLIENT_START_STAGES))
    return [{"stage": name, "result": "succeeded", "run_id": "20261206_183901"}
            for name in names]


def good_report() -> dict:
    return {"launch_id": "2026-12-06T18:39:01.411Z", "result": "succeeded",
            "stage": "complete", "stage_result": "succeeded",
            "build_id": BUILD, "failure_code": "", "failure_stage": "",
            "failure_detail": ""}


def good_manifest() -> dict:
    return {"instances": [
        {"role": "server", "state": "online", "build_id": BUILD,
         "build_match": True, "pid": 30740},
        {"role": "client", "state": "online", "build_id": BUILD,
         "build_match": True, "pid": 29224,
         "journal_path": "client/events.jsonl"},
    ]}


class DashboardLaunchCheckTests(unittest.TestCase):
    def validate(self, report=None, stages=None, manifest=None,
                 snapshots=None, window=None, daemon=None, processes=None,
                 freshness=None) -> list[str]:
        return check.validate_evidence(
            report or good_report(),
            stages if stages is not None else good_stages(),
            manifest if manifest is not None else good_manifest(),
            snapshots or {"matched": 2},
            window or {"visible": True, "title": "mimita.exe"},
            daemon=daemon,
            processes=processes,
            freshness=freshness,
        )

    def test_complete_evidence_passes(self) -> None:
        self.assertEqual(self.validate(), [])

    def test_reused_server_satisfies_server_evidence(self) -> None:
        stages = [row for row in good_stages()
                  if row["stage"] not in check.SERVER_START_STAGES]
        stages.append({"stage": "server_reuse", "result": "reused",
                       "run_id": "20261206_183901"})
        self.assertEqual(self.validate(stages=stages), [])

    def test_missing_server_evidence_fails(self) -> None:
        stages = [row for row in good_stages()
                  if row["stage"] not in check.SERVER_START_STAGES]
        failures = self.validate(stages=stages)
        self.assertTrue(any("server launch" in item for item in failures), failures)

    def test_missing_required_stage_fails_named_stage(self) -> None:
        stages = [row for row in good_stages()
                  if row["stage"] != "client_connection"]
        failures = self.validate(stages=stages)
        self.assertTrue(any("client_connection" in item for item in failures), failures)

    def test_failed_stage_result_fails(self) -> None:
        stages = good_stages()
        for row in stages:
            if row["stage"] == "client_connection":
                row["result"] = "timeout"
                row["reason"] = "client did not connect"
        failures = self.validate(stages=stages)
        self.assertTrue(any("client_connection" in item for item in failures), failures)

    def test_failed_report_reports_code_and_stage(self) -> None:
        report = good_report()
        report.update({"result": "failed", "stage": "complete",
                       "stage_result": "failed",
                       "failure_code": "client_connect_timeout",
                       "failure_stage": "client_connection"})
        failures = self.validate(report=report)
        self.assertTrue(any("client_connect_timeout" in item for item in failures), failures)

    def test_build_mismatch_between_server_and_client_fails(self) -> None:
        manifest = good_manifest()
        manifest["instances"][1]["build_id"] = "other"
        failures = self.validate(manifest=manifest)
        self.assertTrue(any("build mismatch" in item for item in failures), failures)

    def test_offline_client_fails(self) -> None:
        manifest = good_manifest()
        manifest["instances"][1]["state"] = "offline"
        failures = self.validate(manifest=manifest)
        self.assertTrue(any("client instance state" in item for item in failures), failures)

    def test_missing_snapshot_event_fails(self) -> None:
        failures = self.validate(snapshots={"matched": 0, "error": "byte cap"})
        self.assertTrue(any("snapshot.applied" in item for item in failures), failures)

    def test_missing_visible_window_fails(self) -> None:
        failures = self.validate(window={"visible": False, "title": ""})
        self.assertTrue(any("visible" in item for item in failures), failures)

    def test_missing_manifest_fails(self) -> None:
        failures = self.validate(manifest={})
        self.assertTrue(any("manifest" in item for item in failures), failures)

    def test_daemon_rpc_failure_is_reported_as_control_path(self) -> None:
        failures = self.validate(daemon={
            "daemon_pid": 9664, "rpc_ok": False,
            "detail": "status RPC timed out after 5.0s"})
        self.assertTrue(any("status RPC" in item and "control-path" in item
                            for item in failures), failures)

    def test_dead_client_pid_fails(self) -> None:
        failures = self.validate(processes={
            "server_pid": 30740, "client_pid": 27436,
            "server_alive": True, "client_alive": False})
        self.assertTrue(any("client PID 27436" in item for item in failures), failures)

    def test_stale_client_journal_fails(self) -> None:
        failures = self.validate(freshness={
            "server_journal_age_s": 10.0, "client_journal_age_s": 600.0,
            "manifest_age_s": 10.0, "max_age_s": 120.0})
        self.assertTrue(any("client_journal is stale" in item for item in failures),
                        failures)

    def test_fresh_live_evidence_passes(self) -> None:
        self.assertEqual(self.validate(
            daemon={"daemon_pid": 9664, "rpc_ok": True, "detail": ""},
            processes={"server_pid": 30740, "client_pid": 29224,
                       "server_alive": True, "client_alive": True},
            freshness={"server_journal_age_s": 1.0, "client_journal_age_s": 1.0,
                       "manifest_age_s": 1.0, "max_age_s": 120.0}), [])

    def test_rocket_league_launch_detection(self) -> None:
        stages = [{"stage": "launch_configuration",
                   "mode_name": "Vehicle Arena - Rocket League Free Play",
                   "map": "rl_arena"}]
        self.assertTrue(check.is_rocket_league_launch({}, stages, {}))
        self.assertFalse(check.is_rocket_league_launch(
            {}, [{"stage": "launch_configuration", "mode_name": "TDM",
                  "map": "dust2cyberiav4"}], {}))


def good_baseline() -> dict:
    return {
        "solver": {
            "version": "1.4.1",
            "revision": "506bb8ab02909beedaab4cf6e510e1b59254e197",
            "library_sha256": "d924d66f187b577bd17afedbfb8e762fcfc9e6e8a976e60d9652465c7fbb8e47",
            "cache_key": "fe4704ac41c0e2404568f7acda84f27558555eca6735ff792244a4e53385b24d",
            "tick_rate_hz": 120,
        },
        "arena": {
            "reference_manifest_sha256":
                "5741b495fee13f0cb486d64b3ef250f684c0679a4075729366c3a70e709a7f6c",
            "triangle_count": 8020,
        },
    }


def good_physics() -> dict:
    identity = {
        "backend": "rocketgpu",
        "engine_version": "1.4.1",
        "reference_revision": "506bb8ab02909beedaab4cf6e510e1b59254e197",
        "library_sha256": "d924d66f187b577bd17afedbfb8e762fcfc9e6e8a976e60d9652465c7fbb8e47",
        "cache_key": "fe4704ac41c0e2404568f7acda84f27558555eca6735ff792244a4e53385b24d",
        "geometry_hash": "5741b495fee13f0cb486d64b3ef250f684c0679a4075729366c3a70e709a7f6c",
        "arena_manifest_sha256":
            "5741b495fee13f0cb486d64b3ef250f684c0679a4075729366c3a70e709a7f6c",
        "collision_triangle_count": 8020,
        "tick_rate_hz": 120,
        "selection_source": "default",
        "explicit_override": False,
        "client_role": "authoritative_snapshot_mirror",
        "local_solver": False,
    }
    return {
        "required": True,
        "published_generation": 1264,
        "published_dll": "build/game/generation-1264/game-g1264.dll",
        "client_loaded_dll": "build/game/generation-1264/game-g1264.dll",
        "client_loaded_generation": 1264,
        "server_generation": 1264,
        "client_selected": dict(identity),
        "client_selected_found": True,
        "server_selected": dict(identity),
        "server_selected_found": True,
        "client_failure_events": 0,
        "server_failure_events": 0,
        "soft_correct_count": 0,
        "pose_server_error_count": 0,
        "ball_state_found": True,
        "ball_server_driven": True,
        "prediction_disabled_count": 1,
        "gameplay_probe": {
            "returncode": 0,
            "error": "",
            "probe": {"ok": True, "mapping_ok": True,
                      "input_directions_ok": True,
                      "infinite_boost_ok": True},
        },
    }


class RocketGpuNormalLaunchTests(unittest.TestCase):
    def valid(self, physics=None, baseline=None) -> list[str]:
        return check.validate_rocketgpu_launch_evidence(
            physics or good_physics(),
            baseline if baseline is not None else good_baseline())

    def test_complete_rocketgpu_launch_evidence_passes(self) -> None:
        self.assertEqual(self.valid(), [])

    def test_mimita_backend_fails(self) -> None:
        physics = good_physics()
        physics["client_selected"]["backend"] = "mimita"
        failures = self.valid(physics)
        self.assertTrue(any("expected 'rocketgpu'" in item for item in failures), failures)

    def test_environment_override_selection_fails_normal_launch_contract(self) -> None:
        physics = good_physics()
        physics["server_selected"]["selection_source"] = "env"
        failures = self.valid(physics)
        self.assertTrue(any("selection source" in item for item in failures), failures)

    def test_client_server_identity_mismatch_fails(self) -> None:
        physics = good_physics()
        physics["server_selected"]["library_sha256"] = "other"
        failures = self.valid(physics)
        self.assertTrue(any("identity mismatch" in item for item in failures), failures)

    def test_accepted_baseline_hash_mismatch_fails(self) -> None:
        physics = good_physics()
        physics["server_selected"]["reference_revision"] = "drifted"
        failures = self.valid(physics)
        self.assertTrue(any("accepted baseline mismatch" in item for item in failures), failures)

    def test_old_generation_launch_fails(self) -> None:
        physics = good_physics()
        physics["client_loaded_generation"] = 1263
        failures = self.valid(physics)
        self.assertTrue(any("expected selected generation" in item for item in failures), failures)

    def test_recorded_fallback_must_match_both_processes(self) -> None:
        physics = good_physics()
        physics.update(selected_generation=1263,
                       selected_dll="build/game/generation-1263/game-g1263.dll",
                       restored_from_failed=True, fallback_reason="client exit")
        self.assertTrue(self.valid(physics))
        physics.update(client_loaded_generation=1263,
                       client_loaded_dll=physics["selected_dll"], server_generation=1263)
        self.assertEqual(self.valid(physics), [])
        physics["fallback_reason"] = ""
        self.assertTrue(any("failure reason" in item for item in self.valid(physics)))

    def test_initialization_failure_event_fails(self) -> None:
        physics = good_physics()
        physics["server_failure_events"] = 1
        failures = self.valid(physics)
        self.assertTrue(any("failure event" in item for item in failures), failures)

    def test_ball_ownership_fix_absent_fails(self) -> None:
        physics = good_physics()
        physics["ball_server_driven"] = False
        failures = self.valid(physics)
        self.assertTrue(any("not serverDriven" in item for item in failures), failures)

    def test_ball_soft_correction_fails(self) -> None:
        physics = good_physics()
        physics["soft_correct_count"] = 3
        failures = self.valid(physics)
        self.assertTrue(any("arena.ball.soft_correct" in item for item in failures), failures)

    def test_missing_gameplay_probe_fails(self) -> None:
        physics = good_physics()
        physics["gameplay_probe"] = {"returncode": 0, "error": "", "probe": None}
        failures = self.valid(physics)
        self.assertTrue(any("gameplay regression probe" in item for item in failures), failures)

    def test_failing_input_probe_fails(self) -> None:
        physics = good_physics()
        physics["gameplay_probe"]["probe"]["input_directions_ok"] = False
        failures = self.valid(physics)
        self.assertTrue(any("input_directions_ok" in item for item in failures), failures)

    def test_missing_client_mirror_role_fails(self) -> None:
        physics = good_physics()
        physics["client_selected"]["client_role"] = "local_solver"
        failures = self.valid(physics)
        self.assertTrue(any("authoritative_snapshot_mirror" in item for item in failures), failures)

    def test_missing_prediction_disabled_event_fails(self) -> None:
        physics = good_physics()
        physics["prediction_disabled_count"] = 0
        failures = self.valid(physics)
        self.assertTrue(any("vehicle.prediction.disabled" in item for item in failures), failures)


if __name__ == "__main__":
    unittest.main()
