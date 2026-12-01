#!/usr/bin/env python3
"""Shared pause state for the durable agent wake queue.

One owner for the automatic-wake kill switch. The wake launcher, the
build-friction reviewer path, and the coordination review scheduler all read
this state so a single decision stops every adapter.

Paused when either:

- ``.dev/agent-wake/paused.json`` has ``paused: true`` (persisted), or
- ``MIMITA_WAKE_DISABLED`` is a truthy value (ephemeral, per-process).

``MIMITA_AGENT_WAKE_ROOT`` overrides the state directory (used by tests).
"""

from __future__ import annotations

import datetime
import json
import os
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DEFAULT_ROOT = ROOT / ".dev" / "agent-wake"
TRUTHY = {"1", "true", "yes", "on", "enabled", "paused"}


def utc_now() -> str:
    return datetime.datetime.now(datetime.timezone.utc).isoformat(
        timespec="milliseconds").replace("+00:00", "Z")


def state_root() -> Path:
    override = os.environ.get("MIMITA_AGENT_WAKE_ROOT", "").strip()
    return Path(override) if override else DEFAULT_ROOT


def state_path() -> Path:
    return state_root() / "paused.json"


def env_paused() -> bool:
    return os.environ.get("MIMITA_WAKE_DISABLED", "").strip().lower() in TRUTHY


def read() -> dict:
    try:
        value = json.loads(state_path().read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError):
        return {}
    return value if isinstance(value, dict) else {}


def is_paused() -> tuple[bool, str]:
    """Return (paused, human-readable reason); reason is empty when active."""
    if env_paused():
        return True, "MIMITA_WAKE_DISABLED"
    record = read()
    if record.get("paused"):
        return True, str(record.get("reason") or "wake paused")
    return False, ""


def _write(record: dict) -> dict:
    root = state_root()
    root.mkdir(parents=True, exist_ok=True)
    path = state_path()
    temporary = path.with_suffix(path.suffix + ".tmp")
    temporary.write_text(
        json.dumps(record, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    os.replace(temporary, path)
    return record


def set_paused(agent: str, reason: str = "") -> dict:
    return _write({
        "paused": True,
        "reason": reason or "wake paused",
        "by": agent or "wake-operator",
        "updated_utc": utc_now(),
    })


def clear_paused(agent: str) -> dict:
    return _write({
        "paused": False,
        "reason": "",
        "by": agent or "wake-operator",
        "updated_utc": utc_now(),
    })
