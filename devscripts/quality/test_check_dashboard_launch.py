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


if __name__ == "__main__":
    unittest.main()
