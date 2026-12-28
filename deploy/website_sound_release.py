"""Build and activate the portfolio frontend while preserving the live API.

Build from a pushed commit. Run stage and activate on the website host as root.
The previous runtime is retained for rollback.
"""

import argparse
import hashlib
import io
import json
import os
from pathlib import Path, PurePosixPath
import re
import shutil
import subprocess
import tarfile
import tempfile
import time

BASE = "724644f8fea150f038493857cf893d76729bf3c4"
FRONTEND_BASE = "f94b5636ff3431806b91e4966f85d2ecaa38a738"
ROOT = Path("/root/mimita-site-live")
FLOOR = 5 * 1024**3
PATCH = "deploy/website-privacy-bootstrap.patch"
PORTFOLIO_FILES = (
    "website/src/pages/Portfolio.jsx",
    "website/src/styles/portfolio.css",
    "website/src/data/portfolio-motion.js",
    "website/src/assets/backroomswall.png",
    "website/src/audio/site-sound.js",
    "website/src/audio/useSiteSound.js",
    "website/src/components/SiteSound.jsx",
    "website/src/components/dream/Audio.jsx",
    "website/src/pages/AimTestV1.jsx",
    "website/src/pages/ChiliRace.jsx",
)


def run(args, **kwargs):
    return subprocess.check_output(args, **kwargs)


def digest(data):
    return hashlib.sha256(data).hexdigest()


def sha(value):
    if not re.fullmatch(r"[0-9a-f]{40}", value or ""):
        raise ValueError("invalid commit")
    return value


def frontend_path(name):
    p = PurePosixPath(name)
    return (not p.is_absolute() and ".." not in p.parts
            and name.startswith("website/dist/") and len(p.parts) > 2)


def build(source, branch, out):
    source = sha(source)
    from deploy.website_release import require_pushed
    require_pushed(Path.cwd(), source, branch, fetch=True)

    def git(*args):
        return run(["git", *args])

    changed = git("diff", "--name-only", BASE, source, "--", "website").decode().splitlines()
    allowed = ("website/src/", "website/public/", "website/scripts/")
    if not changed or any(not (p.startswith(allowed) or p == "website/.gitignore") for p in changed):
        raise ValueError("website changes must be frontend-only")
    patch = git("show", f"{BASE}:{PATCH}")
    patch_hash = digest(patch)
    with tempfile.TemporaryDirectory(prefix="mimita-portfolio-release-") as temporary:
        root = Path(temporary)
        archive = git("archive", "--format=tar", FRONTEND_BASE, "website")
        with tarfile.open(fileobj=io.BytesIO(archive)) as tar:
            for item in tar:
                if item.isdir():
                    continue
                if not item.isfile() or not item.name.startswith("website/") or ".." in PurePosixPath(item.name).parts:
                    raise ValueError("unsafe source archive")
                dest = root / item.name
                dest.parent.mkdir(parents=True, exist_ok=True)
                dest.write_bytes(tar.extractfile(item).read())
        # Preserve the live bootstrap's frontend privacy change.
        subprocess.run(["git", "apply", "--include=website/src/components/Layout.jsx", "-"],
                       input=patch, cwd=root, check=True)
        tree = git("ls-tree", "-r", "--name-only", source, "--",
                   *PORTFOLIO_FILES, "website/src/assets/portfolio-clips", "website/public").decode().splitlines()
        files = [p for p in tree if p in PORTFOLIO_FILES
                 or p.startswith("website/src/assets/portfolio-clips/")
                 or p.startswith("website/public/portfolio-")]
        if not set(PORTFOLIO_FILES).issubset(files):
            raise ValueError("missing portfolio source")
        for name in files:
            dest = root / name
            dest.parent.mkdir(parents=True, exist_ok=True)
            dest.write_bytes(git("show", f"{source}:{name}"))
        main = root / "website/src/main.jsx"
        text = main.read_text(encoding="utf-8")
        anchor = 'import Home from "./pages/Home"'
        route = '<Route path="/jorj1357" element={<Jorj />} />'
        if text.count(anchor) != 1 or text.count(route) != 1:
            raise ValueError("unexpected live route source")
        text = text.replace(anchor, 'import Portfolio from "./pages/Portfolio"\n' + anchor)
        text = text.replace(route, route + '\n        <Route path="/jorj1357/portfolio" element={<Portfolio />} />')
        main.write_text(text, encoding="utf-8")
        artist = root / "website/src/pages/Socials-jorj.jsx"
        text = artist.read_text(encoding="utf-8")
        anchor = '<div className="socialsLinks">'
        if text.count(anchor) != 1:
            raise ValueError("unexpected artist page")
        text = text.replace(anchor, anchor + '\n          <a className="socialLink" href="/jorj1357/portfolio">Portfolio ↗</a>')
        artist.write_text(text, encoding="utf-8")
        npm = shutil.which("npm")
        if not npm:
            raise RuntimeError("npm unavailable")
        website = root / "website"
        subprocess.run([npm, "ci", "--no-audit", "--no-fund"], cwd=website, check=True)
        subprocess.run([npm, "run", "build"], cwd=website, check=True)
        dist = website / "dist"
        out.mkdir(parents=True, exist_ok=True)
        archive_path = out / f"portfolio-frontend-{source}.tar.gz"
        entries = []
        with tarfile.open(archive_path, "w:gz") as tar:
            for path in sorted(dist.rglob("*")):
                if not path.is_file():
                    continue
                name = "website/dist/" + path.relative_to(dist).as_posix()
                data = path.read_bytes()
                info = tarfile.TarInfo(name)
                info.size, info.mode = len(data), 0o644
                tar.addfile(info, io.BytesIO(data))
                entries.append({"path": name, "sha256": digest(data)})
        manifest = {"base": BASE, "source": source, "patch_sha256": patch_hash,
                    "archive_sha256": digest(archive_path.read_bytes()), "entries": entries}
        manifest_path = out / f"portfolio-frontend-{source}.json"
        manifest_path.write_text(json.dumps(manifest, indent=2), encoding="utf-8")
        print(json.dumps({"archive": str(archive_path), "manifest": str(manifest_path),
                          "sha256": manifest["archive_sha256"], "entries": len(entries)}))


def active():
    current = ROOT / "current"
    if not current.is_symlink():
        raise ValueError("current is not a symlink")
    release = current.resolve()
    if release.parent != (ROOT / "releases").resolve():
        raise ValueError("current outside releases")
    return release


def check_entries(release, entries):
    for entry in entries:
        name = entry["path"]
        p = release / name
        if (PurePosixPath(name).is_absolute() or ".." in PurePosixPath(name).parts
                or p.is_symlink() or not p.is_file() or digest(p.read_bytes()) != entry["sha256"]):
            raise ValueError("runtime entry mismatch: " + name)


def stage(source, archive, manifest, expected):
    source = sha(source)
    old = active()
    if old.name != BASE or source == BASE:
        raise ValueError("unexpected active release")
    m = json.loads(manifest.read_text(encoding="utf-8"))
    prior = json.loads((old / "release-manifest.json").read_text())
    if (m["base"] != BASE or m["source"] != source or m["archive_sha256"] != expected
            or m["patch_sha256"] != prior["patch_sha256"]
            or digest(archive.read_bytes()) != expected):
        raise ValueError("release identity mismatch")
    entries = {e["path"]: e["sha256"] for e in m["entries"]}
    if len(entries) != len(m["entries"]) or not all(frontend_path(p) for p in entries):
        raise ValueError("invalid frontend manifest")
    if "website/dist/index.html" not in entries or not any(p.endswith(".js") for p in entries):
        raise ValueError("missing frontend")
    inherited = [e for e in prior["entries"] if not e["path"].startswith("website/dist/")]
    check_entries(old, inherited)
    prior_entries = {e["path"]: e["sha256"] for e in prior["entries"] if frontend_path(e["path"])}
    reused = {name for name, checksum in entries.items() if prior_entries.get(name) == checksum}
    check_entries(old, [{"path": name, "sha256": entries[name]} for name in reused])
    # Unchanged files are hard-linked from the verified active release.
    with tarfile.open(archive) as tar:
        extracted_bytes = sum(item.size for item in tar if item.isfile() and item.name not in reused)
    if shutil.disk_usage(ROOT).free < FLOOR + extracted_bytes + 16 * 1024**2:
        raise ValueError("disk headroom")
    dest = ROOT / "releases" / source
    if dest.exists() or dest.is_symlink():
        raise ValueError("release already exists")
    with tarfile.open(archive) as tar:
        members = {}
        for item in tar:
            if not item.isfile() or item.name not in entries or item.name in members:
                raise ValueError("invalid archive member")
            data = tar.extractfile(item).read()
            if digest(data) != entries[item.name]:
                raise ValueError("archive entry mismatch")
            members[item.name] = data
        if members.keys() != entries.keys():
            raise ValueError("missing archive entries")
    def ignore(directory, names):
        if Path(directory) == old:
            return ["release-manifest.json"]
        if Path(directory) == old / "website":
            return ["dist"]
        return []
    # Files in the inherited runtime are immutable. Never write through a link.
    shutil.copytree(old, dest, symlinks=True, copy_function=os.link, ignore=ignore)
    for name, data in members.items():
        path = dest / name
        path.parent.mkdir(parents=True, exist_ok=True)
        if name in reused:
            os.link(old / name, path)
        else:
            with path.open("xb") as stream:
                stream.write(data)
            path.chmod(0o644)
    combined = {**m, "entries": inherited + m["entries"], "frontend_only": True}
    fd = os.open(dest / "release-manifest.json", os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600)
    with os.fdopen(fd, "w") as stream:
        json.dump(combined, stream, indent=2)
    check_entries(dest, combined["entries"])
    if shutil.disk_usage(ROOT).free < FLOOR:
        raise ValueError("disk floor")
    print("staged", source)


def switch(target):
    temporary = ROOT / ".current-next"
    if temporary.exists() or temporary.is_symlink():
        raise ValueError("temporary symlink exists")
    temporary.symlink_to(target, target_is_directory=True)
    os.replace(temporary, ROOT / "current")


def verify_live(release):
    index = (release / "website/dist/index.html").read_bytes()
    match = re.search(rb'src="(/assets/[^"]+\.js)"', index)
    if not match:
        raise ValueError("index script missing")
    asset = match.group(1).decode()
    js = (release / "website/dist" / asset.lstrip("/")).read_bytes()
    for _ in range(15):
        try:
            origin = run(["curl", "-fsS", "--resolve", "mimita.fun:443:127.0.0.1",
                          "https://mimita.fun/?release=" + release.name], timeout=10)
            public = run(["curl", "-fsS", "https://mimita.fun/jorj1357/portfolio?release=" + release.name],
                         timeout=15)
            public_js = run(["curl", "-fsS", "https://mimita.fun" + asset], timeout=15)
            ready = run(["curl", "-fsS", "http://127.0.0.1:3002/api/health/ready"], timeout=10)
            if digest(origin) == digest(index) == digest(public) and digest(public_js) == digest(js) and ready:
                return
        except (subprocess.CalledProcessError, subprocess.TimeoutExpired):
            pass
        time.sleep(1)
    raise RuntimeError("origin, public frontend or API readiness failed")


def activate(source):
    source = sha(source)
    old = active()
    if old.name != BASE:
        raise ValueError("active release changed")
    new = ROOT / "releases" / source
    m = json.loads((new / "release-manifest.json").read_text())
    if m.get("source") != source or m.get("base") != BASE or not m.get("frontend_only"):
        raise ValueError("unexpected staged release")
    check_entries(new, m["entries"])
    if shutil.disk_usage(ROOT).free < FLOOR:
        raise ValueError("disk floor")
    subprocess.run(["nginx", "-t"], check=True)
    switch(new)
    try:
        verify_live(new)
    except Exception:
        switch(old)
        verify_live(old)
        raise
    print("activated", source, "previous", old.name)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    sub = parser.add_subparsers(dest="action", required=True)
    b = sub.add_parser("build")
    b.add_argument("--source", required=True)
    b.add_argument("--branch", required=True)
    b.add_argument("--out", type=Path, default=Path(".dev/website-releases"))
    s = sub.add_parser("stage")
    s.add_argument("--source", required=True)
    s.add_argument("--archive", type=Path, required=True)
    s.add_argument("--manifest", type=Path, required=True)
    s.add_argument("--digest", required=True)
    a = sub.add_parser("activate")
    a.add_argument("--source", required=True)
    args = parser.parse_args()
    if args.action == "build":
        build(args.source, args.branch, args.out)
    else:
        if not hasattr(os, "geteuid") or os.geteuid() != 0:
            raise SystemExit("root required")
        if args.action == "stage":
            stage(args.source, args.archive, args.manifest, args.digest)
        else:
            activate(args.source)
