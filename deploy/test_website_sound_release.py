import io
import json
import os
from pathlib import Path
import tarfile
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import patch

from deploy import website_sound_release as release


class ReuseTests(unittest.TestCase):
    def test_stage_links_verified_unchanged_files_within_disk_floor(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            old = root / "releases" / release.BASE
            dist = old / "website/dist"
            dist.mkdir(parents=True)
            media = b"unchanged video" * 10000
            (dist / "video.mp4").write_bytes(media)
            entries = [
                {"path": "website/dist/video.mp4", "sha256": release.digest(media)},
                {"path": "website/dist/index.html", "sha256": release.digest(b"index")},
                {"path": "website/dist/app.js", "sha256": release.digest(b"app")},
            ]
            (old / "release-manifest.json").write_text(json.dumps({
                "patch_sha256": "patch", "entries": entries[:1]
            }))
            archive = root / "frontend.tar.gz"
            with tarfile.open(archive, "w:gz") as tar:
                for entry, data in zip(entries, (media, b"index", b"app")):
                    item = tarfile.TarInfo(entry["path"])
                    item.size = len(data)
                    tar.addfile(item, io.BytesIO(data))
            source = "a" * 40
            manifest = root / "manifest.json"
            manifest.write_text(json.dumps({
                "base": release.BASE, "source": source, "patch_sha256": "patch",
                "archive_sha256": release.digest(archive.read_bytes()), "entries": entries,
            }))
            free = SimpleNamespace(free=release.FLOOR + 16 * 1024**2 + 1024)
            with patch.object(release, "ROOT", root), patch.object(release, "active", return_value=old), \
                    patch.object(release.shutil, "disk_usage", return_value=free):
                release.stage(source, archive, manifest, release.digest(archive.read_bytes()))
            new = root / "releases" / source / "website/dist"
            self.assertTrue(os.path.samefile(dist / "video.mp4", new / "video.mp4"))
            self.assertEqual((new / "app.js").read_bytes(), b"app")


if __name__ == "__main__":
    unittest.main()
