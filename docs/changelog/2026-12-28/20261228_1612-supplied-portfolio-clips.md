# Supplied portfolio clips with audio

## Decision record

The user supplied three original local videos and requested 15-second middle
sections with audio. All three originals contain AAC. The existing portfolio
clips were video-only. Use the existing FFmpeg preparation script and player
controls. A silent clip cannot recover its original audio, and fetching media
externally is unnecessary. Verify each output has a non-silent audio stream,
a square frame and a working live mute control.

The release disk guard now measures extracted bytes plus working headroom.
The previous guard counted the already-uploaded archive again. The 5 GiB
floor and post-stage check remain in force.

See the Decision log in [the portfolio specification](../../specs/website/portfolio-and-local-development.md).

## Verification

- Source 724644f8fea150f038493857cf893d76729bf3c4 was pushed and activated.
- Archive SHA-256 d997d60ff888986342a50a5951a8a7e0dbd2d06bdfd665dbfbded402339b80e8.
- 3cage starts at 51.746 s, jorj1357 at 49.366 s, Roblox at 330.652 s.
- Each output is 720 by 720, H.264 and AAC, with 15.000 s audio.
  Mean audio levels were -10.5, -15.0 and -14.8 dB respectively.
- The three prior download outputs were restored from the supplied originals.
- Frontend build and two release tests passed. Origin, public index,
  frontend hashes and API readiness passed. The previous release is retained.
- Live browser checks observed all three videos playing unmuted when enabled
  and the individual Roblox mute control working. Human listening was not checked.
- Disk free after activation was 5385523200 bytes, above the 5 GiB floor.

## Exact source changes

The diff records line numbers and verbatim before/after text. Binary clips
have no text lines. Their SHA-256 hashes follow the diff.

```diff
diff --git a/deploy/website_sound_release.py b/deploy/website_sound_release.py
index 3dfe40290..702320361 100644
--- a/deploy/website_sound_release.py
+++ b/deploy/website_sound_release.py
@@ -20 +20 @@ import time
-BASE = "abcc5b3c8dc6b82f95dc0b7c3e7a538b564a5494"
+BASE = "75b7aef5fce0f5da06f3b810f9be626d87133944"
@@ -185 +185,4 @@ def stage(source, archive, manifest, expected):
-    if shutil.disk_usage(ROOT).free < FLOOR + sum(i.stat().st_size for i in [archive, manifest]) + 64 * 1024**2:
+    # The uploaded archive already occupies disk. Measure the bytes stage will write.
+    with tarfile.open(archive) as tar:
+        extracted_bytes = sum(item.size for item in tar if item.isfile())
+    if shutil.disk_usage(ROOT).free < FLOOR + extracted_bytes + 16 * 1024**2:
diff --git a/docs/specs/website/portfolio-and-local-development.md b/docs/specs/website/portfolio-and-local-development.md
index 840d7e59f..dd65f6340 100644
--- a/docs/specs/website/portfolio-and-local-development.md
+++ b/docs/specs/website/portfolio-and-local-development.md
@@ -329,0 +330,11 @@ period to make the default movement observable.
+
+
+### 2026-12-28 supplied audio clips
+
+Under R-PORTFOLIO-CLIPS-06 and R-WEBSITE-SOUND-01, use the three supplied
+originals for jorj1357, 3cage and Roblox. Take 15 seconds centered on each
+source duration, stretch to 720 by 720, and preserve AAC audio. Expose the
+existing sound controls for all three clips. Keep the original files intact.
+The user requested middle sections after supplying audio-bearing files.
+Verify video dimensions, duration and non-silent audio, then check live mute
+and unmute behavior for each clip. Source links remain available.
diff --git a/docs/specs/website/website-runtime-separation.md b/docs/specs/website/website-runtime-separation.md
index 72665f284..6b348cc17 100644
--- a/docs/specs/website/website-runtime-separation.md
+++ b/docs/specs/website/website-runtime-separation.md
@@ -86,0 +87,10 @@ avoids activating unrelated frontend or API changes in the shared checkout.
+
+
+### 2026-12-28 portfolio clip release
+
+Advance the guarded frontend release base to the active sound-control release.
+Retain the API and previous release. Verify the three supplied clips in the
+built frontend and on the live portfolio before accepting the release.
+
+Stage checks the uncompressed archive size plus 16 MiB of working headroom
+above the 5 GiB floor. The uploaded archive is already included in disk usage.
diff --git a/website/src/assets/portfolio-clips/3cage.mp4 b/website/src/assets/portfolio-clips/3cage.mp4
index e752cb061..9a18db41f 100644
Binary files a/website/src/assets/portfolio-clips/3cage.mp4 and b/website/src/assets/portfolio-clips/3cage.mp4 differ
diff --git a/website/src/assets/portfolio-clips/jorj1357.mp4 b/website/src/assets/portfolio-clips/jorj1357.mp4
index 004d796f2..c7f26de53 100644
Binary files a/website/src/assets/portfolio-clips/jorj1357.mp4 and b/website/src/assets/portfolio-clips/jorj1357.mp4 differ
diff --git a/website/src/assets/portfolio-clips/roblox.mp4 b/website/src/assets/portfolio-clips/roblox.mp4
index a1704b1c3..b18c6c5da 100644
Binary files a/website/src/assets/portfolio-clips/roblox.mp4 and b/website/src/assets/portfolio-clips/roblox.mp4 differ
diff --git a/website/src/pages/Portfolio.jsx b/website/src/pages/Portfolio.jsx
index 9efe8269a..ce0b570a6 100644
--- a/website/src/pages/Portfolio.jsx
+++ b/website/src/pages/Portfolio.jsx
@@ -193 +193 @@ function PortfolioClip({ project, videoId, label, motionEnabled, start = 0 }) {
-        <PortfolioVideo src={src} label={label} motionEnabled={motionEnabled} hasAudio={false} />
+        <PortfolioVideo src={src} label={label} motionEnabled={motionEnabled} />

```

- 3cage.mp4 d133ff3cfd45c14f4cb2c1daa1db015c87910bc9f7c992502d322f659e85a678
- jorj1357.mp4 8aa221c2e0553e45a4cc9071744b00007c252daa4baed8e99fc0ab98835acadb
- roblox.mp4 bdff3d468107a86ee12e2b11c915f20e1d51cc1c75948dfac056ae9b65e43ba8
