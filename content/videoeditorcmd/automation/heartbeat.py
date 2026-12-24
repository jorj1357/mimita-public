from __future__ import annotations

import json
import os
import random
import shutil
import subprocess
import time
from dataclasses import asdict
from datetime import date, datetime
from pathlib import Path
from typing import Any

from config.app_config import OUTPUT_DIR, PROJECT_ROOT
from config.heartbeat import (
    CONTENT_RESERVE_DIR,
    HEARTBEAT_OUTPUT_DIRNAME,
    ProjectConfig,
    load_fallback_messages,
    load_projects,
)
from core.debug import debug, warn


HEARTBEAT_DIR = OUTPUT_DIR / HEARTBEAT_OUTPUT_DIRNAME
STATE_PATH = HEARTBEAT_DIR / "heartbeat_state.json"
SESSION_FILENAME = "session.json"
REMINDER_MIN_SECONDS = 70
REMINDER_MAX_SECONDS = 150
PROJECTS = load_projects()
FALLBACK_MESSAGES = load_fallback_messages()


RAINBOW = ("\033[91m", "\033[93m", "\033[92m", "\033[96m", "\033[94m", "\033[95m")
RESET = "\033[0m"
BOLD = "\033[1m"


def heartbeat_dir_for_today() -> Path:
    return HEARTBEAT_DIR / date.today().isoformat()


def state_path() -> Path:
    return STATE_PATH


def load_state() -> dict[str, Any]:
    path = state_path()
    if not path.exists():
        return {"streak": 0, "completed_days": [], "missed_days": [], "sessions": {}}
    return json.loads(path.read_text(encoding="utf-8"))


def save_state(state: dict[str, Any]) -> None:
    path = state_path()
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(state, indent=2), encoding="utf-8")


def today_key() -> str:
    return date.today().isoformat()


def today_session_path() -> Path:
    return heartbeat_dir_for_today() / SESSION_FILENAME


def load_today_session() -> dict[str, Any]:
    path = today_session_path()
    if path.exists():
        return json.loads(path.read_text(encoding="utf-8"))
    now = datetime.now().isoformat(timespec="seconds")
    return {
        "date": today_key(),
        "started_at": now,
        "completed_at": "",
        "channels": {},
        "timings": {"total_started_at": now},
    }


def save_today_session(session: dict[str, Any]) -> None:
    path = today_session_path()
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(session, indent=2), encoding="utf-8")


def is_today_complete(session: dict[str, Any]) -> bool:
    channels = session.get("channels", {})
    return all(channels.get(project.key, {}).get("uploaded_at") for project in PROJECTS)


def update_streak_if_complete(state: dict[str, Any], session: dict[str, Any]) -> None:
    day = today_key()
    if not is_today_complete(session):
        return
    completed_days = set(state.get("completed_days", []))
    if day in completed_days:
        return
    yesterday = date.fromordinal(date.today().toordinal() - 1).isoformat()
    streak = int(state.get("streak", 0))
    state["streak"] = streak + 1 if yesterday in completed_days or streak == 0 else streak + 1
    completed_days.add(day)
    state["completed_days"] = sorted(completed_days)
    session["completed_at"] = datetime.now().isoformat(timespec="seconds")
    state.setdefault("sessions", {})[day] = str(today_session_path())


def mark_missed_days(state: dict[str, Any]) -> None:
    completed_days = set(state.get("completed_days", []))
    missed_days = set(state.get("missed_days", []))
    if not completed_days:
        return
    latest = max(date.fromisoformat(day) for day in completed_days)
    cursor = date.fromordinal(latest.toordinal() + 1)
    today = date.today()
    missed = False
    while cursor < today:
        key = cursor.isoformat()
        if key not in completed_days:
            missed_days.add(key)
            missed = True
        cursor = date.fromordinal(cursor.toordinal() + 1)
    if missed:
        state["streak"] = 0
    state["missed_days"] = sorted(missed_days)


def channel_output_dir(project: ProjectConfig) -> Path:
    path = heartbeat_dir_for_today() / project.key
    path.mkdir(parents=True, exist_ok=True)
    return path


def write_channel_metadata(project: ProjectConfig, data: dict[str, Any]) -> Path:
    path = channel_output_dir(project) / "heartbeat_metadata.json"
    path.write_text(json.dumps(data, indent=2), encoding="utf-8")
    return path


def open_upload_pages(project: ProjectConfig, dry_run: bool = False) -> None:
    command = [find_chrome(), f"--profile-directory={project.chrome_profile}", *project.upload_urls.values()]
    if dry_run:
        debug("Dry run browser command: " + " ".join(command), "heartbeat")
        return
    subprocess.Popen(command)


def open_rendered_folder(path: Path, dry_run: bool = False) -> None:
    folder = str(path if path.is_dir() else path.parent)
    if dry_run:
        debug(f"Dry run folder open: {folder}", "heartbeat")
        return
    os.startfile(folder)


def open_content_reserve(dry_run: bool = False) -> None:
    if dry_run:
        debug(f"Dry run reserve open: {CONTENT_RESERVE_DIR}", "heartbeat")
        return
    if CONTENT_RESERVE_DIR.exists():
        os.startfile(str(CONTENT_RESERVE_DIR))
    else:
        warn(f"Reserve folder not found: {CONTENT_RESERVE_DIR}")


def open_obs(dry_run: bool = False) -> None:
    candidates = [
        shutil.which("obs64.exe"),
        r"C:\Program Files\obs-studio\bin\64bit\obs64.exe",
        r"C:\Program Files (x86)\obs-studio\bin\64bit\obs64.exe",
    ]
    obs_path = next((Path(path) for path in candidates if path and Path(path).exists()), None)
    if dry_run:
        debug(f"Dry run OBS open: {obs_path or 'obs64.exe'}", "heartbeat")
        return
    if obs_path:
        subprocess.Popen([str(obs_path)], cwd=str(obs_path.parent))
    else:
        warn("OBS was not found. Install OBS or add obs64.exe to PATH.")


def find_chrome() -> str:
    candidates = [
        shutil.which("chrome.exe"),
        os.environ.get("CHROME_PATH"),
        r"C:\Program Files\Google\Chrome\Application\chrome.exe",
        r"C:\Program Files (x86)\Google\Chrome\Application\chrome.exe",
    ]
    for candidate in candidates:
        if candidate and Path(candidate).exists():
            return str(candidate)
    return "chrome.exe"


def loud_header(title: str) -> None:
    width = 76
    print()
    print(_rainbow("=" * width))
    print(_rainbow(center(title.upper(), width)))
    print(_rainbow("=" * width))
    print()


def channel_header(index: int, total: int, project: ProjectConfig) -> None:
    loud_header(f"{index}/{total} feed {project.name}")
    for line in project.identity_lines:
        print(f"{BOLD}{_rainbow('> ' + line)}{RESET}")
    print()


def show_status(state: dict[str, Any], session: dict[str, Any]) -> None:
    streak = int(state.get("streak", 0))
    print(f"{BOLD}{_rainbow(f'streak: {streak}')}{RESET}")
    channels = session.get("channels", {})
    for project in PROJECTS:
        item = channels.get(project.key, {})
        status = "uploaded" if item.get("uploaded_at") else "queued" if item.get("output_video") else "hungry"
        print(f"  {project.name}: {status}")
    print()


def reminder_loop_until_complete(state: dict[str, Any], session: dict[str, Any]) -> None:
    while not is_today_complete(session):
        delay = random.randint(REMINDER_MIN_SECONDS, REMINDER_MAX_SECONDS)
        time.sleep(delay)
        loud_header("daily uploads are not done")
        print("The projects still need food today.")
        print(random_fallback_text())
        show_status(state, session)


def random_fallback_text() -> str:
    if not FALLBACK_MESSAGES:
        return "Low effort is valid. Repost. Archive clip. OBS emergency recording. Upload something."
    item = random.choice(FALLBACK_MESSAGES)
    return f"{item.get('level', 'OK')}:\n{item.get('text', '').strip()}"


def _rainbow(text: str) -> str:
    parts = []
    for index, char in enumerate(text):
        parts.append(RAINBOW[index % len(RAINBOW)] + char)
    return "".join(parts) + RESET


def center(text: str, width: int) -> str:
    if len(text) >= width:
        return text
    left = (width - len(text)) // 2
    return " " * left + text


def now_perf() -> float:
    return time.perf_counter()


def elapsed(start: float) -> float:
    return round(time.perf_counter() - start, 3)


def project_root() -> Path:
    return PROJECT_ROOT


def dataclass_to_dict(value: Any) -> dict[str, Any]:
    return _jsonable(asdict(value))


def _jsonable(value: Any) -> Any:
    if isinstance(value, Path):
        return str(value)
    if isinstance(value, dict):
        return {str(key): _jsonable(item) for key, item in value.items()}
    if isinstance(value, list):
        return [_jsonable(item) for item in value]
    if isinstance(value, tuple):
        return [_jsonable(item) for item in value]
    return value
