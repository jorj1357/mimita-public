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


if __name__ == "__main__":
    unittest.main()
