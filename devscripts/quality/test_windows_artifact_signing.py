"""Exercise signing orchestration without Azure credentials or Windows tools."""

import sys
import tempfile
import unittest
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

DEVSCRIPTS = Path(__file__).resolve().parents[1]
if str(DEVSCRIPTS) not in sys.path:
    sys.path.insert(0, str(DEVSCRIPTS))

from windows_artifact_signing import sign_windows_release  # noqa: E402


class WindowsSigningTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.root = Path(self.tmp.name)
        for name in ("game.exe", "game.dll", "launcher.exe", "signtool", "dlib", "metadata"):
            (self.root / name).write_bytes(name.encode())
        self.args = dict(executable=self.root / "game.exe", game_dll=self.root / "game.dll",
                         launcher=self.root / "launcher.exe", output=self.root / "signed",
                         config={name: str(self.root / name) for name in ("signtool", "dlib", "metadata")})

    @patch("windows_artifact_signing.subprocess.run")
    def test_sign_and_verify_each_copy(self, run):
        run.return_value = SimpleNamespace(returncode=0)
        outputs = sign_windows_release(**self.args)
        self.assertEqual([p.name for p in outputs], ["mimita.exe", "game.dll", "MimitaLauncher.exe"])
        self.assertTrue(all(p.is_file() for p in outputs))
        commands = [call.args[0] for call in run.call_args_list]
        self.assertEqual([cmd[1] for cmd in commands], ["sign", "verify"] * 3)
        self.assertIn("/tr", commands[0])
        self.assertIn("/tw", commands[1])

    @patch("windows_artifact_signing.subprocess.run")
    def test_failed_verification_stops(self, run):
        run.side_effect = [SimpleNamespace(returncode=0), SimpleNamespace(returncode=1)]
        with self.assertRaisesRegex(RuntimeError, "verify failed"):
            sign_windows_release(**self.args)
        self.assertEqual(run.call_count, 2)

    def test_missing_config_fails_closed(self):
        self.args["config"] = {}
        with self.assertRaisesRegex(RuntimeError, "signtool"):
            sign_windows_release(**self.args)


if __name__ == "__main__":
    unittest.main()
