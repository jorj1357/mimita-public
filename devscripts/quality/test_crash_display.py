import json
import tempfile
import unittest
from pathlib import Path

from devscripts.dev_loop.crash_display import (
    crash_details, crash_evidence_paths, crash_summary)
from devscripts.dev_loop.incident_evidence import incident_evidence


class CrashDisplayTests(unittest.TestCase):
    def test_native_evidence_survives_and_is_displayed(self):
        with tempfile.TemporaryDirectory() as root:
            journal = Path(root) / "events.jsonl"
            fields = {"stack": "game.dll!render", "allocation_location": "unknown",
                      "memory_working_set_bytes": 1048576,
                      "memory_private_bytes": -1, "recent_operations": "map.save",
                      "minidump_path": "crash.dmp", "minidump_written": True}
            journal.write_text(json.dumps({"event": "process.crash",
                                           "reason": "access violation",
                                           "fields": fields}), encoding="utf-8")
            report = {"incident_evidence": incident_evidence(str(journal))}
            details = crash_details(report)
            for value in ("game.dll!render", "1.0 MiB", "map.save", "crash.dmp",
                          "Private: Unavailable"):
                self.assertIn(value, details)
            self.assertIn("Recorded crash", crash_summary(report))

    def test_symptom_does_not_claim_cause(self):
        report = {"incident_evidence": {"failure": {
            "event": "game.frame.render-failed", "reason": "std::bad_alloc"}}}
        self.assertIn("cause unconfirmed", crash_summary(report))

    def test_missing_and_recovered_evidence(self):
        self.assertIn("Unavailable", crash_details({}))
        report = {"incident_evidence": {"recovered": True, "failure": {
            "event": "game.frame.render-failed", "reason": "failed"}}}
        self.assertIn("Recovered", crash_summary(report))
        self.assertIn("not the exit cause", crash_summary(report))

    def test_recovered_failure_is_not_a_later_exit_cause(self):
        with tempfile.TemporaryDirectory() as root:
            journal = Path(root) / "events.jsonl"
            rows = [
                {"event": "game.frame.render-failed", "reason": "std::bad_alloc"},
                {"event": "game.frame.render-recovered", "reason": "recovered"},
                {"event": "game.frame.tick", "reason": "normal"},
            ]
            journal.write_text("\n".join(json.dumps(row) for row in rows) + "\n",
                               encoding="utf-8")
            report = {"classification": "external termination", "exit_code": 9,
                      "incident_evidence": incident_evidence(str(journal))}
            summary = crash_summary(report)
            self.assertIn("not the exit cause", summary)
            self.assertNotIn("Recorded crash", summary)
            details = crash_details(report)
            self.assertIn("Earlier failure (recovered; not the exit cause)", details)
            self.assertIn("Cause status: unknown", details)

    def test_catch_site_stack_is_labeled_separately_from_faulting_stack(self):
        report = {"incident_evidence": incident_evidence("")}
        report["incident_evidence"] = {
            "failure": {"event": "game.frame.render-failed", "reason": "threw",
                        "fields": {"catch_site_stack": "host!render catch",
                                   "stack_kind": "catch_site",
                                   "allocation_location": "unavailable"}}}
        details = crash_details(report)
        self.assertIn("Faulting stack: Unavailable (caught exception", details)
        self.assertIn("Catch-site stack\nhost!render catch", details)
        self.assertIn("Allocation location: unavailable", details)

    def test_crash_details_show_exact_fields_and_copyable_paths(self):
        report = {
            "instance_id": "client-01", "pid": 123, "exit_code": 3221225477,
            "exit_code_hex": "0xC0000005", "cause_status": "unknown",
            "journal_path": "logs/run/events.jsonl",
            "report_path": ".dev/exit-reports/client-123.json",
            "crash_artifacts": ["C:/crashes/crash-x-123.txt"],
            "incident_evidence": {"failure": {
                "event": "process.crash", "reason": "ACCESS_VIOLATION",
                "journal_path": "logs/run/events.jsonl",
                "fields": {
                    "exception_code": 3221225477, "exception_address": "0x1234",
                    "stack": "00 mimita.exe+render", "allocation_location": "unavailable",
                    "memory_working_set_bytes": -1, "memory_private_bytes": 2048,
                    "report_written": True, "minidump_written": False,
                    "crash_report_path": "C:/crashes/crash-x-123.txt",
                    "minidump_path": "C:/crashes/crash-x-123.dmp",
                    "recent_operations": "maxprobe-39"}}}
        }
        details = crash_details(report)
        for value in ("Exception code: 3221225477", "Exception address: 0x1234",
                      "Working set: Unavailable (-1)",
                      "Private: 2048 bytes", "Report written: True",
                      "Dump written: False", "Allocation location: unavailable",
                      "00 mimita.exe+render", "maxprobe-39",
                      "Exit report: .dev/exit-reports/client-123.json"):
            self.assertIn(value, details)
        paths = crash_evidence_paths(report)
        self.assertEqual(paths[0], "C:/crashes/crash-x-123.txt")
        self.assertNotIn("C:/crashes/crash-x-123.dmp", paths)
        self.assertIn("logs/run/events.jsonl", paths)
        self.assertIn(".dev/exit-reports/client-123.json", paths)


if __name__ == "__main__":
    unittest.main()
