import json
import re
import sys
import tempfile
import threading
import time
import unittest
from pathlib import Path

from devscripts.dev_loop.build_stop import BuildStopController
from devscripts.dev_loop.game_build import _run_checked


class BuildStopTests(unittest.TestCase):
    def test_human_request_is_scoped_and_idempotent(self):
        controller = BuildStopController()
        old = controller.begin("game-dll", "old")
        old_token = controller.snapshot()["token"]
        controller.finish(old)
        event = controller.begin("exe", "new")
        token = controller.snapshot()["token"]
        self.assertFalse(controller.request(old_token)[0])
        self.assertFalse(event.is_set())
        accepted, _, intent = controller.request(token)
        self.assertTrue(accepted)
        self.assertTrue(event.is_set())
        self.assertEqual(intent["reason"], "human_request_stop")
        self.assertEqual(intent["requested_by"], "human")
        self.assertRegex(intent["requested_utc"],
                         r"^\d{4}-\d\d-\d\dT\d\d:\d\d:\d\d\.\d{3}Z$")
        self.assertEqual(controller.request(token)[2], intent)
        controller.finish(old)
        self.assertEqual(controller.snapshot()["token"], token)
        controller.finish(event)
        self.assertFalse(controller.request(token)[0])

    def test_owned_worker_stops_without_stopping_test_runner(self):
        stop = threading.Event()
        timer = threading.Timer(0.4, stop.set)
        with tempfile.TemporaryDirectory() as directory:
            timer.start()
            try:
                result = _run_checked(
                    Path(directory), [sys.executable, "-c", "import time; time.sleep(30)"],
                    None, timeout=10, stop_event=stop)
            finally:
                timer.cancel()
        self.assertEqual(result, 126)

    def test_normal_worker_completion(self):
        with tempfile.TemporaryDirectory() as directory:
            result = _run_checked(
                Path(directory), [sys.executable, "-c", "print('done')"],
                None, timeout=10, stop_event=threading.Event())
        self.assertEqual(result, 0)

    def test_stop_journal_preserves_matching_progress_and_context(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            progress = root / "build/game/progress.json"
            progress.parent.mkdir(parents=True)
            progress.write_text(json.dumps({"build_attempt_id": "old", "phase": "link"}))
            controller = BuildStopController(root, sample_seconds=0.01)
            event = controller.begin("game-dll", "new", {"request_ids": ["req-1"]})
            token = controller.snapshot()["token"]
            self.assertFalse(controller.request("stale")[0])
            self.assertFalse(event.is_set())
            progress.write_text(json.dumps({"build_attempt_id": "new", "phase": "link"}))
            controller.output("link started")
            path = Path(controller.snapshot()["journal_path"])
            self.assertTrue(controller.request(token)[0])
            self.assertTrue(controller.request(token)[0])
            controller.finish(event)
            rows = [json.loads(line) for line in path.read_text().splitlines()]
            stops = [row for row in rows if row["event"] == "build.stop-requested"]
            self.assertEqual(len(stops), 1)
            self.assertEqual(stops[0]["progress"]["build_attempt_id"], "new")
            self.assertEqual(stops[0]["context"]["request_ids"], ["req-1"])
            self.assertEqual(stops[0]["output_tail"], ["link started"])
            self.assertEqual(rows[-1]["event"], "build.ended")
            self.assertEqual(controller.snapshot()["last_journal_path"], str(path))

    def test_stale_progress_is_not_captured(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            progress = root / "build/game/progress.json"
            progress.parent.mkdir(parents=True)
            progress.write_text(json.dumps({"build_attempt_id": "old", "phase": "link"}))
            controller = BuildStopController(root)
            event = controller.begin("game-dll", "new")
            path = Path(controller.snapshot()["journal_path"])
            controller.request(controller.snapshot()["token"])
            controller.finish(event)
            rows = [json.loads(line) for line in path.read_text().splitlines()]
            stop = next(row for row in rows if row["event"] == "build.stop-requested")
            self.assertEqual(stop["progress"], {})

    def test_exe_progress_is_recorded(self):
        with tempfile.TemporaryDirectory() as directory:
            controller = BuildStopController(directory)
            event = controller.begin("exe", "exe-generation-1")
            controller.progress({"phase": "linking", "compiled": 13})
            path = Path(controller.snapshot()["journal_path"])
            controller.request(controller.snapshot()["token"])
            controller.finish(event)
            rows = [json.loads(line) for line in path.read_text().splitlines()]
            stop = next(row for row in rows if row["event"] == "build.stop-requested")
            self.assertEqual(stop["progress"]["phase"], "linking")

    def test_link_deadline_preserves_normal_completion(self):
        from devscripts.game_build_worker import _run_link_tool
        import subprocess
        result = _run_link_tool([sys.executable, "-c", "print('linked')"],
                                 timeout=5, stdout=subprocess.PIPE, text=True)
        self.assertEqual(result.returncode, 0)
        self.assertIn("linked", result.stdout)

    def test_link_deadline_stops_sleeping_process(self):
        from devscripts.game_build_worker import _run_link_tool
        import subprocess
        result = _run_link_tool([sys.executable, "-c", "import time; time.sleep(30)"],
                                 timeout=0.3, stdout=subprocess.PIPE, text=True)
        self.assertEqual(result.returncode, 124)


if __name__ == "__main__":
    unittest.main()
