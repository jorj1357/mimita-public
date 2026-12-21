import json
import tempfile
import unittest
from pathlib import Path

from devscripts.dev_loop.incident_evidence import incident_evidence


class IncidentEvidenceTests(unittest.TestCase):
    def write(self, path, rows):
        path.write_text("\n".join(json.dumps(row) for row in rows) + "\n", encoding="utf-8")

    def test_preserves_failure_before_ordinary_events(self):
        with tempfile.TemporaryDirectory() as root:
            path = Path(root) / "events.jsonl"
            self.write(path, [
                {"event": "game.frame.render-failed", "reason": "std::bad_alloc",
                 "fields": {"exception_message": "std::bad_alloc", "failure_count": 19572}},
                *[{"event": "postfx.pass"} for _ in range(20)],
            ])
            result = incident_evidence(str(path))
            self.assertFalse(result["recovered"])
            self.assertEqual(result["failure"]["fields"]["failure_count"], 19572)
            self.assertEqual(result["failure"]["reason"], "std::bad_alloc")

    def test_recovery_in_new_segment(self):
        with tempfile.TemporaryDirectory() as root:
            path = Path(root) / "events.jsonl"
            self.write(Path(root) / "events-0001.jsonl",
                       [{"event": "game.frame.render-failed"}])
            self.write(path, [{"event": "game.frame.render-recovered"}])
            self.assertTrue(incident_evidence(str(path))["recovered"])

    def test_new_failure_after_recovery_is_active(self):
        with tempfile.TemporaryDirectory() as root:
            path = Path(root) / "events.jsonl"
            self.write(path, [{"event": "game.frame.render-recovered"},
                              {"event": "game.frame.render-failed"}])
            self.assertFalse(incident_evidence(str(path))["recovered"])

    def test_watcher_publishes_failure_in_exit_report(self):
        import importlib.util
        from unittest.mock import patch
        script = Path(__file__).resolve().parents[1] / "dev-loop-watch.py"
        spec = importlib.util.spec_from_file_location("incident_test_watch", script)
        watch = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(watch)
        with tempfile.TemporaryDirectory() as root:
            root = Path(root)
            journal = root / "events.jsonl"
            self.write(journal, [{"event": "game.frame.render-failed",
                                  "reason": "std::bad_alloc"}])
            with (patch.object(watch, "EXIT_REPORTS_DIR", root / "reports"),
                  patch.object(watch, "LAST_GAME_CLIENT_EXIT_PATH", root / "last.json"),
                  patch.object(watch, "TERMINATION_INTENT_DIR", root / "intents"),
                  patch.object(watch, "_crash_artifacts", return_value=[]),
                  patch.object(watch, "append_journal_event"),
                  patch.object(watch, "log")):
                watch._publish_client_exit({"run_id": "test"},
                    {"pid": 123, "journal_path": str(journal)}, 1, "watchdog")
            report = json.loads((root / "last.json").read_text(encoding="utf-8"))
            self.assertEqual(report["incident_evidence"]["failure"]["reason"], "std::bad_alloc")
            self.assertEqual(report["cause_status"], "unknown")

    def test_matching_crash_artifact_fallback(self):
        from unittest.mock import patch
        from devscripts.dev_loop.incident_evidence import with_crash_artifact
        with tempfile.TemporaryDirectory() as root:
            root = Path(root)
            report = root / "crash-test-123.txt"
            report.write_text("Crash Report\nException: ACCESS_VIOLATION\n"
                "Recent activity (oldest first):\nmap.save\n"
                "Stack (most recent call first):\nframe 1\n"
                "Process memory (bytes, -1 unavailable):\n"
                "  working set: 1024\n  private: 512\n  available physical: 4096\n"
                "Allocation location: unavailable unless captured at the allocation site.\n",
                encoding="utf-8")
            report.with_suffix(".dmp").write_bytes(b"dump")
            prior = {"failure": {"event": "game.frame.render-failed"},
                     "recovered": True}
            with patch("devscripts.dev_loop.incident_evidence.CRASH_ROOT", root):
                result = with_crash_artifact(prior, [str(report)], 123)
                self.assertEqual(result["failure"]["event"], "process.crash")
                self.assertEqual(result["failure"]["fields"]["stack"], "frame 1")
                self.assertEqual(result["failure"]["fields"]["memory_working_set_bytes"], 1024)
                self.assertEqual(result["failure"]["fields"]["memory_private_bytes"], 512)
                self.assertEqual(result["failure"]["fields"]["memory_available_bytes"], 4096)
                self.assertTrue(result["failure"]["fields"]["minidump_written"])
                self.assertEqual(result["preceding_failure"], prior["failure"])
                self.assertTrue(result["preceding_failure_recovered"])
                self.assertFalse(result["recovered"])
                self.assertEqual(with_crash_artifact(prior, [str(report)], 456), prior)

    def test_bound_fields_truncate_at_limits(self):
        with tempfile.TemporaryDirectory() as root:
            path = Path(root) / "events.jsonl"
            self.write(path, [{"event": "process.crash", "reason": "x" * 900,
                               "fields": {"stack": "s" * 9000,
                                          "recent_operations": "o" * 9000,
                                          "catch_site_stack": "c" * 9000}}])
            fields = incident_evidence(str(path))["failure"]["fields"]
            self.assertEqual(len(fields["stack"]), 4096)
            self.assertEqual(len(fields["recent_operations"]), 4096)
            self.assertEqual(len(fields["catch_site_stack"]), 4096)

    def test_missing_and_malformed_are_safe_and_bounded(self):
        with tempfile.TemporaryDirectory() as root:
            path = Path(root) / "events.jsonl"
            self.assertIsNone(incident_evidence(str(path))["failure"])
            path.write_bytes(b"invalid\n" * 1000)
            result = incident_evidence(str(path), 100)
            self.assertLessEqual(result["bytes_read"], 100)
            self.assertIsNone(result["failure"])


if __name__ == "__main__":
    unittest.main()
