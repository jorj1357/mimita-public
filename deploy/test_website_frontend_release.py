import io
import json
from pathlib import Path
import tarfile
import tempfile
import unittest
from unittest.mock import patch

from deploy import website_frontend_release as release


class FrontendReleaseTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.old = self.root / "releases" / release.BASE
        (self.old / "website/dist").mkdir(parents=True)
        (self.old / "website/server").mkdir()
        (self.old / "website/dist/index.html").write_bytes(b"old index")
        (self.old / "website/server/server.js").write_bytes(b"unchanged API")
        entries = [{"path": "website/server/server.js", "sha256": release.digest(b"unchanged API")},
                   {"path": "website/dist/index.html", "sha256": release.digest(b"old index")}]
        (self.old / "release-manifest.json").write_text(json.dumps({
            "source": release.BASE, "patch_sha256": "patch", "entries": entries
        }))
        self.source = "a" * 40
        self.archive = self.root / "frontend.tar.gz"
        self.manifest = self.root / "frontend.json"

    def make_package(self, extra=None):
        files = {"website/dist/index.html": b"new index",
                 "website/dist/assets/index.js": b"new javascript"}
        if extra:
            files.update(extra)
        with tarfile.open(self.archive, "w:gz") as tar:
            for name, data in files.items():
                item = tarfile.TarInfo(name)
                item.size = len(data)
                tar.addfile(item, io.BytesIO(data))
        digest = release.digest(self.archive.read_bytes())
        self.manifest.write_text(json.dumps({
            "base": release.BASE, "source": self.source, "patch_sha256": "patch",
            "archive_sha256": digest,
            "entries": [{"path": p, "sha256": release.digest(b)} for p, b in files.items()]
        }))
        return digest

    def test_stage_preserves_api_and_previous_frontend(self):
        digest = self.make_package()
        with patch.object(release, "ROOT", self.root), patch.object(release, "active", return_value=self.old):
            release.stage(self.source, self.archive, self.manifest, digest)
        new = self.root / "releases" / self.source
        self.assertEqual((new / "website/dist/index.html").read_bytes(), b"new index")
        self.assertEqual((self.old / "website/dist/index.html").read_bytes(), b"old index")
        self.assertEqual((new / "website/server/server.js").read_bytes(), b"unchanged API")

    def test_rejects_traversal_and_tampered_archive(self):
        digest = self.make_package({"website/dist/../../server.js": b"bad"})
        with patch.object(release, "ROOT", self.root), patch.object(release, "active", return_value=self.old):
            with self.assertRaises(ValueError):
                release.stage(self.source, self.archive, self.manifest, digest)
        digest = self.make_package()
        with patch.object(release, "ROOT", self.root), patch.object(release, "active", return_value=self.old):
            with self.assertRaises(ValueError):
                release.stage(self.source, self.archive, self.manifest, "0" * 64)


if __name__ == "__main__":
    unittest.main()
