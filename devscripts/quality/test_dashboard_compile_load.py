"""Check dashboard count semantics and the pure compile admission policy."""

import subprocess
import sys
import threading
import unittest

from devscripts.dev_loop.gui import _dashboard_compile_load
from devscripts.game_build_worker import (
    _adjust_compile_capacity, _run_tracked_compile_process,
)


class DashboardCompileLoadTests(unittest.TestCase):
    def test_active_units_are_distinct_from_capacity(self):
        progress = {"status": "running", "jobs": 10, "active_sources": ["a", "b"]}
        model = {"game_build": {"status": "building"}, "active_build_generation": 123}
        self.assertEqual(_dashboard_compile_load(progress, model),
                         {"active": 2, "capacity": 10, "maximum": 10})

    def test_idle_does_not_show_historical_jobs(self):
        progress = {"status": "running", "jobs": 10, "active_sources": ["a"]}
        model = {"game_build": {"status": "idle"}, "active_build_generation": None}
        self.assertEqual(_dashboard_compile_load(progress, model),
                         {"active": 0, "capacity": None, "maximum": 10})

    def test_pressure_reduces_and_healthy_samples_restore_capacity(self):
        capacity, streak = _adjust_compile_capacity(10, 10, {"cpu_percent": 95}, 0)
        self.assertEqual(capacity, 10)
        capacity, streak = _adjust_compile_capacity(capacity, 10, {"cpu_percent": 95}, streak)
        self.assertEqual(capacity, 8)
        capacity, streak = _adjust_compile_capacity(capacity, 10, {"cpu_percent": 60}, streak)
        self.assertEqual(capacity, 8)
        capacity, streak = _adjust_compile_capacity(capacity, 10, {"cpu_percent": 60}, streak)
        self.assertEqual(capacity, 10)

    def test_critical_ram_immediately_limits_admission(self):
        self.assertEqual(_adjust_compile_capacity(
            10, 10, {"cpu_percent": 30, "available_ram_mb": 400}, 0), (1, 0))
        self.assertEqual(_adjust_compile_capacity(
            10, 3, {"cpu_percent": None}, 0), (3, 0))

    def test_preempted_child_is_distinguished_from_compile_failure(self):
        preempted = set()

        class TrackedProcesses(dict):
            def __setitem__(self, pid, process):
                super().__setitem__(pid, process)
                preempted.add(pid)
                process.kill()

        active = TrackedProcesses()
        result = _run_tracked_compile_process(
            [sys.executable, "-c", "import time; time.sleep(20)"],
            {"stdout": subprocess.PIPE, "stderr": subprocess.STDOUT, "text": True},
            active_processes=active, active_lock=threading.Lock(),
            stop_event=threading.Event(), terminate_process=lambda _pid, proc: proc.kill(),
            resource_preempted=preempted)
        self.assertTrue(result.resource_preempted)
        self.assertEqual(active, {})
        self.assertEqual(preempted, set())


if __name__ == "__main__":
    unittest.main()
