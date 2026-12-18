"""Last-known-good generation tracking and failed hot-swap preservation.

Rules: R-DEVLOOP-HOTSWAP-ROLLBACK-01, R-DEVLOOP-HOTSWAP-CLIENT-LIFECYCLE-01.
The game DLL build publishes ``build/game/current.json`` before delivery has
been proven. This module keeps a separate last-known-good pointer that is only
updated after the normal launch/hot-reload verification passes, and records the
failed candidate separately so the next launch resolves to known-good code.
"""

from __future__ import annotations

import datetime
import json
import os
from pathlib import Path

SCHEMA_VERSION = 1


def utc_now() -> str:
    return datetime.datetime.now(datetime.timezone.utc).isoformat(
        timespec="milliseconds").replace("+00:00", "Z")


def normalize_repo_path(root: Path, value: object) -> str:
    text = str(value or "").strip().replace("\\", "/")
    if not text:
        return ""
    candidate = Path(text)
    if not candidate.is_absolute():
        candidate = root / candidate
    try:
        return str(candidate.resolve().relative_to(root.resolve())).replace("\\", "/")
    except (OSError, ValueError):
        return str(candidate)


def _paths(root: Path) -> tuple[Path, Path, Path]:
    return (
        root / "build" / "game" / "last-known-good.json",
        root / ".dev" / "hotswap-failed.json",
        root / ".dev" / "hotswap-active.json",
    )


def _read_json(path: Path) -> dict:
    try:
        value = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError, ValueError):
        return {}
    return value if isinstance(value, dict) else {}


def _write_json(path: Path, value: dict) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    temporary = path.with_name(f".{path.name}.{os.getpid()}.tmp")
    temporary.write_text(json.dumps(value, indent=2, sort_keys=True) + "\n",
                         encoding="utf-8")
    os.replace(temporary, path)


def _dll_exists(root: Path, dll: str) -> bool:
    if not dll:
        return False
    path = Path(dll)
    if not path.is_absolute():
        path = root / path
    return path.is_file()


def read_last_known_good(root: Path) -> dict:
    path, _, _ = _paths(Path(root))
    value = _read_json(path)
    if not value:
        return {}
    try:
        generation = int(value.get("generation") or 0)
    except (TypeError, ValueError):
        generation = 0
    dll = normalize_repo_path(Path(root), value.get("dll"))
    if generation <= 0 or not _dll_exists(Path(root), dll):
        return {}
    result = dict(value)
    result["generation"] = generation
    result["dll"] = dll
    return result


def record_good_generation(root: Path, *, generation: int, dll: str,
                           code_hash: str = "", revision: str = "",
                           source: str = "post-build-verification",
                           run_id: str = "", client_pid: int = 0,
                           server_generation: int = 0) -> dict:
    """Record a generation as last-known-good only after delivery passes."""
    root = Path(root)
    generation = int(generation or 0)
    normalized = normalize_repo_path(root, dll)
    if generation <= 0:
        raise ValueError("last-known-good generation must be positive")
    if not _dll_exists(root, normalized):
        raise FileNotFoundError(f"last-known-good DLL does not exist: {normalized}")
    path, _, _ = _paths(root)
    previous = read_last_known_good(root)
    record = {
        "schema_version": SCHEMA_VERSION,
        "generation": generation,
        "dll": normalized,
        "code_hash": str(code_hash or ""),
        "revision": str(revision or ""),
        "recorded_utc": utc_now(),
        "source": str(source or ""),
        "run_id": str(run_id or ""),
        "client_pid": int(client_pid or 0),
        "server_generation": int(server_generation or 0),
        "previous_generation": int(previous.get("generation") or 0),
        "previous_dll": str(previous.get("dll") or ""),
    }
    _, failed_path, _ = _paths(root)
    failed = _read_json(failed_path)
    resolves_failure = bool(
        failed and str(failed.get("failed_generation") or "") == str(generation)
        and normalize_repo_path(root, failed.get("failed_dll")) == normalized)
    if resolves_failure:
        record["resolved_failed_swap"] = failed
    _write_json(path, record)
    # Only successful verification of this exact candidate can retire its
    # failure marker. Preserve the reason in the good-generation record.
    if resolves_failure and _read_json(failed_path) == failed:
        try:
            failed_path.unlink()
        except FileNotFoundError:
            pass
    # A verified generation closes any pending swap marker; a later process exit
    # is not attributed to an old in-flight swap.
    _, _, active_path = _paths(root)
    try:
        active_path.unlink()
    except FileNotFoundError:
        pass
    except OSError:
        pass
    return record


def write_hotswap_failed(root: Path, *, failed_generation: int, failed_dll: str,
                         last_known_good_generation: int = 0,
                         last_known_good_dll: str = "",
                         reason: str = "hot_swap_failed",
                         source: str = "dev-loop",
                         attempt_id: str = "") -> dict:
    """Record a failed candidate without ever promoting it to last-known-good."""
    root = Path(root)
    failed_generation = int(failed_generation or 0)
    failed_dll = normalize_repo_path(root, failed_dll)
    lkg = read_last_known_good(root)
    fallback_generation = int(last_known_good_generation or 0)
    fallback_dll = normalize_repo_path(root, last_known_good_dll)
    fallback_valid = (
        fallback_generation > 0 and _dll_exists(root, fallback_dll)
        and fallback_generation != failed_generation
        and os.path.normcase(fallback_dll) != os.path.normcase(failed_dll)
    )
    if not lkg and fallback_valid:
        lkg = record_good_generation(
            root, generation=fallback_generation, dll=fallback_dll,
            source="rollback-preserved-old-active",
            run_id=str(attempt_id or ""),
            server_generation=fallback_generation)
    if not lkg and fallback_valid:
        lkg = {
            "generation": fallback_generation,
            "dll": fallback_dll,
        }
    good_generation = int(lkg.get("generation") or 0)
    good_dll = str(lkg.get("dll") or "")
    if good_generation == failed_generation and good_dll and             os.path.normcase(good_dll) == os.path.normcase(failed_dll):
        # Never let a failed candidate be the recorded known-good generation.
        good_generation = 0
        good_dll = ""
    _, failed_path, _ = _paths(root)
    record = {
        "schema_version": SCHEMA_VERSION,
        "failed_generation": failed_generation,
        "failed_dll": failed_dll,
        "last_known_good_generation": good_generation,
        "last_known_good_dll": good_dll,
        "reason": str(reason or "hot_swap_failed"),
        "source": str(source or ""),
        "observed_utc": utc_now(),
        "build_attempt_id": str(attempt_id or ""),
    }
    ready_restored = False
    if good_generation > 0 and good_dll and _dll_exists(root, good_dll):
        ready_path = root / "build" / "game" / "ready.json"
        ready = _read_json(ready_path)
        ready_is_candidate = False
        if ready:
            try:
                ready_generation = int(ready.get("generation") or 0)
            except (TypeError, ValueError):
                ready_generation = 0
            ready_dll = normalize_repo_path(root, ready.get("dll"))
            ready_is_candidate = (
                ready_generation == failed_generation
                or (failed_dll and ready_dll and
                    os.path.normcase(ready_dll) == os.path.normcase(failed_dll)))
        if ready_is_candidate:
            try:
                _write_json(ready_path, {
                    "status": "ready",
                    "generation": good_generation,
                    "dll": good_dll,
                    "revision": str(lkg.get("revision") or ""),
                    "code_hash": str(lkg.get("code_hash") or ""),
                    "published_utc": utc_now(),
                    "restored_from_failed_generation": failed_generation,
                    "restore_reason": str(reason or "hot_swap_failed"),
                })
                ready_restored = True
            except OSError:
                ready_restored = False
    record["ready_restored_to_last_known_good"] = ready_restored
    _write_json(failed_path, record)
    return record


def read_hotswap_failed(root: Path) -> dict:
    _, failed_path, _ = _paths(Path(root))
    return _read_json(failed_path)


def read_hotswap_active(root: Path) -> dict:
    _, _, active_path = _paths(Path(root))
    return _read_json(active_path)


def _matches_failed_candidate(root: Path, current: dict, failed: dict) -> bool:
    if not failed:
        return False
    try:
        failed_generation = int(failed.get("failed_generation") or 0)
        current_generation = int(current.get("generation") or 0)
    except (TypeError, ValueError):
        return False
    if failed_generation and failed_generation == current_generation:
        return True
    failed_dll = normalize_repo_path(root, failed.get("failed_dll"))
    current_dll = normalize_repo_path(root, current.get("dll"))
    return bool(failed_dll and current_dll and
                os.path.normcase(failed_dll) == os.path.normcase(current_dll))


def resolve_launch_generation(root: Path, current: dict | None = None) -> dict:
    """Resolve the DLL a normal launch should load.

    If the published candidate matches the recorded failed swap, return the
    last-known-good DLL (or the failed marker's old active DLL) instead.
    """
    root = Path(root)
    current = dict(current if isinstance(current, dict) else _read_json(
        root / "build" / "game" / "current.json"))
    if not current:
        return {}
    failed = read_hotswap_failed(root)
    if not _matches_failed_candidate(root, current, failed):
        return {
            "generation": int(current.get("generation") or 0),
            "dll": normalize_repo_path(root, current.get("dll")),
            "code_hash": str(current.get("code_hash") or ""),
            "revision": str(current.get("revision") or ""),
            "restored_from_failed": False,
        }
    lkg = read_last_known_good(root)
    if lkg:
        return {
            **lkg,
            "restored_from_failed": True,
            "failed_generation": int(failed.get("failed_generation") or 0),
            "failed_dll": str(failed.get("failed_dll") or ""),
            "failure_reason": str(failed.get("reason") or ""),
        }
    fallback_generation = int(failed.get("last_known_good_generation") or 0)
    fallback_dll = normalize_repo_path(root, failed.get("last_known_good_dll"))
    if fallback_generation > 0 and _dll_exists(root, fallback_dll):
        return {
            "generation": fallback_generation,
            "dll": fallback_dll,
            "code_hash": str(current.get("code_hash") or ""),
            "revision": "",
            "restored_from_failed": True,
            "failed_generation": int(failed.get("failed_generation") or 0),
            "failed_dll": str(failed.get("failed_dll") or ""),
            "failure_reason": str(failed.get("reason") or ""),
        }
    # No usable fallback exists; return current with a flag so callers can fail
    # visibly instead of silently pretending the candidate was verified.
    return {
        "generation": int(current.get("generation") or 0),
        "dll": normalize_repo_path(root, current.get("dll")),
        "code_hash": str(current.get("code_hash") or ""),
        "revision": str(current.get("revision") or ""),
        "restored_from_failed": False,
        "failed_generation": int(failed.get("failed_generation") or 0),
        "failed_dll": str(failed.get("failed_dll") or ""),
        "failure_reason": str(failed.get("reason") or ""),
        "fallback_unavailable": True,
    }
