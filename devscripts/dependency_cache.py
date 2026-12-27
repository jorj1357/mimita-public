"""Stat-stamped identity caches for pinned external build dependencies.

The dependency checkouts are pinned and clean, but hashing every source/header
on every whole-game build costs seconds under host load. These caches reuse the
content hash only while the exact file set, sizes, mtimes, and pinned revision
match; a periodic age limit and explicit force env force a full rehash. Missing
or unreadable inputs always fail closed by recomputing.
"""

from __future__ import annotations

import hashlib
import json
import os
import time
from pathlib import Path
from typing import Callable

SCHEMA_VERSION = 1
DEFAULT_MAX_AGE_SECONDS = 24 * 60 * 60.0


def _atomic_write(path: Path, payload: dict) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    temporary = path.with_name(f"{path.name}.{os.getpid()}.tmp")
    temporary.write_text(json.dumps(payload, sort_keys=True,
                                    separators=(",", ":")) + "\n",
                          encoding="utf-8")
    os.replace(temporary, path)


def _read_cache(path: Path) -> dict:
    try:
        value = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError):
        return {}
    return value if isinstance(value, dict) else {}


def stat_manifest(files: list[Path], root: Path) -> list[list]:
    manifest: list[list] = []
    for path in files:
        stat = path.stat()
        manifest.append([path.relative_to(root).as_posix(), int(stat.st_size),
                         int(stat.st_mtime_ns)])
    manifest.sort(key=lambda item: item[0].lower())
    return manifest


def hash_files(files: list[Path], root: Path) -> str:
    digest = hashlib.sha256()
    for path in files:
        relative = path.relative_to(root).as_posix()
        digest.update(relative.encode("utf-8"))
        digest.update(b"\0")
        file_digest = hashlib.sha256()
        with path.open("rb") as handle:
            for block in iter(lambda: handle.read(1024 * 1024), b""):
                file_digest.update(block)
        digest.update(file_digest.hexdigest().encode("ascii"))
        digest.update(b"\n")
    return digest.hexdigest()


def source_tree_identity(files: list[Path], root: Path, cache_path: Path | None,
                         revision: str,
                         max_age_seconds: float = DEFAULT_MAX_AGE_SECONDS
                         ) -> tuple[str, bool]:
    """Return (source_tree_sha256, cache_hit)."""
    manifest = stat_manifest(files, root)
    force = os.environ.get("MIMITA_DEPENDENCY_FORCE_REHASH", "").strip() == "1"
    now = time.time()
    if cache_path is not None and not force:
        cached = _read_cache(cache_path)
        try:
            age = now - float(cached.get("cached_epoch") or 0.0)
        except (TypeError, ValueError):
            age = float("inf")
        if (int(cached.get("schema_version") or 0) == SCHEMA_VERSION
                and str(cached.get("revision") or "") == revision
                and cached.get("files") == manifest
                and 0.0 <= age <= max_age_seconds
                and isinstance(cached.get("sha256"), str)
                and len(cached["sha256"]) == 64):
            return str(cached["sha256"]), True
    digest = hash_files(files, root)
    if cache_path is not None:
        try:
            _atomic_write(cache_path, {
                "schema_version": SCHEMA_VERSION,
                "revision": revision,
                "files": manifest,
                "sha256": digest,
                "cached_epoch": now,
            })
        except OSError:
            pass
    return digest, False


def tool_probe(cache_path: Path | None, tool: str, probe: str,
               runner: Callable[[], str]) -> tuple[str, bool]:
    """Return (probe result, cache_hit) keyed by executable stat identity."""
    key = ""
    if cache_path is not None:
        try:
            stat = Path(tool).stat()
            key = (f"{tool}|{probe}|{int(stat.st_size)}|"
                   f"{int(stat.st_mtime_ns)}")
        except OSError:
            key = ""
    if cache_path is not None and key:
        cached = _read_cache(cache_path)
        probes = cached.get("probes")
        if (int(cached.get("schema_version") or 0) == SCHEMA_VERSION
                and isinstance(probes, dict)
                and isinstance(probes.get(key), str)):
            return str(probes[key]), True
    value = runner()
    if cache_path is not None and key:
        cached = _read_cache(cache_path)
        probes = (cached.get("probes") if isinstance(
            cached.get("probes"), dict) else {})
        probes[key] = value
        try:
            _atomic_write(cache_path, {
                "schema_version": SCHEMA_VERSION,
                "probes": probes,
            })
        except OSError:
            pass
    return value, False
