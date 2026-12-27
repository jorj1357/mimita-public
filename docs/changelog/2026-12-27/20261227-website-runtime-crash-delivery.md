# Website runtime separation and crash delivery

# Task
- Session ID: session-b5765930d39a
- Owner: codex-privacy-followup
- Issue: issue-260667351e04, issue-6ed35f7f4d87
- Status: deployed and verified

# Decision record

## Website runtime separation
- Problem and observed evidence: The live monorepo contains game sources and the newer branch includes unrelated migrations.
- Options considered: Deploying the entire checkout was rejected because it includes game files and unreviewed changes. The chosen option is a pinned website-only bootstrap.
- Why this option: It preserves the live schema and persistent paths while separating runtime files.
- Falsifiable check: The manifest contains only allowed runtime paths, the origin matches the built index, and public assets and readiness return 200.
- Rollback: Restore the saved PM2 and nginx configuration and retain the legacy checkout.

# Evidence and limits
- Active release 55d63f0618dff8d81013ca958ca2902824127958; archive SHA-256 3998b62b4f584b93127dfac0fcbcdd8851f5c9fc4e565bba8c8958ed851e961d. Activation helper revision 113989c099de8caf49915c4dde7b3eb018ece2e4.
- PM2 online from the isolated runtime; nginx origin index matches the package. Public homepage, JS, CSS and readiness returned 200. Initial failed activations rolled back.
- Labeled crash test returned 202 with accepted=1 after Discord delivery. Sampled weapon, map, session and settings events returned accepted=0; page visit returned accepted=1. No webhook credential recorded here.
- Coturn restarted after relay drain and listened on 3478; routine journal entries were absent in the subsequent observation window.
- Bootstrap unit tests: 3 passed. Linux production npm install, focused crash tests and frontend build passed.
- The legacy checkout remains for rollback and environment/article links. Historical analytics and database rows were not deleted.
- The user shared a webhook credential in chat. Rotate it through Discord and securely stage the replacement when practical.

# Changed files

| File | Scope |
| --- | --- |
| `deploy/website_bootstrap.py` | Exact changes below |
| `deploy/website_bootstrap_activate.py` | Exact changes below |
| `deploy/website-privacy-bootstrap.patch` | Exact changes below |
| `deploy/test_website_bootstrap.py` | Exact changes below |
| `website/package-lock.json` | Exact changes below |
| `docs/specs/website/website-runtime-separation.md` | Exact changes below |
| `docs/operations/website-agent-deployment.md` | Exact changes below |

# Exact implementation changes
Changed lines are quoted from the starting revision and final files.

## File: `deploy/website_bootstrap.py`

Before, no text at line 1.

After, lines 1–111
`````text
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
`````


## File: `deploy/website_bootstrap_activate.py`

Before, no text at line 1.

After, lines 1–256
`````text
#!/usr/bin/env python3
"""Stage and activate the pinned initial website runtime with rollback."""
import argparse
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import re
import shutil
import stat
import subprocess
import tarfile
import time
import urllib.error
import urllib.request

BASE = "f94b5636ff3431806b91e4966f85d2ecaa38a738"
ROOT = Path("/root/mimita-site-live")
LEGACY = Path("/root/mimita-site")
NGINX = Path("/etc/nginx/sites-enabled/mimita-site.conf")
FLOOR = 5 * 1024**3
REQUIRED = {"website/dist/index.html", "website/package.json", "website/package-lock.json",
            "website/server/server.js", "website/server/gameAnalytics.js",
            "website/server/crash-discord.js", "website/server/health.js"}


def run(args, **kwargs):
    result = subprocess.run(args, capture_output=True, text=True, **kwargs)
    if result.returncode:
        raise RuntimeError("command_failed:" + str(args[0]))
    return result.stdout


def allowed(name):
    p = PurePosixPath(name)
    return (not p.is_absolute() and ".." not in p.parts and
            (name in ("website/package.json", "website/package-lock.json") or
             name.startswith(("website/server/", "website/dist/", "website/public/"))) and
            not any(x in p.parts for x in (".git", "node_modules", "migrations", "avatars")) and
            not any(x.startswith(".env") for x in p.parts) and
            not name.endswith((".test.js", "/migrate.js", ".pem", ".key")))


def private_write(path, data):
    fd = os.open(path, os.O_WRONLY | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW, 0o600)
    with os.fdopen(fd, "wb") as stream:
        stream.write(data)
        stream.flush()
        os.fsync(stream.fileno())


def verify(archive, manifest, source, digest):
    m = json.loads(manifest.read_text())
    if m["base"] != BASE or m["source"] != source or m["archive_sha256"] != digest:
        raise ValueError("manifest_identity")
    if hashlib.sha256(archive.read_bytes()).hexdigest() != digest:
        raise ValueError("archive_digest")
    expected = {e["path"]: e["sha256"] for e in m["entries"]}
    if len(expected) != len(m["entries"]) or not all(allowed(p) for p in expected):
        raise ValueError("manifest_paths")
    if not REQUIRED.issubset(expected) or not any(p.startswith("website/dist/assets/") and p.endswith(".js") for p in expected):
        raise ValueError("runtime_incomplete")
    with tarfile.open(archive) as tar:
        found = {}
        for item in tar:
            if not item.isfile() or not allowed(item.name) or item.name in found:
                raise ValueError("archive_paths")
            data = tar.extractfile(item).read()
            found[item.name] = hashlib.sha256(data).hexdigest()
        if found != expected:
            raise ValueError("entry_digest")
    return m


def stage(archive, manifest, source, digest):
    verify(archive, manifest, source, digest)
    if ROOT.is_symlink() or ROOT.stat().st_uid != 0:
        raise ValueError("runtime_root_owner")
    # Nginx needs traversal to public files. Incoming and rollback remain private.
    ROOT.chmod(0o711)
    release = ROOT / "releases" / source
    if release.exists():
        raise ValueError("release_exists")
    if shutil.disk_usage("/").free < FLOOR + 400 * 1024**2:
        raise ValueError("disk_headroom")
    release.mkdir(parents=True, mode=0o755)
    with tarfile.open(archive) as tar:
        for item in tar:
            path = release / item.name
            path.parent.mkdir(parents=True, exist_ok=True)
            with path.open("xb") as f:
                shutil.copyfileobj(tar.extractfile(item), f)
    env = LEGACY / "website/.env"
    articles = LEGACY / "content/articles"
    if not env.is_file() or not articles.is_dir() or not Path("/var/mimita/avatars").is_dir():
        raise ValueError("persistent_paths")
    (release / "website/.env").symlink_to(env)
    (release / "content").mkdir()
    (release / "content/articles").symlink_to(articles, target_is_directory=True)
    run(["npm", "ci", "--omit=dev", "--no-audit", "--no-fund"], cwd=release / "website", timeout=600)
    for path in (release / "website/server").glob("*.js"):
        run(["node", "--check", str(path)])
    run(["su", "-s", "/bin/sh", "www-data", "-c",
         f"test -r {release}/website/dist/index.html"])
    if shutil.disk_usage("/").free < FLOOR:
        raise ValueError("disk_floor")
    private_write(release / "release-manifest.json", manifest.read_bytes())
    print("staged", source)


def request(url, data=None):
    req = urllib.request.Request(url, data=data, headers={
        "Content-Type": "application/json", "User-Agent": "MiMITA-Release-Health/1.0"
    })
    try:
        with urllib.request.urlopen(req, timeout=5) as response:
            return response.status
    except urllib.error.HTTPError as error:
        return error.code


def wait_ready():
    for _ in range(30):
        try:
            if request("http://127.0.0.1:3002/api/health/ready") == 200:
                return
        except (OSError, urllib.error.URLError):
            pass
        time.sleep(1)
    raise RuntimeError("api_readiness")


def wait_public(source):
    # A previous 404 for this new route may be cached at the public edge.
    statuses = None
    for _ in range(15):
        try:
            probe = f"https://mimita.fun/api/health/ready?release={source}&t={time.time_ns()}"
            statuses = (request(f"https://mimita.fun/?release={source}&t={time.time_ns()}"), request(probe))
            if statuses == (200, 200):
                return
        except (OSError, urllib.error.URLError):
            statuses = "network_error"
        time.sleep(1)
    raise RuntimeError(f"public_readiness:{statuses}")


def wait_origin_index(index):
    expected = hashlib.sha256(index.read_bytes()).digest()
    for _ in range(15):
        try:
            origin = subprocess.check_output([
                "curl", "--fail", "--silent", "--show-error", "--resolve",
                "mimita.fun:443:127.0.0.1", "https://mimita.fun/"
            ], stderr=subprocess.DEVNULL, timeout=5)
            if hashlib.sha256(origin).digest() == expected:
                return
        except (subprocess.CalledProcessError, subprocess.TimeoutExpired):
            pass
        time.sleep(1)
    raise RuntimeError("origin_frontend_mismatch")


def activate(source):
    if not re.fullmatch("[0-9a-f]{40}", source):
        raise ValueError("source")
    release = ROOT / "releases" / source
    manifest = json.loads((release / "release-manifest.json").read_text())
    if manifest["source"] != source or manifest["base"] != BASE:
        raise ValueError("release_identity")
    for entry in manifest["entries"]:
        name = entry["path"]
        path = release / name
        if (not allowed(name) or path.is_symlink() or not path.is_file() or
                hashlib.sha256(path.read_bytes()).hexdigest() != entry["sha256"]):
            raise ValueError("staged_file_changed")
    current = ROOT / "current"
    if os.path.lexists(current) or NGINX.is_symlink() or not NGINX.is_file():
        raise ValueError("unexpected_activation_state")
    if run(["git", "-C", str(LEGACY), "rev-parse", "HEAD"]).strip() != BASE:
        raise ValueError("legacy_revision_changed")
    run(["git", "-C", str(LEGACY), "diff", "--quiet", "HEAD", "--", "website", "content/articles"])
    if shutil.disk_usage("/").free < FLOOR:
        raise ValueError("disk_floor")
    processes = json.loads(run(["pm2", "jlist"]))
    app = next(x["pm2_env"] for x in processes if x["name"] == "mimita-api")
    if (app.get("status") != "online" or app.get("pm_cwd") != str(LEGACY / "website") or
            app.get("pm_exec_path") != str(LEGACY / "website/server/server.js") or
            app.get("exec_mode") != "fork_mode" or app.get("watch")):
        raise ValueError("unexpected_pm2_state")
    old_nginx = NGINX.read_bytes()
    old_root = b"root /root/mimita-site/website/dist;"
    new_root = b"root /root/mimita-site-live/current/website/dist;"
    if old_nginx.count(old_root) != 1:
        raise ValueError("unexpected_nginx_root")
    state = ROOT / ("rollback-" + source)
    state.mkdir(mode=0o700)
    private_write(state / "nginx.conf", old_nginx)
    original = {"name": "mimita-api", "script": app["pm_exec_path"], "cwd": app["pm_cwd"],
                "exec_mode": "fork", "autorestart": True, "env": app.get("env", {})}
    replacement = {**original, "script": str(current / "website/server/server.js"),
                   "cwd": str(current / "website")}
    for name, config in (("old.config.json", original), ("new.config.json", replacement)):
        private_write(state / name, json.dumps({"apps": [config]}).encode())
    info = NGINX.stat()

    def write_nginx(data):
        temporary = NGINX.with_name(NGINX.name + ".mimita-tmp")
        private_write(temporary, data)
        os.chmod(temporary, stat.S_IMODE(info.st_mode))
        os.chown(temporary, info.st_uid, info.st_gid)
        os.replace(temporary, NGINX)

    switched = False
    try:
        current.symlink_to(release, target_is_directory=True)
        write_nginx(old_nginx.replace(old_root, new_root))
        run(["nginx", "-t"])
        switched = True
        run(["pm2", "delete", "mimita-api"])
        run(["pm2", "start", str(state / "new.config.json"), "--only", "mimita-api"])
        wait_ready()
        run(["systemctl", "reload", "nginx"])
        wait_origin_index(release / "website/dist/index.html")
        wait_public(source)
        if request("http://127.0.0.1:3002/api/auth/signin",
                   b'{"identifier":"__mimita_release_probe__","password":"invalid-probe"}') != 401:
            raise RuntimeError("auth_probe")
        run(["pm2", "save"])
    except Exception:
        write_nginx(old_nginx)
        if switched:
            subprocess.run(["pm2", "delete", "mimita-api"], capture_output=True)
            run(["pm2", "start", str(state / "old.config.json"), "--only", "mimita-api"])
        run(["nginx", "-t"])
        run(["systemctl", "reload", "nginx"])
        if current.is_symlink():
            current.unlink()
        raise
    print("activated", source)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("action", choices=("stage", "activate"))
    parser.add_argument("--source", required=True)
    parser.add_argument("--archive", type=Path)
    parser.add_argument("--manifest", type=Path)
    parser.add_argument("--digest")
    args = parser.parse_args()
    if os.geteuid() != 0 or not re.fullmatch("[0-9a-f]{40}", args.source):
        raise SystemExit("root_and_source_required")
    if args.action == "stage":
        stage(args.archive, args.manifest, args.source, args.digest)
    else:
        activate(args.source)
`````


## File: `deploy/website-privacy-bootstrap.patch`

Before, no text at line 1.

After, lines 1–679
`````text
diff --git a/website/server/gameAnalytics.js b/website/server/gameAnalytics.js
--- a/website/server/gameAnalytics.js
+++ b/website/server/gameAnalytics.js
@@ -3,6 +3,7 @@
 import { getClientIp } from "./authCore.js"
 import { pool } from "./db.js"
 import { trackEvent } from "./analytics.js"
+import { sendCrashToDiscord } from "./crash-discord.js"
 import { sendDataDeletionRequestEmail } from "./mail.js"
 import { createRateLimit } from "./rateLimit.js"
 
@@ -11,51 +12,10 @@
 const deletionRequestRateLimit = createRateLimit({ windowMs: 60 * 1000, max: 3, name: "game_deletion_request" })
 const analyticsConsentRateLimit = createRateLimit({ windowMs: 60 * 1000, max: 30, name: "game_consent" })
 
+// Owner rule R-ANALYTICS-PRIVACY-01
 const EVENT_CATALOG = new Map([
-    ["account_created", "account"],
-    ["login", "account"],
-    ["logout", "account"],
-    ["failed_login", "errors"],
-    ["session_start", "gameplay"],
-    ["session_end", "gameplay"],
-    ["session_duration", "gameplay"],
-    ["jump", "movement"],
-    ["dash", "movement"],
-    ["air_jump", "movement"],
-    ["wall_jump", "movement"],
-    ["map_loaded", "engagement"],
-    ["map_completed", "engagement"],
-    ["weapon_used", "engagement"],
-    ["settings_opened", "ui"],
-    ["outfit_editor_opened", "ui"],
-    ["replay_viewed", "ui"],
-    ["first_launch", "retention"],
-    ["day_1_return", "retention"],
-    ["day_7_return", "retention"],
-    ["day_30_return", "retention"],
-    ["crash_detected", "errors"],
-    ["disconnect", "errors"],
     ["page_visit", "engagement"],
-    ["page_view", "engagement"],
-    ["download", "conversion"],
-    ["game_open", "gameplay"],
-    ["feedback_submit", "engagement"],
-    ["donation", "conversion"],
-    ["replay_save", "engagement"],
-    ["replay_share", "social"],
-    ["friend_request", "social"],
-    ["discord_join", "social"]
-])
-
-const BLOCKED_KEYS = new Set([
-    "password",
-    "pass",
-    "token",
-    "session",
-    "cookie",
-    "chat",
-    "message",
-    "text"
+    ["crash_detected", "errors"]
 ])
 
 function cleanText(value, max = 160) {
@@ -83,142 +43,38 @@
         .digest("hex")
 }
 
-function sanitizeProperties(value, depth = 0) {
-    if (!value || typeof value !== "object" || Array.isArray(value) || depth > 2) {
-        return {}
-    }
-
-    const out = {}
-    for (const [rawKey, rawValue] of Object.entries(value)) {
-        const key = cleanText(rawKey, 48)
-        if (!key || BLOCKED_KEYS.has(key.toLowerCase())) continue
-
-        if (rawValue === null || rawValue === undefined) {
-            continue
-        }
-        if (typeof rawValue === "number" && Number.isFinite(rawValue)) {
-            out[key] = rawValue
-        }
-        else if (typeof rawValue === "boolean") {
-            out[key] = rawValue
-        }
-        else if (typeof rawValue === "string") {
-            out[key] = cleanText(rawValue, 240)
-        }
-        else if (typeof rawValue === "object" && !Array.isArray(rawValue)) {
-            out[key] = sanitizeProperties(rawValue, depth + 1)
-        }
-    }
-    return out
-}
-
-function normalizeGameEvent(raw) {
-    const eventName = cleanText(raw.event_name || raw.name, 80)
-    if (!EVENT_CATALOG.has(eventName)) return null
-
-    const data = {
-        source: "game",
-        category: cleanText(raw.event_category || EVENT_CATALOG.get(eventName), 48),
-        anonymous_id: cleanText(raw.anonymous_id, 96),
-        session_id: cleanText(raw.session_id, 96),
-        client_event_id: cleanText(raw.client_event_id, 128),
-        username: cleanText(raw.username, 64),
-        app_version: cleanText(raw.app_version, 64),
-        occurred_at: cleanText(raw.occurred_at, 64),
-        ...sanitizeProperties(raw.properties || raw.event_data || {})
-    }
-
-    return {
-        eventName,
-        userId: cleanUserId(raw.account_id || raw.user_id),
-        data
-    }
-}
-
 router.post("/events", async (req, res, next) => {
     try {
-        const rawEvents = Array.isArray(req.body.events)
-            ? req.body.events
-            : [req.body]
-        const events = rawEvents.slice(0, 64)
-            .map(normalizeGameEvent)
-            .filter(Boolean)
-
-        for (const event of events) {
-            await trackEvent(event.eventName, {
-                event_data: event.data,
-                user_id: event.userId,
-                ip_address: null,
-                page_url: null
-            })
+        const rawEvents = Array.isArray(req.body?.events) ? req.body.events : [req.body]
+        let accepted = 0
+        let crashSent = false
+        let deliveryFailure = false
+        for (const raw of rawEvents.slice(0, 64)) {
+            const name = raw && (raw.event_name || raw.name)
+            if (!EVENT_CATALOG.has(name)) continue
+            if (name === "page_visit") {
+                await trackEvent("page_visit")
+                accepted++
+            } else if (name === "crash_detected" && !crashSent) {
+                crashSent = true
+                const result = await sendCrashToDiscord(raw)
+                if (result === "delivered") accepted++
+                else deliveryFailure = true
+            }
         }
-
-        res.status(202).json({
-            success: true,
-            accepted: events.length,
-            rejected: rawEvents.length - events.length
-        })
+        if (deliveryFailure && accepted === 0) {
+            return res.status(503).json({ success: false, accepted, rejected: rawEvents.length })
+        }
+        res.status(202).json({ success: true, accepted, rejected: rawEvents.length - accepted })
     }
     catch (error) {
         next(error)
     }
 })
 
-router.post("/consent", analyticsConsentRateLimit, async (req, res, next) => {
-    try {
-        const anonymousId = cleanText(req.body.anonymous_id, 96)
-        if (!anonymousId) {
-            return res.status(400).json({
-                success: false,
-                message: "anonymous_id required"
-            })
-        }
-
-        const enabled = req.body.analytics_enabled !== false
-        const permanentlyDisabled = req.body.permanently_disabled === true
-        const userId = cleanUserId(req.body.account_id || req.body.user_id)
-        const username = cleanText(req.body.username, 64)
-
-        await pool.query(
-            `
-            INSERT INTO analytics_consent (
-                anonymous_id, user_id, username, analytics_enabled,
-                permanently_disabled, source, updated_at
-            )
-            VALUES ($1, $2, $3, $4, $5, 'game', NOW())
-            ON CONFLICT (anonymous_id)
-            DO UPDATE SET
-                user_id = COALESCE(EXCLUDED.user_id, analytics_consent.user_id),
-                username = EXCLUDED.username,
-                analytics_enabled = EXCLUDED.analytics_enabled,
-                permanently_disabled = EXCLUDED.permanently_disabled,
-                updated_at = NOW()
-            `,
-            [anonymousId, userId, username, enabled, permanentlyDisabled]
-        )
-
-        await pool.query(
-            `
-            INSERT INTO analytics_audit_log (action, user_id, anonymous_id, details)
-            VALUES ('consent_updated', $1, $2, $3)
-            `,
-            [
-                userId,
-                anonymousId,
-                JSON.stringify({
-                    analytics_enabled: enabled,
-                    permanently_disabled: permanentlyDisabled,
-                    source: "game",
-                    ip_hash: requestIpHash(req)
-                })
-            ]
-        )
-
-        res.json({ success: true })
-    }
-    catch (error) {
-        next(error)
-    }
+// Older clients may still send consent updates. Do not store identifiers.
+router.post("/consent", analyticsConsentRateLimit, (req, res) => {
+    res.json({ success: true })
 })
 
 router.post("/deletion-request", deletionRequestRateLimit, async (req, res, next) => {
diff --git a/website/server/rateLimit.js b/website/server/rateLimit.js
--- a/website/server/rateLimit.js
+++ b/website/server/rateLimit.js
@@ -6,7 +6,8 @@
     const {
         windowMs = 60 * 1000,
         max = 20,
-        name = "default"
+        name = "default",
+        persist = true
     } = options
 
     if (!stores.has(name)) {
@@ -53,7 +54,7 @@
             })
         }
 
-        persistRateLimit(key, now, windowMs)
+        if (persist) persistRateLimit(key, now, windowMs)
         next()
     }
 }
diff --git a/website/src/components/Layout.jsx b/website/src/components/Layout.jsx
--- a/website/src/components/Layout.jsx
+++ b/website/src/components/Layout.jsx
@@ -13,11 +13,10 @@
     try {
       fetch("/api/game/analytics/events", {
         method: "POST",
-        credentials: "include",
+        credentials: "omit",
         headers: { "Content-Type": "application/json" },
         body: JSON.stringify({
-          event_name: "page_visit",
-          event_data: { page_url: location.pathname }
+          event_name: "page_visit"
         })
       }).catch(() => {})
     }
@@ -63,4 +62,4 @@
       <Footer />
     </div>
   )
-}
\ No newline at end of file
+}
diff --git a/website/server/crash-discord.js b/website/server/crash-discord.js
new file mode 100644
--- /dev/null
+++ b/website/server/crash-discord.js
@@ -0,0 +1,52 @@
+// Owner rule R-ANALYTICS-PRIVACY-01
+export function crashSummary(raw = {}) {
+    const version = typeof raw.app_version === "string" &&
+        /^[A-Za-z0-9][A-Za-z0-9._+-]{0,63}$/.test(raw.app_version)
+        ? raw.app_version : "unknown"
+    const code = raw.properties?.exception_code ?? raw.event_data?.exception_code
+    return {
+        version,
+        reason: Number.isInteger(code) && code > 0 && code <= 0xffffffff
+            ? "Unhandled Windows exception" : "Previous run ended uncleanly",
+        exception: Number.isInteger(code) && code > 0 && code <= 0xffffffff
+            ? `0x${code.toString(16).toUpperCase()}` : null
+    }
+}
+
+export function createCrashReporter({ env = process.env, fetchImpl = fetch, now = Date.now } = {}) {
+    let nextAllowed = 0
+    return async raw => {
+        let url
+        try { url = new URL(env.MIMITA_CRASH_DISCORD_WEBHOOK_URL) } catch { return "unconfigured" }
+        if (url.protocol !== "https:" || url.hostname !== "discord.com" || url.port ||
+            url.username || url.password || !/^\/api(?:\/v\d+)?\/webhooks\/\d+\/[A-Za-z0-9._-]+$/.test(url.pathname)) {
+            return "unconfigured"
+        }
+        const time = now()
+        if (time < nextAllowed) return "rate_limited"
+        nextAllowed = time + 30000
+        const summary = crashSummary(raw)
+        url.search = ""
+        url.searchParams.set("wait", "true")
+        try {
+            const response = await fetchImpl(url.toString(), {
+                method: "POST",
+                headers: { "Content-Type": "application/json" },
+                body: JSON.stringify({
+                    content: `MiMITA crash summary\nBuild: ${summary.version}\n${summary.reason}` +
+                        (summary.exception ? `\nException: ${summary.exception}` : ""),
+                    allowed_mentions: { parse: [] }
+                }),
+                signal: AbortSignal.timeout(5000)
+            })
+            if (response.ok) return "delivered"
+            console.error("[CRASH DISCORD] delivery failed status=", response.status)
+        } catch {
+            console.error("[CRASH DISCORD] delivery failed")
+        }
+        nextAllowed = 0
+        return "failed"
+    }
+}
+
+export const sendCrashToDiscord = createCrashReporter()
diff --git a/website/server/health.js b/website/server/health.js
new file mode 100644
--- /dev/null
+++ b/website/server/health.js
@@ -0,0 +1,87 @@
+import { Router } from "express"
+import { readFileSync, statfsSync } from "node:fs"
+
+const WARNING_USED_PERCENT = 80
+const CRITICAL_USED_PERCENT = 90
+const MIN_READY_FREE_BYTES = 5 * 1024 * 1024 * 1024
+const BACKUP_STATUS_PATH = "/var/lib/mimita-database-backup/status"
+const MAX_BACKUP_AGE_SECONDS = 26 * 60 * 60
+
+export function hasFreshVerifiedBackup(statusText, nowMs = Date.now()) {
+    const match = /^(success|failure) ([0-9]+)$/.exec(statusText.trim())
+    if (!match || match[1] !== "success") return false
+    const timestamp = Number(match[2])
+    const nowSeconds = Math.floor(nowMs / 1000)
+    return Number.isSafeInteger(timestamp) && timestamp <= nowSeconds &&
+        nowSeconds - timestamp <= MAX_BACKUP_AGE_SECONDS
+}
+
+function readStorage(rootPath, statfs) {
+    const stats = statfs(rootPath)
+    const totalBytes = stats.blocks * stats.bsize
+    const availableBytes = stats.bavail * stats.bsize
+    if (!Number.isFinite(totalBytes) || totalBytes <= 0 || !Number.isFinite(availableBytes)) {
+        throw new Error("storage-status-unavailable")
+    }
+    return {
+        usedPercent: 100 * (1 - availableBytes / totalBytes),
+        availableBytes
+    }
+}
+
+function status(res, available) {
+    return res.status(available ? 200 : 503).json({
+        status: available ? "ok" : "unavailable"
+    })
+}
+
+export function createHealthRouter({
+    pool,
+    rootPath = "/",
+    statfs = statfsSync,
+    backupStatusPath = BACKUP_STATUS_PATH,
+    now = Date.now
+} = {}) {
+    const router = Router()
+
+    router.get("/ready", async (_req, res) => {
+        try {
+            await pool.query({ text: "SELECT 1", query_timeout: 3000 })
+            const storage = readStorage(rootPath, statfs)
+            return status(res,
+                storage.availableBytes >= MIN_READY_FREE_BYTES &&
+                storage.usedPercent < WARNING_USED_PERCENT)
+        } catch {
+            return status(res, false)
+        }
+    })
+
+    router.get("/storage-warning", (_req, res) => {
+        try {
+            return status(res,
+                readStorage(rootPath, statfs).usedPercent < WARNING_USED_PERCENT)
+        } catch {
+            return status(res, false)
+        }
+    })
+
+    router.get("/storage-critical", (_req, res) => {
+        try {
+            return status(res,
+                readStorage(rootPath, statfs).usedPercent < CRITICAL_USED_PERCENT)
+        } catch {
+            return status(res, false)
+        }
+    })
+
+    router.get("/backup", (_req, res) => {
+        try {
+            return status(res, hasFreshVerifiedBackup(
+                readFileSync(backupStatusPath, "utf8"), now()))
+        } catch {
+            return status(res, false)
+        }
+    })
+
+    return router
+}
diff --git a/website/server/analytics.js b/website/server/analytics.js
--- a/website/server/analytics.js
+++ b/website/server/analytics.js
@@ -100,20 +100,16 @@
     "weapon_used"
 ]
 
-export async function trackEvent(eventName, data = {}) {
+// Owner rule R-ANALYTICS-PRIVACY-01
+export async function trackEvent(eventName) {
+    if (eventName !== "account_created" && eventName !== "page_visit") return
     try {
         await pool.query(
             `
             INSERT INTO analytics_events (event_name, event_data, user_id, ip_address, page_url)
             VALUES ($1, $2, $3, $4, $5)
             `,
-            [
-                eventName,
-                JSON.stringify(data.event_data || {}),
-                data.user_id || null,
-                data.ip_address || null,
-                data.page_url || null
-            ]
+            [eventName, "{}", null, null, null]
         )
     }
     catch (error) {
diff --git a/website/server/server.js b/website/server/server.js
--- a/website/server/server.js
+++ b/website/server/server.js
@@ -1,5 +1,6 @@
 import dotenv from "dotenv"
 dotenv.config()
+dotenv.config({ path: "/root/mimita-crash-discord.env" })
 
 import express from "express"
 import cors from "cors"
@@ -21,7 +22,8 @@
     recordFailedAttempt,
     resetFailedAttempts
 } from "./authCore.js"
-import { pool, runMigrations } from "./db.js"
+import { pool } from "./db.js"
+import { createHealthRouter } from "./health.js"
 import {
     sendAccountWelcomeEmail,
     sendNewsletterWelcomeEmail,
@@ -93,7 +95,7 @@
 const authRateLimit = createRateLimit({ windowMs: 60 * 1000, max: 10, name: "auth" })
 const adminRateLimit = createRateLimit({ windowMs: 60 * 1000, max: 20, name: "admin" })
 const newsletterRateLimit = createRateLimit({ windowMs: 60 * 1000, max: 5, name: "newsletter" })
-const gameAnalyticsRateLimit = createRateLimit({ windowMs: 60 * 1000, max: 120, name: "game_analytics" })
+const gameAnalyticsRateLimit = createRateLimit({ windowMs: 60 * 1000, max: 120, name: "game_analytics", persist: false })
 const avatarRateLimit = createRateLimit({ windowMs: 60 * 1000, max: 3, name: "avatar" })
 const feedbackRateLimit = createRateLimit({ windowMs: 60 * 1000, max: 5, name: "feedback" })
 const passwordChangeRateLimit = createRateLimit({ windowMs: 60 * 60 * 1000, max: 5, name: "password_change" })
@@ -1176,6 +1178,7 @@
 app.use("/api/admin", adminRateLimit, adminRouter)
 app.use("/api/admin/email-campaigns", adminRateLimit, emailCampaignsRouter)
 app.use("/api/debug", debugRouter)
+app.use("/api/health", createHealthRouter({ pool }))
 app.use("/api/game/analytics", gameAnalyticsRateLimit, gameAnalyticsRouter)
 app.use("/api/banner/payment", createCheckoutSessionRouter())
 app.use("/api/vip/payment", createVipCheckoutRouter())
@@ -1548,14 +1551,8 @@
     console.log("[STARTUP] SMTP configured:", Boolean(process.env.SMTP_HOST))
     console.log("-".repeat(50))
 
-    try {
-        await runMigrations()
-        console.log("[STARTUP] Migrations applied successfully")
-    }
-    catch (error) {
-        console.log("[STARTUP] Migration failed:", error.message)
-        console.log("[STARTUP] Server will start anyway. Run migrations separately if needed.")
-    }
+    // Schema changes require an independently approved migration.
+    console.log("[STARTUP] Automatic migrations disabled.")
 
     // Generate articles/news JSON from markdown files (admin editor is source of truth)
     try {
diff --git a/website/server/crash-discord.test.js b/website/server/crash-discord.test.js
new file mode 100644
--- /dev/null
+++ b/website/server/crash-discord.test.js
@@ -0,0 +1,37 @@
+import test from "node:test"
+import assert from "node:assert/strict"
+import { crashSummary, createCrashReporter } from "./crash-discord.js"
+
+const env = { MIMITA_CRASH_DISCORD_WEBHOOK_URL: "https://discord.com/api/webhooks/123/test-token" }
+
+test("crash summaries contain only bounded diagnostic fields", () => {
+    assert.deepEqual(crashSummary({ app_version: "1.2.3", username: "private",
+        properties: { exception_code: 3221225477, path: "private" } }), {
+        version: "1.2.3", reason: "Unhandled Windows exception", exception: "0xC0000005"
+    })
+    assert.deepEqual(crashSummary({ app_version: "@everyone\nsecret" }), {
+        version: "unknown", reason: "Previous run ended uncleanly", exception: null
+    })
+})
+
+test("Discord delivery excludes private fields and is rate limited", async () => {
+    const calls = []
+    const send = createCrashReporter({ env, now: () => 1000, fetchImpl: async (url, options) => {
+        calls.push({ url, options })
+        return { ok: true }
+    } })
+    assert.equal(await send({ app_version: "1.2", username: "private", session_id: "secret" }), "delivered")
+    assert.equal(await send({}), "rate_limited")
+    assert.equal(calls.length, 1)
+    assert.match(calls[0].url, /wait=true/)
+    assert.doesNotMatch(calls[0].options.body, /private|secret|session_id/)
+    assert.deepEqual(JSON.parse(calls[0].options.body).allowed_mentions, { parse: [] })
+})
+
+test("unconfigured or non-Discord endpoints never receive data", async () => {
+    let calls = 0
+    const fetchImpl = async () => { calls++; return { ok: true } }
+    assert.equal(await createCrashReporter({ env: {}, fetchImpl })({}), "unconfigured")
+    assert.equal(await createCrashReporter({ env: { MIMITA_CRASH_DISCORD_WEBHOOK_URL: "https://example.com/" }, fetchImpl })({}), "unconfigured")
+    assert.equal(calls, 0)
+})
diff --git a/website/package-lock.json b/website/package-lock.json
--- a/website/package-lock.json
+++ b/website/package-lock.json
@@ -70,7 +70,6 @@
       "integrity": "sha512-CGOfOJqWjg2qW/Mb6zNsDm+u5vFQ8DxXfbM09z69p5Z6+mE1ikP2jUXw+j42Pf1XTYED2Rni5f95npYeuwMDQA==",
       "dev": true,
       "license": "MIT",
-      "peer": true,
       "dependencies": {
         "@babel/code-frame": "^7.29.0",
         "@babel/generator": "^7.29.0",
@@ -287,6 +286,29 @@
       "dev": true,
       "license": "Apache-2.0"
     },
+    "node_modules/@emnapi/core": {
+      "version": "1.11.3",
+      "resolved": "https://registry.npmjs.org/@emnapi/core/-/core-1.11.3.tgz",
+      "integrity": "sha512-zLpS5asjEb7lq8jYLq37N6XKaE41DIexlY1rF/z4/tIl3wo13Sqm28fRyfIsKZD+NZ8mM5RoKkpW/rBcuoSZSg==",
+      "dev": true,
+      "license": "MIT",
+      "optional": true,
+      "peer": true,
+      "dependencies": {
+        "@emnapi/wasi-threads": "1.2.3",
+        "tslib": "^2.4.0"
+      }
+    },
+    "node_modules/@emnapi/runtime": {
+      "version": "1.11.3",
+      "resolved": "https://registry.npmjs.org/@emnapi/runtime/-/runtime-1.11.3.tgz",
+      "integrity": "sha512-Xz4Tpyki7XyrpbUK1jR1AhdAdaXyhhY4lZ3neLodmhpuWfy2PAQN5B46sAiU4liOXGLkHypn/qU+jvfWSCYYLA==",
+      "license": "MIT",
+      "optional": true,
+      "dependencies": {
+        "tslib": "^2.4.0"
+      }
+    },
     "node_modules/@emnapi/wasi-threads": {
       "version": "1.2.3",
       "resolved": "https://registry.npmjs.org/@emnapi/wasi-threads/-/wasi-threads-1.2.3.tgz",
@@ -294,6 +316,7 @@
       "dev": true,
       "license": "MIT",
       "optional": true,
+      "peer": true,
       "dependencies": {
         "tslib": "^2.4.0"
       }
@@ -1470,7 +1493,6 @@
       "resolved": "https://registry.npmjs.org/@types/react/-/react-19.2.14.tgz",
       "integrity": "sha512-ilcTH/UniCkMdtexkoCN0bI7pMcJDvmQFPvuPvmEaYA/NSfFTAgdUSLAoVjaRJm7+6PvcM+q1zYOwS4wTYMF9w==",
       "license": "MIT",
-      "peer": true,
       "dependencies": {
         "csstype": "^3.2.2"
       }
@@ -1542,7 +1564,6 @@
       "integrity": "sha512-UVJyE9MttOsBQIDKw1skb9nAwQuR5wuGD3+82K6JgJlm/Y+KI92oNsMNGZCYdDsVtRHSak0pcV5Dno5+4jh9sw==",
       "dev": true,
       "license": "MIT",
-      "peer": true,
       "bin": {
         "acorn": "bin/acorn"
       },
@@ -1696,7 +1717,6 @@
         }
       ],
       "license": "MIT",
-      "peer": true,
       "dependencies": {
         "baseline-browser-mapping": "^2.10.12",
         "caniuse-lite": "^1.0.30001782",
@@ -2220,7 +2240,6 @@
       "integrity": "sha512-loXy6bWOoP3EP6JA7jo6p5jMpBJmHmsNZM5SFRHLdh1MGOPurMnNBj4ZlAbaqUAaQWbCr7jHV4P7gzAyryZWkQ==",
       "dev": true,
       "license": "MIT",
-      "peer": true,
       "dependencies": {
         "@eslint-community/eslint-utils": "^4.8.0",
         "@eslint-community/regexpp": "^4.12.2",
@@ -4858,7 +4877,6 @@
       "resolved": "https://registry.npmjs.org/pg/-/pg-8.21.0.tgz",
       "integrity": "sha512-AUP1EYJuHraQGsVoCQVIcM7TEJVGtDzxWtGFZd8rds9d+CCXlU5Js1rYgfLNvxy9iJrpHjGrRjoi/3BT9fRyiA==",
       "license": "MIT",
-      "peer": true,
       "dependencies": {
         "pg-connection-string": "^2.13.0",
         "pg-pool": "^3.14.0",
@@ -4956,7 +4974,6 @@
       "integrity": "sha512-QP88BAKvMam/3NxH6vj2o21R6MjxZUAd6nlwAS/pnGvN9IVLocLHxGYIzFhg6fUQ+5th6P4dv4eW9jX3DSIj7A==",
       "dev": true,
       "license": "MIT",
-      "peer": true,
       "engines": {
         "node": ">=12"
       },
@@ -5119,7 +5136,6 @@
       "resolved": "https://registry.npmjs.org/react/-/react-19.2.6.tgz",
       "integrity": "sha512-sfWGGfavi0xr8Pg0sVsyHMAOziVYKgPLNrS7ig+ivMNb3wbCBw3KxtflsGBAwD3gYQlE/AEZsTLgToRrSCjb0Q==",
       "license": "MIT",
-      "peer": true,
       "engines": {
         "node": ">=0.10.0"
       }
@@ -5129,7 +5145,6 @@
       "resolved": "https://registry.npmjs.org/react-dom/-/react-dom-19.2.6.tgz",
       "integrity": "sha512-0prMI+hvBbPjsWnxDLxlCGyM8PN6UuWjEUCYmZhO67xIV9Xasa/r/vDnq+Xyq4Lo27g8QSbO5YzARu0D1Sps3g==",
       "license": "MIT",
-      "peer": true,
       "dependencies": {
         "scheduler": "^0.27.0"
       },
@@ -6083,7 +6098,6 @@
       "integrity": "sha512-MFtjBYgzmSxmgA4RAfjIyXWpGe1oALnjgUTzzV7QLx/TKxCzjtMH6Fd9/eVK+5Fg1qNoz5VAwsmMs/NofrmJvw==",
       "dev": true,
       "license": "MIT",
-      "peer": true,
       "dependencies": {
         "lightningcss": "^1.32.0",
         "picomatch": "^4.0.4",
@@ -6233,7 +6247,6 @@
       "integrity": "sha512-ytENFjIJFl2UwYglde2jchW2Hwm4GJFLDiSXWdTrJQBIN9Fcyp7n4DhxJEiWNAJMV1/BqWfW/kkg71UDcHJyTQ==",
       "dev": true,
       "license": "MIT",
-      "peer": true,
       "funding": {
         "url": "https://github.com/sponsors/colinhacks"
       }
`````


## File: `deploy/test_website_bootstrap.py`

Before, no text at line 1.

After, lines 1–53
`````text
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
`````


## File: `website/package-lock.json`

Before, lines 73–73
`````text
      "peer": true,
`````

After, no text at line 73.

Before, no text at line 290.

After, lines 289–311
`````text
    "node_modules/@emnapi/core": {
      "version": "1.11.3",
      "resolved": "https://registry.npmjs.org/@emnapi/core/-/core-1.11.3.tgz",
      "integrity": "sha512-zLpS5asjEb7lq8jYLq37N6XKaE41DIexlY1rF/z4/tIl3wo13Sqm28fRyfIsKZD+NZ8mM5RoKkpW/rBcuoSZSg==",
      "dev": true,
      "license": "MIT",
      "optional": true,
      "peer": true,
      "dependencies": {
        "@emnapi/wasi-threads": "1.2.3",
        "tslib": "^2.4.0"
      }
    },
    "node_modules/@emnapi/runtime": {
      "version": "1.11.3",
      "resolved": "https://registry.npmjs.org/@emnapi/runtime/-/runtime-1.11.3.tgz",
      "integrity": "sha512-Xz4Tpyki7XyrpbUK1jR1AhdAdaXyhhY4lZ3neLodmhpuWfy2PAQN5B46sAiU4liOXGLkHypn/qU+jvfWSCYYLA==",
      "license": "MIT",
      "optional": true,
      "dependencies": {
        "tslib": "^2.4.0"
      }
    },
`````

Before, no text at line 297.

After, lines 319–319
`````text
      "peer": true,
`````

Before, lines 1473–1473
`````text
      "peer": true,
`````

After, no text at line 1496.

Before, lines 1545–1545
`````text
      "peer": true,
`````

After, no text at line 1567.

Before, lines 1699–1699
`````text
      "peer": true,
`````

After, no text at line 1720.

Before, lines 2223–2223
`````text
      "peer": true,
`````

After, no text at line 2243.

Before, lines 4861–4861
`````text
      "peer": true,
`````

After, no text at line 4880.

Before, lines 4959–4959
`````text
      "peer": true,
`````

After, no text at line 4977.

Before, lines 5122–5122
`````text
      "peer": true,
`````

After, no text at line 5139.

Before, lines 5132–5132
`````text
      "peer": true,
`````

After, no text at line 5148.

Before, lines 6086–6086
`````text
      "peer": true,
`````

After, no text at line 6101.

Before, lines 6236–6236
`````text
      "peer": true,
`````

After, no text at line 6250.


## File: `docs/specs/website/website-runtime-separation.md`

Before, no text at line 1.

After, lines 1–53
`````text
# Website runtime separation

## Intent and owners

The first isolated website release preserves the live website's behavior and
persistent data while applying the approved analytics privacy change.
`deploy/website_bootstrap.py` builds the release from the exact live Git
revision and a reviewed, website-only patch. The existing release preflight
continues to govern ordinary releases. No game files or migrations are deployed.

## Release contract

The base must match the live checkout's clean tracked state. The patch may
change only its explicit allowlist. Build the frontend from those exact inputs.
Package the API, built frontend, package lock and manifest. Install production
dependencies on Linux. Link the existing environment, avatars and article
directory. Keep the legacy checkout intact for rollback.

Disable automatic migrations in the bootstrap API. Verify database readiness
with a read-only query. Activate the release through a stable symlink, restart
only the website API, and reload nginx after validating its configuration.
Restore the previous PM2 and nginx configuration on failed readiness.

The optional crash credential is read from the root-only staged file. It never
enters the archive or manifest. Without it, crash delivery remains disabled
and reports an unavailable status.

## Evidence

Require a matching manifest, no paths outside the website runtime, a clean
frontend build, API and nginx health, an invalid-login 401, unchanged persistent
paths, and sufficient disk headroom. Crash delivery needs a separate confirmed
Discord post. Failed activation must restore the prior service and nginx root.
The package must contain the built index and assets. Verify the nginx worker can
read the index and compare the origin response with the packaged index before
accepting a public-edge response, which may be cached.

## Decision log

- 2026-12-27, context `ctx-533d01ca7fe8`, issue `issue-260667351e04`.
  The user asked to finish the pending privacy and hosting work. The live
  revision predates unrelated website features and schema changes. Use a
  narrowly reviewed bootstrap patch against the live revision to avoid
  activating those unrelated changes. Preserve the old checkout for rollback.
- 2026-12-27, issue `issue-260667351e04`. The initial package omitted the built
  frontend because the source-archive filter excluded `dist`. Restore the
  explicit runtime inclusion and verify nginx origin content before acceptance.

- 2026-12-27, issue `issue-260667351e04`. Release
  `55d63f0618dff8d81013ca958ca2902824127958` is active. The origin index
  matched the package, the public assets and readiness endpoint returned
  HTTP 200, and a labeled crash test was delivered. Preserve the legacy
  checkout while persistent links and rollback still depend on it.
`````


## File: `docs/operations/website-agent-deployment.md`

Before, lines 34–34
`````text
**Current setup status:** the local allowlist/package preflight exists, but the live website-only activation path is not yet established or validated. Do not use an ad hoc remote script or claim agents can deploy live until that setup is implemented and reviewed. The inspected source range also contains a SQL migration, which this authorization excludes.
`````

After, lines 34–36
`````text
The initial separation uses the pinned bootstrap procedure in
`docs/specs/website/website-runtime-separation.md`. The ordinary release
preflight continues to reject migrations and non-website changes.
`````

Before, lines 149–154
`````text
The currently active PM2 process runs from
`/root/mimita-site/website`, and nginx serves
`/root/mimita-site/website/dist`. That checkout is the monorepo, contains 854
tracked game source files, and also has untracked production backups/content.
Do not update it with `git pull`, and do not clean or relocate it as part of a
routine website release.
`````

After, lines 151–160
`````text
Build the initial package with
`python -m deploy.website_bootstrap --source <pushed-sha> --branch <branch>`.
The pinned live base and reviewed patch isolate the privacy changes from
unrelated features and migrations. Transfer the archive, manifest and exact
committed activation helper to a root-only staging directory. Run the helper's
`stage` action with the source and archive digest, then its `activate` action.
Activation checks the live revision, persistent paths, disk floor and PM2 state,
and restores the previous API and nginx configuration if readiness fails.
Record the manifest and readiness results. Never transfer credentials in the
archive. The crash webhook can be staged through the separate hidden prompt.
`````

Before, lines 156–163
`````text
Before the first website-only release can go live, establish an isolated
runtime release root under `/root/mimita-site` containing only the allowlisted
website package. Keep a persistent shared directory for the current `.env`,
avatar uploads, and admin-authored articles; inspect exact live paths read-only
and link the release to those same paths without copying their contents. Keep
the existing monorepo clone intact as a rollback/reference until the new
runtime, nginx root, and PM2 process are proven healthy. Do not delete that
legacy checkout under this authorization.
`````

After, lines 162–170
`````text
The initial live PM2 process ran from `/root/mimita-site/website`, with nginx
serving its built frontend. That monorepo contains tracked game sources and
untracked production content. Do not update it with `git pull` or clean it
as part of a routine website release.

The separated runtime lives under `/root/mimita-site-live`. Its environment
and article links still refer to the legacy checkout, and uploads retain
their existing path. Preserve the legacy checkout for rollback and these
dependencies until a separate migration is authorized and verified.
`````

Before, no text at line 178.

After, lines 185–196
`````text

## Initial separation result

The active release is `55d63f0618dff8d81013ca958ca2902824127958`, with archive
SHA-256 `3998b62b4f584b93127dfac0fcbcdd8851f5c9fc4e565bba8c8958ed851e961d`.
The activation helper at `113989c099de8caf49915c4dde7b3eb018ece2e4` waits for
nginx workers to serve the packaged index. The VPS reported the new PM2
working directory and nginx root, and the origin index matched the package.
The public homepage, JS, CSS and readiness endpoint returned HTTP 200.
A labeled crash test was accepted after Discord delivery; sampled paused
gameplay events were rejected. Earlier failed activations were rolled back.
No legacy checkout or historical analytics rows were deleted.
`````

