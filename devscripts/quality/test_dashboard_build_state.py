"""Headless regression tests for dashboard game-DLL build status."""

from __future__ import annotations

import json
import os
import shutil
import sys
import tempfile
import time
import unittest
from datetime import datetime, timedelta, timezone
from pathlib import Path
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))

from devscripts.dev_loop import gui


class DashboardBuildStateTests(unittest.TestCase):
    def test_worker_clocks_freeze_when_snapshot_is_stale(self) -> None:
        self.assertEqual(gui._observed_build_seconds(12000, 0.5, True, 1000), 12.5)
        self.assertEqual(gui._observed_build_seconds(12000, 180, True, 1000), 12.0)
        self.assertIsNone(gui._observed_build_seconds(None, 1, True))
        root = self.make_checkout({"status": "running", "phase": "compile",
                                   "elapsed_s": 30, "phase_elapsed_ms": 12000},
                                  "building", progress_age_s=180)
        _, _, progress = self.dashboard_progress(root)
        _, _, _, _, timer = gui._game_dll_queue_view(
            {"game_build": {"status": "building"}}, progress)
        self.assertIn("SNAPSHOT STALE", timer)
        self.assertIn("PHASE COMPILE 00:12.0", timer)

    def test_compile_heartbeat_does_not_hide_missing_completions(self) -> None:
        now = datetime.now(timezone.utc)
        progress = {
            "status": "running", "phase": "compile", "completed": 615,
            "total": 789, "compiled": 19, "pending": 174,
            "phase_started_utc": (now - timedelta(minutes=30)).isoformat(),
            "file_events": [{"status": "compiled", "ended_utc":
                             (now - timedelta(minutes=25)).isoformat()}],
        }
        root = self.make_checkout(progress, "building")
        _, _, model = self.dashboard_progress(root)
        _, _, _, _, timer = gui._game_dll_queue_view(
            {"game_build": {"status": "building"}}, model)
        self.assertIn("NO RECORDED COMPILE COMPLETION", timer)
        progress["file_events"][0]["ended_utc"] = now.isoformat()
        self.assertLess(gui._compile_completion_age(progress, now), 1)

    def test_truthful_separate_build_values(self) -> None:
        now = datetime.now(timezone.utc)
        progress = {
            "status": "running", "phase": "compile", "total": 10,
            "completed": 2, "compiled": 1, "pending": 3, "jobs": 2,
            "elapsed_s": 30.0, "phase_elapsed_ms": 12000.0,
            "build_attempt_id": "game-dll-attempt-1",
            "request_ids": ["build-request-1"],
            "active_sources": ["src/a.cpp", "src/b.cpp", "src/c.cpp"],
            "last_completed_path": "src/a.cpp",
            "last_completed_utc": (now - timedelta(seconds=60)).isoformat(),
            "last_completion_ms": 500.0,
            "last_completion_status": "compiled",
            "last_completion_compile_invoked": True,
            "heartbeat_utc": (now - timedelta(seconds=2)).isoformat(),
        }
        root = self.make_checkout(progress, "building", progress_age_s=180)
        (root / "build" / "game" / "current.json").write_text(json.dumps({
            "status": "ok", "generation": 100, "revision": "old-revision",
        }), encoding="utf-8")
        (root / ".dev" / "state.json").write_text(json.dumps({
            "game_build": {
                "status": "building",
                "request_details": {
                    "build-request-1": {
                        "request_id": "build-request-1",
                        "status": "building", "wait_reason": "",
                        "build_attempt_id": "game-dll-attempt-1",
                    }}},
            "active_build_generation": None,
        }), encoding="utf-8")
        _, details, model = self.dashboard_progress(root)
        _, _, _, _, timer = gui._game_dll_queue_view(
            {"game_build": {"status": "building"}}, model)

        self.assertIn("attempt elapsed 30.0s x phase elapsed 12.0s", details)
        self.assertIn("last completed file src/a.cpp x compiled", details)
        self.assertIn("duration 500.0 ms", details)
        self.assertIn("time since last completion", details)
        self.assertIn("worker heartbeat age", details)
        self.assertIn("request build-request-1 x attempt game-dll-attempt-1",
                      details)
        self.assertIn("reported in-flight sources 3 / capacity 2", details)
        self.assertIn("IN-FLIGHT EXCEEDS CAPACITY", details)
        self.assertIn("ATTEMPT ELAPSED 00:30.0", timer)
        self.assertIn("PHASE ELAPSED 00:12.0", timer)
        self.assertIn("SNAPSHOT STALE", timer)
        self.assertIn("LAST COMPLETED src/a.cpp", timer)
        self.assertIn("TIME SINCE LAST COMPLETION", timer)
        self.assertIn("WORKER HEARTBEAT AGE", timer)
        self.assertIn("REQUEST build-request-1", timer)
        self.assertIn("ATTEMPT game-dll-attempt-1", timer)
        self.assertIn("PUBLISHED GENERATION 100", timer)

    def test_missing_completion_and_snapshot_values_are_explicit(self) -> None:
        progress = {
            "status": "running", "phase": "compile", "total": 10,
            "completed": 0, "compiled": 0, "pending": 2, "jobs": 2,
        }
        root = self.make_checkout(progress, "building", progress_age_s=180)
        _, details, model = self.dashboard_progress(root)
        _, _, _, _, timer = gui._game_dll_queue_view(
            {"game_build": {"status": "building"}}, model)
        self.assertIn("last completed file unknown / none recorded", details)
        self.assertIn("time since last completion unknown", details)
        self.assertIn("worker heartbeat age 180s", details)
        self.assertIn("LAST COMPLETED none reported", timer)
        self.assertIn("REQUEST unknown", timer)
        self.assertIn("ATTEMPT not assigned", timer)
        self.assertIn("STATUS unknown", timer)

    def make_checkout(self, progress: dict | None, daemon_status: str = "idle",
                      progress_age_s: float = 0) -> Path:
        root = Path(tempfile.mkdtemp())
        self.addCleanup(shutil.rmtree, root)
        (root / "build" / "game").mkdir(parents=True)
        (root / ".dev").mkdir()
        if progress is not None:
            progress_path = root / "build" / "game" / "progress.json"
            progress_path.write_text(json.dumps(progress), encoding="utf-8")
            stamp = time.time() - progress_age_s
            os.utime(progress_path, (stamp, stamp))
        (root / ".dev" / "state.json").write_text(json.dumps({
            "game_build": {"status": daemon_status},
            "active_build_generation": None,
        }), encoding="utf-8")
        return root

    def dashboard_progress(self, root: Path) -> tuple[str, str, dict]:
        with (patch.object(gui, "_latest_generation_activation", return_value=None),
              patch.object(gui, "_recent_game_generations", return_value=[])):
            return gui._game_dll_progress(str(root))

    def test_idle_daemon_overrides_stale_preparing_progress(self) -> None:
        progress = {"status": "preparing", "phase": "source_snapshot",
                    "elapsed_s": 9.3, "started_utc": "2026-12-05T20:45:27Z"}
        root = self.make_checkout(progress, "idle", progress_age_s=4100)
        headline, details, model = self.dashboard_progress(root)

        self.assertEqual(headline, "Game DLL: IDLE · stale progress record")
        self.assertIn("STALE", details)
        self.assertIn("attempt elapsed 9.3s", details)
        queue, *_ = gui._game_dll_queue_view(
            {"game_build": {"status": "idle"}}, model)
        self.assertTrue(queue.startswith("0 active DLL build"), queue)
        _, title, _, _, timer = gui._game_dll_queue_view(
            {"game_build": {"status": "idle"}}, model)
        self.assertEqual(title, "INCOMPLETE · NOT RUNNING · last progress 4100s ago")
        self.assertIn("ATTEMPT 00:09.3  ·  INCOMPLETE · NOT RUNNING", timer)
        self.assertIn("last progress 4100s ago", timer)

        model["progress_age_s"] = 4101
        _, title_after, _, _, timer_after = gui._game_dll_queue_view(
            {"game_build": {"status": "idle"}}, model)
        self.assertIn("4101s ago", title_after)
        self.assertIn("4101s ago", timer_after)

    def test_fresh_progress_with_building_daemon_is_live(self) -> None:
        progress = {"status": "running", "phase": "compile",
                    "completed": 2, "total": 10, "elapsed_s": 4.0}
        root = self.make_checkout(progress, "building")
        headline, details, _ = self.dashboard_progress(root)

        self.assertIn("COMPILE 2/10", headline)
        self.assertNotIn("STALE", details)

    def test_active_compile_shows_compile_counts_and_structured_subphase(self) -> None:
        progress = {
            "status": "running", "phase": "compile", "completed": 720,
            "total": 730, "compiled": 2, "pending": 10, "elapsed_s": 49.8,
            "subphase": {"subphase": "compile.vehicle_system",
                         "elapsed_ms": 731.0, "state": "started"},
        }
        root = self.make_checkout(progress, "building")
        headline, _, model = self.dashboard_progress(root)
        queue, title, _, _, timer = gui._game_dll_queue_view(
            {"game_build": {"status": "building"}}, model)

        self.assertIn("2/12 compiled", headline)
        self.assertIn("10 pending", headline)
        self.assertEqual(title, "BUILDING game DLL · selecting generation")
        self.assertTrue(queue.startswith("1 active DLL build"), queue)
        self.assertIn("COMPILED 2/12", timer)
        self.assertIn("10 LEFT TO COMPILE", timer)
        self.assertIn("SUBPHASE compile.vehicle_system 00:00.7", timer)
        self.assertNotIn("{'subphase'", timer)

    def test_compile_total_excludes_reused_units_and_handles_missing_counts(self) -> None:
        self.assertEqual(gui._compile_task_total(
            {"compiled": 86, "pending": 13, "skipped": 707}), 99)
        self.assertEqual(gui._compile_task_total(
            {"compiled": 2, "pending": 3, "failed": 1, "cancelled": 1}), 7)
        self.assertIsNone(gui._compile_task_total({"compiled": 2}))
        self.assertEqual(gui._compile_overview_text(
            {"compiled": 86, "pending": 13, "skipped": 707}),
            "CXX 86/99 compiled    |    13 pending")
        self.assertEqual(gui._compile_overview_text({}), "CXX compile total unknown")

    def test_published_build_labels_worker_count_as_historical(self) -> None:
        progress = {"status": "published", "phase": "done", "completed": 730,
                    "total": 730, "compiled": 8, "skipped": 722,
                    "jobs": 5, "generation": 1051}
        root = self.make_checkout(progress, "idle")
        _, _, model = self.dashboard_progress(root)
        queue, title, _, ratio, _ = gui._game_dll_queue_view(
            {"game_build": {"status": "idle", "generation": 1051}}, model)

        self.assertTrue(queue.startswith("0 active DLL build"), queue)
        self.assertIn("last build used 5 compile job(s)", queue)
        self.assertNotIn("· 5 compile job(s)", queue)
        self.assertIn("PUBLISHED · game-g1051.dll · 100%", title)
        self.assertEqual(ratio, 1.0)

    def test_stale_heartbeat_remains_active_when_daemon_says_building(self) -> None:
        progress = {"status": "running", "phase": "compile", "elapsed_s": 8.0}
        root = self.make_checkout(progress, "building", progress_age_s=180)
        headline, details, model = self.dashboard_progress(root)

        self.assertIn("NO PROGRESS", headline)
        self.assertIn("180s", details)
        queue, *_ = gui._game_dll_queue_view(
            {"game_build": {"status": "building"}}, model)
        self.assertTrue(queue.startswith("1 active DLL build"), queue)

    def test_terminal_build_statuses_are_not_active(self) -> None:
        self.assertEqual(gui._game_build_activity("published", "idle", 5),
                         (False, "PUBLISHED"))
        self.assertEqual(gui._game_build_activity("failed", "idle", 5),
                         (False, "FAILED"))

    def test_missing_or_corrupt_progress_is_reported_as_unavailable(self) -> None:
        root = self.make_checkout(None)
        headline, _, _ = self.dashboard_progress(root)
        self.assertIn("no active build progress", headline)

        (root / ".dev" / "state.json").write_text(json.dumps({
            "game_build": {"status": "building"},
            "active_build_generation": 11,
        }), encoding="utf-8")
        headline, _, _ = self.dashboard_progress(root)
        self.assertEqual(headline, "Game DLL: BUILDING · progress unavailable")

        progress_path = root / "build" / "game" / "progress.json"
        progress_path.write_text("{broken", encoding="utf-8")
        (root / ".dev" / "state.json").write_text(json.dumps({
            "game_build": {"status": "idle"},
            "active_build_generation": None,
        }), encoding="utf-8")
        headline, _, _ = self.dashboard_progress(root)
        self.assertIn("no active build progress", headline)


if __name__ == "__main__":
    unittest.main()
