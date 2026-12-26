import importlib.util
from pathlib import Path
import unittest
from unittest.mock import patch

PATH = Path(__file__).resolve().parents[2] / "devscripts/request-launcher-build.py"
spec = importlib.util.spec_from_file_location("request_launcher_build", PATH)
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)


class LauncherEntryTests(unittest.TestCase):
    def test_probe_only_never_dispatches(self):
        probe = {"ok": False, "phase": "connect", "elapsed_ms": 2, "error": "timeout"}
        with patch.object(module, "read_object", return_value={}), \
             patch.object(module.runpy, "run_path", return_value={"probe_daemon_health": lambda *a, **k: probe}), \
             patch.object(module.subprocess, "call") as call, \
             patch("sys.argv", [str(PATH), "--probe-only"]):
            self.assertEqual(module.main(), 1)
            call.assert_not_called()

    def test_dispatches_only_through_dev_loop(self):
        probe = {"ok": True, "phase": "complete", "elapsed_ms": 2, "error": ""}
        with patch.object(module, "read_object", return_value={}), \
             patch.object(module.runpy, "run_path", return_value={"probe_daemon_health": lambda *a, **k: probe}), \
             patch.object(module.subprocess, "call", return_value=0) as call, \
             patch("sys.argv", [str(PATH), "--build-request", "approved-id"]):
            self.assertEqual(module.main(), 0)
            command = call.call_args.args[0]
            self.assertIn("--build-request", command)
            self.assertIn("approved-id", command)
            self.assertIn("launcher-build", command)
            self.assertEqual(call.call_count, 1)


if __name__ == "__main__":
    unittest.main()
