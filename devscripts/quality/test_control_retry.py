import json
import importlib.util
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch
from devscripts.dev_loop import control_retry as cr


class FakeConnection:
    def __init__(self, response):
        self.response = response
        self.sent = []

    def __enter__(self):
        return self

    def __exit__(self, *args):
        pass

    def sendall(self, data):
        self.sent.append(json.loads(data))

    def recv(self, size):
        if isinstance(self.response, Exception):
            raise self.response
        return (json.dumps(self.response) + "\n").encode()


class BuildControlRetryTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.journal = patch.object(cr, "JOURNAL", Path(self.temp.name) / "attempts.jsonl")
        self.journal.start()
        self.addCleanup(self.journal.stop)
        self.endpoint = {"control_port": 123, "control_token": "secret"}

    def test_retries_connection_then_acknowledges(self):
        connection = FakeConnection({"accepted": True, "queued": True})
        calls = iter([ConnectionRefusedError("refused"), connection])
        def connect(*args, **kwargs):
            result = next(calls)
            if isinstance(result, Exception):
                raise result
            return result
        retry = cr.BuildControlRetry("launcher-build", sleep=lambda _: None, connect=connect)
        current = retry.prepare(lambda: self.endpoint)
        self.assertTrue(retry.send(current, {}, lambda: self.endpoint)["accepted"])
        self.assertEqual(retry.attempt, 2)
        self.assertEqual(len(connection.sent), 1)
        self.assertEqual(cr.recent_events()[-1]["status"], "acknowledged")

    def test_rejection_is_terminal(self):
        connection = FakeConnection({"accepted": False, "error": "not approved"})
        retry = cr.BuildControlRetry("launcher-build", sleep=lambda _: None,
                                     connect=lambda *a, **k: connection)
        result = retry.send(retry.prepare(lambda: self.endpoint), {}, lambda: self.endpoint)
        self.assertFalse(result["accepted"])
        self.assertEqual(retry.attempt, 1)
        self.assertEqual(cr.recent_events()[-1]["reason"], "not approved")

    def test_ambiguous_send_does_not_repeat(self):
        connection = FakeConnection(TimeoutError("timeout"))
        retry = cr.BuildControlRetry("launcher-build", sleep=lambda _: None,
                                     connect=lambda *a, **k: connection)
        self.assertIsNone(retry.send(retry.prepare(lambda: self.endpoint), {}, lambda: self.endpoint))
        self.assertEqual(len(connection.sent), 1)
        self.assertEqual(cr.recent_events()[-1]["status"], "unknown")

    def test_unavailable_endpoint_is_bounded(self):
        retry = cr.BuildControlRetry("launcher-build", sleep=lambda _: None)
        self.assertIsNone(retry.prepare(lambda: None))
        self.assertEqual(retry.attempt, 5)
        self.assertEqual(cr.recent_events()[-1]["status"], "unavailable")

    def test_daemon_result_records_elapsed_seconds(self):
        cr.record_result({"build_control_attempt": 1,
                          "build_control_attempt_utc": "2020-01-01T00:00:00Z",
                          "request_id": "test"}, "rejected", "not approved")
        event = cr.recent_events()[-1]
        self.assertEqual(event["reason"], "not approved")
        self.assertGreater(event["elapsed_s"], 0)


class DaemonReadinessTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        path = Path(__file__).resolve().parents[1] / "dev-loop.py"
        spec = importlib.util.spec_from_file_location("dev_loop_client_test", path)
        cls.client = importlib.util.module_from_spec(spec)
        with patch.object(sys, "path", [str(path.parent), *sys.path]):
            spec.loader.exec_module(cls.client)

    def test_health_requires_matching_pid(self):
        current = {"daemon_pid": 123, "control_port": 456, "control_token": "secret"}
        with patch.object(self.client, "send_control_request",
                          return_value={"accepted": True, "health": {"daemon_pid": 123}}) as send:
            self.assertTrue(self.client.daemon_control_ready(current))
            self.assertEqual(send.call_args.args[2]["action"], "health")
        with patch.object(self.client, "send_control_request",
                          return_value={"accepted": True, "health": {"daemon_pid": 999}}):
            self.assertFalse(self.client.daemon_control_ready(current))


if __name__ == "__main__":
    unittest.main()
