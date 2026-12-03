"""Tests for the generic reference-coverage checker."""

from __future__ import annotations

import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

CHECKER = Path(__file__).resolve().parents[1] / "check-reference-coverage.py"


class ReferenceCoverageTests(unittest.TestCase):
    def run_checker(self, root: Path, manifest: Path) -> subprocess.CompletedProcess:
        return subprocess.run(
            [
                sys.executable,
                str(CHECKER),
                "--root",
                str(root),
                "--manifest",
                str(manifest),
                "--json",
            ],
            capture_output=True,
            text=True,
            check=False,
        )

    def test_consumed_item_passes(self) -> None:
        with tempfile.TemporaryDirectory() as temp_dir:
            root = Path(temp_dir)
            (root / "src").mkdir()
            (root / "config").mkdir()
            (root / "src" / "camera.cpp").write_text(
                "if (pad.lookBehind()) { targetYaw += 180.0f; }\n",
                encoding="utf-8",
            )
            (root / "config" / "input.json").write_text(
                json.dumps({"bindings": {"lookBehind": {"button": 10}}}),
                encoding="utf-8",
            )
            manifest = root / "manifest.json"
            manifest.write_text(
                json.dumps(
                    {
                        "defaults": {
                            "consumer_roots": ["src"],
                            "extensions": [".cpp"],
                        },
                        "domains": [
                            {
                                "id": "controls",
                                "sources": [
                                    {
                                        "file": "config/input.json",
                                        "path": ["bindings"],
                                        "extract": ["keys"],
                                    }
                                ],
                            }
                        ],
                    }
                ),
                encoding="utf-8",
            )

            result = self.run_checker(root, manifest)

            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            report = json.loads(result.stdout)
            self.assertEqual(report["items"][0]["status"], "consumed")
            self.assertEqual(
                report["items"][0]["consumers"], ["src/camera.cpp"]
            )

    def test_missing_item_fails(self) -> None:
        with tempfile.TemporaryDirectory() as temp_dir:
            root = Path(temp_dir)
            (root / "src").mkdir()
            manifest = root / "manifest.json"
            manifest.write_text(
                json.dumps(
                    {
                        "defaults": {
                            "consumer_roots": ["src"],
                            "extensions": [".cpp"],
                        },
                        "domains": [
                            {
                                "id": "controls",
                                "sources": [],
                                "required_items": [{"name": "missing_zzz"}],
                            }
                        ],
                    }
                ),
                encoding="utf-8",
            )

            result = self.run_checker(root, manifest)

            self.assertEqual(result.returncode, 1)
            report = json.loads(result.stdout)
            self.assertEqual(report["items"][0]["status"], "missing")

    def test_known_gap_is_visible_but_passes(self) -> None:
        with tempfile.TemporaryDirectory() as temp_dir:
            root = Path(temp_dir)
            (root / "src").mkdir()
            manifest = root / "manifest.json"
            manifest.write_text(
                json.dumps(
                    {
                        "defaults": {
                            "consumer_roots": ["src"],
                            "extensions": [".cpp"],
                        },
                        "domains": [
                            {
                                "id": "controls",
                                "sources": [],
                                "required_items": [
                                    {
                                        "name": "passBall",
                                        "known_gap": "not implemented",
                                        "issue": "issue-test",
                                    }
                                ],
                            }
                        ],
                    }
                ),
                encoding="utf-8",
            )

            result = self.run_checker(root, manifest)

            self.assertEqual(result.returncode, 0)
            report = json.loads(result.stdout)
            self.assertEqual(report["items"][0]["status"], "known-gap")
            self.assertEqual(report["items"][0]["issue"], "issue-test")


if __name__ == "__main__":
    unittest.main()
