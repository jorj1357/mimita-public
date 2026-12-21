"""Checks the join regression controller's verdict handling."""

import unittest
import sys
import tempfile
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import Mock, patch

ROOT = Path(__file__).resolve().parents[2]
for path in (ROOT, ROOT / "devscripts"):
    if str(path) not in sys.path:
        sys.path.insert(0, str(path))

from devscripts.dev_loop import parallel_test_runs as runs


class JoinRegressionVerdictTests(unittest.TestCase):
    def setUp(self):
        self.layout = SimpleNamespace(server_journal=Path("server.jsonl"),
                                      client_journal=Path("client.jsonl"))
        self.server = Mock(pid=10)
        self.client = Mock(pid=20)
        self.server.poll.return_value = None
        self.client.poll.return_value = None

    @patch.object(runs, "_check_join_journal")
    @patch.object(runs, "_wait_event", return_value={"seq": 1})
    def test_requires_both_processes_and_all_stages(self, wait, _check):
        evidence = runs._require_join_integrity(self.layout, self.server, self.client)
        self.assertEqual(len(evidence), 6)
        self.assertEqual(evidence["network.server.spawn.assigned"]["pid"], 10)
        self.assertEqual(evidence["network.client.snapshot.applied"]["pid"], 20)
        self.assertEqual(wait.call_count, 6)

    @patch.object(runs, "_wait_event", return_value=None)
    def test_missing_stage_fails(self, _wait):
        with self.assertRaisesRegex(RuntimeError, "network.server.map.ready_received"):
            runs._require_join_integrity(self.layout, self.server, self.client)

    def test_crash_in_journal_fails(self):
        with tempfile.TemporaryDirectory() as directory:
            journal = Path(directory) / "events.jsonl"
            journal.write_text('{"pid":10,"event":"process.crash"}\n', encoding="utf-8")
            with self.assertRaisesRegex(RuntimeError, "process.crash"):
                runs._check_join_journal(journal, 10)

    @patch.object(runs, "_check_join_journal")
    @patch.object(runs, "_wait_event", return_value={"seq": 1})
    def test_exit_cannot_pass_even_with_recorded_events(self, _wait, _check):
        self.server.poll.return_value = 0xC0000374
        with self.assertRaisesRegex(RuntimeError, "process exited"):
            runs._require_join_integrity(self.layout, self.server, self.client)


if __name__ == "__main__":
    unittest.main()
