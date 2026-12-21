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
    def test_approved_request_remains_queued_when_notification_is_unavailable(self) -> None:
        dev_loop = load_dev_loop()
        args = create_parser().parse_args([
            "--request", "agent-build",
            "--build-request", "build-request-approved-fixture",
        ])
        stdout, stderr = io.StringIO(), io.StringIO()
        with (mock.patch.object(dev_loop, "persist_agent_build_submission",
                                return_value=(True, "durably queued")) as persist,
              mock.patch.object(dev_loop, "read_current_run", return_value={"control_port": 123, "control_token": "fixture"}),
              mock.patch.object(dev_loop, "send_control_request", return_value=None) as send,
              contextlib.redirect_stdout(stdout), contextlib.redirect_stderr(stderr)):
            result = dev_loop.run_control_client(args)

        self.assertEqual(result, 0)
        persist.assert_called_once()
        send.assert_called_once()
        self.assertIn("durably queued", stdout.getvalue())
        self.assertIn("notification=pending", stdout.getvalue())

    def test_approved_request_without_endpoint_returns_queued(self) -> None:
        dev_loop = load_dev_loop()
        args = create_parser().parse_args([
            "--request", "agent-build",
            "--build-request", "build-request-approved-fixture",
        ])
        stdout, stderr = io.StringIO(), io.StringIO()
        with (mock.patch.object(dev_loop, "persist_agent_build_submission",
                                return_value=(True, "durably queued")) as persist,
              mock.patch.object(dev_loop, "read_current_run", return_value={}),
              mock.patch.object(dev_loop, "send_control_request") as send,
              contextlib.redirect_stdout(stdout), contextlib.redirect_stderr(stderr)):
            result = dev_loop.run_control_client(args)

        self.assertEqual(result, 0, stderr.getvalue())
        persist.assert_called_once()
        send.assert_not_called()
        self.assertIn("notification=pending", stdout.getvalue())

    def test_unapproved_request_is_never_notified(self) -> None:
        dev_loop = load_dev_loop()
        args = create_parser().parse_args([
            "--request", "agent-build",
            "--build-request", "build-request-unapproved-fixture",
        ])
        stdout, stderr = io.StringIO(), io.StringIO()
        with (mock.patch.object(dev_loop, "persist_agent_build_submission",
                                return_value=(False, "request status is proposed")),
              mock.patch.object(dev_loop, "read_current_run", return_value={}),
              mock.patch.object(dev_loop, "send_control_request") as send,
              contextlib.redirect_stdout(stdout), contextlib.redirect_stderr(stderr)):
            result = dev_loop.run_control_client(args)

        self.assertEqual(result, 2)
        self.assertIn("agent-build rejected", stderr.getvalue())
        send.assert_not_called()


if __name__ == "__main__":
    unittest.main()
