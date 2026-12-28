"""Release inventory validation and runtime-file collection.

The packager only ships an explicit runtime allowlist. It never walks user data,
source, tests, credentials, or the developer's build directories except for the
explicitly supplied executable and game DLL.
"""

from __future__ import annotations

import hashlib
import json
import re
import subprocess
from pathlib import Path
from typing import Iterable

RUNTIME_DIRS = ("assets", "config", "shaders", "Characters")
RUNTIME_FILES = (
    "glfw3.dll",
    "libgcc_s_seh-1.dll",
    "libstdc++-6.dll",
    "libwinpthread-1.dll",
    "tools/ffmpeg.exe",
)
EXCLUDED_PREFIXES = (
    "assets/sound/music/ingame/donttrack/",
    "characters/_template/",
    "config/accounts/",
)
EXCLUDED_PATHS = {
    "config/profiles.json",
    "config/current-profile.json",
    "assets/font/mingliu.ttf",
    "assets/font/notoserifcjktc-regular.otf",
}
EXCLUDED_SUFFIXES = (".kra", ".png~")
LFS_POINTER_PREFIX = b"version https://git-lfs.github.com/spec/v1"
ASSET_REF_RE = re.compile(r"^(assets|shaders|Characters)/.+\.(?:[A-Za-z0-9]{2,5})$")
UNSAFE_REF_MARKERS = ("{", "}", "*", "%", "$", "\x00")


class ReleaseError(ValueError):
    """Raised when a release input fails inventory or integrity checks."""


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as handle:
        for chunk in iter(lambda: handle.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def excluded(relative: str) -> bool:
    lower = relative.lower()
    if lower == "config/accounts/default.json":
        return False
    if lower.rsplit("/", 1)[-1] in (".gitkeep", ".keep"):
        return True
    if lower in EXCLUDED_PATHS or lower.endswith(EXCLUDED_SUFFIXES):
        return True
    if "/donttrack/" in lower or lower.rsplit("/", 1)[-1].startswith("readme"):
        return True
    return lower.startswith(EXCLUDED_PREFIXES)


def is_lfs_pointer(path: Path) -> bool:
    try:
        with path.open("rb") as handle:
            head = handle.read(256)
    except OSError:
        return False
    return head.startswith(LFS_POINTER_PREFIX)


def validate_archive_path(name: str) -> str:
    """Validate and return a normalized POSIX archive path."""
    if not isinstance(name, str) or not name:
        raise ReleaseError("empty archive path")
    if "\x00" in name:
        raise ReleaseError(f"archive path contains NUL: {name!r}")
    normalized = name.replace("\\", "/")
    if normalized.startswith("/"):
        raise ReleaseError(f"absolute archive path is forbidden: {name}")
    if re.match(r"^[A-Za-z]:", normalized):
        raise ReleaseError(f"drive-qualified archive path is forbidden: {name}")
    parts = normalized.split("/")
    if any(part in ("", ".", "..") for part in parts):
        raise ReleaseError(f"unsafe archive path: {name}")
    return normalized


def _iter_json_strings(value):
    if isinstance(value, str):
        yield value
    elif isinstance(value, dict):
        for item in value.values():
            yield from _iter_json_strings(item)
    elif isinstance(value, list):
        for item in value:
            yield from _iter_json_strings(item)


def find_missing_referenced_assets(source_root: Path, packaged_paths: Iterable[str]) -> list[str]:
    """Find concrete runtime asset paths referenced by config JSON files."""
    packaged = set(packaged_paths)
    missing: set[str] = set()
    config_root = source_root / "config"
    if not config_root.is_dir():
        return []
    for path in sorted(config_root.rglob("*.json")):
        relative = path.relative_to(source_root).as_posix()
        if excluded(relative):
            continue
        try:
            data = json.loads(path.read_text(encoding="utf-8"))
        except (OSError, UnicodeDecodeError, json.JSONDecodeError):
            continue
        for text in _iter_json_strings(data):
            candidate = text.replace("\\", "/").strip()
            if not ASSET_REF_RE.match(candidate):
                continue
            if any(marker in candidate for marker in UNSAFE_REF_MARKERS):
                continue
            if candidate not in packaged:
                missing.add(candidate)
    return sorted(missing)


def verify_source_commit(source_root: Path, commit: str) -> None:
    """Require a clean tracked source tree at the exact requested commit."""
    if not (source_root / ".git").exists():
        return
    head = subprocess.check_output(
        ["git", "-C", str(source_root), "rev-parse", "HEAD"], text=True
    ).strip()
    if head != commit:
        raise ReleaseError(f"source HEAD {head} does not match release commit {commit}")
    status = subprocess.check_output(
        ["git", "-C", str(source_root), "status", "--porcelain", "--untracked-files=no"],
        text=True,
    ).strip()
    if status:
        raise ReleaseError("tracked source tree is dirty; package an exact clean commit snapshot")


def collect_runtime_files(
    source_root: Path,
    executable: Path,
    *,
    game_dll: Path | None,
    game_generation: int | None = None,
    game_revision: str = "",
    include_version: bool = True,
    verify_references: bool = True,
) -> list[tuple[str, Path, bytes | None]]:
    """Return (archive_path, source_path_or_none, in_memory_bytes) entries."""
    source_root = source_root.resolve()
    executable = executable.resolve()
    if not executable.is_file():
        raise ReleaseError(f"release executable not found: {executable}")
    if executable.stat().st_size > 60 * 1024 * 1024:
        raise ReleaseError("refusing to package a debug-sized executable; build release mode first")
    files: list[tuple[str, Path, bytes | None]] = []
    seen: set[str] = set()

    def add(relative: str, path: Path) -> None:
        relative = validate_archive_path(relative)
        if relative in seen:
            raise ReleaseError(f"duplicate runtime path: {relative}")
        if excluded(relative):
            raise ReleaseError(f"excluded path selected for release: {relative}")
        if not path.is_file():
            raise ReleaseError(f"required runtime file is missing: {relative}")
        if is_lfs_pointer(path):
            raise ReleaseError(f"Git LFS pointer file cannot be packaged: {relative}")
        if path.stat().st_size == 0 and relative not in {"version.txt"}:
            raise ReleaseError(f"required runtime file is empty: {relative}")
        seen.add(relative)
        files.append((relative, path, None))

    def add_bytes(relative: str, payload: bytes) -> None:
        relative = validate_archive_path(relative)
        if relative in seen:
            raise ReleaseError(f"duplicate runtime path: {relative}")
        if is_lfs_pointer_bytes(payload):
            raise ReleaseError(f"Git LFS pointer file cannot be packaged: {relative}")
        seen.add(relative)
        files.append((relative, source_root / relative, payload))

    add("mimita.exe", executable)
    if include_version:
        add("version.txt", source_root / "version.txt")
    for relative in RUNTIME_FILES:
        add(relative, source_root.joinpath(*relative.split("/")))

    presence_config = source_root / "config/discord-presence.json"
    if presence_config.is_file():
        try:
            presence_enabled = json.loads(presence_config.read_text(encoding="utf-8")).get("enabled", False)
        except (ValueError, OSError) as error:
            raise ReleaseError(f"invalid Discord presence configuration: {error}") from error
        if presence_enabled or (source_root / "discord_partner_sdk.dll").is_file():
            add("discord_partner_sdk.dll", source_root / "discord_partner_sdk.dll")
            add("discord-sdk-notices.txt", source_root / "external/discord-social-sdk/License-Notices.txt")

    for directory in RUNTIME_DIRS + ("scripts",):
        base = source_root / directory
        if directory == "scripts" and not base.is_dir():
            continue
        if not base.is_dir():
            raise ReleaseError(f"required runtime directory is missing: {directory}")
        for path in sorted(item for item in base.rglob("*") if item.is_file()):
            relative = path.relative_to(source_root).as_posix()
            if excluded(relative):
                continue
            add(relative, path)

    if game_dll is not None:
        game_dll = game_dll.resolve()
        if not game_dll.is_file():
            raise ReleaseError(f"game DLL not found: {game_dll}")
        add("build/game/game.dll", game_dll)
        metadata = {
            "dll": "build/game/game.dll",
            "revision": game_revision,
        }
        if game_generation is not None:
            metadata["generation"] = int(game_generation)
        add_bytes("build/game/current.json", json.dumps(metadata, indent=2, sort_keys=True).encode("utf-8") + b"\n")

    if verify_references:
        missing = find_missing_referenced_assets(source_root, seen)
        if missing:
            preview = ", ".join(missing[:8])
            more = "" if len(missing) <= 8 else f" (+{len(missing) - 8} more)"
            raise ReleaseError(f"runtime configs reference missing assets: {preview}{more}")

    return files


def is_lfs_pointer_bytes(payload: bytes) -> bool:
    return payload.startswith(LFS_POINTER_PREFIX)
