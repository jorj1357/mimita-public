"""Regression coverage for missing streams and dashboard startup evidence."""

from __future__ import annotations

import importlib.util
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
spec = importlib.util.spec_from_file_location(
    "check_dashboard_startup", ROOT / "devscripts" / "check-dashboard-startup.py")
assert spec and spec.loader
check = importlib.util.module_from_spec(spec)
spec.loader.exec_module(check)


class DashboardStartupTests(unittest.TestCase):
    def run_bootstrap(self, directory: Path, source: str):
        script = directory / "probe.py"
        error = directory / "error.txt"
        script.write_text(source, encoding="utf-8")
        process = subprocess.run(
            [sys.executable, "-c", check.BOOTSTRAP, str(script), str(error)],
            cwd=ROOT, capture_output=True, timeout=15)
        return process, error

    def test_terminal_startup_without_standard_streams(self):
        with tempfile.TemporaryDirectory() as tmp:
            process, error = self.run_bootstrap(Path(tmp), """
import sys
from devscripts.dev_loop import terminal
assert sys.stdout is None and sys.stderr is None
assert terminal._stdout_isatty() is False
assert terminal.supports_ansi() is False
terminal.enable_virtual_terminal()
terminal.set_title('Dashboard startup regression')
""")
            self.assertEqual(process.returncode, 0, error.read_text() if error.exists() else "")
            self.assertFalse(error.exists())

    def test_bootstrap_preserves_startup_exception(self):
        with tempfile.TemporaryDirectory() as tmp:
            process, error = self.run_bootstrap(Path(tmp), "raise RuntimeError('startup failure')")
            self.assertNotEqual(process.returncode, 0)
            self.assertIn("RuntimeError: startup failure", error.read_text(encoding="utf-8"))

    def test_session_evidence_requires_matching_pid_and_event(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            journal = root / ".dev" / "dashboard-sessions" / "test-pid123-abcd" / "events.jsonl"
            journal.parent.mkdir(parents=True)
            journal.write_text(json.dumps({"event": "dashboard.session.started", "pid": 456})
                               + "\n", encoding="utf-8")
            self.assertEqual(check.session_started(root, 123), "")
            with journal.open("a", encoding="utf-8") as handle:
                handle.write(json.dumps({"event": "dashboard.session.started", "pid": 123}) + "\n")
            self.assertEqual(check.session_started(root, 123), str(journal))


if __name__ == "__main__":
    unittest.main()
