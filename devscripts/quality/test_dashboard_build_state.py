"""Headless regression tests for dashboard game-DLL build status."""

from __future__ import annotations

import json
import os
import shutil
import sys
import tempfile
import time
import unittest
from pathlib import Path
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))

from devscripts.dev_loop import gui


class DashboardBuildStateTests(unittest.TestCase):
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

        self.assertIn("COMPILE · 2 compiled / 10 compile tasks pending", headline)
        self.assertEqual(title, "BUILDING game DLL · selecting generation")
        self.assertTrue(queue.startswith("1 active DLL build"), queue)
        self.assertIn("COMPILED 2 / 10 LEFT TO COMPILE", timer)
        self.assertIn("SUBPHASE compile.vehicle_system 00:00.7", timer)
        self.assertNotIn("{'subphase'", timer)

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
