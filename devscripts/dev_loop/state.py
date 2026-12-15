"""Durable JSON state-file IO used by the dev-loop daemon.

Rules: R-DEVLOOP-STATUS-01, R-DEVLOOP-EXIT-REPORT-01.
"""

from __future__ import annotations

import errno
import json
import os
import tempfile
import threading
import time
from pathlib import Path

from jsonc import load as load_jsonc


_JSON_WRITE_LOCK = threading.Lock()
_JSON_REPLACE_RETRIES = 8


def write_json(path: Path, value: dict) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    payload = json.dumps(value, indent=2) + "\n"
    temporary = None
    with _JSON_WRITE_LOCK:
        try:
            with tempfile.NamedTemporaryFile(
                mode="w", encoding="utf-8", newline="\n",
                dir=path.parent, prefix=f".{path.name}.", suffix=".tmp",
                delete=False,
            ) as handle:
                temporary = Path(handle.name)
                handle.write(payload)
                handle.flush()
                os.fsync(handle.fileno())

            for attempt in range(_JSON_REPLACE_RETRIES):
                try:
                    os.replace(temporary, path)
                    temporary = None
                    break
                except PermissionError as error:
                    winerror = getattr(error, "winerror", None)
                    retryable = winerror in (5, 32, 33) or error.errno in (
                        errno.EACCES, errno.EBUSY, errno.EPERM,
                    )
                    if not retryable or attempt + 1 == _JSON_REPLACE_RETRIES:
                        raise
                    time.sleep(0.025 * (attempt + 1))
        finally:
            if temporary is not None:
                try:
                    temporary.unlink()
                except FileNotFoundError:
                    pass


def read_json(path: Path) -> dict:
    return load_jsonc(path)


def read_json_safe(path: Path, default=None, *, retries: int = 4,
                   retry_delay: float = 0.025):
    """Read status-only JSON without letting transient locks kill a caller.

    Returns ``(value, error_info)`` where ``value`` is ``default`` on failure
    and ``error_info`` is ``None`` on success or a bounded diagnostic dict with
    ``path``, ``error_type``, ``error``, and ``attempts``.
    """
    attempts = max(1, int(retries))
    last_error: Exception | None = None
    for attempt in range(attempts):
        try:
            value = load_jsonc(path)
            return (value if value is not None else default), None
        except FileNotFoundError as error:
            last_error = error
            break
        except (OSError, ValueError, json.JSONDecodeError) as error:
            last_error = error
            if attempt + 1 < attempts:
                time.sleep(max(0.0, float(retry_delay)) * (attempt + 1))
    assert last_error is not None
    retryable = isinstance(last_error, PermissionError) or isinstance(last_error, OSError)
    info = {
        "path": str(path),
        "error_type": type(last_error).__name__,
        "error": str(last_error),
        "attempts": attempts if retryable and not isinstance(last_error, FileNotFoundError) else 1,
        "retryable": retryable,
    }
    return default, info


def write_termination_intent(intents_dir: Path, *, pid: int, role: str,
                             instance_id: str, reason: str,
                             requested_by: str, daemon_pid: int,
                             generation: int = 0, dll: str = "",
                             run_id: str = "", executable: str = "") -> dict:
    """Record why the daemon is about to terminate an owned process.

    The watcher reads this per-PID intent so a cleanup exit is reported as an
    observed termination instead of an unknown crash.
    """
    from datetime import datetime, timezone
    intent = {
        "schema_version": 1,
        "pid": int(pid),
        "role": str(role),
        "instance_id": str(instance_id),
        "reason": str(reason or "daemon_shutdown"),
        "requested_by": str(requested_by or "dev-loop-daemon"),
        "requested_utc": datetime.now(timezone.utc).isoformat(
            timespec="milliseconds").replace("+00:00", "Z"),
        "daemon_pid": int(daemon_pid),
        "generation": int(generation or 0),
        "dll": str(dll or ""),
        "run_id": str(run_id or ""),
        "executable": str(executable or ""),
    }
    try:
        write_json(intents_dir / f"{int(pid)}.json", intent)
    except OSError:
        pass
    return intent


def read_termination_intent(intents_dir: Path, pid: int) -> dict | None:
    """Read a termination intent without failing on transient filesystem I/O."""
    try:
        value = load_jsonc(intents_dir / f"{int(pid)}.json")
    except (OSError, ValueError, json.JSONDecodeError):
        return None
    return value if isinstance(value, dict) else None
