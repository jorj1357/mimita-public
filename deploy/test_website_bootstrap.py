import hashlib
import io
import json
from pathlib import Path
import tarfile
import tempfile
import unittest

from deploy.website_bootstrap import ALLOWED_PATCH, runtime_forbidden
from deploy.website_bootstrap_activate import BASE, REQUIRED, allowed, verify


class BootstrapTests(unittest.TestCase):
    def test_runtime_allowlist(self):
        self.assertTrue(allowed("website/server/server.js"))
        self.assertTrue(allowed("website/dist/index.html"))
        for name in ("src/game.cpp", "website/.env", "website/server/migrations/001.sql",
                     "website/public/avatars/user.png", "website/server/../.env"):
            self.assertFalse(allowed(name), name)
        self.assertFalse(runtime_forbidden("website/dist/index.html"))
        self.assertTrue(runtime_forbidden("website/dist/.env"))

    def test_archive_identity_and_tampering(self):
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            archive, manifest = root / "release.tar", root / "manifest.json"
            data = b"export const ok = true\n"
            names = sorted(REQUIRED | {"website/dist/assets/index.js"})
            with tarfile.open(archive, "w") as tar:
                for name in names:
                    info = tarfile.TarInfo(name)
                    info.size = len(data)
                    tar.addfile(info, io.BytesIO(data))
            digest = hashlib.sha256(archive.read_bytes()).hexdigest()
            source = "a" * 40
            m = {"base": BASE, "source": source, "archive_sha256": digest,
                 "entries": [{"path": name, "sha256": hashlib.sha256(data).hexdigest()} for name in names]}
            manifest.write_text(json.dumps(m))
            verify(archive, manifest, source, digest)
            m["entries"][0]["sha256"] = "0" * 64
            manifest.write_text(json.dumps(m))
            with self.assertRaisesRegex(ValueError, "entry_digest"):
                verify(archive, manifest, source, digest)

    def test_patch_paths_are_exact(self):
        patch = Path(__file__).with_name("website-privacy-bootstrap.patch").read_text()
        paths = {line.removeprefix("diff --git a/").split(" b/", 1)[0]
                 for line in patch.splitlines() if line.startswith("diff --git a/")}
        self.assertEqual(paths, ALLOWED_PATCH)


if __name__ == "__main__":
    unittest.main()
