"""Persistent dev-loop watcher behavior shared by the dashboard and watcher."""

import json
import os
import uuid
from pathlib import Path

POLICY_PATH = Path(__file__).resolve().parents[2] / ".dev" / "watcher-behavior.json"
KEY = "allow_restart_while_game_running"


def allow_restart_while_game_running(path: Path = POLICY_PATH) -> bool:
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
        value = data.get(KEY, True) if isinstance(data, dict) else True
        return value if type(value) is bool else True
    except (OSError, ValueError):
        return True


def set_allow_restart_while_game_running(value: bool, path: Path = POLICY_PATH) -> None:
    if type(value) is not bool:
        raise ValueError("expected a boolean")
    path.parent.mkdir(parents=True, exist_ok=True)
    temporary = path.with_name(f".{path.name}.{uuid.uuid4().hex}.tmp")
    try:
        temporary.write_text(json.dumps({KEY: value}, indent=2) + "\n", encoding="utf-8")
        os.replace(temporary, path)
    finally:
        temporary.unlink(missing_ok=True)
