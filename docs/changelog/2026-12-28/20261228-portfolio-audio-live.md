# Portfolio audio and live publication

## Decision record

The user requested sound for every video, muted startup, working controls and
a live publication. Inspection found three audio-bearing videos and four
video-only clips. Original audio for the latter was unavailable locally.

A universal unmute button was rejected because it cannot produce sound from
a video-only stream. Shared controls now use the media element's mute state
and identify unavailable audio. Original local audio is needed to finish
the four silent clips. Portfolio Spotify embeds became external links to
avoid fetching music through embedded players.

The original bootstrap only supports the first runtime separation. A guarded
frontend-only release preserves the live API and persistent links, stages a
new release and atomically switches the current symlink. It restores the
previous symlink on failed readiness checks.

## Verification

- Source commit abcc5b3c8dc6b82f95dc0b7c3e7a538b564a5494 was pushed.
- Archive SHA-256 7590a7b4b49a895d27ddc48a3c6ace72b5e5e24f3ccc75bba68c6d9958c4feee.
- Frontend build, focused ESLint and two release tests passed.
- The initial preview exposed an ignored hero video. It was added to Git
  before building the published release.
- Live Edge mobile emulation 390x844 and desktop 1440x900 verified all three
  audio-bearing videos start muted, play while unmuted, mute other videos,
  and mute again. All seven video elements loaded.
- Public portfolio and API readiness returned HTTP 200. Origin and public
  frontend hashes matched. PM2 stayed online. Previous release
  55d63f0618dff8d81013ca958ca2902824127958 remains available.
- Disk free after activation was 5571432448 bytes, above the 5 GiB floor.
- Physical mobile devices and human listening were not tested.

## Exact source changes

The following diff records line numbers and verbatim old and new text.
Binary clips contain no text. Their SHA-256 hashes follow the diff.

```diff
diff --git a/deploy/test_website_frontend_release.py b/deploy/test_website_frontend_release.py
new file mode 100644
index 000000000..65bddd7b0
--- /dev/null
+++ b/deploy/test_website_frontend_release.py
@@ -0,0 +1,70 @@
+import io
+import json
+from pathlib import Path
+import tarfile
+import tempfile
+import unittest
+from unittest.mock import patch
+
+from deploy import website_frontend_release as release
+
+
+class FrontendReleaseTests(unittest.TestCase):
+    def setUp(self):
+        self.temp = tempfile.TemporaryDirectory()
+        self.addCleanup(self.temp.cleanup)
+        self.root = Path(self.temp.name)
+        self.old = self.root / "releases" / release.BASE
+        (self.old / "website/dist").mkdir(parents=True)
+        (self.old / "website/server").mkdir()
+        (self.old / "website/dist/index.html").write_bytes(b"old index")
+        (self.old / "website/server/server.js").write_bytes(b"unchanged API")
+        entries = [{"path": "website/server/server.js", "sha256": release.digest(b"unchanged API")},
+                   {"path": "website/dist/index.html", "sha256": release.digest(b"old index")}]
+        (self.old / "release-manifest.json").write_text(json.dumps({
+            "source": release.BASE, "patch_sha256": "patch", "entries": entries
+        }))
+        self.source = "a" * 40
+        self.archive = self.root / "frontend.tar.gz"
+        self.manifest = self.root / "frontend.json"
+
+    def make_package(self, extra=None):
+        files = {"website/dist/index.html": b"new index",
+                 "website/dist/assets/index.js": b"new javascript"}
+        if extra:
+            files.update(extra)
+        with tarfile.open(self.archive, "w:gz") as tar:
+            for name, data in files.items():
+                item = tarfile.TarInfo(name)
+                item.size = len(data)
+                tar.addfile(item, io.BytesIO(data))
+        digest = release.digest(self.archive.read_bytes())
+        self.manifest.write_text(json.dumps({
+            "base": release.BASE, "source": self.source, "patch_sha256": "patch",
+            "archive_sha256": digest,
+            "entries": [{"path": p, "sha256": release.digest(b)} for p, b in files.items()]
+        }))
+        return digest
+
+    def test_stage_preserves_api_and_previous_frontend(self):
+        digest = self.make_package()
+        with patch.object(release, "ROOT", self.root), patch.object(release, "active", return_value=self.old):
+            release.stage(self.source, self.archive, self.manifest, digest)
+        new = self.root / "releases" / self.source
+        self.assertEqual((new / "website/dist/index.html").read_bytes(), b"new index")
+        self.assertEqual((self.old / "website/dist/index.html").read_bytes(), b"old index")
+        self.assertEqual((new / "website/server/server.js").read_bytes(), b"unchanged API")
+
+    def test_rejects_traversal_and_tampered_archive(self):
+        digest = self.make_package({"website/dist/../../server.js": b"bad"})
+        with patch.object(release, "ROOT", self.root), patch.object(release, "active", return_value=self.old):
+            with self.assertRaises(ValueError):
+                release.stage(self.source, self.archive, self.manifest, digest)
+        digest = self.make_package()
+        with patch.object(release, "ROOT", self.root), patch.object(release, "active", return_value=self.old):
+            with self.assertRaises(ValueError):
+                release.stage(self.source, self.archive, self.manifest, "0" * 64)
+
+
+if __name__ == "__main__":
+    unittest.main()
diff --git a/deploy/website_frontend_release.py b/deploy/website_frontend_release.py
new file mode 100644
index 000000000..221289217
--- /dev/null
+++ b/deploy/website_frontend_release.py
@@ -0,0 +1,291 @@
+"""Build and activate the portfolio frontend while preserving the live API.
+
+Build from a pushed commit. Run stage and activate on the website host as root.
+The previous runtime is retained for rollback.
+"""
+
+import argparse
+import hashlib
+import io
+import json
+import os
+from pathlib import Path, PurePosixPath
+import re
+import shutil
+import subprocess
+import tarfile
+import tempfile
+import time
+
+BASE = "55d63f0618dff8d81013ca958ca2902824127958"
+FRONTEND_BASE = "f94b5636ff3431806b91e4966f85d2ecaa38a738"
+ROOT = Path("/root/mimita-site-live")
+FLOOR = 5 * 1024**3
+PATCH = "deploy/website-privacy-bootstrap.patch"
+PORTFOLIO_FILES = (
+    "website/src/pages/Portfolio.jsx",
+    "website/src/styles/portfolio.css",
+    "website/src/data/portfolio-motion.js",
+    "website/src/assets/backroomswall.png",
+)
+
+
+def run(args, **kwargs):
+    return subprocess.check_output(args, **kwargs)
+
+
+def digest(data):
+    return hashlib.sha256(data).hexdigest()
+
+
+def sha(value):
+    if not re.fullmatch(r"[0-9a-f]{40}", value or ""):
+        raise ValueError("invalid commit")
+    return value
+
+
+def frontend_path(name):
+    p = PurePosixPath(name)
+    return (not p.is_absolute() and ".." not in p.parts
+            and name.startswith("website/dist/") and len(p.parts) > 2)
+
+
+def build(source, branch, out):
+    source = sha(source)
+    from deploy.website_release import require_pushed
+    require_pushed(Path.cwd(), source, branch, fetch=True)
+
+    def git(*args):
+        return run(["git", *args])
+
+    changed = git("diff", "--name-only", BASE, source, "--", "website").decode().splitlines()
+    allowed = ("website/src/", "website/public/", "website/scripts/")
+    if not changed or any(not (p.startswith(allowed) or p == "website/.gitignore") for p in changed):
+        raise ValueError("website changes must be frontend-only")
+    patch = git("show", f"{BASE}:{PATCH}")
+    patch_hash = digest(patch)
+    with tempfile.TemporaryDirectory(prefix="mimita-portfolio-release-") as temporary:
+        root = Path(temporary)
+        archive = git("archive", "--format=tar", FRONTEND_BASE, "website")
+        with tarfile.open(fileobj=io.BytesIO(archive)) as tar:
+            for item in tar:
+                if item.isdir():
+                    continue
+                if not item.isfile() or not item.name.startswith("website/") or ".." in PurePosixPath(item.name).parts:
+                    raise ValueError("unsafe source archive")
+                dest = root / item.name
+                dest.parent.mkdir(parents=True, exist_ok=True)
+                dest.write_bytes(tar.extractfile(item).read())
+        # Preserve the live bootstrap's frontend privacy change.
+        subprocess.run(["git", "apply", "--include=website/src/components/Layout.jsx", "-"],
+                       input=patch, cwd=root, check=True)
+        tree = git("ls-tree", "-r", "--name-only", source, "--",
+                   *PORTFOLIO_FILES, "website/src/assets/portfolio-clips", "website/public").decode().splitlines()
+        files = [p for p in tree if p in PORTFOLIO_FILES
+                 or p.startswith("website/src/assets/portfolio-clips/")
+                 or p.startswith("website/public/portfolio-")]
+        if not set(PORTFOLIO_FILES).issubset(files):
+            raise ValueError("missing portfolio source")
+        for name in files:
+            dest = root / name
+            dest.parent.mkdir(parents=True, exist_ok=True)
+            dest.write_bytes(git("show", f"{source}:{name}"))
+        main = root / "website/src/main.jsx"
+        text = main.read_text(encoding="utf-8")
+        anchor = 'import Home from "./pages/Home"'
+        route = '<Route path="/jorj1357" element={<Jorj />} />'
+        if text.count(anchor) != 1 or text.count(route) != 1:
+            raise ValueError("unexpected live route source")
+        text = text.replace(anchor, 'import Portfolio from "./pages/Portfolio"\n' + anchor)
+        text = text.replace(route, route + '\n        <Route path="/jorj1357/portfolio" element={<Portfolio />} />')
+        main.write_text(text, encoding="utf-8")
+        artist = root / "website/src/pages/Socials-jorj.jsx"
+        text = artist.read_text(encoding="utf-8")
+        anchor = '<div className="socialsLinks">'
+        if text.count(anchor) != 1:
+            raise ValueError("unexpected artist page")
+        text = text.replace(anchor, anchor + '\n          <a className="socialLink" href="/jorj1357/portfolio">Portfolio ↗</a>')
+        artist.write_text(text, encoding="utf-8")
+        npm = shutil.which("npm")
+        if not npm:
+            raise RuntimeError("npm unavailable")
+        website = root / "website"
+        subprocess.run([npm, "ci", "--no-audit", "--no-fund"], cwd=website, check=True)
+        subprocess.run([npm, "run", "build"], cwd=website, check=True)
+        dist = website / "dist"
+        out.mkdir(parents=True, exist_ok=True)
+        archive_path = out / f"portfolio-frontend-{source}.tar.gz"
+        entries = []
+        with tarfile.open(archive_path, "w:gz") as tar:
+            for path in sorted(dist.rglob("*")):
+                if not path.is_file():
+                    continue
+                name = "website/dist/" + path.relative_to(dist).as_posix()
+                data = path.read_bytes()
+                info = tarfile.TarInfo(name)
+                info.size, info.mode = len(data), 0o644
+                tar.addfile(info, io.BytesIO(data))
+                entries.append({"path": name, "sha256": digest(data)})
+        manifest = {"base": BASE, "source": source, "patch_sha256": patch_hash,
+                    "archive_sha256": digest(archive_path.read_bytes()), "entries": entries}
+        manifest_path = out / f"portfolio-frontend-{source}.json"
+        manifest_path.write_text(json.dumps(manifest, indent=2), encoding="utf-8")
+        print(json.dumps({"archive": str(archive_path), "manifest": str(manifest_path),
+                          "sha256": manifest["archive_sha256"], "entries": len(entries)}))
+
+
+def active():
+    current = ROOT / "current"
+    if not current.is_symlink():
+        raise ValueError("current is not a symlink")
+    release = current.resolve()
+    if release.parent != (ROOT / "releases").resolve():
+        raise ValueError("current outside releases")
+    return release
+
+
+def check_entries(release, entries):
+    for entry in entries:
+        name = entry["path"]
+        p = release / name
+        if (PurePosixPath(name).is_absolute() or ".." in PurePosixPath(name).parts
+                or p.is_symlink() or not p.is_file() or digest(p.read_bytes()) != entry["sha256"]):
+            raise ValueError("runtime entry mismatch: " + name)
+
+
+def stage(source, archive, manifest, expected):
+    source = sha(source)
+    old = active()
+    if old.name != BASE or source == BASE:
+        raise ValueError("unexpected active release")
+    m = json.loads(manifest.read_text(encoding="utf-8"))
+    prior = json.loads((old / "release-manifest.json").read_text())
+    if (m["base"] != BASE or m["source"] != source or m["archive_sha256"] != expected
+            or m["patch_sha256"] != prior["patch_sha256"]
+            or digest(archive.read_bytes()) != expected):
+        raise ValueError("release identity mismatch")
+    entries = {e["path"]: e["sha256"] for e in m["entries"]}
+    if len(entries) != len(m["entries"]) or not all(frontend_path(p) for p in entries):
+        raise ValueError("invalid frontend manifest")
+    if "website/dist/index.html" not in entries or not any(p.endswith(".js") for p in entries):
+        raise ValueError("missing frontend")
+    inherited = [e for e in prior["entries"] if not e["path"].startswith("website/dist/")]
+    check_entries(old, inherited)
+    if shutil.disk_usage(ROOT).free < FLOOR + sum(i.stat().st_size for i in [archive, manifest]) + 64 * 1024**2:
+        raise ValueError("disk headroom")
+    dest = ROOT / "releases" / source
+    if dest.exists() or dest.is_symlink():
+        raise ValueError("release already exists")
+    with tarfile.open(archive) as tar:
+        members = {}
+        for item in tar:
+            if not item.isfile() or item.name not in entries or item.name in members:
+                raise ValueError("invalid archive member")
+            data = tar.extractfile(item).read()
+            if digest(data) != entries[item.name]:
+                raise ValueError("archive entry mismatch")
+            members[item.name] = data
+        if members.keys() != entries.keys():
+            raise ValueError("missing archive entries")
+    def ignore(directory, names):
+        if Path(directory) == old:
+            return ["release-manifest.json"]
+        if Path(directory) == old / "website":
+            return ["dist"]
+        return []
+    # Files in the inherited runtime are immutable. Never write through a link.
+    shutil.copytree(old, dest, symlinks=True, copy_function=os.link, ignore=ignore)
+    for name, data in members.items():
+        path = dest / name
+        path.parent.mkdir(parents=True, exist_ok=True)
+        with path.open("xb") as stream:
+            stream.write(data)
+        path.chmod(0o644)
+    combined = {**m, "entries": inherited + m["entries"], "frontend_only": True}
+    fd = os.open(dest / "release-manifest.json", os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600)
+    with os.fdopen(fd, "w") as stream:
+        json.dump(combined, stream, indent=2)
+    check_entries(dest, combined["entries"])
+    if shutil.disk_usage(ROOT).free < FLOOR:
+        raise ValueError("disk floor")
+    print("staged", source)
+
+
+def switch(target):
+    temporary = ROOT / ".current-next"
+    if temporary.exists() or temporary.is_symlink():
+        raise ValueError("temporary symlink exists")
+    temporary.symlink_to(target, target_is_directory=True)
+    os.replace(temporary, ROOT / "current")
+
+
+def verify_live(release):
+    index = (release / "website/dist/index.html").read_bytes()
+    match = re.search(rb'src="(/assets/[^"]+\.js)"', index)
+    if not match:
+        raise ValueError("index script missing")
+    asset = match.group(1).decode()
+    js = (release / "website/dist" / asset.lstrip("/")).read_bytes()
+    for _ in range(15):
+        try:
+            origin = run(["curl", "-fsS", "--resolve", "mimita.fun:443:127.0.0.1",
+                          "https://mimita.fun/?release=" + release.name], timeout=10)
+            public = run(["curl", "-fsS", "https://mimita.fun/jorj1357/portfolio?release=" + release.name],
+                         timeout=15)
+            public_js = run(["curl", "-fsS", "https://mimita.fun" + asset], timeout=15)
+            ready = run(["curl", "-fsS", "http://127.0.0.1:3002/api/health/ready"], timeout=10)
+            if digest(origin) == digest(index) == digest(public) and digest(public_js) == digest(js) and ready:
+                return
+        except (subprocess.CalledProcessError, subprocess.TimeoutExpired):
+            pass
+        time.sleep(1)
+    raise RuntimeError("origin, public frontend or API readiness failed")
+
+
+def activate(source):
+    source = sha(source)
+    old = active()
+    if old.name != BASE:
+        raise ValueError("active release changed")
+    new = ROOT / "releases" / source
+    m = json.loads((new / "release-manifest.json").read_text())
+    if m.get("source") != source or m.get("base") != BASE or not m.get("frontend_only"):
+        raise ValueError("unexpected staged release")
+    check_entries(new, m["entries"])
+    if shutil.disk_usage(ROOT).free < FLOOR:
+        raise ValueError("disk floor")
+    subprocess.run(["nginx", "-t"], check=True)
+    switch(new)
+    try:
+        verify_live(new)
+    except Exception:
+        switch(old)
+        verify_live(old)
+        raise
+    print("activated", source, "previous", old.name)
+
+
+if __name__ == "__main__":
+    parser = argparse.ArgumentParser()
+    sub = parser.add_subparsers(dest="action", required=True)
+    b = sub.add_parser("build")
+    b.add_argument("--source", required=True)
+    b.add_argument("--branch", required=True)
+    b.add_argument("--out", type=Path, default=Path(".dev/website-releases"))
+    s = sub.add_parser("stage")
+    s.add_argument("--source", required=True)
+    s.add_argument("--archive", type=Path, required=True)
+    s.add_argument("--manifest", type=Path, required=True)
+    s.add_argument("--digest", required=True)
+    a = sub.add_parser("activate")
+    a.add_argument("--source", required=True)
+    args = parser.parse_args()
+    if args.action == "build":
+        build(args.source, args.branch, args.out)
+    else:
+        if not hasattr(os, "geteuid") or os.geteuid() != 0:
+            raise SystemExit("root required")
+        if args.action == "stage":
+            stage(args.source, args.archive, args.manifest, args.digest)
+        else:
+            activate(args.source)
diff --git a/website/.gitignore b/website/.gitignore
index b18856311..ee3ee9c84 100644
--- a/website/.gitignore
+++ b/website/.gitignore
@@ -13,0 +14,5 @@ deploy.tar
+
+!src/assets/portfolio-clips/jorj1357.mp4
+!src/assets/portfolio-clips/3cage.mp4
+!src/assets/portfolio-clips/roblox.mp4
+!public/portfolio-dust2-lucki.mp4
diff --git a/website/scripts/prepare-portfolio-clip.bat b/website/scripts/prepare-portfolio-clip.bat
new file mode 100644
index 000000000..3e49b6695
--- /dev/null
+++ b/website/scripts/prepare-portfolio-clip.bat
@@ -0,0 +1,9 @@
+@echo off
+if "%~1"=="" (
+  echo Drag a local video file onto this .bat file to prepare a portfolio clip.
+  pause
+  exit /b 1
+)
+python "%~dp0prepare-portfolio-clip.py" "%~1"
+echo.
+pause
diff --git a/website/scripts/prepare-portfolio-clip.py b/website/scripts/prepare-portfolio-clip.py
new file mode 100644
index 000000000..66cd89c55
--- /dev/null
+++ b/website/scripts/prepare-portfolio-clip.py
@@ -0,0 +1,90 @@
+"""Prepare a square portfolio clip from a local video you are authorized to use.
+
+Example
+    python website/scripts/prepare-portfolio-clip.py "recording.mp4" jorj1357 --start 12 --duration 20
+"""
+
+import argparse
+from collections import Counter
+from pathlib import Path
+import re
+import shutil
+import subprocess
+import sys
+
+
+ASSETS = Path(__file__).resolve().parents[1] / "src" / "assets" / "portfolio-clips"
+
+
+def detect_borders(ffmpeg, source, start, duration):
+    """Crop only substantial black borders consistently seen in the sample."""
+    command = [
+        ffmpeg, "-hide_banner", "-ss", str(start), "-i", str(source),
+        "-t", str(min(duration, 5)), "-vf", "cropdetect=24:2:0",
+        "-an", "-f", "null", "-",
+    ]
+    result = subprocess.run(command, capture_output=True, text=True, errors="replace", check=True)
+    matches = re.findall(r"crop=(\d+):(\d+):(\d+):(\d+)", result.stderr)
+    if not matches:
+        return None
+    (width, height, x, y), count = Counter(matches).most_common(1)[0]
+    if count < len(matches) * 0.8:
+        return None
+    width, height, x, y = map(int, (width, height, x, y))
+    if x > width * 0.03 or y > height * 0.03:
+        return f"crop={width}:{height}:{x}:{y}"
+    return None
+
+
+def main():
+    parser = argparse.ArgumentParser(description=__doc__)
+    parser.add_argument("source", type=Path, help="Local video file")
+    projects = ["jorj1357", "3cage", "roblox"]
+    parser.add_argument("project", nargs="?", choices=projects)
+    parser.add_argument("--start", type=float, help="Start time in seconds")
+    parser.add_argument("--duration", type=float, default=20, help="Clip length in seconds")
+    parser.add_argument("--output", type=Path, help="Override the portfolio asset path")
+    parser.add_argument("--replace", action="store_true", help="Replace an existing output")
+    args = parser.parse_args()
+    if args.project is None:
+        print("Choose a project")
+        for index, project in enumerate(projects, 1):
+            print(f"  {index}. {project}")
+        choice = input("Project number: ").strip()
+        if choice not in ("1", "2", "3"):
+            parser.error("Choose 1, 2 or 3")
+        args.project = projects[int(choice) - 1]
+    if args.start is None:
+        args.start = 268 if args.project == "roblox" else 0
+    ffmpeg = shutil.which("ffmpeg")
+    if not ffmpeg:
+        parser.error("FFmpeg must be installed and available on PATH")
+    if not args.source.is_file():
+        parser.error("The source must be an existing local file")
+    if args.start < 0 or args.duration <= 0:
+        parser.error("Start must be nonnegative and duration must be positive")
+    output = args.output or ASSETS / f"{args.project}.mp4"
+    if output.resolve() == args.source.resolve():
+        parser.error("Output must differ from the source")
+    if output.exists() and not args.replace:
+        parser.error("Output already exists. Use --replace to overwrite it")
+    output.parent.mkdir(parents=True, exist_ok=True)
+    try:
+        crop = detect_borders(ffmpeg, args.source, args.start, args.duration)
+        filters = ([crop] if crop else []) + ["scale=720:720", "setsar=1"]
+        subprocess.run([
+            ffmpeg, "-hide_banner", "-loglevel", "error", "-y" if args.replace else "-n",
+            "-ss", str(args.start), "-i", str(args.source), "-t", str(args.duration),
+            "-map", "0:v:0", "-map", "0:a:0?", "-vf", ",".join(filters),
+            "-c:v", "libx264", "-preset", "fast", "-crf", "22", "-pix_fmt", "yuv420p",
+            "-c:a", "aac", "-movflags", "+faststart", str(output),
+        ], check=True)
+    except subprocess.CalledProcessError as error:
+        print(f"FFmpeg failed with exit code {error.returncode}", file=sys.stderr)
+        return 1
+    print(f"Prepared {output}")
+    return 0
+
+
+if __name__ == "__main__":
+    sys.exit(main())
diff --git a/website/src/pages/Portfolio.jsx b/website/src/pages/Portfolio.jsx
index 7645b688d..9d3984c5d 100644
--- a/website/src/pages/Portfolio.jsx
+++ b/website/src/pages/Portfolio.jsx
@@ -3 +2,0 @@ import { Link } from "react-router-dom"
-import SpotifyEmbed from "../components/SpotifyEmbed"
@@ -10,0 +10,5 @@ const DUST2_VIDEO = "/portfolio-dust2-lucki.mp4"
+// Prepared local clips are added automatically by prepare-portfolio-clip.py.
+const preparedClips = import.meta.glob("../assets/portfolio-clips/*.mp4", {
+  eager: true, query: "?url", import: "default"
+})
+
@@ -93 +97 @@ function PortfolioOrnaments({ motionEnabled, mode }) {
-function SilentVideo({ src, poster, label, motionEnabled, controls = false }) {
+function PortfolioVideo({ src, poster, label, motionEnabled, hasAudio = true, className = "portfolio-preview silent-video", children }) {
@@ -96,0 +101,2 @@ function SilentVideo({ src, poster, label, motionEnabled, controls = false }) {
+  const [muted, setMuted] = useState(true)
+
@@ -101 +107 @@ function SilentVideo({ src, poster, label, motionEnabled, controls = false }) {
-      if (inView && motionEnabled && !userPaused.current) {
+      if (inView && !document.hidden && motionEnabled && !userPaused.current) {
@@ -106,0 +113,3 @@ function SilentVideo({ src, poster, label, motionEnabled, controls = false }) {
+    function muteOtherVideo(event) {
+      if (event.detail !== element && !element.muted) element.muted = true
+    }
@@ -112,0 +122 @@ function SilentVideo({ src, poster, label, motionEnabled, controls = false }) {
+    window.addEventListener("portfolio-video-unmute", muteOtherVideo)
@@ -115,0 +126 @@ function SilentVideo({ src, poster, label, motionEnabled, controls = false }) {
+      window.removeEventListener("portfolio-video-unmute", muteOtherVideo)
@@ -119 +130,2 @@ function SilentVideo({ src, poster, label, motionEnabled, controls = false }) {
-  function toggle() {
+
+  function togglePlayback() {
@@ -128,0 +141,18 @@ function SilentVideo({ src, poster, label, motionEnabled, controls = false }) {
+
+  function onVolumeChange() {
+    const element = video.current
+    setMuted(element.muted)
+    if (!element.muted) {
+      window.dispatchEvent(new CustomEvent("portfolio-video-unmute", { detail: element }))
+    }
+  }
+
+  function toggleSound() {
+    const element = video.current
+    if (element.muted && element.volume === 0) {
+      try { element.volume = 1 } catch { /* Some mobile browsers own volume. */ }
+    }
+    element.muted = !element.muted
+    onVolumeChange()
+  }
+
@@ -130,4 +160,17 @@ function SilentVideo({ src, poster, label, motionEnabled, controls = false }) {
-    <figure className="portfolio-preview silent-video">
-      <video ref={video} src={src} poster={poster} controls={controls} playsInline muted loop autoPlay={motionEnabled} preload="metadata"
-        aria-label={label} onPlay={() => setPlaying(true)} onPause={() => setPlaying(false)} />
-      <figcaption>{label} ;; <button type="button" onClick={toggle}>{playing ? "Pause video" : "Play video"}</button></figcaption>
+    <figure className={className}>
+      <video ref={video} src={src} poster={poster} controls playsInline muted={muted}
+        loop autoPlay={motionEnabled} preload="metadata" aria-label={label}
+        onVolumeChange={onVolumeChange} onPlay={() => setPlaying(true)}
+        onPause={() => setPlaying(false)} />
+      <figcaption>
+        {children || label}
+        <span className="portfolio-video-actions">
+          <button type="button" onClick={togglePlayback}>{playing ? "Pause video" : "Play video"}</button>
+          {hasAudio ? (
+            <button type="button" onClick={toggleSound} aria-pressed={!muted}
+              aria-label={`${muted ? "Unmute" : "Mute"} ${label}`}>
+              {muted ? "Unmute sound" : "Mute sound"}
+            </button>
+          ) : <span>Audio unavailable</span>}
+        </span>
+      </figcaption>
@@ -137,0 +181,21 @@ function SilentVideo({ src, poster, label, motionEnabled, controls = false }) {
+function PortfolioClip({ project, videoId, label, motionEnabled, start = 0 }) {
+  const src = preparedClips[`../assets/portfolio-clips/${project}.mp4`]
+  const url = `https://www.youtube.com/watch?v=${videoId}${start ? `&t=${start}s` : ""}`
+  return (
+    <div className="portfolio-clip">
+      {src ? (
+        <PortfolioVideo src={src} label={label} motionEnabled={motionEnabled} hasAudio={false} />
+      ) : (
+        <figure className="portfolio-clip-preview">
+          <a href={url}>
+            <img src={`https://i.ytimg.com/vi/${videoId}/mqdefault.jpg`}
+              alt={`${label} on YouTube`} loading="lazy" />
+          </a>
+          <figcaption><a href={url}>Watch {label} on YouTube ↗</a></figcaption>
+        </figure>
+      )}
+      {src && <p><a href={url}>Original video ↗</a></p>}
+    </div>
+  )
+}
+
@@ -152,2 +216 @@ export default function Portfolio() {
-  const heroVideo = useRef(null)
-  const [mode, setMode] = useState(1)
+  const [mode, setMode] = useState(4)
@@ -162,5 +224,0 @@ export default function Portfolio() {
-  useEffect(() => {
-    const video = heroVideo.current
-    if (motionEnabled) video.play().catch(() => {})
-    else video.pause()
-  }, [motionEnabled])
@@ -182,0 +241 @@ export default function Portfolio() {
+        <div className="portfolio-landing">
@@ -192 +250,0 @@ export default function Portfolio() {
-          <Link to="/jorj1357/history">History ↗</Link>
@@ -198,6 +256,6 @@ export default function Portfolio() {
-        <figure className="portfolio-feature">
-          <video ref={heroVideo} controls autoPlay={motionEnabled} muted loop playsInline preload="metadata"
-            src={DUST2_VIDEO} poster="/portfolio-dust2-lucki-poster.jpg"
-            aria-label="MiMITA Dust2 gameplay" />
-          <figcaption>This is MiMITA footage. It's Team Deathmatch mode, on the map "dust2cyberiav4". Sickest 180 no-look flick at 0:24 btw ;;;;;<a href="https://www.youtube.com/watch?v=YnvTKsPvc7E">Also here's the original video ↗</a></figcaption>
-        </figure>
+        <PortfolioVideo className="portfolio-feature" src={DUST2_VIDEO}
+          poster="/portfolio-dust2-lucki-poster.jpg" label="MiMITA Dust2 gameplay" motionEnabled={motionEnabled}>
+          This is MiMITA footage. It's Team Deathmatch mode, on the map "dust2cyberiav4". Sickest 180 no-look flick at 0:24 btw ;;;;;
+          <a href="https://www.youtube.com/watch?v=YnvTKsPvc7E">Also here's the original video ↗</a>
+        </PortfolioVideo>
+        </div>
@@ -224 +282 @@ export default function Portfolio() {
-              <SilentVideo motionEnabled={motionEnabled} src={GAMEPLAY_VIDEO} controls
+              <PortfolioVideo motionEnabled={motionEnabled} src={GAMEPLAY_VIDEO}
@@ -235 +293 @@ export default function Portfolio() {
-            <SilentVideo motionEnabled={motionEnabled} src="/portfolio-creator-tools.mp4" label="Using creator tools inside MiMITA like a boss" />
+            <PortfolioVideo motionEnabled={motionEnabled} src="/portfolio-creator-tools.mp4" label="Using creator tools inside MiMITA like a boss" />
@@ -238 +296 @@ export default function Portfolio() {
-            <SilentVideo motionEnabled={motionEnabled} src="/portfolio-rocketgpu.mp4" label="RocketGPU physics recreation" />
+            <PortfolioVideo hasAudio={false} motionEnabled={motionEnabled} src="/portfolio-rocketgpu.mp4" label="RocketGPU physics recreation" />
@@ -245,0 +304 @@ export default function Portfolio() {
+            <PortfolioClip project="jorj1357" videoId="ZsiJ1P6rYDw" label="jorj1357 video" motionEnabled={motionEnabled} />
@@ -247,3 +306,3 @@ export default function Portfolio() {
-              <SpotifyEmbed id="1Lcf1wNp5feZOvHIjjIvqq" title="sometimes im inconsistent" />
-              <SpotifyEmbed id="4C4wDfpBE98WeOaNimstF1" title="？？" />
-              <SpotifyEmbed id="2zU4FsPP1Hz5NJv4P4gDXk" title="MiMITA theme v1" />
+              <p><a href="https://open.spotify.com/track/1Lcf1wNp5feZOvHIjjIvqq">sometimes im inconsistent on Spotify ↗</a></p>
+              <p><a href="https://open.spotify.com/track/4C4wDfpBE98WeOaNimstF1">？？ on Spotify ↗</a></p>
+              <p><a href="https://open.spotify.com/track/2zU4FsPP1Hz5NJv4P4gDXk">MiMITA theme v1 on Spotify ↗</a></p>
@@ -256,0 +316 @@ export default function Portfolio() {
+            <PortfolioClip project="3cage" videoId="nage43yLyU8" label="3cage video" motionEnabled={motionEnabled} />
@@ -259,2 +319,2 @@ export default function Portfolio() {
-              <SpotifyEmbed id="2IONszCJQJUJBjQ8fxonLn" title="OY OY OY" />
-              <Link to="/3cage">Artist page ↗</Link>
+              <p><a href="https://open.spotify.com/track/2IONszCJQJUJBjQ8fxonLn">OY OY OY on Spotify ↗</a></p>
+              <a href="https://www.youtube.com/watch?v=nage43yLyU8">3cage video ↗</a>
@@ -265,0 +326 @@ export default function Portfolio() {
+            <PortfolioClip project="roblox" videoId="q0Uo8iWzxzU" label="Roblox games video" motionEnabled={motionEnabled} start={268} />
@@ -276 +336,0 @@ export default function Portfolio() {
-          <p><Link to="/jorj1357/history" onClick={() => window.scrollTo(0, 0)}>Explore the history and evidence →</Link></p>
diff --git a/website/src/styles/portfolio.css b/website/src/styles/portfolio.css
index 09509db65..da0be0d83 100644
--- a/website/src/styles/portfolio.css
+++ b/website/src/styles/portfolio.css
@@ -92 +92 @@
-.portfolioPage video, .portfolioPage .video-placeholder { display: block; width: 100%; aspect-ratio: 1; object-fit: contain; background: #000; }
+.portfolioPage video, .portfolioPage .video-placeholder { display: block; width: 100%; aspect-ratio: 1; object-fit: fill; background: #000; }
@@ -231 +231 @@
-  padding: 10px clamp(12px, 4vw, 60px) 50px;
+  padding: 10px clamp(12px, 4vw, 60px) 12px;
@@ -259,2 +259,2 @@
-  display: block; width: 100%; height: auto; max-height: 65vh;
-  aspect-ratio: 16 / 9; object-fit: contain; background: #080808;
+  display: block; width: 100%; height: auto; max-height: none;
+  aspect-ratio: 1; object-fit: fill; background: #080808;
@@ -290 +290 @@
-.portfolioPage .portfolio-feature video { aspect-ratio: 1; max-height: 55vh; }
+
@@ -372 +372 @@
-.portfolioPage footer.portfolio-header { margin: 24px 0 0; }
+.portfolioPage footer.portfolio-header { margin: 10px 0 0; }
@@ -412 +412 @@
-:is(.portfolio-mode-3, .portfolio-mode-4) .silent-video { padding: 6px; }
+:is(.portfolio-mode-3, .portfolio-mode-4) .silent-video { padding: 0; }
@@ -461,0 +462,34 @@
+
+/* R-PORTFOLIO-CLIPS-06. Keep the opening compact and media square. */
+.portfolio-landing { display: flow-root; }
+.portfolioPage .portfolio-clip-preview {
+  width: 100%;
+  max-width: 720px;
+  margin: 12px 0;
+}
+.portfolio-clip-preview a { display: block; }
+.portfolio-clip-preview img {
+  display: block;
+  width: 100%;
+  aspect-ratio: 1;
+  object-fit: fill;
+}
+.portfolio-clip-preview figcaption a { display: inline; }
+
+/* R-PORTFOLIO-AUDIO-07. Controls share the video's actual mute state. */
+.portfolio-video-actions {
+  display: flex;
+  flex-wrap: wrap;
+  align-items: center;
+  gap: 8px 14px;
+  margin-top: 6px;
+}
+.portfolioPage .portfolio-video-actions button {
+  color: var(--link-color);
+  background: none;
+  border: 0;
+  padding: 2px 0;
+  font: inherit;
+  text-decoration: underline;
+  cursor: pointer;
+}

```

- `website/public/portfolio-dust2-lucki.mp4` added as binary, SHA-256 `e873eee6d8b87730560b72027b5ea4521134dc3009b88ea3ff1379a36b2c1282`.

- `website/src/assets/portfolio-clips/jorj1357.mp4` added as binary, SHA-256 `5000804aeb3cfc054168d6672125acd83e518beb725976d6c619d39e1836443c`.

- `website/src/assets/portfolio-clips/3cage.mp4` added as binary, SHA-256 `4d54a7ae9804432f38eac6bca85bafb388b623ed1dd9a762329f61193357bd7f`.

- `website/src/assets/portfolio-clips/roblox.mp4` added as binary, SHA-256 `4f624348f1e1c4442c5fd5c5f372d129acce5a298d855caabf1d001dfa3ed3d5`.

## Documentation changes

```diff
diff --git a/docs/operations/website-agent-deployment.md b/docs/operations/website-agent-deployment.md
index fd04eb5a1..e43c1b86d 100644
--- a/docs/operations/website-agent-deployment.md
+++ b/docs/operations/website-agent-deployment.md
@@ -229,0 +230,20 @@ expected emails.
+
+## Portfolio frontend release
+
+The portfolio release used `python -m deploy.website_frontend_release build
+--source <pushed-sha> --branch <branch>`. Its pinned baseline preserves the
+live API and reconstructs the bootstrap frontend with the portfolio files.
+Transfer the verified archive, manifest and exact committed helper into a
+root-only incoming directory. Run the helper's `stage` and `activate`
+actions with the source SHA and the archive digest. Activation checks the
+origin, public frontend and API readiness and restores the prior symlink on
+failure. The prior release remains available for rollback.
+
+Release `abcc5b3c8dc6b82f95dc0b7c3e7a538b564a5494` is active. The frontend
+archive SHA-256 is
+`7590a7b4b49a895d27ddc48a3c6ace72b5e5e24f3ccc75bba68c6d9958c4feee`.
+The previous release was `55d63f0618dff8d81013ca958ca2902824127958`.
+The public portfolio and readiness endpoint returned 200. Edge mobile
+emulation at 390x844 and desktop at 1440x900 verified muted startup,
+unmute/playback, exclusive audio and mute for all three audio-bearing clips.
+Four clips still need original audio sources.
diff --git a/docs/specs/website/portfolio-and-local-development.md b/docs/specs/website/portfolio-and-local-development.md
index cb4870bf5..158d8b5cd 100644
--- a/docs/specs/website/portfolio-and-local-development.md
+++ b/docs/specs/website/portfolio-and-local-development.md
@@ -289,0 +290,8 @@ Evidence contract
+
+### 2026-12-28 playback verification
+
+Release `abcc5b3c8dc6b82f95dc0b7c3e7a538b564a5494` is live at
+`/jorj1357/portfolio`. Edge at 390x844 and 1440x900 verified that the
+three audio-bearing clips start muted, play after unmuting and mute each
+other. RocketGPU, jorj1357, 3cage and Roblox still require original audio
+files. Their controls show Audio unavailable.
diff --git a/docs/specs/website/website-runtime-separation.md b/docs/specs/website/website-runtime-separation.md
index 05e4c1c4b..f34481167 100644
--- a/docs/specs/website/website-runtime-separation.md
+++ b/docs/specs/website/website-runtime-separation.md
@@ -71,0 +72,7 @@ Retain the previous release for rollback and enforce the 5 GiB disk floor.
+
+### 2026-12-28 verification
+
+Portfolio release `abcc5b3c8dc6b82f95dc0b7c3e7a538b564a5494` activated
+successfully from `55d63f0618dff8d81013ca958ca2902824127958`. The origin and
+public index matched the packaged frontend, API readiness passed, and the
+previous release remains intact. No API restart or database change occurred.

```
