#!/usr/bin/env python3
"""Build a pinned, website-only initial runtime without a Git checkout."""
import argparse
import hashlib
import io
import json
from pathlib import Path, PurePosixPath
import shutil
import subprocess
import tarfile
import tempfile

from deploy.website_release import is_forbidden, require_commit, require_pushed

BASE = "f94b5636ff3431806b91e4966f85d2ecaa38a738"
PATCH = "deploy/website-privacy-bootstrap.patch"
ALLOWED_PATCH = {
    "website/server/analytics.js", "website/server/gameAnalytics.js",
    "website/server/rateLimit.js", "website/server/server.js",
    "website/server/crash-discord.js", "website/server/crash-discord.test.js",
    "website/server/health.js", "website/src/components/Layout.jsx",
    "website/package-lock.json",
}


def runtime_forbidden(relative):
    # The source packager excludes dist; this runtime package requires it.
    checked = ("website/public/" + relative.removeprefix("website/dist/")
               if relative.startswith("website/dist/") else relative)
    return is_forbidden(checked)


def git(repo, *args):
    return subprocess.check_output(["git", *args], cwd=repo)


def extract_source(repo, root):
    data = git(repo, "-c", "core.autocrlf=false", "archive", "--format=tar", BASE, "website")
    with tarfile.open(fileobj=io.BytesIO(data)) as archive:
        for member in archive:
            if member.isdir():
                continue
            if not member.isfile() or not member.name.startswith("website/") or is_forbidden(member.name):
                raise ValueError("unsafe source archive entry")
            path = root / member.name
            if not path.resolve().is_relative_to(root.resolve()):
                raise ValueError("unsafe source path")
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(archive.extractfile(member).read())


def build(repo, source, branch, out):
    source = require_commit(repo, source)
    require_pushed(repo, source, branch, fetch=True)
    patch = git(repo, "show", f"{source}:{PATCH}")
    patch_paths = {line.removeprefix("diff --git a/").split(" b/", 1)[0] for line in patch.decode().splitlines()
                   if line.startswith("diff --git a/")}
    if patch_paths != ALLOWED_PATCH:
        raise ValueError("unexpected patch paths")
    with tempfile.TemporaryDirectory(prefix="mimita-website-build-") as temp:
        root = Path(temp)
        extract_source(repo, root)
        subprocess.run(["git", "apply", "--check", "-"], input=patch, cwd=root, check=True)
        subprocess.run(["git", "apply", "-"], input=patch, cwd=root, check=True)
        npm = shutil.which("npm")
        if not npm:
            raise RuntimeError("npm unavailable")
        website = root / "website"
        for command in ([npm, "ci", "--no-audit", "--no-fund"],
                        ["node", "--test", "server/crash-discord.test.js"],
                        [npm, "run", "build"]):
            subprocess.run(command, cwd=website, check=True)
        out.mkdir(parents=True, exist_ok=True)
        archive_path = out / f"website-bootstrap-{source[:12]}.tar.gz"
        entries = []
        with tarfile.open(archive_path, "w:gz") as archive:
            files = [website / "package.json", website / "package-lock.json"]
            files += list((website / "server").rglob("*"))
            files += list((website / "dist").rglob("*"))
            files += list((website / "public").rglob("*"))
            for path in sorted(files):
                relative = path.relative_to(root).as_posix()
                if not path.is_file() or path.is_symlink() or runtime_forbidden(relative):
                    continue
                if "/migrations/" in relative or relative.endswith((".test.js", "/migrate.js")):
                    continue
                if relative.startswith("website/public/avatars/"):
                    continue
                data = path.read_bytes()
                info = tarfile.TarInfo(relative)
                info.size, info.mode = len(data), 0o644
                archive.addfile(info, io.BytesIO(data))
                entries.append({"path": relative, "sha256": hashlib.sha256(data).hexdigest()})
        if "website/dist/index.html" not in {entry["path"] for entry in entries}:
            raise ValueError("built frontend missing")
        manifest = {"base": BASE, "source": source, "patch_sha256": hashlib.sha256(patch).hexdigest(),
                    "archive_sha256": hashlib.sha256(archive_path.read_bytes()).hexdigest(),
                    "entries": entries}
        manifest_path = out / f"website-bootstrap-{source[:12]}.json"
        manifest_path.write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
        print(json.dumps({"archive": str(archive_path), "manifest": str(manifest_path),
                          "entries": len(entries), "sha256": manifest["archive_sha256"]}))


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--source", required=True)
    parser.add_argument("--branch", required=True)
    parser.add_argument("--out", type=Path, default=Path(".dev/website-releases"))
    args = parser.parse_args()
    build(Path.cwd(), args.source, args.branch, args.out)
