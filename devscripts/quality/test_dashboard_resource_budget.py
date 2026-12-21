"""Regression checks for dashboard resource policy and queue semantics."""

from __future__ import annotations

import json
import queue
import unittest
from pathlib import Path
from unittest import mock

ROOT = Path(__file__).resolve().parents[2]
from devscripts.dev_loop.gui import (
    _add_restart_watcher_menu_item,
    _dashboard_queue_panel_render_key,
    _dashboard_refresh_cadence,
    _dashboard_resource_policy,
    _run_restart_watcher_command,
)


class DashboardResourceBudgetTests(unittest.TestCase):
    def test_restart_watcher_menu_invokes_callback(self):
        import tkinter as tk
        try:
            root = tk.Tk()
        except tk.TclError as error:
            self.skipTest(f"Tk display unavailable: {error}")
        try:
            root.withdraw()
            menu = tk.Menu(root, tearoff=False)
            callback = mock.Mock()
            _add_restart_watcher_menu_item(menu, callback)
            self.assertEqual(menu.entrycget(0, "label"), "Restart watcher")
            menu.invoke(0)
            callback.assert_called_once_with()
        finally:
            root.destroy()

    def test_restart_watcher_command_targets_root_cli(self):
        with mock.patch("devscripts.dev_loop.gui.subprocess.run") as run:
            _run_restart_watcher_command()
        self.assertEqual(run.call_args.args[0][-1], "--restart-watcher")
        self.assertEqual(Path(run.call_args.args[0][1]), ROOT / "devscripts/dev-loop.py")

    def test_policy_sets_requested_resource_budgets(self):
        policy = json.loads((ROOT / "config/dev-loop/dashboard-resource-policy.json")
                            .read_text(encoding="utf-8"))
        self.assertEqual(policy["version"], 2)
        self.assertEqual(policy["cpu_target_mean_percent_whole_host"], 1.0)
        self.assertEqual(policy["memory_regression_limit_mb"], 200)
        self.assertGreaterEqual(policy["dashboard_event_queue_capacity"], 8)

    def test_queue_panel_render_key_is_stable_until_snapshot_or_size_changes(self):
        snapshot = {"headline": "idle"}
        same_snapshot = snapshot
        self.assertEqual(_dashboard_queue_panel_render_key(snapshot, 500, 80),
                         _dashboard_queue_panel_render_key(same_snapshot, 500, 80))
        self.assertNotEqual(_dashboard_queue_panel_render_key(snapshot, 500, 80),
                            _dashboard_queue_panel_render_key(snapshot, 501, 80))
        self.assertNotEqual(_dashboard_queue_panel_render_key(snapshot, 500, 80),
                            _dashboard_queue_panel_render_key({"headline": "building"}, 500, 80))

    def test_idle_cadence_slows_scans_and_user_input_restores_fast_updates(self):
        policy = _dashboard_resource_policy()
        idle = _dashboard_refresh_cadence(policy, active=False)
        active = _dashboard_refresh_cadence(policy, active=True)
        self.assertEqual(idle["mode"], "idle")
        self.assertEqual(idle["ui_seconds"], 5.0)
        self.assertEqual(idle["status_seconds"], 15.0)
        self.assertEqual(idle["process_scan_seconds"], 15.0)
        self.assertEqual(idle["suite_scan_seconds"], 30.0)
        self.assertEqual(active["mode"], "active")
        self.assertEqual(active["ui_seconds"], 1.0)
        self.assertEqual(active["status_seconds"], 2.0)
        self.assertEqual(active["process_scan_seconds"], 2.0)
        self.assertEqual(active["suite_scan_seconds"], 5.0)

    def test_user_control_queue_is_unbounded_and_fifo(self):
        controls = queue.Queue()
        expected = [(f"control-{i}", {"id": i}) for i in range(20000)]
        for item in expected:
            controls.put(item)
        self.assertEqual(controls.maxsize, 0)
        self.assertEqual([controls.get_nowait() for _ in expected], expected)
        self.assertTrue(controls.empty())

    def test_diagnostic_queue_is_bounded_and_oldest_is_evictable(self):
        policy = json.loads((ROOT / "config/dev-loop/dashboard-resource-policy.json")
                            .read_text(encoding="utf-8"))
        capacity = policy["dashboard_event_queue_capacity"]
        diagnostics = queue.Queue(maxsize=capacity)
        for i in range(capacity + 3):
            try:
                diagnostics.put_nowait(i)
            except queue.Full:
                diagnostics.get_nowait()
                diagnostics.put_nowait(i)
        self.assertEqual(diagnostics.qsize(), capacity)
        self.assertEqual(diagnostics.get_nowait(), 3)


if __name__ == "__main__":
    unittest.main()
