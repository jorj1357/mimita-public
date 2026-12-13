"""Regression tests for build requests that cannot reach the root daemon."""

from __future__ import annotations

import contextlib
import importlib.util
import io
import sys
import unittest
from pathlib import Path
from unittest import mock

ROOT = Path(__file__).resolve().parents[2]
if str(ROOT / "devscripts") not in sys.path:
    sys.path.insert(0, str(ROOT / "devscripts"))

from dev_loop.cli import create_parser  # noqa: E402


def load_dev_loop():
    path = ROOT / "devscripts" / "dev-loop.py"
    spec = importlib.util.spec_from_file_location(
        "mimita_dev_loop_request_delivery", path)
    assert spec and spec.loader
    module = importlib.util.module_from_spec(spec)
    sys.modules[spec.name] = module
    spec.loader.exec_module(module)
    return module


class BuildRequestDeliveryTests(unittest.TestCase):
    def test_unresponsive_daemon_fails_agent_build_visibly_before_send(self) -> None:
        dev_loop = load_dev_loop()
        args = create_parser().parse_args([
            "--request", "agent-build",
            "--build-request", "build-request-approved-fixture",
        ])
        stdout = io.StringIO()
        stderr = io.StringIO()
        with (mock.patch.object(dev_loop, "read_current_run", return_value={}),
              mock.patch.object(dev_loop, "ensure_running",
                                return_value=(None, [])),
              mock.patch.object(dev_loop, "send_control_request") as send,
              contextlib.redirect_stdout(stdout),
              contextlib.redirect_stderr(stderr)):
            result = dev_loop.run_control_client(args)

        self.assertEqual(result, 2)
        self.assertIn("daemon/watchdog recovery failed; no control endpoint",
                      stderr.getvalue())
        self.assertNotIn("accepted=True", stdout.getvalue())
        send.assert_not_called()


if __name__ == "__main__":
    unittest.main()
