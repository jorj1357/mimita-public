"""Tests for release key provisioning, public-key embedding, and CLI gates."""

from __future__ import annotations

import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
DEVSCRIPTS = ROOT / "devscripts"
if str(DEVSCRIPTS) not in sys.path:
    sys.path.insert(0, str(DEVSCRIPTS))

from dev_loop.release_build import load_env_config, validate_release_config  # noqa: E402
from dev_loop.cli import create_parser  # noqa: E402


class ReleaseKeyProvisioningTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory(); self.addCleanup(self.tmp.cleanup)
        self.root = Path(self.tmp.name)
        self.repo = self.root / "repo"; self.repo.mkdir()
        self.secrets = self.root / "secrets"
        self.private = self.secrets / "release-key.pem"
        self.public = self.secrets / "release-key.pub.pem"

    def run_script(self, script: str, *args: str, check: bool = True):
        return subprocess.run(
            [sys.executable, str(DEVSCRIPTS / script), *args],
            cwd=str(self.root), text=True, capture_output=True, check=check)

    def test_generate_outside_repo_trust_config_and_embed_public_only(self):
        subprocess.run(
            [sys.executable, str(DEVSCRIPTS / "provision-release-key.py"),
             "--repo-root", str(self.repo), "generate",
             "--key-id", "prod-2026-12", "--private-key", str(self.private),
             "--public-key", str(self.public)],
            cwd=str(self.root), text=True, capture_output=True, check=True)
        self.assertTrue(self.private.is_file() and self.public.is_file())
        config = self.root / "trusted-keys.json"
        self.run_script(
            "provision-release-key.py", "--repo-root", str(self.repo), "trust",
            "--key-id", "prod-2026-12", "--public-key", str(self.public),
            "--config", str(config))
        check = self.run_script(
            "provision-release-key.py", "--repo-root", str(self.repo), "check",
            "--config", str(config))
        data = json.loads(check.stdout)
        self.assertEqual(data["status"], "ok")
        self.assertEqual(data["key_ids"], ["prod-2026-12"])
        header = self.root / "trusted_keys.generated.h"
        self.run_script(
            "embed-trusted-key.py", "--config", str(config), "--output", str(header))
        text = header.read_text(encoding="utf-8")
        self.assertIn("prod-2026-12", text)
        self.assertIn("MIMITA_PEM", text)
        self.assertNotIn("PRIVATE KEY", text)
        # Embedding a private key file is rejected.
        with self.assertRaises(subprocess.CalledProcessError):
            self.run_script(
                "embed-trusted-key.py", "--public-key", str(self.private),
                "--key-id", "bad", "--output", str(self.root / "bad.h"))

    def test_generate_inside_repository_is_rejected(self):
        result = subprocess.run(
            [sys.executable, str(DEVSCRIPTS / "provision-release-key.py"),
             "--repo-root", str(self.repo), "generate", "--key-id", "prod",
             "--private-key", str(self.repo / "key.pem"),
             "--public-key", str(self.repo / "key.pub.pem")],
            cwd=str(self.root), text=True, capture_output=True)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("outside the repository", result.stderr)
        self.assertFalse((self.repo / "key.pem").exists())

    def test_release_build_config_requires_credentials_and_external_key(self):
        config = load_env_config({})
        errors = validate_release_config(self.repo, config)
        self.assertTrue(any("MIMITA_RELEASE_GITHUB_TOKEN" in e for e in errors))
        self.assertTrue(any("MIMITA_RELEASE_KEY_ID" in e for e in errors))
        self.assertTrue(any("MIMITA_RELEASE_SIGNING_KEY_FILE" in e for e in errors))
        inside = self.repo / "release.pem"; inside.write_text("placeholder", encoding="utf-8")
        config.update({"repository": "jorj1357/mimita-public",
                       "allowed_actors": ["authorized-dev"], "github_token": "t",
                       "key_id": "k", "signing_key_file": str(inside)})
        errors = validate_release_config(self.repo, config)
        self.assertTrue(any("outside the repository" in e for e in errors))

    def test_cli_parser_accepts_release_build_request_options(self):
        args = create_parser().parse_args([
            "--request", "release-build", "--build-request", "build-request-x",
            "--release-commit", "a" * 40, "--release-job", "job.json",
        ])
        self.assertEqual(args.request, "release-build")
        self.assertEqual(args.build_request, "build-request-x")
        self.assertEqual(args.release_commit, "a" * 40)
        self.assertEqual(args.release_job, "job.json")


if __name__ == "__main__":
    unittest.main(verbosity=2)
