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
