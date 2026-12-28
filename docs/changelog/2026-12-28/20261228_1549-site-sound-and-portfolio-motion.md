# Site sound and portfolio motion

## Decision record

The user requested a global sound switch, 10% video volume and immediate
Mode 4 background motion. The supplied RocketGPU source contained AAC audio.
The three named downloads had video streams only.

Independent mute controls alone would allow site audio after a global mute.
Replacing silent clips with the same files cannot restore their audio.
Use one site permission for media and synthesized sound, preserve supplied
audio, and bound Mode 4 fall durations. Check that off silences active media
and artwork transforms change during the first visit.
See the Decision log in [the portfolio specification](../../specs/website/portfolio-and-local-development.md).

## Verification

- Source 75b7aef5fce0f5da06f3b810f9be626d87133944 was pushed and activated.
- Frontend archive SHA-256 da2883f62603a4d800c5d2557a6e6d2c5047c0057521be21c3c97e359fd10c2d.
- RocketGPU has 15 seconds of square H.264 video and AAC audio from the
  provided David Smith file. Audio measured -17.6 dB mean and -5.7 dB peak
  before browser volume scaling.
- Frontend build, focused ESLint, two sound/motion tests and two release tests passed.
  The full website suite failed in unrelated database and payment tests.
- Origin and public index, frontend asset hashes and API readiness passed.
  The prior release remains available. Disk free was 5470363648 bytes.
- Browser checks observed global on/off changing video mute state, RocketGPU
  playback and a running falling animation. A narrow viewport was checked.
  Physical devices and audible listening were not verified. Browser volume
  support can vary by device.
- The three video-only downloads were preserved. Audio-bearing originals
  remain needed.

## Exact source changes

The diff records line numbers and verbatim before/after text. New files have
no prior text. The binary clip has no text lines.

```diff
diff --git a/deploy/website_sound_release.py b/deploy/website_sound_release.py
new file mode 100644
index 000000000..3dfe40290
--- /dev/null
+++ b/deploy/website_sound_release.py
@@ -0,0 +1,302 @@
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
+BASE = "abcc5b3c8dc6b82f95dc0b7c3e7a538b564a5494"
+FRONTEND_BASE = "f94b5636ff3431806b91e4966f85d2ecaa38a738"
+ROOT = Path("/root/mimita-site-live")
+FLOOR = 5 * 1024**3
+PATCH = "deploy/website-privacy-bootstrap.patch"
+PORTFOLIO_FILES = (
+    "website/src/pages/Portfolio.jsx",
+    "website/src/styles/portfolio.css",
+    "website/src/data/portfolio-motion.js",
+    "website/src/assets/backroomswall.png",
+    "website/src/audio/site-sound.js",
+    "website/src/audio/useSiteSound.js",
+    "website/src/components/SiteSound.jsx",
+    "website/src/components/dream/Audio.jsx",
+    "website/src/pages/AimTestV1.jsx",
+    "website/src/pages/ChiliRace.jsx",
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
+        text = 'import SiteSound from "./components/SiteSound"\n' + text
+        router = '    <BrowserRouter>'
+        if text.count(router) != 1:
+            raise ValueError("unexpected live router")
+        text = text.replace(router, router + '\n      <SiteSound />')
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
diff --git a/docs/specs/website/portfolio-and-local-development.md b/docs/specs/website/portfolio-and-local-development.md
index 158d8b5cd..840d7e59f 100644
--- a/docs/specs/website/portfolio-and-local-development.md
+++ b/docs/specs/website/portfolio-and-local-development.md
@@ -297,0 +298,32 @@ files. Their controls show Audio unavailable.
+
+
+## Site sound and initial portfolio motion
+
+### Rule R-WEBSITE-SOUND-01
+
+The site header exposes a Sound on/off control. Sound starts off for a new
+visitor and the choice is retained when storage is available. Off silences
+site-owned media and synthesized audio. On permits playback subject to browser
+policies and the individual video mute control. Videos start at volume 0.10
+where the browser permits programmatic volume. Preserve the audio streams of
+provided clips. A clip without an audio stream remains labeled unavailable.
+
+### Rule R-PORTFOLIO-MOTION-07
+
+Mode 4 opens with falling artwork moving immediately. The motion toggle can
+pause it. Keep the stationary panel artwork from R-PORTFOLIO-ART-04 and bound
+fall durations so the movement is visible during the first visit.
+
+### Evidence and decisions
+
+Good evidence includes a visible Sound control on every route, video volume
+0.10, silent playback when off, and changing ornament positions over a short
+sample in Mode 4. Bad evidence includes audible playback while off, a silent
+clip presented as containing audio, or stationary ornaments while motion is on.
+Browser and device volume restrictions remain a review item.
+
+2026-12-28, user requests for global sound and moving Mode 4 backgrounds.
+Use one site sound owner and the existing portfolio player controls. Keep local
+clips with their supplied audio. Replacing video-only files requires an
+audio-bearing source. Retain the existing motion toggle and bound the fall
+period to make the default movement observable.
diff --git a/docs/specs/website/website-runtime-separation.md b/docs/specs/website/website-runtime-separation.md
index f34481167..72665f284 100644
--- a/docs/specs/website/website-runtime-separation.md
+++ b/docs/specs/website/website-runtime-separation.md
@@ -78,0 +79,8 @@ previous release remains intact. No API restart or database change occurred.
+
+
+### 2026-12-28 site sound release decision
+
+Preserve the currently active portfolio frontend and API while overlaying the
+site sound owner and its audio consumers. Build from an exact pushed commit,
+verify the new frontend and retain the previous release for rollback. This
+avoids activating unrelated frontend or API changes in the shared checkout.
diff --git a/website/public/portfolio-rocketgpu.mp4 b/website/public/portfolio-rocketgpu.mp4
index 0578727a4..aadc2c3a8 100644
Binary files a/website/public/portfolio-rocketgpu.mp4 and b/website/public/portfolio-rocketgpu.mp4 differ
diff --git a/website/src/audio/site-sound.js b/website/src/audio/site-sound.js
new file mode 100644
index 000000000..0f44a8b39
--- /dev/null
+++ b/website/src/audio/site-sound.js
@@ -0,0 +1,76 @@
+// R-WEBSITE-SOUND-01. The single permission for site-owned sound.
+const key = "mimita-site-sound"
+const listeners = new Set()
+const media = new Set()
+const activeAudio = new Set()
+let enabled = false
+try { enabled = localStorage.getItem(key) === "on" } catch { /* Storage is optional. */ }
+
+export const getSiteSound = () => enabled
+export function subscribeSiteSound(listener) {
+  listeners.add(listener)
+  return () => listeners.delete(listener)
+}
+
+function applyPermission(element) {
+  element.muted = !enabled
+}
+
+export function setSiteSound(value) {
+  if (enabled === value) return
+  enabled = value
+  try { localStorage.setItem(key, value ? "on" : "off") } catch { /* Storage is optional. */ }
+  for (const element of media) applyPermission(element)
+  for (const element of activeAudio) applyPermission(element)
+  for (const listener of listeners) listener()
+}
+
+export function createSiteAudio(src) {
+  const element = new Audio(src)
+  applyPermission(element)
+  element.addEventListener("play", () => {
+    activeAudio.add(element)
+    applyPermission(element)
+  })
+  for (const event of ["pause", "ended", "error"]) {
+    element.addEventListener(event, () => activeAudio.delete(element))
+  }
+  return element
+}
+
+export function observeSiteMedia() {
+  function visit(root, add) {
+    if (root.nodeType !== 1) return
+    const elements = [...(root.matches("video, audio") ? [root] : []),
+      ...root.querySelectorAll("video, audio")]
+    for (const element of elements) {
+      // Portfolio players handle their individual mute state through the same permission.
+      if (element.hasAttribute("data-site-sound-managed")) continue
+      if (add && !media.has(element)) {
+        media.add(element)
+        try { element.volume = 0.1 } catch { /* Some mobile browsers own volume. */ }
+        applyPermission(element)
+      } else if (!add) media.delete(element)
+    }
+  }
+  visit(document.documentElement, true)
+  const observer = new MutationObserver(records => {
+    for (const record of records) {
+      for (const node of record.removedNodes) visit(node, false)
+      for (const node of record.addedNodes) visit(node, true)
+    }
+  })
+  observer.observe(document.documentElement, { childList: true, subtree: true })
+  function guard(event) {
+    const element = event.target
+    if (media.has(element) && !enabled && !element.muted) element.muted = true
+  }
+  document.addEventListener("volumechange", guard, true)
+  document.addEventListener("play", guard, true)
+  return () => {
+    observer.disconnect()
+    document.removeEventListener("volumechange", guard, true)
+    document.removeEventListener("play", guard, true)
+    media.clear()
+  }
+}
diff --git a/website/src/audio/useSiteSound.js b/website/src/audio/useSiteSound.js
new file mode 100644
index 000000000..b54d88df5
--- /dev/null
+++ b/website/src/audio/useSiteSound.js
@@ -0,0 +1,6 @@
+import { useSyncExternalStore } from "react"
+import { getSiteSound, subscribeSiteSound } from "./site-sound"
+
+export function useSiteSound() {
+  return useSyncExternalStore(subscribeSiteSound, getSiteSound, () => false)
+}
diff --git a/website/src/components/SiteSound.jsx b/website/src/components/SiteSound.jsx
new file mode 100644
index 000000000..187b6a20b
--- /dev/null
+++ b/website/src/components/SiteSound.jsx
@@ -0,0 +1,18 @@
+import { useEffect } from "react"
+import { getSiteSound, observeSiteMedia, setSiteSound } from "../audio/site-sound"
+import { useSiteSound } from "../audio/useSiteSound"
+
+export default function SiteSound() {
+  const enabled = useSiteSound()
+  useEffect(() => observeSiteMedia(), [])
+  return (
+    <div style={{ display: "flex", justifyContent: "flex-end", padding: "2px 8px",
+      background: "#171717", position: "relative", zIndex: 10 }}>
+      <button type="button" aria-pressed={enabled} onClick={() => setSiteSound(!getSiteSound())}
+        style={{ font: "inherit", padding: "4px 9px", cursor: "pointer", color: "#fff",
+          background: "#171717", border: "1px solid #aaa", borderRadius: 3 }}>
+        Sound: {enabled ? "on" : "off"}
+      </button>
+    </div>
+  )
+}
diff --git a/website/src/components/dream/Audio.jsx b/website/src/components/dream/Audio.jsx
index d4b60e8f7..749e8e20b 100644
--- a/website/src/components/dream/Audio.jsx
+++ b/website/src/components/dream/Audio.jsx
@@ -0,0 +1 @@
+import { getSiteSound, subscribeSiteSound } from "../../audio/site-sound"
@@ -20 +21 @@ export function useDreamAudio() {
-    master.gain.value = 0.5
+    master.gain.value = getSiteSound() && !mutedRef.current ? 0.5 : 0
@@ -100 +101 @@ export function useDreamAudio() {
-    if (masterRef.current) masterRef.current.gain.value = m ? 0 : 0.5
+    if (masterRef.current) masterRef.current.gain.value = m || !getSiteSound() ? 0 : 0.5
@@ -102,0 +104,4 @@ export function useDreamAudio() {
+  useEffect(() => subscribeSiteSound(() => {
+    if (masterRef.current) masterRef.current.gain.value = getSiteSound() && !mutedRef.current ? 0.5 : 0
+  }), [])
+
diff --git a/website/src/data/portfolio-motion.js b/website/src/data/portfolio-motion.js
index e90c265ed..dd10df186 100644
--- a/website/src/data/portfolio-motion.js
+++ b/website/src/data/portfolio-motion.js
@@ -32 +32 @@ export function makePortfolioOrnaments(count, random = Math.random, mode = 1) {
-  const professional = mode === 3
+  const professional = mode >= 3
@@ -37 +37 @@ export function makePortfolioOrnaments(count, random = Math.random, mode = 1) {
-    const duration = c.fallSeconds / Math.max(speed, 0.01)
+    const duration = mode === 4 ? 35 + random() * 35 : c.fallSeconds / Math.max(speed, 0.01)
diff --git a/website/src/lib/site-sound.test.js b/website/src/lib/site-sound.test.js
new file mode 100644
index 000000000..d9ac85705
--- /dev/null
+++ b/website/src/lib/site-sound.test.js
@@ -0,0 +1,28 @@
+import test from "node:test"
+import assert from "node:assert/strict"
+
+test("site sound starts off and silences active audio", async () => {
+  globalThis.localStorage = { getItem: () => null, setItem: () => {} }
+  globalThis.Audio = class extends EventTarget {
+    muted = false
+  }
+  const sound = await import("../audio/site-sound.js")
+  assert.equal(sound.getSiteSound(), false)
+  const audio = sound.createSiteAudio("test.mp3")
+  assert.equal(audio.muted, true)
+  let changes = 0
+  const unsubscribe = sound.subscribeSiteSound(() => changes++)
+  sound.setSiteSound(true)
+  audio.dispatchEvent(new Event("play"))
+  assert.equal(audio.muted, false)
+  sound.setSiteSound(false)
+  assert.equal(audio.muted, true)
+  assert.equal(changes, 2)
+  unsubscribe()
+})
+
+test("Mode 4 falling artwork moves on a visible timescale", async () => {
+  const { makePortfolioOrnaments } = await import("../data/portfolio-motion.js")
+  const ornaments = makePortfolioOrnaments(30, Math.random, 4)
+  assert.ok(ornaments.every(o => o.duration >= 35 && o.duration <= 70 && o.delay <= 0))
+})
diff --git a/website/src/main.jsx b/website/src/main.jsx
index feb099216..373ffac9a 100644
--- a/website/src/main.jsx
+++ b/website/src/main.jsx
@@ -0,0 +1 @@
+import SiteSound from "./components/SiteSound"
@@ -80,0 +82 @@ ReactDOM.createRoot(
+      <SiteSound />
diff --git a/website/src/pages/AimTestV1.jsx b/website/src/pages/AimTestV1.jsx
index 59fedf5f3..bf449e632 100644
--- a/website/src/pages/AimTestV1.jsx
+++ b/website/src/pages/AimTestV1.jsx
@@ -0,0 +1 @@
+import { createSiteAudio } from "../audio/site-sound"
@@ -109 +110 @@ export default function AimTestV1() {
-    if (!hitAudioRef.current) hitAudioRef.current = new Audio(ASSET_PATHS.hitSound)
+    if (!hitAudioRef.current) hitAudioRef.current = createSiteAudio(ASSET_PATHS.hitSound)
@@ -113 +114 @@ export default function AimTestV1() {
-    if (!missAudioRef.current) missAudioRef.current = new Audio(ASSET_PATHS.missSound)
+    if (!missAudioRef.current) missAudioRef.current = createSiteAudio(ASSET_PATHS.missSound)
@@ -126 +127 @@ export default function AimTestV1() {
-      const audio = new Audio(path)
+      const audio = createSiteAudio(path)
diff --git a/website/src/pages/ChiliRace.jsx b/website/src/pages/ChiliRace.jsx
index 6c535cbc1..186715bac 100644
--- a/website/src/pages/ChiliRace.jsx
+++ b/website/src/pages/ChiliRace.jsx
@@ -0,0 +1 @@
+import { createSiteAudio } from "../audio/site-sound"
@@ -133 +134 @@ export default function ChiliRace() {
-      musicRef.current = new Audio(ASSET_PATHS.music)
+      musicRef.current = createSiteAudio(ASSET_PATHS.music)
@@ -155 +156 @@ export default function ChiliRace() {
-    if (!clickAudioRef.current) clickAudioRef.current = new Audio(ASSET_PATHS.clickSound)
+    if (!clickAudioRef.current) clickAudioRef.current = createSiteAudio(ASSET_PATHS.clickSound)
@@ -159 +160 @@ export default function ChiliRace() {
-    if (!loseAudioRef.current) loseAudioRef.current = new Audio(ASSET_PATHS.loseSound)
+    if (!loseAudioRef.current) loseAudioRef.current = createSiteAudio(ASSET_PATHS.loseSound)
@@ -163 +164 @@ export default function ChiliRace() {
-    if (!countAudioRef.current) countAudioRef.current = new Audio(ASSET_PATHS.countSound)
+    if (!countAudioRef.current) countAudioRef.current = createSiteAudio(ASSET_PATHS.countSound)
@@ -167 +168 @@ export default function ChiliRace() {
-    if (!goAudioRef.current) goAudioRef.current = new Audio(ASSET_PATHS.goSound)
+    if (!goAudioRef.current) goAudioRef.current = createSiteAudio(ASSET_PATHS.goSound)
diff --git a/website/src/pages/Portfolio.jsx b/website/src/pages/Portfolio.jsx
index 9d3984c5d..9efe8269a 100644
--- a/website/src/pages/Portfolio.jsx
+++ b/website/src/pages/Portfolio.jsx
@@ -0,0 +1,2 @@
+import { useSiteSound } from "../audio/useSiteSound"
+import { setSiteSound } from "../audio/site-sound"
@@ -61 +63 @@ function PortfolioOrnaments({ motionEnabled, mode }) {
-    mode === 3 ? Math.ceil(portfolioMotion.maxImages / portfolioMotion.mode3.countDivisor) : portfolioMotion.maxImages,
+    mode >= 3 ? Math.ceil(portfolioMotion.maxImages / portfolioMotion.mode3.countDivisor) : portfolioMotion.maxImages,
@@ -68 +70 @@ function PortfolioOrnaments({ motionEnabled, mode }) {
-      const divisor = mode === 3 ? portfolioMotion.mode3.countDivisor : 1
+      const divisor = mode >= 3 ? portfolioMotion.mode3.countDivisor : 1
@@ -99,0 +102 @@ function PortfolioVideo({ src, poster, label, motionEnabled, hasAudio = true, cl
+  const soundEnabled = useSiteSound()
@@ -101 +104,13 @@ function PortfolioVideo({ src, poster, label, motionEnabled, hasAudio = true, cl
-  const [muted, setMuted] = useState(true)
+  const [inView, setInView] = useState(false)
+  const [locallyMuted, setLocallyMuted] = useState(false)
+  const muted = !soundEnabled || locallyMuted || !inView
+
+  useEffect(() => {
+    const element = video.current
+    try { element.volume = 0.1 } catch { /* Some mobile browsers own volume. */ }
+    const observer = new IntersectionObserver(([entry]) => {
+      setInView(entry.isIntersecting)
+    }, { threshold: 0.15 })
+    observer.observe(element)
+    return () => observer.disconnect()
+  }, [])
@@ -105 +119,0 @@ function PortfolioVideo({ src, poster, label, motionEnabled, hasAudio = true, cl
-    let inView = false
@@ -113,8 +127 @@ function PortfolioVideo({ src, poster, label, motionEnabled, hasAudio = true, cl
-    function muteOtherVideo(event) {
-      if (event.detail !== element && !element.muted) element.muted = true
-    }
-    const observer = new IntersectionObserver(([entry]) => {
-      inView = entry.isIntersecting
-      update()
-    }, { threshold: 0.15 })
-    observer.observe(element)
+    update()
@@ -122,8 +129,2 @@ function PortfolioVideo({ src, poster, label, motionEnabled, hasAudio = true, cl
-    window.addEventListener("portfolio-video-unmute", muteOtherVideo)
-    return () => {
-      observer.disconnect()
-      document.removeEventListener("visibilitychange", update)
-      window.removeEventListener("portfolio-video-unmute", muteOtherVideo)
-      element.pause()
-    }
-  }, [motionEnabled])
+    return () => document.removeEventListener("visibilitychange", update)
+  }, [inView, motionEnabled])
@@ -142 +143 @@ function PortfolioVideo({ src, poster, label, motionEnabled, hasAudio = true, cl
-  function onVolumeChange() {
+  function toggleSound() {
@@ -144,3 +145,9 @@ function PortfolioVideo({ src, poster, label, motionEnabled, hasAudio = true, cl
-    setMuted(element.muted)
-    if (!element.muted) {
-      window.dispatchEvent(new CustomEvent("portfolio-video-unmute", { detail: element }))
+    if (!soundEnabled) {
+      setSiteSound(true)
+      setLocallyMuted(false)
+      element.muted = false
+      element.play().catch(() => {})
+    } else {
+      setLocallyMuted(!locallyMuted)
+      element.muted = !locallyMuted
+      if (locallyMuted) element.play().catch(() => {})
@@ -150 +157 @@ function PortfolioVideo({ src, poster, label, motionEnabled, hasAudio = true, cl
-  function toggleSound() {
+  function onVolumeChange() {
@@ -152,2 +159,3 @@ function PortfolioVideo({ src, poster, label, motionEnabled, hasAudio = true, cl
-    if (element.muted && element.volume === 0) {
-      try { element.volume = 1 } catch { /* Some mobile browsers own volume. */ }
+    if (!soundEnabled && !element.muted) element.muted = true
+    else if (soundEnabled && inView && element.muted !== locallyMuted) {
+      setLocallyMuted(element.muted)
@@ -155,2 +162,0 @@ function PortfolioVideo({ src, poster, label, motionEnabled, hasAudio = true, cl
-    element.muted = !element.muted
-    onVolumeChange()
@@ -162 +168 @@ function PortfolioVideo({ src, poster, label, motionEnabled, hasAudio = true, cl
-        loop autoPlay={motionEnabled} preload="metadata" aria-label={label}
+        data-site-sound-managed="" loop autoPlay={motionEnabled} preload="metadata" aria-label={label}
@@ -218,7 +224 @@ export default function Portfolio() {
-  const [motionEnabled, setMotionEnabled] = useState(() => {
-    try {
-      const saved = localStorage.getItem("portfolio-motion")
-      if (saved !== null) return saved === "on"
-    } catch { /* Storage may be unavailable. */ }
-    return !window.matchMedia("(prefers-reduced-motion: reduce)").matches
-  })
+  const [motionEnabled, setMotionEnabled] = useState(true)
@@ -228 +227,0 @@ export default function Portfolio() {
-    try { localStorage.setItem("portfolio-motion", next ? "on" : "off") } catch { /* Optional preference. */ }
@@ -239 +238 @@ export default function Portfolio() {
-      <PortfolioOrnaments motionEnabled={motionEnabled} mode={mode === 4 ? 3 : mode} />
+      <PortfolioOrnaments motionEnabled={motionEnabled} mode={mode} />
@@ -296 +295 @@ export default function Portfolio() {
-            <PortfolioVideo hasAudio={false} motionEnabled={motionEnabled} src="/portfolio-rocketgpu.mp4" label="RocketGPU physics recreation" />
+            <PortfolioVideo motionEnabled={motionEnabled} src="/portfolio-rocketgpu.mp4" label="RocketGPU physics recreation" />

```

RocketGPU SHA-256 de997dd3dfb5561628817de8a3a73c923b33b5df7bd79b3de2b057f97eb815ed.
