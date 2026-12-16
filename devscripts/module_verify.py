"""Immutable, cached verification for independent C++ module targets.

The whole-game dev-loop remains the integration builder. This tool compiles only
declared dependency-closed module targets from a frozen byte snapshot, so an
unrelated source error cannot block or mutate an independent verification.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import os
import shutil
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
MANIFEST = ROOT / "config" / "module-targets.json"
CACHE = ROOT / "build" / "modules"


def digest_bytes(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def snapshot(root: Path, target: dict) -> dict:
    files = {}
    blobs = {}
    names = list(target["sources"] + target.get("headers", []))
    for directory in target.get("include_dirs", []):
        base = root / directory
        for path in sorted(base.rglob("*")):
            if path.is_file():
                names.append(path.relative_to(root).as_posix())
    for name in names:
        data = (root / name).read_bytes()  # read once: later edits cannot alter inputs
        files[name] = digest_bytes(data)
        blobs[name] = data
    identity = digest_bytes(json.dumps({
        "files": files, "compiler": target.get("compiler", "g++"),
        "flags": target.get("flags", ["-std=c++20", "-O2"]),
    }, sort_keys=True).encode())
    return {"identity": identity, "files": files, "blobs": blobs}


def verify(name: str, root: Path = ROOT, use_cache: bool = True) -> dict:
    targets = json.loads((root / "config" / "module-targets.json").read_text(encoding="utf-8"))
    if name not in targets:
        raise SystemExit(f"unknown module target: {name}")
    target = targets[name]
    snap = snapshot(root, target)
    out = CACHE / name / snap["identity"]
    exe = out / (name + (".exe" if os.name == "nt" else ""))
    record_path = out / "record.json"
    if use_cache and exe.exists() and record_path.exists():
        record = json.loads(record_path.read_text(encoding="utf-8"))
        record["cache_hit"] = True
        return record
    out.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="mimita-module-") as td:
        temp = Path(td)
        # Materialize only the frozen bytes, never a live-tree path.
        for rel, data in snap["blobs"].items():
            dest = temp / rel
            dest.parent.mkdir(parents=True, exist_ok=True)
            dest.write_bytes(data)
        compiler = shutil.which(target.get("compiler", "g++"))
        if not compiler:
            raise SystemExit("g++ not found for module verification")
        cmd = [compiler, *target.get("flags", ["-std=c++20", "-O2"]),
               "-I", str(temp / "src"), "-I", str(temp / "include"), "-I", str(temp),
               *[str(temp / s) for s in target["sources"]], "-o", str(exe)]
        env = dict(os.environ)
        env["PATH"] = str(Path(compiler).parent) + os.pathsep + env.get("PATH", "")
        proc = subprocess.run(cmd, cwd=temp, env=env, capture_output=True, text=True, timeout=180)
    if proc.returncode != 0:
        raise SystemExit(f"module {name} compile failed:\n{proc.stdout}\n{proc.stderr}")
    run_env = dict(os.environ)
    compiler = shutil.which(target.get("compiler", "g++"))
    if compiler:
        run_env["PATH"] = str(Path(compiler).parent) + os.pathsep + run_env.get("PATH", "")
    for key, value in target.get("env", {}).items():
        run_env[key] = str(value).replace("{root}", str(root.resolve()))
    run = subprocess.run([str(exe)], capture_output=True, text=True, timeout=120,
                         env=run_env)
    record = {
        "target": name, "snapshot": snap["identity"], "files": snap["files"],
        "compile_ok": True, "test_exit": run.returncode,
        "test_output": run.stdout.strip(), "cache_hit": False,
    }
    record_path.write_text(json.dumps(record, indent=2) + "\n", encoding="utf-8")
    if run.returncode != 0:
        raise SystemExit(f"module {name} tests failed:\n{run.stdout}\n{run.stderr}")
    return record


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("target")
    ap.add_argument("--no-cache", action="store_true")
    args = ap.parse_args()
    print(json.dumps(verify(args.target, use_cache=not args.no_cache), indent=2))


if __name__ == "__main__":
    main()
