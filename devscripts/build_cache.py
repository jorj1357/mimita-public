"""Read-only-safe filesystem cleanup and object-cache retention.

Windows marks build artifacts ReadOnly (and cloud/backup agents can add
placeholder attributes), which makes ``shutil.rmtree`` stop with WinError 5.
The game-DLL pre-build prune used to fail that way and then the disk gate
refused the build (issue-1198a47be544). This module owns the retry policy and
the obsolete object-cache selection so the dev-loop and prune-builds.py share
one implementation.
"""

from __future__ import annotations

import json
import os
import re
import shutil
import stat
import sys
from pathlib import Path


OBJECT_IDENTITY = re.compile(r"^[0-9a-f]{16}$")
QUARANTINE_MARKER = ".bak-"

_ATTRIBUTES = (
    (0x1, "ReadOnly"),
    (0x2, "Hidden"),
    (0x4, "System"),
    (0x10, "Directory"),
    (0x400, "ReparsePoint"),
    (0x1000, "Offline"),
    (0x40000, "RecallOnOpen"),
    (0x400000, "RecallOnDataAccess"),
)


def attribute_text(path: Path) -> str:
    """Return the Windows attributes that explain why a path is blocked."""
    try:
        attributes = int(getattr(path.stat(), "st_file_attributes", 0))
    except OSError:
        return "unknown"
    names = [name for bit, name in _ATTRIBUTES if attributes & bit]
    return ", ".join(names) or "Normal"


def _make_writable(target: str) -> bool:
    try:
        mode = stat.S_IWRITE | stat.S_IREAD
        if os.path.isdir(target):
            mode |= stat.S_IEXEC
        os.chmod(target, mode)
        return True
    except OSError:
        return False


def remove_tree(path: Path) -> list[str]:
    """Remove ``path`` recursively, clearing ReadOnly attributes and retrying.

    Returns blocking errors as ``"<path> (<attributes>): <error>"`` strings; an
    empty list means the tree is gone. Filesystem errors never raise so a build
    attempt can report the blocked paths instead of dying in housekeeping.
    """
    path = Path(path)
    if not path.exists():
        return []
    errors: list[str] = []

    def retry(function, target, error) -> None:
        target_path = Path(target)
        if _make_writable(target):
            try:
                function(target)
                return
            except OSError as retry_error:
                errors.append(
                    f"{target} ({attribute_text(target_path)}): {retry_error}")
                return
        errors.append(f"{target} ({attribute_text(target_path)}): {error}")

    if sys.version_info >= (3, 12):
        shutil.rmtree(path, onexc=retry)
    else:
        shutil.rmtree(
            path, onerror=lambda function, target, info: retry(
                function, target, info[1]))
    if path.exists() and not errors:
        errors.append(
            f"{path} ({attribute_text(path)}): still present after cleanup")
    return errors


def dir_size(path: Path) -> int:
    total = 0
    for item in path.rglob("*"):
        try:
            if item.is_file():
                total += item.stat().st_size
        except OSError:
            pass
    return total


def object_cache_entries(root: Path) -> list[dict]:
    """List ``build/game/objects`` children with their retention meaning."""
    objects = root / "build" / "game" / "objects"
    entries: list[dict] = []
    try:
        children = sorted(objects.iterdir(), key=lambda path: path.name)
    except OSError:
        return entries
    for path in children:
        if not path.is_dir():
            continue
        name = path.name
        entries.append({
            "name": name,
            "path": path,
            "quarantined": QUARANTINE_MARKER in name,
            "identity": name if OBJECT_IDENTITY.match(name) else "",
        })
    return entries


def protected_object_identities(root: Path) -> set[str]:
    """Return the flags identities named by the published manifests."""
    game = root / "build" / "game"
    protected: set[str] = set()
    for name in ("ready.json", "current.json"):
        try:
            payload = json.loads((game / name).read_text(encoding="utf-8"))
        except (OSError, json.JSONDecodeError):
            continue
        identity = str(payload.get("flags_identity") or "")
        if OBJECT_IDENTITY.match(identity):
            protected.add(identity)
    return protected


def prune_object_caches(root: Path, dry_run: bool = False) -> dict:
    """Remove object-cache identities that no published generation uses.

    Quarantined ``<identity>.bak-*`` directories are build-cache evidence and
    are never touched; the identity named by ready.json/current.json is kept,
    as is any directory that is not a plain flags identity.
    """
    protected = protected_object_identities(root)
    report = {
        "current": sorted(protected),
        "removed": [],
        "kept": [],
        "quarantined": [],
        "blocked": [],
        "freed_bytes": 0,
    }
    for entry in object_cache_entries(root):
        if entry["quarantined"]:
            report["quarantined"].append(entry["name"])
            continue
        if not entry["identity"] or entry["identity"] in protected:
            report["kept"].append(entry["name"])
            continue
        size = dir_size(entry["path"])
        if dry_run:
            report["removed"].append(entry["name"])
            report["freed_bytes"] += size
            continue
        errors = remove_tree(entry["path"])
        if errors:
            report["blocked"].extend(errors[:2])
            continue
        report["removed"].append(entry["name"])
        report["freed_bytes"] += size
    return report
