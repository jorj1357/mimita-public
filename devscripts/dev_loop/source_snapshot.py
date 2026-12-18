"""Fast source-snapshot fingerprint for build request deduplication.

Rule: R-DEVLOOP-BUILD-DEDUPE-01.
Uses the canonical source manifest revision (the same revision the whole-game
DLL build records in build/game/current.json) with a bounded git/file fallback
for minimal test trees.
"""

from __future__ import annotations

import hashlib
import json
import os
import subprocess
from pathlib import Path

from .process import hidden_subprocess_kwargs

_CACHE_REL = Path(".dev") / "source-hash-cache.json"


def _fallback_fingerprint(root: Path) -> str:
    digest = hashlib.sha256()
    try:
        completed = subprocess.run(
            ["git", "ls-files", "-co", "--exclude-standard"],
            cwd=root, capture_output=True, text=True, timeout=8, check=False,
            **hidden_subprocess_kwargs())
        names = [line.strip() for line in completed.stdout.splitlines() if line.strip()]
    except (OSError, subprocess.SubprocessError):
        names = []
    if not names:
        names = []
        for path in sorted(root.rglob("*")):
            if not path.is_file():
                continue
            relative = path.relative_to(root)
            if any(part in {".git", ".dev", "build", "logs"} for part in relative.parts):
                continue
            names.append(str(relative).replace("\\", "/"))
    relevant = []
    for name in sorted(set(names)):
        normalized = name.replace("\\", "/")
        lower = normalized.lower()
        if (lower.startswith(("src/", "include/", "config/", "tools/", "devscripts/"))
                or lower in {"cmakelists.txt", "build.py", "build_game_dll.py",
                             "build_lock.py", "build_toolchain.py", "mimita.rc"}):
            relevant.append(normalized)
    for name in relevant:
        path = root / name
        try:
            data = path.read_bytes()
        except OSError:
            continue
        digest.update(name.encode("utf-8"))
        digest.update(b"\0")
        digest.update(hashlib.sha256(data).digest())
        digest.update(b"\0")
    return digest.hexdigest()


def source_snapshot_fingerprint(root: Path) -> dict:
    """Return ``{fingerprint, source, revision, ...}`` for the current tree."""
    root = Path(root).resolve()
    cache_path = root / _CACHE_REL
    hash_cache: dict = {}
    try:
        value = json.loads(cache_path.read_text(encoding="utf-8"))
        if isinstance(value, dict):
            hash_cache = value
    except (OSError, ValueError, json.JSONDecodeError):
        hash_cache = {}
    try:
        import sys
        if str(root) not in sys.path:
            sys.path.insert(0, str(root))
        from devscripts.source_manifest import build_manifest
        manifest = build_manifest(root, hash_cache=hash_cache)
        revision = str(manifest.get("revision") or "")
        if revision:
            try:
                cache_path.parent.mkdir(parents=True, exist_ok=True)
                temporary = cache_path.with_name(
                    f".{cache_path.name}.{os.getpid()}.tmp")
                temporary.write_text(
                    json.dumps(hash_cache, indent=2, sort_keys=True) + "\n",
                    encoding="utf-8")
                os.replace(temporary, cache_path)
            except OSError:
                pass
            return {
                "fingerprint": revision,
                "revision": revision,
                "source": "source_manifest",
                "source_count": len(manifest.get("sources") or []),
                "header_count": len(manifest.get("headers") or []),
            }
    except Exception as error:  # noqa: BLE001 - fallback for minimal trees
        fallback_reason = f"{type(error).__name__}: {error}"[:240]
    else:
        fallback_reason = "manifest revision missing"
    fingerprint = _fallback_fingerprint(root)
    return {
        "fingerprint": fingerprint,
        "revision": "",
        "source": "fallback_git_hash",
        "fallback_reason": fallback_reason,
    }


def snapshot_fingerprint(root: Path) -> str:
    return str(source_snapshot_fingerprint(root).get("fingerprint") or "")


def published_snapshot(root: Path) -> dict:
    """Return the currently published game DLL snapshot identity."""
    root = Path(root)
    try:
        current = json.loads((root / "build" / "game" / "current.json").read_text(
            encoding="utf-8"))
    except (OSError, ValueError, json.JSONDecodeError):
        return {}
    if not isinstance(current, dict):
        return {}
    return {
        "generation": int(current.get("generation") or 0),
        "revision": str(current.get("revision") or ""),
        "dll": str(current.get("dll") or ""),
        "code_hash": str(current.get("code_hash") or ""),
    }
