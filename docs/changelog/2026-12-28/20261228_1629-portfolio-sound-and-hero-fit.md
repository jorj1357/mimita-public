# Portfolio sound and square hero fit

## Decision record

The user reported a wide-screen hero cutout and asked for the sound switch
only on the portfolio. The switch was mounted at the application root.
The square video could exceed the available viewport height. RocketGPU
already contained audio from the supplied David Smith file.

A fixed video height would fail on short screens. Use a flexible square stage
bounded by the viewport space left after the header, title and caption.
Move the switch into the portfolio header and restore the other pages' audio
behavior. Keep the existing RocketGPU asset after confirming its audio match.
The falsifiable checks are square bounds within the viewport and no switch on
the homepage. See the [portfolio specification](../../specs/website/portfolio-and-local-development.md).

The release stage reuses verified unchanged files through hard links. This
avoids rewriting the full media library while maintaining the 5 GiB floor.

## Verification

- Source ebcdf102ee0022e67db710f96a73d4919ad3ff9d was pushed and activated.
- Archive SHA-256 f8cd429a78be92b0bddadac095576b7e9a3121988f3663f8aa638c7a592bcadf.
- Live 1920x600 viewport emulation measured a 294.33x294.33 hero, with its
  bottom at 497.73 px. At 390x844 it measured 343.81x343.81, with its bottom
  at 501.88 px.
- The live homepage had no Sound button. RocketGPU played unmuted after
  enabling portfolio sound.
- RocketGPU audio matched the supplied source's first 15 seconds with
  correlation 0.9981 at zero sample lag. The deployed file SHA-256 was
  de997dd3dfb5561628817de8a3a73c923b33b5df7bd79b3de2b057f97eb815ed.
- Frontend build, focused lint, two sound/motion tests and three release tests
  passed. Origin, public index, frontend hashes and API readiness passed.
- Previous release retained. Disk free after activation was 5390958592 bytes.
- Physical devices and human listening were not checked.

## Exact source changes

The diff records line numbers and verbatim before/after text. New files have
no prior text.

```diff
diff --git a/deploy/test_website_sound_release.py b/deploy/test_website_sound_release.py
new file mode 100644
index 000000000..9f10fb901
--- /dev/null
+++ b/deploy/test_website_sound_release.py
@@ -0,0 +1,53 @@
+import io
+import json
+import os
+from pathlib import Path
+import tarfile
+import tempfile
+from types import SimpleNamespace
+import unittest
+from unittest.mock import patch
+
+from deploy import website_sound_release as release
+
+
+class ReuseTests(unittest.TestCase):
+    def test_stage_links_verified_unchanged_files_within_disk_floor(self):
+        with tempfile.TemporaryDirectory() as tmp:
+            root = Path(tmp)
+            old = root / "releases" / release.BASE
+            dist = old / "website/dist"
+            dist.mkdir(parents=True)
+            media = b"unchanged video" * 10000
+            (dist / "video.mp4").write_bytes(media)
+            entries = [
+                {"path": "website/dist/video.mp4", "sha256": release.digest(media)},
+                {"path": "website/dist/index.html", "sha256": release.digest(b"index")},
+                {"path": "website/dist/app.js", "sha256": release.digest(b"app")},
+            ]
+            (old / "release-manifest.json").write_text(json.dumps({
+                "patch_sha256": "patch", "entries": entries[:1]
+            }))
+            archive = root / "frontend.tar.gz"
+            with tarfile.open(archive, "w:gz") as tar:
+                for entry, data in zip(entries, (media, b"index", b"app")):
+                    item = tarfile.TarInfo(entry["path"])
+                    item.size = len(data)
+                    tar.addfile(item, io.BytesIO(data))
+            source = "a" * 40
+            manifest = root / "manifest.json"
+            manifest.write_text(json.dumps({
+                "base": release.BASE, "source": source, "patch_sha256": "patch",
+                "archive_sha256": release.digest(archive.read_bytes()), "entries": entries,
+            }))
+            free = SimpleNamespace(free=release.FLOOR + 16 * 1024**2 + 1024)
+            with patch.object(release, "ROOT", root), patch.object(release, "active", return_value=old), \
+                    patch.object(release.shutil, "disk_usage", return_value=free):
+                release.stage(source, archive, manifest, release.digest(archive.read_bytes()))
+            new = root / "releases" / source / "website/dist"
+            self.assertTrue(os.path.samefile(dist / "video.mp4", new / "video.mp4"))
+            self.assertEqual((new / "app.js").read_bytes(), b"app")
+
+
+if __name__ == "__main__":
+    unittest.main()
diff --git a/deploy/website_sound_release.py b/deploy/website_sound_release.py
index 702320361..5da2b5e5a 100644
--- a/deploy/website_sound_release.py
+++ b/deploy/website_sound_release.py
@@ -20 +20 @@ import time
-BASE = "75b7aef5fce0f5da06f3b810f9be626d87133944"
+BASE = "724644f8fea150f038493857cf893d76729bf3c4"
@@ -106,5 +105,0 @@ def build(source, branch, out):
-        text = 'import SiteSound from "./components/SiteSound"\n' + text
-        router = '    <BrowserRouter>'
-        if text.count(router) != 1:
-            raise ValueError("unexpected live router")
-        text = text.replace(router, router + '\n      <SiteSound />')
@@ -185 +180,4 @@ def stage(source, archive, manifest, expected):
-    # The uploaded archive already occupies disk. Measure the bytes stage will write.
+    prior_entries = {e["path"]: e["sha256"] for e in prior["entries"] if frontend_path(e["path"])}
+    reused = {name for name, checksum in entries.items() if prior_entries.get(name) == checksum}
+    check_entries(old, [{"path": name, "sha256": entries[name]} for name in reused])
+    # Unchanged files are hard-linked from the verified active release.
@@ -187 +185 @@ def stage(source, archive, manifest, expected):
-        extracted_bytes = sum(item.size for item in tar if item.isfile())
+        extracted_bytes = sum(item.size for item in tar if item.isfile() and item.name not in reused)
@@ -215,3 +213,6 @@ def stage(source, archive, manifest, expected):
-        with path.open("xb") as stream:
-            stream.write(data)
-        path.chmod(0o644)
+        if name in reused:
+            os.link(old / name, path)
+        else:
+            with path.open("xb") as stream:
+                stream.write(data)
+            path.chmod(0o644)
diff --git a/docs/specs/website/portfolio-and-local-development.md b/docs/specs/website/portfolio-and-local-development.md
index dd65f6340..3899b9316 100644
--- a/docs/specs/website/portfolio-and-local-development.md
+++ b/docs/specs/website/portfolio-and-local-development.md
@@ -340,0 +341,17 @@ and unmute behavior for each clip. Source links remain available.
+
+
+### 2026-12-28 portfolio-only sound and hero fit
+
+The Sound control appears only on /jorj1357/portfolio. It governs portfolio
+players, with sound off by default and 10% initial volume where supported.
+Other site pages retain their own audio behavior. The opening video keeps a
+square frame sized to the available viewport width and height. Show the entire
+frame without cropping, including on wide or short screens. Keep the header,
+title and caption visible when space permits.
+
+Decision log
+- The user reported the wide-screen hero showing a 16:9 cutout. Fit the square
+  player within the space remaining after the opening controls and caption.
+  Verify the frame bounds on wide desktop and narrow mobile viewports.
+- RocketGPU already uses the supplied David Smith file's first 15 seconds with
+  AAC audio. Verify the deployed asset and source audio before replacing it.
diff --git a/docs/specs/website/website-runtime-separation.md b/docs/specs/website/website-runtime-separation.md
index 6b348cc17..7fa4b9804 100644
--- a/docs/specs/website/website-runtime-separation.md
+++ b/docs/specs/website/website-runtime-separation.md
@@ -96,0 +97,11 @@ above the 5 GiB floor. The uploaded archive is already included in disk usage.
+
+
+### 2026-12-28 portfolio framing release
+
+Advance the frontend release base to the current portfolio clips release.
+Keep the API and persistent paths unchanged. The sound switch belongs to the
+portfolio header and other routes retain their native audio behavior.
+
+When staging a frontend with identical files, verify the active manifest and
+hard-link those files into the new release. Count only newly written bytes
+against the disk floor and retain the previous release for rollback.
diff --git a/website/src/audio/site-sound.js b/website/src/audio/site-sound.js
index 0f44a8b39..9e182b21e 100644
--- a/website/src/audio/site-sound.js
+++ b/website/src/audio/site-sound.js
@@ -1,2 +1,2 @@
-// R-WEBSITE-SOUND-01. The single permission for site-owned sound.
-const key = "mimita-site-sound"
+// R-PORTFOLIO-SOUND-08. Sound preference for portfolio players only.
+const key = "mimita-portfolio-sound"
@@ -4,2 +3,0 @@ const listeners = new Set()
-const media = new Set()
-const activeAudio = new Set()
@@ -9,0 +8 @@ export const getSiteSound = () => enabled
+
@@ -15,4 +13,0 @@ export function subscribeSiteSound(listener) {
-function applyPermission(element) {
-  element.muted = !enabled
-}
-
@@ -23,2 +17,0 @@ export function setSiteSound(value) {
-  for (const element of media) applyPermission(element)
-  for (const element of activeAudio) applyPermission(element)
@@ -27,50 +19,0 @@ export function setSiteSound(value) {
-
-export function createSiteAudio(src) {
-  const element = new Audio(src)
-  applyPermission(element)
-  element.addEventListener("play", () => {
-    activeAudio.add(element)
-    applyPermission(element)
-  })
-  for (const event of ["pause", "ended", "error"]) {
-    element.addEventListener(event, () => activeAudio.delete(element))
-  }
-  return element
-}
-
-export function observeSiteMedia() {
-  function visit(root, add) {
-    if (root.nodeType !== 1) return
-    const elements = [...(root.matches("video, audio") ? [root] : []),
-      ...root.querySelectorAll("video, audio")]
-    for (const element of elements) {
-      // Portfolio players handle their individual mute state through the same permission.
-      if (element.hasAttribute("data-site-sound-managed")) continue
-      if (add && !media.has(element)) {
-        media.add(element)
-        try { element.volume = 0.1 } catch { /* Some mobile browsers own volume. */ }
-        applyPermission(element)
-      } else if (!add) media.delete(element)
-    }
-  }
-  visit(document.documentElement, true)
-  const observer = new MutationObserver(records => {
-    for (const record of records) {
-      for (const node of record.removedNodes) visit(node, false)
-      for (const node of record.addedNodes) visit(node, true)
-    }
-  })
-  observer.observe(document.documentElement, { childList: true, subtree: true })
-  function guard(event) {
-    const element = event.target
-    if (media.has(element) && !enabled && !element.muted) element.muted = true
-  }
-  document.addEventListener("volumechange", guard, true)
-  document.addEventListener("play", guard, true)
-  return () => {
-    observer.disconnect()
-    document.removeEventListener("volumechange", guard, true)
-    document.removeEventListener("play", guard, true)
-    media.clear()
-  }
-}
diff --git a/website/src/components/SiteSound.jsx b/website/src/components/SiteSound.jsx
index 187b6a20b..0c3ee429b 100644
--- a/website/src/components/SiteSound.jsx
+++ b/website/src/components/SiteSound.jsx
@@ -1,2 +1 @@
-import { useEffect } from "react"
-import { getSiteSound, observeSiteMedia, setSiteSound } from "../audio/site-sound"
+import { getSiteSound, setSiteSound } from "../audio/site-sound"
@@ -5 +4 @@ import { useSiteSound } from "../audio/useSiteSound"
-export default function SiteSound() {
+export default function PortfolioSound() {
@@ -7 +5,0 @@ export default function SiteSound() {
-  useEffect(() => observeSiteMedia(), [])
@@ -9,8 +7,4 @@ export default function SiteSound() {
-    <div style={{ display: "flex", justifyContent: "flex-end", padding: "2px 8px",
-      background: "#171717", position: "relative", zIndex: 10 }}>
-      <button type="button" aria-pressed={enabled} onClick={() => setSiteSound(!getSiteSound())}
-        style={{ font: "inherit", padding: "4px 9px", cursor: "pointer", color: "#fff",
-          background: "#171717", border: "1px solid #aaa", borderRadius: 3 }}>
-        Sound: {enabled ? "on" : "off"}
-      </button>
-    </div>
+    <button type="button" className="portfolio-motion-toggle" aria-pressed={enabled}
+      onClick={() => setSiteSound(!getSiteSound())}>
+      Sound: {enabled ? "on" : "off"}
+    </button>
diff --git a/website/src/components/dream/Audio.jsx b/website/src/components/dream/Audio.jsx
index 749e8e20b..d4b60e8f7 100644
--- a/website/src/components/dream/Audio.jsx
+++ b/website/src/components/dream/Audio.jsx
@@ -1 +0,0 @@
-import { getSiteSound, subscribeSiteSound } from "../../audio/site-sound"
@@ -21 +20 @@ export function useDreamAudio() {
-    master.gain.value = getSiteSound() && !mutedRef.current ? 0.5 : 0
+    master.gain.value = 0.5
@@ -101 +100 @@ export function useDreamAudio() {
-    if (masterRef.current) masterRef.current.gain.value = m || !getSiteSound() ? 0 : 0.5
+    if (masterRef.current) masterRef.current.gain.value = m ? 0 : 0.5
@@ -104,4 +102,0 @@ export function useDreamAudio() {
-  useEffect(() => subscribeSiteSound(() => {
-    if (masterRef.current) masterRef.current.gain.value = getSiteSound() && !mutedRef.current ? 0.5 : 0
-  }), [])
-
diff --git a/website/src/lib/site-sound.test.js b/website/src/lib/site-sound.test.js
index d9ac85705..396730666 100644
--- a/website/src/lib/site-sound.test.js
+++ b/website/src/lib/site-sound.test.js
@@ -4 +4 @@ import assert from "node:assert/strict"
-test("site sound starts off and silences active audio", async () => {
+test("portfolio sound starts off and notifies players", async () => {
@@ -6,3 +5,0 @@ test("site sound starts off and silences active audio", async () => {
-  globalThis.Audio = class extends EventTarget {
-    muted = false
-  }
@@ -11,2 +7,0 @@ test("site sound starts off and silences active audio", async () => {
-  const audio = sound.createSiteAudio("test.mp3")
-  assert.equal(audio.muted, true)
@@ -16,2 +11 @@ test("site sound starts off and silences active audio", async () => {
-  audio.dispatchEvent(new Event("play"))
-  assert.equal(audio.muted, false)
+  assert.equal(sound.getSiteSound(), true)
@@ -19 +13 @@ test("site sound starts off and silences active audio", async () => {
-  assert.equal(audio.muted, true)
+  assert.equal(sound.getSiteSound(), false)
diff --git a/website/src/main.jsx b/website/src/main.jsx
index 373ffac9a..feb099216 100644
--- a/website/src/main.jsx
+++ b/website/src/main.jsx
@@ -1 +0,0 @@
-import SiteSound from "./components/SiteSound"
@@ -82 +80,0 @@ ReactDOM.createRoot(
-      <SiteSound />
diff --git a/website/src/pages/AimTestV1.jsx b/website/src/pages/AimTestV1.jsx
index bf449e632..59fedf5f3 100644
--- a/website/src/pages/AimTestV1.jsx
+++ b/website/src/pages/AimTestV1.jsx
@@ -1 +0,0 @@
-import { createSiteAudio } from "../audio/site-sound"
@@ -110 +109 @@ export default function AimTestV1() {
-    if (!hitAudioRef.current) hitAudioRef.current = createSiteAudio(ASSET_PATHS.hitSound)
+    if (!hitAudioRef.current) hitAudioRef.current = new Audio(ASSET_PATHS.hitSound)
@@ -114 +113 @@ export default function AimTestV1() {
-    if (!missAudioRef.current) missAudioRef.current = createSiteAudio(ASSET_PATHS.missSound)
+    if (!missAudioRef.current) missAudioRef.current = new Audio(ASSET_PATHS.missSound)
@@ -127 +126 @@ export default function AimTestV1() {
-      const audio = createSiteAudio(path)
+      const audio = new Audio(path)
diff --git a/website/src/pages/ChiliRace.jsx b/website/src/pages/ChiliRace.jsx
index 186715bac..6c535cbc1 100644
--- a/website/src/pages/ChiliRace.jsx
+++ b/website/src/pages/ChiliRace.jsx
@@ -1 +0,0 @@
-import { createSiteAudio } from "../audio/site-sound"
@@ -134 +133 @@ export default function ChiliRace() {
-      musicRef.current = createSiteAudio(ASSET_PATHS.music)
+      musicRef.current = new Audio(ASSET_PATHS.music)
@@ -156 +155 @@ export default function ChiliRace() {
-    if (!clickAudioRef.current) clickAudioRef.current = createSiteAudio(ASSET_PATHS.clickSound)
+    if (!clickAudioRef.current) clickAudioRef.current = new Audio(ASSET_PATHS.clickSound)
@@ -160 +159 @@ export default function ChiliRace() {
-    if (!loseAudioRef.current) loseAudioRef.current = createSiteAudio(ASSET_PATHS.loseSound)
+    if (!loseAudioRef.current) loseAudioRef.current = new Audio(ASSET_PATHS.loseSound)
@@ -164 +163 @@ export default function ChiliRace() {
-    if (!countAudioRef.current) countAudioRef.current = createSiteAudio(ASSET_PATHS.countSound)
+    if (!countAudioRef.current) countAudioRef.current = new Audio(ASSET_PATHS.countSound)
@@ -168 +167 @@ export default function ChiliRace() {
-    if (!goAudioRef.current) goAudioRef.current = createSiteAudio(ASSET_PATHS.goSound)
+    if (!goAudioRef.current) goAudioRef.current = new Audio(ASSET_PATHS.goSound)
diff --git a/website/src/pages/Portfolio.jsx b/website/src/pages/Portfolio.jsx
index ce0b570a6..87402e3a1 100644
--- a/website/src/pages/Portfolio.jsx
+++ b/website/src/pages/Portfolio.jsx
@@ -0,0 +1 @@
+import SiteSound from "../components/SiteSound"
@@ -99 +100 @@ function PortfolioOrnaments({ motionEnabled, mode }) {
-function PortfolioVideo({ src, poster, label, motionEnabled, hasAudio = true, className = "portfolio-preview silent-video", children }) {
+function PortfolioVideo({ src, poster, label, motionEnabled, hasAudio = true, className = "portfolio-preview silent-video", fitViewport = false, children }) {
@@ -164,0 +166,7 @@ function PortfolioVideo({ src, poster, label, motionEnabled, hasAudio = true, cl
+  const player = (
+    <video ref={video} src={src} poster={poster} controls playsInline muted={muted}
+      loop autoPlay={motionEnabled} preload="metadata" aria-label={label}
+      onVolumeChange={onVolumeChange} onPlay={() => setPlaying(true)}
+      onPause={() => setPlaying(false)} />
+  )
+
@@ -167,4 +175 @@ function PortfolioVideo({ src, poster, label, motionEnabled, hasAudio = true, cl
-      <video ref={video} src={src} poster={poster} controls playsInline muted={muted}
-        data-site-sound-managed="" loop autoPlay={motionEnabled} preload="metadata" aria-label={label}
-        onVolumeChange={onVolumeChange} onPlay={() => setPlaying(true)}
-        onPause={() => setPlaying(false)} />
+      {fitViewport ? <div className="portfolio-video-stage">{player}</div> : player}
@@ -242,0 +248 @@ export default function Portfolio() {
+          <SiteSound />
@@ -255 +261 @@ export default function Portfolio() {
-        <PortfolioVideo className="portfolio-feature" src={DUST2_VIDEO}
+        <PortfolioVideo className="portfolio-feature" src={DUST2_VIDEO} fitViewport
diff --git a/website/src/styles/portfolio.css b/website/src/styles/portfolio.css
index da0be0d83..324bfa8bd 100644
--- a/website/src/styles/portfolio.css
+++ b/website/src/styles/portfolio.css
@@ -495,0 +496,45 @@
+
+/* Fit the complete square hero within the space left by the opening controls. */
+.portfolio-landing {
+  display: flex;
+  flex-direction: column;
+  max-height: calc(100vh - 22px);
+  max-height: calc(100svh - 22px);
+}
+.portfolio-landing > .portfolio-header,
+.portfolio-landing > .portfolio-title { flex: 0 0 auto; }
+.portfolio-landing .portfolio-feature {
+  display: flex;
+  flex: 0 1 auto;
+  flex-direction: column;
+  min-height: 0;
+  margin-bottom: 0;
+  border: 0;
+  background: transparent;
+  box-shadow: none;
+}
+.portfolio-video-stage {
+  display: grid;
+  place-items: center;
+  flex: 0 1 auto;
+  width: 100%;
+  min-height: 0;
+  aspect-ratio: 1;
+  container-type: size;
+}
+.portfolioPage .portfolio-feature .portfolio-video-stage video {
+  width: min(100cqw, 100cqh);
+  height: auto;
+  aspect-ratio: 1;
+  object-fit: fill;
+  box-sizing: border-box;
+  border: 2px solid #b52626;
+}
+.portfolio-landing .portfolio-feature figcaption {
+  flex: 0 0 auto;
+  text-align: center;
+  background: #050505;
+}
+.portfolio-landing .portfolio-video-actions { justify-content: center; }
+.portfolio-landing .portfolio-title h1 { font-size: clamp(20px, min(6vw, 8svh), 67px); }
+.portfolio-landing .portfolio-title p { font-size: clamp(15px, min(3vw, 4svh), 32px); }

```
