"""Stage a pinned website API replacement without copying the full runtime."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import time

ROOT = Path("/root/mimita-site-live")
BASE = "ebcdf102ee0022e67db710f96a73d4919ad3ff9d"
TARGET = "website/server/gameAnalytics.js"
OLD_HASH = "d9df1e3fbd078809619d8423796a5f2cb6b0c4d4942e3daab74c4ea2c3e18354"
FLOOR = 5 * 1024**3
GENERATED = {f"website/{folder}/{name}.generated.json"
             for folder in ("public", "dist") for name in ("articles", "news")}


def sha(value):
    if not re.fullmatch(r"[0-9a-f]{40}", value):
        raise ValueError("invalid commit")
    return value


def digest(data):
    return hashlib.sha256(data).hexdigest()


def run(args):
    return subprocess.check_output(args, stderr=subprocess.PIPE)


def check_entries(root, entries):
    for entry in entries:
        name = entry["path"]
        path = root / name
        if (not name.startswith(("website/", "content/")) or
                ".." in Path(name).parts or path.is_symlink() or
                not path.is_file() or
                (not (name in GENERATED and entry.get("mutable_generated"))
                 and digest(path.read_bytes()) != entry["sha256"])):
            raise ValueError("runtime entry mismatch: " + name)


def build(source, branch, out):
    source = sha(source)
    run(["git", "fetch", "--quiet", "origin", branch])
    run(["git", "merge-base", "--is-ancestor", source, "origin/" + branch])
    data = run(["git", "show", source + ":" + TARGET])
    out.mkdir(parents=True, exist_ok=True)
    (out / "gameAnalytics.js").write_bytes(data)
    manifest = {"base": BASE, "source": source, "path": TARGET,
                "old_sha256": OLD_HASH, "sha256": digest(data)}
    (out / "manifest.json").write_text(json.dumps(manifest, indent=2), encoding="utf-8")
    print(json.dumps(manifest))


def stage(source, incoming, manifest_hash):
    source = sha(source)
    manifest_bytes = (incoming / "manifest.json").read_bytes()
    if digest(manifest_bytes) != manifest_hash:
        raise ValueError("manifest hash")
    m = json.loads(manifest_bytes)
    data = (incoming / "gameAnalytics.js").read_bytes()
    if (m["base"] != BASE or m["source"] != source or m["path"] != TARGET or
            m["old_sha256"] != OLD_HASH or digest(data) != m["sha256"]):
        raise ValueError("artifact identity")
    old = (ROOT / "current").resolve()
    if old != ROOT / "releases" / BASE:
        raise ValueError("active release changed")
    prior = json.loads((old / "release-manifest.json").read_text())
    check_entries(old, prior["entries"])
    matches = [e for e in prior["entries"] if e["path"] == TARGET]
    if len(matches) != 1 or matches[0]["sha256"] != OLD_HASH:
        raise ValueError("baseline file changed")
    dest = ROOT / "releases" / source
    if dest.exists() or dest.is_symlink():
        raise ValueError("release exists")
    # Account for new directory blocks and a small working reserve.
    directories = sum(1 for p in old.rglob("*") if p.is_dir() and not p.is_symlink())
    required = directories * 8192 + len(data) + 1024**2
    if shutil.disk_usage(ROOT).free < FLOOR + required:
        raise ValueError("disk headroom")
    shutil.copytree(old, dest, symlinks=True, copy_function=os.link)
    target = dest / TARGET
    target.unlink()
    with target.open("xb") as stream:
        stream.write(data)
    target.chmod(0o644)
    run(["node", "--check", str(target)])
    entries = [{**e, "sha256": m["sha256"]} if e["path"] == TARGET else e
               for e in prior["entries"]]
    combined = {**prior, "base": BASE, "source": source,
                "backend_only": True, "frontend_only": False, "entries": entries}
    manifest = dest / "release-manifest.json"
    manifest.unlink()
    fd = os.open(manifest, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600)
    with os.fdopen(fd, "w") as stream:
        json.dump(combined, stream, indent=2)
    check_entries(dest, entries)
    if shutil.disk_usage(ROOT).free < FLOOR:
        raise ValueError("disk floor")
    print("staged", source, "free", shutil.disk_usage(ROOT).free)


def switch(target):
    tmp = ROOT / ".current-next"
    if os.path.lexists(tmp):
        raise ValueError("temporary symlink exists")
    tmp.symlink_to(target, target_is_directory=True)
    os.replace(tmp, ROOT / "current")


def ready(release):
    for _ in range(20):
        try:
            processes = json.loads(run(["pm2", "jlist"]))
            app = next(p["pm2_env"] for p in processes if p["name"] == "mimita-api")
            pid = next(p["pid"] for p in processes if p["name"] == "mimita-api")
            cwd = Path("/proc") / str(pid) / "cwd"
            if app["status"] != "online" or cwd.resolve() != release / "website":
                raise RuntimeError("process identity")
            for url in ("http://127.0.0.1:3002/api/health/ready",
                        "https://mimita.fun/api/health/ready"):
                status = run(["curl", "-fsS", "--max-time", "5", "-o", os.devnull,
                              "-w", "%{http_code}", url])
                if status != b"200":
                    raise RuntimeError("readiness")
            return
        except (OSError, RuntimeError, StopIteration, subprocess.CalledProcessError):
            time.sleep(1)
    raise RuntimeError("readiness failed")


def detach_generated(old, dest, manifest):
    # The API rewrites these files on startup. Never leave shared hard links.
    entries = manifest["entries"]
    check_entries(dest, [e for e in entries if e["path"] not in GENERATED])
    for name in GENERATED:
        original, target = old / name, dest / name
        if not original.is_file() or original.is_symlink() or target.is_symlink():
            raise ValueError("generated file identity")
        data = original.read_bytes()
        temporary = target.with_name(target.name + ".release-next")
        with temporary.open("xb") as stream:
            stream.write(data)
        os.replace(temporary, target)
    manifest["entries"] = [
        {**e, "sha256": digest((dest / e["path"]).read_bytes()), "mutable_generated": True}
        if e["path"] in GENERATED else e for e in entries
    ]
    temporary = dest / "release-manifest.next"
    with temporary.open("x") as stream:
        json.dump(manifest, stream, indent=2)
    temporary.chmod(0o600)
    os.replace(temporary, dest / "release-manifest.json")


def activate(source, expected_hash):
    source = sha(source)
    old = (ROOT / "current").resolve()
    dest = ROOT / "releases" / source
    if old != ROOT / "releases" / BASE or shutil.disk_usage(ROOT).free < FLOOR:
        raise ValueError("active release or disk changed")
    m = json.loads((dest / "release-manifest.json").read_text())
    if m.get("base") != BASE or m.get("source") != source or not m.get("backend_only"):
        raise ValueError("staged identity")
    if digest((dest / TARGET).read_bytes()) != expected_hash:
        raise ValueError("target hash")
    detach_generated(old, dest, m)
    check_entries(dest, m["entries"])
    switch(dest)
    try:
        run(["pm2", "restart", "mimita-api"])
        ready(dest)
        if shutil.disk_usage(ROOT).free < FLOOR:
            raise RuntimeError("disk floor")
    except Exception:
        switch(old)
        run(["pm2", "restart", "mimita-api"])
        ready(old)
        raise
    print("activated", source, "previous", old.name)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    sub = parser.add_subparsers(dest="action", required=True)
    b = sub.add_parser("build")
    b.add_argument("--source", required=True)
    b.add_argument("--branch", required=True)
    b.add_argument("--out", type=Path, required=True)
    s = sub.add_parser("stage")
    s.add_argument("--source", required=True)
    s.add_argument("--incoming", type=Path, required=True)
    s.add_argument("--manifest-hash", required=True)
    a = sub.add_parser("activate")
    a.add_argument("--source", required=True)
    a.add_argument("--target-hash", required=True)
    args = parser.parse_args()
    if args.action == "build":
        build(args.source, args.branch, args.out)
    elif args.action == "stage":
        stage(args.source, args.incoming, args.manifest_hash)
    else:
        activate(args.source, args.target_hash)
