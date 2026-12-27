import importlib.util
import io
import json
from pathlib import Path
import unittest
from unittest.mock import patch

spec = importlib.util.spec_from_file_location(
    "configure_backup", Path(__file__).with_name("configure-mimita-backup.py"))
backup = importlib.util.module_from_spec(spec)
spec.loader.exec_module(backup)


class DriveIdentityTests(unittest.TestCase):
    def test_expected_account_is_accepted(self):
        config = json.dumps({"gdrive": {"token": json.dumps({"access_token": "test"})}})
        response = io.BytesIO(b'{"user":{"emailAddress":"contact@ravgrowth.com"}}')
        with patch.object(backup, "run", side_effect=["{}", config]), \
             patch.object(backup.urllib.request, "urlopen", return_value=response):
            backup.verify_drive()

    def test_wrong_account_is_rejected(self):
        config = json.dumps({"gdrive": {"token": json.dumps({"access_token": "test"})}})
        response = io.BytesIO(b'{"user":{"emailAddress":"other@example.com"}}')
        with patch.object(backup, "run", side_effect=["{}", config]), \
             patch.object(backup.urllib.request, "urlopen", return_value=response):
            with self.assertRaisesRegex(RuntimeError, "drive_identity_mismatch"):
                backup.verify_drive()


if __name__ == "__main__":
    unittest.main()
