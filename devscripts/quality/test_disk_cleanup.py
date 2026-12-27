import json
import os
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

from devscripts.disk_cleanup import cleanup


class DiskCleanupTests(unittest.TestCase):
    def test_dry_run_and_oldest_first_with_active_run(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory).resolve()
            runs = root / "logs" / "2026-12-27"
            active, old = runs / "active", runs / "old"
            active.mkdir(parents=True)
            old.mkdir()
            (active / "run.json").write_text(
                json.dumps({"instances": [{"pid": os.getpid()}]}))
            (old / "run.json").write_text(
                json.dumps({"instances": [{"pid": 99999999}]}))
            rollback = root / ".dev" / "hotswap-rollback"
            rollback.mkdir(parents=True)
            first, last = rollback / "old.dll", rollback / "new.dll"
            first.write_bytes(b"a" * 9)
            last.write_bytes(b"b" * 9)
            os.utime(first, (100, 100))
            os.utime(last, (200, 200))
            with patch("devscripts.disk_cleanup._game_running", return_value=True):
                dry = cleanup(root, limit=10)
                self.assertTrue(first.exists() and old.exists())
                self.assertEqual(dry["rollback_remaining_bytes"], 9)
                result = cleanup(root, execute=True, limit=10)
            self.assertFalse(result["errors"])
            self.assertTrue(active.exists() and last.exists())
            self.assertFalse(old.exists() or first.exists())
            self.assertEqual(result["rollback_remaining_bytes"], 9)

    def test_current_daemon_run_is_protected_without_manifest(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory).resolve()
            run = root / "logs" / "2026-12-27" / "current"
            run.mkdir(parents=True)
            (root / ".dev").mkdir()
            (root / ".dev" / "state.json").write_text(json.dumps({"run_dir": str(run)}))
            os.utime(run, (100, 100))
            with patch("devscripts.disk_cleanup._game_running", return_value=False):
                cleanup(root, execute=True)
            self.assertTrue(run.exists())


if __name__ == "__main__":
    unittest.main()
