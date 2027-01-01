"""Native, compact Tk dashboard for the MiMITA dev-loop daemon."""

# R-DASHBOARD-CPU-01: reduce idle work and bound diagnostic work.
# R-DASHBOARD-CONTROL-EVIDENCE-01: persist and stream dashboard control transitions.
# R-DASHBOARD-FONT-01: select MingLiU when Tk exposes it.
# R-DASHBOARD-ICON-01: register the dashboard icon.
# R-DASHBOARD-THEMES-01, R-DASHBOARD-HOST-01: presets and interactive client view.
# R-DASHBOARD-BUILD-OVERVIEW-01: build overview, navigation and host pressure.

from __future__ import annotations

import ctypes
import json
import os
import queue
import re
import subprocess
import sys
import threading
import time
import uuid
from collections import deque
from datetime import datetime, timezone
from pathlib import Path
import tkinter as tk
from tkinter import font as tkfont
from tkinter import simpledialog
from typing import Callable
from .watcher_behavior import (
    allow_restart_while_game_running, set_allow_restart_while_game_running,
)
from devscripts.dev_loop import agent_windows
from .crash_display import crash_summary, show_crash_details
from .control_retry import recent_events
from . import release_publishing


BLACK = "#000000"
RED = "#ff0000"
GREEN = "#00ff00"
ACCENT = "#00aaff"
WHITE = "#ffffff"
YELLOW = "#ffcc00"
BORDER = "#ff0000"
HOVER = "#282828"
SURFACE = "#260000"
PANEL = "#180000"
MUTED = "#aa0000"
DISABLED = "#660000"
FONT_SCALE = 1.01
THEME_PATH = Path(__file__).resolve().parents[2] / "config/dev-loop/dashboard-themes.json"


def _theme_presets():
    """Load only complete, valid palettes. Keep a built-in recovery palette."""
    keys = ("BLACK", "RED", "GREEN", "ACCENT", "WHITE", "YELLOW", "BORDER",
            "HOVER", "SURFACE", "PANEL", "MUTED", "DISABLED")
    fallback = {"id": "black-red", "name": "1 x Black and red",
                "colors": {key: globals()[key] for key in keys}}
    try:
        data = json.loads(THEME_PATH.read_text(encoding="utf-8"))
        themes = [item for item in data["themes"]
                  if isinstance(item, dict) and isinstance(item.get("id"), str)
                  and isinstance(item.get("name"), str)
                  and isinstance(item.get("colors"), dict)
                  and all(re.fullmatch(r"#[0-9a-fA-F]{6}", str(item["colors"].get(key, "")))
                          for key in keys)]
        if not themes or len({item["id"] for item in themes}) != len(themes):
            return [fallback]
        default = next((item for item in themes if item["id"] == data.get("default")), None)
        return ([default] + [item for item in themes if item is not default]) if default else themes
    except (OSError, ValueError, KeyError, TypeError):
        return [fallback]


def _scaled_size(size):
    return max(1, int(size * FONT_SCALE + 0.5))
FONT_PATH = Path(r"C:\important\mingliu-font\mingliu.ttf")
MIN_WIDTH = 500
MIN_HEIGHT = 500
APP_USER_MODEL_ID = "MiMITA.DevLoop.Dashboard"
UI_STATE_PATH = Path(__file__).resolve().parents[2] / ".dev" / "dashboard-ui.json"
PANEL_HEIGHT_DEFAULTS = {
    "build": 150, "overview": 150, "host": 250, "queue": 360,
    "build_details": 360, "checkouts": 170, "processes": 240,
    "runtimes": 150, "jobs": 240, "regression": 260, "coordination": 460,
    "output": 190, "release": 430,
}
REPO_ROOT = Path(__file__).resolve().parents[2]
DASHBOARD_ICON = Path(__file__).resolve().parent / "assets" / "dev-loop.ico"


def _add_restart_watcher_menu_item(menu, callback):
    menu.add_command(label="Restart watcher", command=callback)


def _run_restart_watcher_command():
    return subprocess.run(
        [sys.executable, str(REPO_ROOT / "devscripts" / "dev-loop.py"),
         "--restart-watcher"], cwd=REPO_ROOT, capture_output=True, text=True,
        timeout=30, creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))


def _dashboard_resource_policy() -> dict:
    """Read dashboard resource targets, adaptive cadence, and queue policy."""
    policy_path = REPO_ROOT / "config" / "dev-loop" / "dashboard-resource-policy.json"
    policy = {
        "cpu_target_mean_percent_whole_host": 1.0,
        "memory_regression_limit_mb": 200,
        "status_refresh_quiet_seconds": 2.0,
        "status_refresh_idle_seconds": 15.0,
        "process_scan_idle_seconds": 15.0,
        "suite_scan_active_seconds": 5.0,
        "suite_scan_idle_seconds": 30.0,
        "ui_refresh_active_seconds": 1.0,
        "ui_refresh_idle_seconds": 5.0,
        "activity_awake_seconds": 15.0,
        "dashboard_event_queue_capacity": 256,
    }
    try:
        raw = json.loads(policy_path.read_text(encoding="utf-8"))
        if not isinstance(raw, dict) or raw.get("version") != 2:
            raise ValueError("expected a version 2 object")
    except (OSError, json.JSONDecodeError, ValueError) as error:
        policy["warning"] = f"using safe defaults for {policy_path}: {error}"
        return policy

    try:
        cpu_target = float(raw.get("cpu_target_mean_percent_whole_host", 1.0))
        if not 0.1 <= cpu_target <= 5.0:
            raise ValueError("must be between 0.1 and 5.0")
        policy["cpu_target_mean_percent_whole_host"] = cpu_target
    except (TypeError, ValueError) as error:
        policy["warning"] = f"invalid CPU target: {error}; using 1.0"

    try:
        memory_limit_mb = raw.get("memory_regression_limit_mb", 200)
        if type(memory_limit_mb) is not int or not 32 <= memory_limit_mb <= 200:
            raise ValueError("must be an integer between 32 and 200")
        policy["memory_regression_limit_mb"] = memory_limit_mb
    except (TypeError, ValueError) as error:
        policy["warning"] = f"invalid measured memory ceiling: {error}; using 200"

    try:
        quiet_seconds = float(raw.get("status_refresh_quiet_seconds", 2.0))
        if not 0.1 <= quiet_seconds <= 60.0:
            raise ValueError("must be between 0.1 and 60")
        policy["status_refresh_quiet_seconds"] = quiet_seconds
    except (TypeError, ValueError) as error:
        policy["warning"] = f"invalid status_refresh_quiet_seconds: {error}; using 2.0"

    cadence_settings = (
        ("status_refresh_idle_seconds", 15.0, 2.0, 60.0),
        ("process_scan_idle_seconds", 15.0, 2.0, 60.0),
        ("suite_scan_active_seconds", 5.0, 1.0, 60.0),
        ("suite_scan_idle_seconds", 30.0, 5.0, 120.0),
        ("ui_refresh_active_seconds", 1.0, 0.25, 5.0),
        ("ui_refresh_idle_seconds", 5.0, 1.0, 60.0),
        ("activity_awake_seconds", 15.0, 1.0, 120.0),
    )
    for key, default, minimum, maximum in cadence_settings:
        try:
            value = float(raw.get(key, default))
            if not minimum <= value <= maximum:
                raise ValueError(f"must be between {minimum} and {maximum}")
            policy[key] = value
        except (TypeError, ValueError) as error:
            policy[key] = default
            policy["warning"] = f"invalid {key}: {error}; using {default}"

    try:
        capacity = raw.get("dashboard_event_queue_capacity", 256)
        if type(capacity) is not int or not 8 <= capacity <= 4096:
            raise ValueError("must be an integer between 8 and 4096")
        policy["dashboard_event_queue_capacity"] = capacity
    except (TypeError, ValueError) as error:
        policy["warning"] = f"invalid dashboard_event_queue_capacity: {error}; using 256"
    return policy


def _dashboard_refresh_cadence(policy: dict, active: bool) -> dict[str, float | str]:
    """Return bounded UI and background refresh intervals for the current state."""
    if active:
        return {
            "mode": "active",
            "ui_seconds": policy["ui_refresh_active_seconds"],
            "status_seconds": policy["status_refresh_quiet_seconds"],
            "process_scan_seconds": policy["status_refresh_quiet_seconds"],
            "suite_scan_seconds": policy["suite_scan_active_seconds"],
        }
    return {
        "mode": "idle",
        "ui_seconds": policy["ui_refresh_idle_seconds"],
        "status_seconds": policy["status_refresh_idle_seconds"],
        "process_scan_seconds": policy["process_scan_idle_seconds"],
        "suite_scan_seconds": policy["suite_scan_idle_seconds"],
    }


def _dashboard_queue_panel_render_key(snapshot: dict, width: int, height: int) -> tuple:
    """Key an immutable queue snapshot's canvas redraw to content and size."""
    return id(snapshot), width, height


def _latest_suite_status():
    best = None
    for path in (REPO_ROOT / "logs").glob("*/*_suite/scenario-suite.status.json"):
        try:
            stamp = path.stat().st_mtime
        except OSError:
            continue
        if best is None or stamp > best[0]:
            best = (stamp, path)
    if best is None:
        return None
    try:
        return json.loads(best[1].read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError):
        return None


def _latest_suite_events(limit=4):
    """Tail scenario events from the newest isolated run journals.

    Scenario events are written to each run's own dev-loop journal, so read the
    few most recently modified journals and merge their scenario lines instead
    of assuming the newest file is the shared daemon journal.
    """
    try:
        files = sorted(
            (REPO_ROOT / "logs").glob("*/*/dev-loop/events.jsonl"),
            key=lambda path: path.stat().st_mtime)[-6:]
    except OSError:
        return []
    stamps = []
    for path in files:
        try:
            size = path.stat().st_size
            with path.open("rb") as handle:
                handle.seek(max(0, size - 200000))
                text = handle.read().decode("utf-8", "replace")
        except OSError:
            continue
        for line in text.splitlines():
            if '"scenario' not in line:
                continue
            try:
                event = json.loads(line)
            except json.JSONDecodeError:
                continue
            name = str(event.get("event") or "")
            if not name.startswith("scenario"):
                continue
            data = event.get("fields") or {}
            detail = (data.get("step_id") or data.get("verdict")
                      or data.get("result") or data.get("type") or "")
            text_row = f"{data.get('scenario_id', '')} {name.split('.')[-1]} {detail}".strip()
            stamps.append((str(event.get("wall_time") or event.get("timestamp")
                               or event.get("time") or ""), text_row))
    stamps.sort(key=lambda item: item[0])
    return [row for _stamp, row in stamps[-limit:]]
PANEL_HEIGHT_MIN = 72
PANEL_HEIGHT_MAX = 1400
_LIVE_ACTIVATION_CACHE: dict[str, dict] = {}
_RECENT_GAME_GENERATIONS_CACHE: dict[str, tuple[float, list[dict]]] = {}
_FAILED_BUILD_METRICS_CACHE: dict[str, dict] = {}
_HOST_RESOURCE_PROBE = None
_HOST_PROCESS_PROBE = None
_PROCESS_CPU_SAMPLES = {}
_CONFIGURED_LAUNCH_MODES_STAMP: tuple[int, int] | None = None
_CONFIGURED_LAUNCH_MODES_CACHE: list[dict[str, str]] | None = None
GUI_RESTART_REQUESTED = 75


def _load_ui_state() -> dict:
    try:
        value = json.loads(UI_STATE_PATH.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError):
        return {}
    return value if isinstance(value, dict) else {}


def _save_ui_state(value: dict) -> None:
    try:
        UI_STATE_PATH.parent.mkdir(parents=True, exist_ok=True)
        temporary = UI_STATE_PATH.with_suffix(".json.tmp")
        temporary.write_text(json.dumps(value, indent=2) + "\n", encoding="utf-8")
        temporary.replace(UI_STATE_PATH)
    except OSError:
        pass


def _saved_panel_heights(value) -> dict[str, int]:
    """Return only bounded heights for known, stable dashboard sections."""
    if not isinstance(value, dict):
        return {}
    result = {}
    for key, height in value.items():
        if key not in PANEL_HEIGHT_DEFAULTS or isinstance(height, bool):
            continue
        try:
            parsed = int(height)
        except (TypeError, ValueError, OverflowError):
            continue
        if isinstance(height, float) and not height.is_integer():
            continue
        result[key] = max(PANEL_HEIGHT_MIN, min(PANEL_HEIGHT_MAX, parsed))
    return result


def _monitor_work_area(hwnd: int) -> tuple[int, int, int, int] | None:
    """Return the work area of the monitor containing this window."""
    if os.name != "nt":
        return None
    try:
        from ctypes import wintypes

        class MONITORINFO(ctypes.Structure):
            _fields_ = [
                ("cbSize", wintypes.DWORD),
                ("rcMonitor", wintypes.RECT),
                ("rcWork", wintypes.RECT),
                ("dwFlags", wintypes.DWORD),
            ]

        user32 = ctypes.WinDLL("user32", use_last_error=True)
        user32.GetAncestor.argtypes = [wintypes.HWND, wintypes.UINT]
        user32.GetAncestor.restype = wintypes.HWND
        user32.MonitorFromWindow.argtypes = [wintypes.HWND, wintypes.DWORD]
        user32.MonitorFromWindow.restype = ctypes.c_void_p
        user32.GetMonitorInfoW.argtypes = [ctypes.c_void_p,
                                           ctypes.POINTER(MONITORINFO)]
        user32.GetMonitorInfoW.restype = wintypes.BOOL

        top_level = user32.GetAncestor(hwnd, 2) or hwnd  # GA_ROOT
        monitor = user32.MonitorFromWindow(top_level, 2)  # MONITOR_DEFAULTTONEAREST
        if not monitor:
            return None
        info = MONITORINFO()
        info.cbSize = ctypes.sizeof(info)
        if not user32.GetMonitorInfoW(monitor, ctypes.byref(info)):
            return None
        work = info.rcWork
        return (work.left, work.top,
                work.right - work.left, work.bottom - work.top)
    except (AttributeError, OSError, ValueError):
        return None


def _primary_work_area() -> tuple[int, int, int, int] | None:
    """Return the primary monitor work area for disconnected-display recovery."""
    if os.name != "nt":
        return None
    try:
        from ctypes import wintypes

        class MONITORINFO(ctypes.Structure):
            _fields_ = [
                ("cbSize", wintypes.DWORD),
                ("rcMonitor", wintypes.RECT),
                ("rcWork", wintypes.RECT),
                ("dwFlags", wintypes.DWORD),
            ]

        user32 = ctypes.WinDLL("user32", use_last_error=True)
        user32.GetDesktopWindow.restype = wintypes.HWND
        user32.MonitorFromWindow.argtypes = [wintypes.HWND, wintypes.DWORD]
        user32.MonitorFromWindow.restype = ctypes.c_void_p
        user32.GetMonitorInfoW.argtypes = [ctypes.c_void_p,
                                           ctypes.POINTER(MONITORINFO)]
        user32.GetMonitorInfoW.restype = wintypes.BOOL
        monitor = user32.MonitorFromWindow(user32.GetDesktopWindow(), 1)
        if not monitor:
            return None
        info = MONITORINFO()
        info.cbSize = ctypes.sizeof(info)
        if not user32.GetMonitorInfoW(monitor, ctypes.byref(info)):
            return None
        work = info.rcWork
        return (work.left, work.top,
                work.right - work.left, work.bottom - work.top)
    except (AttributeError, OSError, ValueError):
        return None


def _recover_disconnected_monitor_position(root) -> bool:
    """Move only a wholly off-screen window onto the primary work area."""
    if os.name != "nt" or root.state() in ("iconic", "withdrawn"):
        return False
    try:
        from ctypes import wintypes

        user32 = ctypes.WinDLL("user32", use_last_error=True)
        user32.MonitorFromWindow.argtypes = [wintypes.HWND, wintypes.DWORD]
        user32.MonitorFromWindow.restype = ctypes.c_void_p
        # MONITOR_DEFAULTTONULL: do not treat a nearby display as an intersection.
        hwnd = int(root.winfo_id())
        if user32.MonitorFromWindow(hwnd, 0):
            return False
        bounds = _window_bounds(hwnd)
        work = _primary_work_area()
        if not bounds or not work:
            return False
        _x, _y, width, height = bounds
        left, top, work_width, work_height = work
        width = min(max(MIN_WIDTH, width), work_width)
        height = min(max(MIN_HEIGHT, height), work_height)
        root.geometry(_tk_geometry(width, height, left + 20, top + 20))
        return True
    except (AttributeError, OSError, ValueError, tk.TclError):
        return False


def _window_bounds(hwnd: int) -> tuple[int, int, int, int] | None:
    """Return the top-level window's absolute x, y, width, and height."""
    if os.name != "nt":
        return None
    try:
        from ctypes import wintypes

        user32 = ctypes.WinDLL("user32", use_last_error=True)
        user32.GetAncestor.argtypes = [wintypes.HWND, wintypes.UINT]
        user32.GetAncestor.restype = wintypes.HWND
        user32.GetWindowRect.argtypes = [wintypes.HWND,
                                         ctypes.POINTER(wintypes.RECT)]
        user32.GetWindowRect.restype = wintypes.BOOL
        top_level = user32.GetAncestor(hwnd, 2) or hwnd  # GA_ROOT
        rect = wintypes.RECT()
        if not user32.GetWindowRect(top_level, ctypes.byref(rect)):
            return None
        return (rect.left, rect.top,
                rect.right - rect.left, rect.bottom - rect.top)
    except (AttributeError, OSError, ValueError):
        return None


def _tk_geometry(width: int, height: int, x: int, y: int) -> str:
    """Format absolute Tk coordinates, including negative virtual-screen positions."""
    return f"{width}x{height}+{x}+{y}"


def _configured_launch_modes() -> list[dict[str, str]]:
    global _CONFIGURED_LAUNCH_MODES_STAMP, _CONFIGURED_LAUNCH_MODES_CACHE
    path = Path(__file__).resolve().parents[2] / "devscripts" / "dev-launch-modes.json"
    try:
        stat = path.stat()
    except OSError:
        return []
    stamp = (stat.st_mtime_ns, stat.st_size)
    if (_CONFIGURED_LAUNCH_MODES_CACHE is not None
            and stamp == _CONFIGURED_LAUNCH_MODES_STAMP):
        return list(_CONFIGURED_LAUNCH_MODES_CACHE)
    try:
        config = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError):
        return []
    modes = config.get("modes") if isinstance(config, dict) else None
    if not isinstance(modes, dict):
        return []
    ordered = sorted(modes, key=lambda value: (
        not bool(modes[value].get("clients")) if isinstance(modes[value], dict) else True,
        not str(value).isdigit(),
        int(str(value)) if str(value).isdigit() else str(value),
    ))
    result = [
        {"id": str(mode_id),
         "name": str(modes[mode_id].get("name", "unnamed"))
         if isinstance(modes[mode_id], dict) else "unnamed"}
        for mode_id in ordered
    ]
    _CONFIGURED_LAUNCH_MODES_STAMP = stamp
    _CONFIGURED_LAUNCH_MODES_CACHE = result
    return list(result)


def _launch_timing_from_journal(events_path: str, request_id: str,
                                launch_started_epoch: float,
                                allow_unmatched: bool = False) -> dict:
    if not events_path or not request_id:
        return {}
    try:
        with open(events_path, "rb") as handle:
            handle.seek(0, os.SEEK_END)
            size = handle.tell()
            tail_size = min(size, 262144)
            handle.seek(size - tail_size)
            lines = handle.read(tail_size).decode("utf-8", errors="replace").splitlines()
    except OSError:
        return {}
    stages = {}
    for line in lines[-600:]:
        try:
            record = json.loads(line)
        except json.JSONDecodeError:
            continue
        if record.get("event") != "dev-loop.launch.stage":
            continue
        fields = record.get("fields") if isinstance(record.get("fields"), dict) else {}
        event_request_id = str(fields.get("request_id") or "")
        if event_request_id != request_id and not (allow_unmatched and not event_request_id):
            continue
        stage_name = str(fields.get("stage") or "")
        try:
            stage_elapsed = float(fields.get("elapsed_ms")) / 1000.0
        except (TypeError, ValueError):
            try:
                event_epoch = datetime.fromisoformat(
                    str(record.get("wall_time", "")).replace("Z", "+00:00")
                ).timestamp()
            except ValueError:
                event_epoch = time.time()
            stage_elapsed = max(0.0, event_epoch - launch_started_epoch)
        accept = fields.get("accept_latency_ms")
        if isinstance(accept, (int, float)):
            stages["accept_latency_ms"] = float(accept)
        if stage_name == "client_process_start" and fields.get("result") == "started":
            stages["client_start_seconds"] = stage_elapsed
        elif stage_name == "process_reuse" and fields.get("result") == "reused":
            stages["client_reused"] = True
        elif stage_name == "complete":
            stages["status"] = "succeeded" if fields.get("result") == "succeeded" else "failed"
            stages["readiness_seconds"] = stage_elapsed
            stages["message"] = str(record.get("reason") or "")
            stages["run_id"] = str(fields.get("run_id") or record.get("run_id") or "")
            stages["launch_id"] = str(fields.get("launch_id") or "")
        elif str(fields.get("result") or "").lower() in ("failed", "error", "timeout"):
            stages["failure_stage"] = stage_name
            stages["message"] = str(record.get("reason") or fields.get("message") or "")
            stages["run_id"] = str(fields.get("run_id") or record.get("run_id") or "")
    return stages


def available() -> bool:
    try:
        import tkinter  # noqa: F401
    except Exception:
        return False
    return True


def _private_font():
    """Load MingLiU for this window process without installing it globally."""
    if os.name != "nt" or not FONT_PATH.is_file():
        return None
    try:
        gdi = ctypes.WinDLL("gdi32", use_last_error=True)
        gdi.AddFontResourceExW.argtypes = [ctypes.c_wchar_p, ctypes.c_uint, ctypes.c_void_p]
        gdi.AddFontResourceExW.restype = ctypes.c_int
        loaded = gdi.AddFontResourceExW(str(FONT_PATH), 0x10, None)
        return gdi if loaded else None
    except (AttributeError, OSError):
        return None


def _artifact_key(value: str) -> str:
    value = value.replace("LEGACY #", "").strip()
    if value.isdecimal():
        return str(int(value))
    return value


def _utc_now_iso() -> str:
    return datetime.now(timezone.utc).isoformat(timespec="milliseconds").replace(
        "+00:00", "Z")


def _age_text(value: str) -> str:
    try:
        then = datetime.fromisoformat(str(value).replace("Z", "+00:00"))
        seconds = max(0, int((datetime.now(timezone.utc) - then).total_seconds()))
    except (TypeError, ValueError):
        return "unknown"
    if seconds < 60:
        return f"{seconds}s ago"
    if seconds < 3600:
        return f"{seconds // 60}m ago"
    return f"{seconds // 3600}h ago"


def _timestamp_elapsed(value: object, now: datetime | None = None) -> float | None:
    """Return live seconds since an ISO UTC timestamp, or None if unavailable."""
    try:
        then = datetime.fromisoformat(str(value).replace("Z", "+00:00"))
        if then.tzinfo is None:
            then = then.replace(tzinfo=timezone.utc)
        return max(0.0, ((now or datetime.now(timezone.utc)) - then).total_seconds())
    except (TypeError, ValueError):
        return None


def _format_duration(seconds: float) -> str:
    tenths = max(0, int(float(seconds) * 10))
    hours, remainder = divmod(tenths, 36_000)
    minutes, remainder = divmod(remainder, 600)
    whole, decimal = divmod(remainder, 10)
    return (f"{hours:02d}:{minutes:02d}:{whole:02d}.{decimal}"
            if hours else f"{minutes:02d}:{whole:02d}.{decimal}")


def _game_build_activity(progress_status: object, daemon_status: object,
                         progress_age_s: object,
                         active_generation: object = None) -> tuple[bool, str]:
    """Resolve live build activity without treating an orphaned heartbeat as a build."""
    progress_state = str(progress_status or "").strip().lower()
    daemon_state = str(daemon_status or "").strip().lower()
    progress_active = progress_state in ("preparing", "running")
    age = (float(progress_age_s) if isinstance(progress_age_s, (int, float))
           else None)

    if progress_state == "failed" or daemon_state == "failed":
        return False, "FAILED"
    if daemon_state == "building" or active_generation is not None:
        return True, "NO PROGRESS" if age is not None and age >= 120 else "LIVE"
    if daemon_state in ("idle", "published", "success", "succeeded"):
        return False, "STALE" if progress_active else "PUBLISHED"
    if not progress_active:
        return False, "FAILED" if progress_state == "failed" else "PUBLISHED"
    if age is None or age >= 120:
        return False, "STALE"
    if age >= 30:
        return True, "SLOW"
    return True, "LIVE"


def _timeline_stage_start(progress: dict, phase: str) -> str | None:
    timeline = progress.get("timeline")
    if not isinstance(timeline, list):
        return None
    for item in reversed(timeline):
        if not isinstance(item, dict):
            continue
        name = str(item.get("phase") or item.get("stage") or "").lower()
        event = str(item.get("event") or "").lower()
        state = str(item.get("state") or "").lower()
        if name == phase and (state == "started" or event.endswith(".started")):
            stamp = item.get("time_utc") or item.get("started_utc")
            if stamp:
                return str(stamp)
    return None


def _short_text(value: object, limit: int = 160) -> str:
    text = " ".join(str(value or "").split())
    return text if len(text) <= limit else text[: limit - 1] + "…"


def _latest_generation_activation(root: Path, state_data: dict) -> dict:
    run_id = str(state_data.get("run_id") or "")
    if len(run_id) < 8 or not run_id[:8].isdigit():
        return {}
    try:
        run_day = datetime.strptime(run_id[:8], "%Y%m%d").strftime("%Y-%m-%d")
    except ValueError:
        return {}
    run = {}
    try:
        run = json.loads((root / "logs" / run_day / run_id / "run.json")
                         .read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError):
        return {}
    servers = [item for item in run.get("instances", [])
               if isinstance(item, dict) and item.get("role") == "server"]
    events = []
    for server in servers:
        journal = Path(str(server.get("journal_path") or ""))
        if not journal.is_file():
            continue
        try:
            key = f"{run_id}:{server.get('instance_id', '')}:{journal}"
            cached = _LIVE_ACTIVATION_CACHE.get(key, {})
            activation = cached.get("event") or {}
            found = {}
            if activation:
                size = journal.stat().st_size
                observed = int(cached.get("observed_current_size", 0))
                next_observed = size
                if size < observed:
                    observed = 0
                if size > observed:
                    with journal.open("rb") as handle:
                        handle.seek(observed)
                        data = handle.read(size - observed)
                    complete = data.rfind(b"\n")
                    if complete >= 0:
                        next_observed = observed + complete + 1
                        data = data[:complete + 1]
                        for raw in reversed(data.splitlines()):
                            try:
                                event = json.loads(raw)
                            except (json.JSONDecodeError, UnicodeDecodeError):
                                continue
                            if event.get("event") == "game.generation.activated":
                                fields = event.get("fields") if isinstance(event.get("fields"), dict) else {}
                                found = {"generation": fields.get("generation"),
                                         "dll": fields.get("dll", ""),
                                         "time_utc": event.get("wall_time", ""),
                                         "run_id": event.get("run_id", run_id),
                                         "instance_id": event.get("instance_id", "")}
                                break
                _LIVE_ACTIVATION_CACHE[key] = {
                    "event": found or activation,
                    "observed_current_size": next_observed,
                    "scan_path": str(cached.get("scan_path") or ""),
                    "scan_cursor": int(cached.get("scan_cursor") or 0),
                }
                events.append(found or activation)
                continue

            segments = [journal]
            segments.extend(sorted(journal.parent.glob("events-*.jsonl"),
                                   key=lambda path: path.stat().st_mtime_ns,
                                   reverse=True))
            scan_path = Path(str(cached.get("scan_path") or segments[0]))
            if scan_path not in segments:
                scan_path = segments[0]
            cursor = int(cached.get("scan_cursor") or scan_path.stat().st_size)
            start = max(0, cursor - 32 * 1024 * 1024)
            with scan_path.open("rb") as handle:
                handle.seek(start)
                data = handle.read(cursor - start)
            if start > 0:
                first_line_end = data.find(b"\n")
                data = data[first_line_end + 1:] if first_line_end >= 0 else b""
        except OSError:
            continue
        for raw in reversed(data.splitlines()):
            try:
                event = json.loads(raw)
            except (json.JSONDecodeError, UnicodeDecodeError):
                continue
            if event.get("event") != "game.generation.activated":
                continue
            fields = event.get("fields") if isinstance(event.get("fields"), dict) else {}
            found = {"generation": fields.get("generation"),
                     "dll": fields.get("dll", ""),
                     "time_utc": event.get("wall_time", ""),
                     "run_id": event.get("run_id", run_id),
                     "instance_id": event.get("instance_id", "")}
            break
        if not found and start == 0:
            segment_index = segments.index(scan_path) + 1
            if segment_index < len(segments):
                scan_path = segments[segment_index]
                cursor = scan_path.stat().st_size
            else:
                cursor = 0
        elif not found:
            cursor = start
        _LIVE_ACTIVATION_CACHE[key] = {
            "event": found,
            "observed_current_size": journal.stat().st_size,
            "scan_path": str(scan_path),
            "scan_cursor": cursor,
        }
        if found:
            events.append(found)
        else:
            events.append({"scan_pending": True,
                           "instance_id": server.get("instance_id", "")})
    return max(events, key=lambda item: str(item.get("time_utc") or "")) if events else {}


def _recent_game_generations(root: Path) -> list[dict]:
    cache_key = str(root)
    cached = _RECENT_GAME_GENERATIONS_CACHE.get(cache_key)
    now = time.monotonic()
    if cached and now - cached[0] < 5.0:
        return [dict(item) for item in cached[1]]
    summaries = root / ".dev" / "build-timings"
    try:
        paths = sorted(summaries.glob("game-dll-*.json"),
                       key=lambda path: path.stat().st_mtime_ns, reverse=True)[:8]
    except OSError:
        return []
    recent = []
    root_resolved = root.resolve()
    for path in paths:
        try:
            item = json.loads(path.read_text(encoding="utf-8"))
        except (OSError, json.JSONDecodeError):
            continue
        if not isinstance(item, dict):
            continue
        if item.get("success") is False:
            worker_metrics = item.get("worker_metrics")
            worker_metrics = worker_metrics if isinstance(worker_metrics, dict) else {}
            if worker_metrics.get("metrics_source") not in (
                    "worker_progress", "attempt_timeline"):
                attempt_id = str(item.get("build_attempt_id") or "")
                cache_id = f"{root_resolved}|{attempt_id}"
                recovered = _FAILED_BUILD_METRICS_CACHE.get(cache_id)
                if recovered is None and attempt_id and item.get("timeline_jsonl"):
                    timeline_path = (root_resolved / str(item["timeline_jsonl"])).resolve()
                    try:
                        timeline_path.relative_to(root_resolved)
                    except ValueError:
                        timeline_path = None
                    if timeline_path is not None:
                        try:
                            try:
                                from .game_build import _attempt_timeline_metrics
                            except ImportError:
                                from game_build import _attempt_timeline_metrics
                            recovered = _attempt_timeline_metrics(
                                timeline_path, attempt_id)
                        except (ImportError, OSError, ValueError):
                            recovered = None
                        if recovered:
                            _FAILED_BUILD_METRICS_CACHE[cache_id] = recovered
                            while len(_FAILED_BUILD_METRICS_CACHE) > 32:
                                _FAILED_BUILD_METRICS_CACHE.pop(
                                    next(iter(_FAILED_BUILD_METRICS_CACHE)))
                if recovered:
                    item["worker_metrics"] = {**worker_metrics, **recovered}
                    if recovered.get("phase_durations_ms"):
                        item["phase_durations_ms"] = recovered["phase_durations_ms"]
                    if recovered.get("cache_invalidations"):
                        item["cache_invalidations"] = recovered["cache_invalidations"]
        postmortem = item.get("postmortem")
        postmortem = postmortem if isinstance(postmortem, dict) else {}
        if (item.get("success") is not False
                and not isinstance(postmortem.get("slowest_translation_units"), list)
                and item.get("timeline_jsonl")):
            try:
                try:
                    from .build_postmortem import _read_timeline_compile_details
                except ImportError:
                    from build_postmortem import _read_timeline_compile_details
                _, _, timeline_tus = _read_timeline_compile_details(item)
            except (ImportError, OSError, ValueError):
                timeline_tus = []
            if timeline_tus:
                item["postmortem"] = {
                    **postmortem,
                    "slowest_translation_units": timeline_tus,
                    "slowest_translation_units_source":
                        "attempt_timeline_reconstructed",
                }
                postmortem = item["postmortem"]
        stage_durations = postmortem.get("stage_durations_seconds")
        if ((not isinstance(stage_durations, dict)
             or not isinstance(stage_durations.get("manifest_snapshot"),
                               (int, float)))
                and item.get("timeline_jsonl")):
            try:
                try:
                    from .build_postmortem import _read_timeline_stage_durations
                except ImportError:
                    from build_postmortem import _read_timeline_stage_durations
                timeline_stages = _read_timeline_stage_durations(item)
            except (ImportError, OSError, ValueError):
                timeline_stages = {}
            if timeline_stages:
                item["postmortem"] = {
                    **postmortem,
                    "stage_durations_seconds": timeline_stages,
                    "stage_durations_source":
                        "attempt_timeline_reconstructed",
                }
        if item.get("generation") is not None or item.get("success") is False:
            recent.append(item)
    result = recent[:5]
    _RECENT_GAME_GENERATIONS_CACHE[cache_key] = (
        time.monotonic(), [dict(item) for item in result])
    return result


def _compile_task_total(progress: dict) -> int | None:
    """Count planned compile tasks, excluding reused source units."""
    pending = progress.get("pending")
    compiled = progress.get("compiled")
    if not isinstance(pending, int) or pending < 0:
        return None
    if not isinstance(compiled, int) or compiled < 0:
        return None
    return (compiled + pending + int(progress.get("failed") or 0)
            + int(progress.get("cancelled") or 0))


def _compile_overview_text(progress: dict) -> str:
    total = _compile_task_total(progress)
    if total is None:
        return "CXX compile total unknown"
    return (f"CXX {int(progress.get('compiled') or 0)}/{total} compiled"
            f"    |    {int(progress.get('pending') or 0)} pending")


def _game_dll_progress(checkout: str) -> tuple[str, str, dict]:
    """Read the root dev-loop's live whole-game DLL progress and identity."""
    if not checkout:
        return "Game DLL: unavailable", "No checkout path in status", {}
    root = Path(checkout)

    def read_json(path: Path) -> dict:
        try:
            value = json.loads(path.read_text(encoding="utf-8"))
            return value if isinstance(value, dict) else {}
        except (OSError, json.JSONDecodeError):
            return {}

    progress_path = root / "build" / "game" / "progress.json"
    progress = read_json(progress_path)
    current = read_json(root / "build" / "game" / "current.json")
    state_data = read_json(root / ".dev" / "state.json")
    last_client_exit = read_json(root / ".dev" / "last-game-client-exit.json")
    change_report = read_json(root / "build" / "hot-reload" / "change-report.json")
    activation = _latest_generation_activation(root, state_data)
    history = _recent_game_generations(root)
    for item in history:
        if item.get("build_attempt_id") == progress.get("build_attempt_id"):
            item["phase_durations_ms"] = progress.get("phase_durations_ms", {})
            item["subphase_durations_ms"] = progress.get("subphase_durations_ms", {})
    try:
        progress_age_s = max(0.0, time.time() - progress_path.stat().st_mtime)
    except OSError:
        progress_age_s = None
    pending_notes = []
    for path in sorted((root / ".dev" / "build-notes" / "pending").glob("*.json"))[-8:]:
        note = read_json(path)
        if note:
            pending_notes.append(note)
    if not progress:
        daemon_game_build = (state_data.get("game_build")
                             if isinstance(state_data.get("game_build"), dict) else {})
        if (str(daemon_game_build.get("status") or "").lower() == "building"
                or state_data.get("active_build_generation") is not None):
            return ("Game DLL: BUILDING · progress unavailable",
                    "Dev-loop reports an active build but progress.json is missing or invalid",
                    {"progress_age_s": progress_age_s,
                     "status": "unavailable",
                     "game_build": daemon_game_build})
        return ("Game DLL: no active build progress",
                "Waiting for root dev-loop game build",
                {"pending_notes": pending_notes,
                 "last_game_client_exit": last_client_exit})

    progress_status = str(progress.get("status") or "").lower()
    phase = str(progress.get("phase") or progress_status or "unknown").upper()
    scan_phase = str(progress.get("scan_phase") or "").lower()
    daemon_game_build = (state_data.get("game_build")
                         if isinstance(state_data.get("game_build"), dict) else {})
    active, resolved_health = _game_build_activity(
        progress_status, daemon_game_build.get("status"), progress_age_s,
        state_data.get("active_build_generation"))
    manifest_progress = progress.get("manifest_progress")
    if not isinstance(manifest_progress, dict):
        manifest_progress = {}
    manifest_subphase = progress.get("subphase")
    if not isinstance(manifest_subphase, dict):
        manifest_subphase = {}
    revision = str(progress.get("revision") or "—")
    current_revision = str(current.get("revision") or "")
    source_count = int(progress.get("total") or 0)
    completed = int(progress.get("completed") or 0)
    scan_parsed = int(progress.get("scan_parsed") or 0)
    scan_total = int(progress.get("scan_total") or 0)
    progress_age_text = ("unknown" if progress_age_s is None
                         else f"{progress_age_s:.0f}s")
    health = (resolved_health + (" " + progress_age_text
                                 if resolved_health in ("NO PROGRESS", "STALE", "SLOW")
                                 and progress_age_s is not None else ""))
    if (current_revision == revision and current.get("source_count") is not None
            and not active):
        source_count = int(current.get("source_count") or source_count)
        completed = max(completed, source_count)
    compiled = int(progress.get("compiled") or 0)
    pending_compile_count = progress.get("pending")
    pending_compile_count = (int(pending_compile_count)
                             if isinstance(pending_compile_count, int)
                             and pending_compile_count >= 0 else None)
    percent = min(100, round(completed * 100 / source_count)) if source_count > 0 else None
    if progress.get("no_op") or progress_status == "no_op":
        headline = "Game DLL: NO-OP x published generation reused"
    elif resolved_health == "STALE":
        headline = "Game DLL: IDLE · stale progress record"
    elif scan_phase == "dependency_prepass":
        parsed_text = f"{scan_parsed}/{scan_total}" if scan_total else str(scan_parsed)
        headline = f"Game DLL: DEPENDENCY PREPASS {parsed_text}  x  {health}"
    elif active and phase == "MANIFEST_SNAPSHOT":
        manifest_subphase_name = str(manifest_subphase.get("subphase") or "starting")
        manifest_done = int(manifest_progress.get("completed") or 0)
        manifest_total = int(manifest_progress.get("total") or 0)
        manifest_percent = manifest_progress.get("percent")
        if manifest_total > 0 and manifest_percent is not None:
            headline = (f"Game DLL: MANIFEST {manifest_subphase_name} "
                        f"{manifest_done}/{manifest_total} ({int(manifest_percent)}%)  x  {health}")
        else:
            headline = f"Game DLL: MANIFEST {manifest_subphase_name}  x  {health}"
    elif active and phase == "COMPILE" and pending_compile_count is not None:
        compile_total = _compile_task_total(progress)
        headline = (f"Game DLL: COMPILE x {compiled}/{compile_total} compiled x "
                    f"{pending_compile_count} pending x {health}")
    elif active and percent is not None:
        headline = f"Game DLL: {phase} {completed}/{source_count} ({percent}%)  x  {health}"
    else:
        headline = f"Game DLL: {phase}  x  {health}"

    now = datetime.now(timezone.utc)
    heartbeat_age_s = _timestamp_elapsed(progress.get("heartbeat_utc"), now)
    if heartbeat_age_s is None:
        heartbeat_age_s = progress_age_s
    snapshot_stale = (isinstance(progress_age_s, (int, float))
                      and progress_age_s > 5.0)
    last_completed = _last_completed_entry(progress)
    last_completion_age_s = (_timestamp_elapsed(
        last_completed.get("ended_utc"), now) if last_completed else None)
    active_sources_value = progress.get("active_sources")
    reported_in_flight = (len(active_sources_value)
                          if isinstance(active_sources_value, list) else 0)
    in_flight_capacity = progress.get("jobs")
    request_detail = _progress_request_detail(progress, state_data)
    request_ids = [str(item) for item in (progress.get("request_ids") or []) if item]
    if not request_ids and request_detail.get("request_id"):
        request_ids = [str(request_detail.get("request_id"))]
    attempt_id = str(progress.get("build_attempt_id") or
                     request_detail.get("build_attempt_id") or "")
    details = [
        f"live: {health} x last progress {progress_age_text} ago",
        f"source gen {progress.get('source_generation') or state_data.get('source_generation') or '—'}"
        f" x published gen {current.get('generation') or '—'}",
        f"revision {revision[:12]}",
    ]
    attempt_elapsed_display = _observed_build_seconds(
        progress.get("elapsed_s"), progress_age_s, active)
    phase_elapsed_display = _observed_build_seconds(
        progress.get("phase_elapsed_ms"), progress_age_s, active, 1000.0)
    details.append(
        "attempt elapsed " + (
            f"{attempt_elapsed_display:.1f}s"
            if isinstance(attempt_elapsed_display, (int, float)) else "unknown") +
        " x phase elapsed " + (
            f"{phase_elapsed_display:.1f}s"
            if isinstance(phase_elapsed_display, (int, float)) else "unknown"))
    if last_completed:
        duration_ms = last_completed.get("duration_ms")
        duration_text = (f"{float(duration_ms):.1f} ms"
                         if isinstance(duration_ms, (int, float)) else "unknown")
        age_completion = (f"{last_completion_age_s:.0f}s ago"
                          if isinstance(last_completion_age_s, (int, float))
                          else "unknown")
        details.append(
            f"last completed file {last_completed.get('path')} x "
            f"{last_completed.get('status')} x duration {duration_text} x "
            f"completed {last_completed.get('ended_utc') or 'unknown'} ({age_completion})")
    else:
        details.append("last completed file unknown / none recorded")
    details.append(
        "time since last completion " + (
            f"{last_completion_age_s:.0f}s"
            if isinstance(last_completion_age_s, (int, float)) else "unknown") +
        " x worker heartbeat age " + (
            f"{heartbeat_age_s:.0f}s"
            if isinstance(heartbeat_age_s, (int, float)) else "unknown") +
        (" x SNAPSHOT STALE" if snapshot_stale else " x snapshot fresh"))
    details.append(
        f"request {', '.join(request_ids) or request_detail.get('request_id') or 'unknown'} "
        f"x attempt {attempt_id or request_detail.get('build_attempt_id') or 'not assigned'} "
        f"x request status {request_detail.get('status') or 'unknown'} "
        f"x result {request_detail.get('wait_reason') or request_detail.get('status') or 'unknown'}")
    details.append(
        f"reported in-flight sources {reported_in_flight}"
        + (f" / capacity {in_flight_capacity}"
           if isinstance(in_flight_capacity, int) else "")
        + (" x IN-FLIGHT EXCEEDS CAPACITY" if (
            isinstance(in_flight_capacity, int)
            and in_flight_capacity > 0
            and reported_in_flight > in_flight_capacity) else ""))
    if isinstance(progress.get("worker_elapsed_s"), (int, float)):
        details.append(f"worker elapsed {float(progress['worker_elapsed_s']):.3f}s")
    if isinstance(progress.get("elapsed_s"), (int, float)) and not isinstance(
            attempt_elapsed_display, (int, float)):
        details.append(f"attempt elapsed {float(progress['elapsed_s']):.1f}s")
    if active and phase == "MANIFEST_SNAPSHOT" and manifest_subphase:
        started_monotonic = manifest_subphase.get("started_monotonic")
        if isinstance(started_monotonic, (int, float)):
            subphase_elapsed_s = max(0.0, time.monotonic() - float(started_monotonic))
        else:
            subphase_elapsed_s = float(manifest_subphase.get("elapsed_ms") or 0) / 1000.0
        subphase_text = (f"manifest {manifest_subphase.get('subphase', 'unknown')} "
                         f"x {subphase_elapsed_s:.1f}s")
        if int(manifest_progress.get("total") or 0) > 0:
            subphase_text += (f" x {int(manifest_progress.get('completed') or 0)}"
                              f"/{int(manifest_progress.get('total') or 0)}"
                              f" ({int(manifest_progress.get('percent') or 0)}%)")
        details.append(subphase_text)
    active_sources = progress.get("active_sources")
    if isinstance(active_sources, list) and active_sources:
        active_started = progress.get("active_source_started") or {}
        for source in active_sources[:4]:
            row = active_started.get(source, {}) if isinstance(active_started, dict) else {}
            destination = str(row.get("object_path") or "object destination unknown")
            details.append(f"last reported in flight: {source} -> {destination}")
    elif progress.get("scan_current"):
        details.append("prepass current: " + str(progress["scan_current"]))
    elif progress.get("current"):
        details.append("current: " + str(progress["current"]))
    if progress.get("compiled") is not None or progress.get("skipped") is not None:
        details.append(f"CXX {int(progress.get('compiled') or 0)}  x  SKIP {int(progress.get('skipped') or 0)}")
    if scan_phase == "dependency_prepass":
        details.append(
            f"dependency prepass {scan_parsed}/{scan_total or '?'} sourced files"
            f"  x  {float(progress.get('scan_prepass_elapsed_s') or 0):.1f}s")
    if isinstance(progress.get("object_scan_s"), (int, float)):
        scan_detail = f"scan {float(progress['object_scan_s']):.3f}s"
        if isinstance(progress.get("scan_unique_dependencies"), int):
            scan_detail += f"  x  {progress['scan_unique_dependencies']} unique deps"
        if isinstance(progress.get("scan_parse_ms"), (int, float)):
            scan_detail += f"  x  parse {float(progress['scan_parse_ms']):.0f} ms"
        if isinstance(progress.get("scan_stat_ms"), (int, float)):
            scan_detail += f"  x  stat {float(progress['scan_stat_ms']):.0f} ms"
        details.append(scan_detail)
    file_events = progress.get("file_events")
    if isinstance(file_events, list) and file_events:
        recent = []
        for item in file_events[-4:]:
            if not isinstance(item, dict):
                continue
            marker = "SKIP" if item.get("status") == "skipped" else "CXX"
            seconds = float(item.get("seconds") or 0)
            recent.append(f"{marker} {seconds:.2f}s {item.get('path', '')}")
        if recent:
            details.append("latest files: " + "  x  ".join(recent))
    notes = progress.get("notes") if isinstance(progress.get("notes"), list) else []
    if notes:
        details.extend("change note: " + str(item.get("changes", ""))
                       for item in notes if isinstance(item, dict))
    else:
        details.append("change note: none; use devscripts/build-note.py --changes \"...\"")
    if current_revision == revision and current.get("status") == "ok":
        details.append(f"published generation {current.get('generation')}  x  DLL SHA256 {str(current.get('code_hash') or '—')[:16]}")
    if str(change_report.get("new_revision") or "") == revision:
        changed = (change_report.get("changed") or []) + (change_report.get("added") or [])
        changed += change_report.get("changed_headers") or []
        if changed:
            details.append("changed: " + ", ".join(str(path) for path in changed[:3]))
            if len(changed) > 3:
                details[-1] += f" (+{len(changed) - 3} more)"
    details.append("CXX = compiled  x  SKIP = existing dependency-clean object reused")
    progress["latest_change_report"] = change_report
    progress["published_generation"] = current.get("generation")
    progress["latest_live_activation"] = activation
    progress["generation_history"] = history
    progress["pending_notes"] = pending_notes
    progress["build_health"] = health
    progress["progress_age_s"] = progress_age_s
    progress["heartbeat_age_s"] = heartbeat_age_s
    progress["snapshot_stale"] = bool(snapshot_stale)
    progress["last_completed_entry"] = dict(last_completed)
    progress["last_completion_age_s"] = last_completion_age_s
    progress["reported_in_flight_count"] = reported_in_flight
    progress["reported_in_flight_capacity"] = in_flight_capacity
    progress["request_ids"] = request_ids
    progress["request_detail"] = request_detail
    progress["request_id"] = (request_ids[0] if request_ids else
                              str(request_detail.get("request_id") or ""))
    progress["attempt_id"] = attempt_id
    progress["request_status"] = str(request_detail.get("status") or "")
    progress["request_result"] = str(
        request_detail.get("wait_reason") or request_detail.get("status") or "")
    progress["source_generation"] = (
        progress.get("source_generation") or state_data.get("source_generation"))
    if activation and activation.get("generation") is not None:
        active_gen = activation.get("generation")
        published_gen = current.get("generation")
        live_text = (f"latest live activation G{active_gen} at "
                     f"{activation.get('time_utc') or 'unknown'}")
        if active_gen != published_gen:
            live_text += f" x published G{published_gen} is not yet proven active"
        details.append(live_text)
    elif activation and activation.get("scan_pending"):
        details.append("latest live activation: scanning server journal history")
    else:
        details.append("latest live activation: no game.generation.activated event found")
    if last_client_exit:
        code = last_client_exit.get("exit_code")
        code_text = (f"{code} ({last_client_exit.get('exit_code_hex') or 'hex unavailable'})"
                     if code is not None else "unavailable")
        identity = (f"{last_client_exit.get('instance_id') or 'client'} "
                    f"PID {last_client_exit.get('pid') or '?'}")
        details.append(
            "LAST GAME CLIENT EXIT: "
            f"{last_client_exit.get('classification') or 'cause unknown'} x "
            f"{identity} x exit {code_text} x "
            f"{last_client_exit.get('observed_utc') or 'time unknown'}")
        last_events = last_client_exit.get("last_events")
        if isinstance(last_events, list) and last_events:
            last_event = last_events[-1]
            if isinstance(last_event, dict):
                details.append(
                    f"last client event: {last_event.get('event') or 'unknown'} x "
                    f"{last_event.get('wall_time') or 'time unknown'}")
        artifacts = last_client_exit.get("crash_artifacts")
        if isinstance(artifacts, list) and artifacts:
            details.append("crash artifacts: " + ", ".join(str(item) for item in artifacts[:3]))
    progress["last_game_client_exit"] = last_client_exit
    return headline, "\n".join(details), progress


def _host_resource_snapshot() -> dict:
    """Sample current host pressure and memory-supported compile capacity."""
    global _HOST_RESOURCE_PROBE
    try:
        import psutil

        cpu_percent = float(psutil.cpu_percent(interval=0.2))
        memory = psutil.virtual_memory()
        available_ram_mb = round(memory.available / (1024 * 1024), 1)
        ram_percent = round(float(memory.percent), 1)
        logical_cpus = os.cpu_count() or 1
        processes = _sample_host_processes(psutil, logical_cpus)
    except Exception as psutil_error:  # noqa: BLE001 - fall back to kernel32
        try:
            if _HOST_RESOURCE_PROBE is None:
                from dev_loop.build_resource_sampler import _WindowsHostMetrics
                _HOST_RESOURCE_PROBE = _WindowsHostMetrics()
            native = _HOST_RESOURCE_PROBE.sample()
            cpu_percent = native.get("cpu_percent")
            available_ram_mb = round(
                native["memory_available_bytes"] / (1024 * 1024), 1)
            logical_cpus = int(native["logical_cpu_count"])
            ram_percent = native.get("memory_used_percent")
            processes = (_sample_host_processes(None, logical_cpus)
                         if os.name == "nt" else {"cpu": [], "ram": []})
        except Exception as native_error:  # noqa: BLE001 - surface both causes
            return {"cpu_percent": None, "available_ram_mb": None,
                    "available_jobs": None, "over_limit": False,
                    "sample_error": (f"psutil: {psutil_error}; "
                                     f"native: {native_error}")[:240]}

    from dev_loop.build_resource_sampler import memory_aware_compile_job_capacity
    available_jobs = memory_aware_compile_job_capacity(
        available_ram_mb, logical_cpus)
    over_limit = ((cpu_percent is not None and cpu_percent >= 85.0)
                  or available_ram_mb < 2048.0)
    return {
        "cpu_percent": round(cpu_percent, 1) if cpu_percent is not None else None,
        "ram_percent": ram_percent,
        "top_processes": processes,
        "available_ram_mb": available_ram_mb,
        "logical_cpus": logical_cpus,
        "available_jobs": available_jobs,
        "over_limit": over_limit,
        "low_ram_fallback": available_ram_mb < 512.0,
        "reason": ("host_saturated_aggressive_jobs" if over_limit
                   else "memory_aware_jobs"),
        "sample_error": "",
    }


def _sample_host_processes(psutil, logical_cpus: int) -> dict:
    """Rank process CPU over successive status samples, in whole-host percent."""
    global _HOST_PROCESS_PROBE
    if os.name == "nt":
        try:
            if _HOST_PROCESS_PROBE is None:
                from .build_resource_sampler import _WindowsProcessMetrics
                _HOST_PROCESS_PROBE = _WindowsProcessMetrics()
            rows = []
            for process in _HOST_PROCESS_PROBE.sample():
                memory = _HOST_PROCESS_PROBE.memory(process["pid"])
                ticks = process.get("cpu_time_100ns")
                rows.append((process["pid"], process["executable"],
                             process.get("create_time"),
                             ticks / 10_000_000 if ticks is not None else None,
                             memory.get("rss_bytes")))
            return _rank_host_processes(rows, logical_cpus)
        except (OSError, AttributeError, KeyError, ValueError):
            # Keep rankings available if native process enumeration fails.
            pass
    if psutil is None:
        return {"cpu": [], "ram": []}
    rows = []
    try:
        for process in psutil.process_iter(
                ["pid", "name", "create_time", "cpu_times", "memory_info"],
                ad_value=None):
            try:
                info = process.info
                times = info.get("cpu_times")
                memory = info.get("memory_info")
                rows.append((info["pid"], info.get("name"), info.get("create_time"),
                             float(times.user + times.system) if times else None,
                             memory.rss if memory else None))
            except (psutil.Error, OSError, AttributeError, TypeError):
                continue
    except (psutil.Error, OSError):
        pass
    return _rank_host_processes(rows, logical_cpus)


def _rank_host_processes(rows, logical_cpus: int) -> dict:
    """Rank only comparable process lifetimes and retain the latest baseline."""
    global _PROCESS_CPU_SAMPLES
    now = time.monotonic()
    previous = _PROCESS_CPU_SAMPLES
    current = {}
    ranked = []
    for pid, name, created, cpu_time, rss in rows:
        identity = (pid, created)
        old = previous.get(identity)
        cpu = None
        if created is not None and cpu_time is not None:
            current[identity] = (now, cpu_time)
            if old and now > old[0] and cpu_time >= old[1]:
                cpu = 100.0 * (cpu_time - old[1]) / (now - old[0]) / max(1, logical_cpus)
        ranked.append({"pid": pid, "name": name or "unknown",
                       "cpu_percent": round(cpu, 1) if cpu is not None else None,
                       "ram_mb": round(rss / (1024 * 1024), 1) if rss is not None else None})
    _PROCESS_CPU_SAMPLES = current
    return {
        "cpu": sorted((row for row in ranked if row["cpu_percent"] is not None),
                      key=lambda row: row["cpu_percent"], reverse=True)[:3],
        "ram": sorted((row for row in ranked if row["ram_mb"] is not None),
                      key=lambda row: row["ram_mb"], reverse=True)[:3],
    }


def _dashboard_compile_load(progress: dict, model: dict) -> dict:
    """Separate live translation units from the worker limit and history."""
    build = model.get("game_build") or {}
    active, _ = _game_build_activity(
        progress.get("status"), build.get("status"),
        progress.get("progress_age_s"), model.get("active_build_generation"))
    sources = progress.get("active_sources")
    return {
        "active": len(sources) if active and isinstance(sources, list)
        else (None if active else 0),
        "capacity": progress.get("jobs") if active else None,
        "maximum": 10,
    }


def _last_completed_entry(progress: dict) -> dict:
    """Return the newest recorded terminal file result, including duration/age."""
    top_path = str(progress.get("last_completed_path") or "")
    top_utc = str(progress.get("last_completed_utc") or "")
    if top_path and top_utc:
        return {
            "path": top_path,
            "status": str(progress.get("last_completion_status") or "completed"),
            "duration_ms": progress.get("last_completion_ms"),
            "ended_utc": top_utc,
            "compile_invoked": bool(
                progress.get("last_completion_compile_invoked")),
        }
    events = progress.get("file_events")
    if isinstance(events, list):
        for event in reversed(events):
            if not isinstance(event, dict):
                continue
            path = str(event.get("path") or "")
            stamp = event.get("ended_utc") or event.get("wall_time")
            if not path or not stamp:
                continue
            compile_invoked = bool(event.get("compile_invoked"))
            duration = (event.get("compile_ms") if compile_invoked
                        else event.get("dependency_check_ms"))
            if duration is None:
                duration = (event.get("duration_ms")
                            if compile_invoked or event.get("status") == "compiled"
                            else event.get("task_elapsed_ms"))
            return {
                "path": path,
                "status": str(event.get("status") or "completed"),
                "duration_ms": duration,
                "ended_utc": str(stamp),
                "compile_invoked": compile_invoked,
            }
    return {}


def _progress_request_detail(progress: dict, state_data: dict) -> dict:
    """Choose the request related to the current/last attempt."""
    game_build = (state_data.get("game_build")
                  if isinstance(state_data.get("game_build"), dict) else {})
    records = (game_build.get("request_details")
               if isinstance(game_build.get("request_details"), dict) else {})
    request_ids = [str(item) for item in (progress.get("request_ids") or []) if item]
    attempt_id = str(progress.get("build_attempt_id") or "")
    for request_id in request_ids:
        record = records.get(request_id)
        if isinstance(record, dict):
            return dict(record)
    if attempt_id:
        for record in records.values():
            if (isinstance(record, dict)
                    and str(record.get("build_attempt_id") or "") == attempt_id):
                return dict(record)
    for record in reversed(list(records.values())):
        if isinstance(record, dict) and str(record.get("status") or "") in (
                "building", "queued"):
            return dict(record)
    if records:
        last = list(records.values())[-1]
        if isinstance(last, dict):
            return dict(last)
    return {}


def _compile_completion_age(progress: dict, now: datetime) -> float | None:
    """Approximate age of the last recorded compile completion or phase start."""
    events = progress.get("file_events")
    if isinstance(events, list):
        for event in reversed(events):
            if not isinstance(event, dict):
                continue
            if not (event.get("compile_invoked") or event.get("status") == "compiled"):
                continue
            stamp = event.get("ended_utc") or event.get("wall_time")
            if stamp:
                return _timestamp_elapsed(stamp, now)
    return _timestamp_elapsed(progress.get("phase_started_utc"), now)


def _observed_build_seconds(value: object, age: object, active: bool,
                            scale: float = 1.0) -> float | None:
    """Advance a worker duration only while its snapshot is fresh."""
    if not isinstance(value, (int, float)):
        return None
    seconds = max(0.0, float(value) / scale)
    if active and isinstance(age, (int, float)) and 0 <= age <= 5:
        seconds += float(age)
    return seconds


def _game_dll_queue_view(model: dict, progress: dict) -> tuple[str, str, str, float | None, str]:
    game_build = model.get("game_build") if isinstance(model.get("game_build"), dict) else {}
    requests = game_build.get("requests") if isinstance(game_build.get("requests"), dict) else {}
    queued = 1 if any(value == "queued" for value in requests.values()) else 0
    progress_status = str(progress.get("status") or "").lower()
    daemon_status = str(game_build.get("status") or "").lower()
    active, activity_health = _game_build_activity(
        progress_status, daemon_status, progress.get("progress_age_s"),
        model.get("active_build_generation"))
    progress_active = progress_status in ("preparing", "running")
    active = int(active)
    queue_summary = f"{active} active DLL build  x  {queued} queued generation"
    jobs = progress.get("jobs")
    resource = progress.get("resource") if isinstance(progress.get("resource"), dict) else {}
    if jobs:
        job_label = (f"{jobs} compile job(s)" if active
                     else f"last build used {jobs} compile job(s)")
        queue_summary += f"  x  {job_label}"
    available_jobs = resource.get("available_jobs")
    recent_job_counts = {}
    generation_history = progress.get("generation_history")
    if isinstance(generation_history, list):
        for generation_summary in generation_history:
            if not isinstance(generation_summary, dict):
                continue
            worker_metrics = generation_summary.get("worker_metrics")
            recent_jobs = (worker_metrics.get("jobs")
                           if isinstance(worker_metrics, dict) else None)
            if isinstance(recent_jobs, int) and recent_jobs > 0:
                recent_job_counts[recent_jobs] = recent_job_counts.get(recent_jobs, 0) + 1
    usual_jobs = (max(recent_job_counts, key=recent_job_counts.get)
                  if recent_job_counts else None)
    if usual_jobs is not None:
        usual_count = recent_job_counts[usual_jobs]
        sample_size = sum(recent_job_counts.values())
        queue_summary += (f"  x  usual capacity {usual_jobs} job(s) "
                          f"({usual_count}/{sample_size} recent builds)")
    elif available_jobs is not None:
        queue_summary += f"  x  resource capacity {available_jobs} job(s)"
    if resource.get("cpu_percent") is not None and resource.get("available_ram_mb") is not None:
        queue_summary += (f"  x  host CPU {float(resource['cpu_percent']):.0f}%"
                          f" / free {float(resource['available_ram_mb']):.0f} MB")
    if resource.get("sample_error"):
        queue_summary += "  x  host resource sample unavailable"
    elif resource.get("over_limit"):
        queue_summary += "  x  HOST PRESSURE: compile may feel slower"
    elif available_jobs is not None:
        queue_summary += "  x  memory-aware job capacity"
    generation = progress.get("generation") or game_build.get("generation")
    source_total = int(progress.get("total") or 0)
    completed = int(progress.get("completed") or 0)
    health = str(progress.get("build_health") or "").upper()
    scan_phase = str(progress.get("scan_phase") or "").lower()
    progress_age = progress.get("progress_age_s")
    age_text = (f"{float(progress_age):.0f}s" if isinstance(progress_age, (int, float))
                else "unknown")
    if active:
        job_title = f"BUILDING game-g{generation}.dll" if generation else "BUILDING game DLL · selecting generation"
        if scan_phase == "dependency_prepass":
            job_title += "  x  DEPENDENCY PREPASS"
        if health.startswith("NO PROGRESS"):
            job_title += f"  x  NO PROGRESS {age_text}"
        elif health.startswith("SLOW"):
            job_title += f"  x  SLOW {age_text}"
    elif queued:
        job_title = "QUEUED x edits coalesce into the next game DLL generation"
    elif not active and activity_health == "STALE" and progress_active:
        job_title = f"INCOMPLETE · NOT RUNNING · last progress {age_text} ago"
    elif daemon_status == "failed" or progress_status == "failed":
        job_title = "LAST GAME DLL BUILD FAILED"
    elif progress_status in ("ok", "published", "success", "succeeded", "no_op") and (
            bool(progress.get("no_op")) or progress_status == "no_op" or
            (source_total > 0 and completed >= source_total)):
        job_title = (f"PUBLISHED · game-g{generation}.dll · 100%"
                     if generation else "PUBLISHED x game DLL x 100%")
        if progress.get("no_op") or progress_status == "no_op":
            job_title += " x NO-OP"
    elif generation:
        job_title = f"IDLE x last published game-g{generation}.dll"
    else:
        job_title = "IDLE x no game DLL build queued"

    phase = str(progress.get("phase") or daemon_status or "idle").replace("_", " ").upper()
    now = datetime.now(timezone.utc)
    elapsed_seconds = _observed_build_seconds(progress.get("elapsed_s"), progress_age, active)
    if elapsed_seconds is None and not active:
        elapsed_seconds = game_build.get("last_duration_seconds")
    total_text = (_format_duration(float(elapsed_seconds)) if isinstance(elapsed_seconds, (int, float))
                  else "unavailable")

    phase_elapsed = _observed_build_seconds(
        progress.get("phase_elapsed_ms"), progress_age, active, 1000.0)
    phase_text = _format_duration(phase_elapsed) if phase_elapsed is not None else "not reported"
    subphase_data = progress.get("subphase")
    if isinstance(subphase_data, dict):
        subphase = str(subphase_data.get("subphase") or "").strip()
        subphase_elapsed_ms = subphase_data.get("elapsed_ms")
    else:
        subphase = str(subphase_data or "").strip()
        subphase_elapsed_ms = progress.get("subphase_elapsed_ms")
    subphase_elapsed = (_observed_build_seconds(
        subphase_elapsed_ms, progress_age, active, 1000.0) if subphase else None)
    compiled = int(progress.get("compiled") or 0)
    pending_compile_count = progress.get("pending")
    pending_compile_count = (int(pending_compile_count)
                             if isinstance(pending_compile_count, int)
                             and pending_compile_count >= 0 else None)
    show_compile_count = (active and phase == "COMPILE"
                          and pending_compile_count is not None)
    attempt_display = f"ATTEMPT {total_text}"
    if not active and activity_health == "STALE" and progress_active:
        attempt_state = f"INCOMPLETE · NOT RUNNING · last progress {age_text} ago"
    else:
        attempt_state = "RUNNING" if active else "TOTAL"
    timer = (f"G{generation}  ·  {attempt_display}  ·  {attempt_state}"
             if generation else f"DLL build  ·  {attempt_display}  ·  {attempt_state}")
    if active and isinstance(progress_age, (int, float)) and progress_age > 5:
        timer += f"\nSNAPSHOT STALE x last update {age_text} ago x clocks frozen"
    compile_total = _compile_task_total(progress)
    timer += (f"\nATTEMPT ELAPSED {total_text} x PHASE ELAPSED {phase_text}"
              f"\nCOMPILED {compiled}/{compile_total if compile_total is not None else 'unknown'}"
              f" x {pending_compile_count if pending_compile_count is not None else 'unknown'} PENDING"
              f" / REPORTED IN FLIGHT {progress.get('reported_in_flight_count', 0)}"
              + (f" (CAPACITY {progress.get('reported_in_flight_capacity')})"
                 if isinstance(progress.get("reported_in_flight_capacity"), int)
                 else ""))
    last_completed = progress.get("last_completed_entry") or {}
    last_age = progress.get("last_completion_age_s")
    if isinstance(last_completed, dict) and last_completed.get("path"):
        duration = last_completed.get("duration_ms")
        duration_text = (f"{float(duration):.1f} ms"
                         if isinstance(duration, (int, float)) else "unknown")
        timer += (f"\nLAST COMPLETED {last_completed.get('path')} x "
                  f"{duration_text} x age "
                  f"{float(last_age):.0f}s" if isinstance(last_age, (int, float))
                  else f"\nLAST COMPLETED {last_completed.get('path')} x {duration_text} x age unknown")
    else:
        timer += "\nLAST COMPLETED none reported"
    hb_age = progress.get("heartbeat_age_s")
    timer += ("\nTIME SINCE LAST COMPLETION " +
              (f"{float(last_age):.0f}s" if isinstance(last_age, (int, float))
               else "unknown") +
              " x WORKER HEARTBEAT AGE " +
              (f"{float(hb_age):.0f}s" if isinstance(hb_age, (int, float))
               else "unknown") +
              (" x SNAPSHOT STALE" if progress.get("snapshot_stale") else ""))
    request_id = str(progress.get("request_id") or "")
    attempt_id = str(progress.get("attempt_id") or
                     progress.get("build_attempt_id") or "")
    timer += (f"\nREQUEST {request_id or 'unknown'} x "
              f"ATTEMPT {attempt_id or 'not assigned'} x "
              f"STATUS {progress.get('request_status') or 'unknown'} x "
              f"RESULT {progress.get('request_result') or 'unknown'}")
    if progress.get("published_generation") is not None:
        timer += f"\nPUBLISHED GENERATION {progress.get('published_generation')}"
    timer += (f"\nPHASE {phase} {phase_text} x COMPILED {compiled}/{compile_total} x "
              f"{pending_compile_count} LEFT TO COMPILE" if show_compile_count
              else f"\nPHASE {phase} {phase_text}")
    if active and phase == "COMPILE":
        completion_age = _compile_completion_age(progress, now)
        if completion_age is not None and completion_age >= 120:
            timer += (f"\nNO RECORDED COMPILE COMPLETION for "
                      f"{_format_duration(completion_age)} x heartbeat may still be live")
    if subphase:
        subphase_text = (_format_duration(subphase_elapsed)
                         if subphase_elapsed is not None else "duration not reported")
        timer += f"  x  SUBPHASE {subphase} {subphase_text}"
    updated = str(progress.get("last_progress_utc")
                  or progress.get("updated_utc")
                  or model.get("updated_at") or "unknown")
    stamp = (f"as of {updated}  x  progress age {age_text}  x  "
             f"health {health or 'UNKNOWN'}  x  phase {phase}")
    skipped = int(progress.get("skipped") or 0)
    scan_parsed = int(progress.get("scan_parsed") or 0)
    scan_total = int(progress.get("scan_total") or 0)
    ratio = None
    if resource.get("sample_error"):
        resource_tip = "RESOURCE TIP: host sample unavailable; current job limit unknown"
    elif resource.get("low_ram_fallback"):
        resource_tip = "RESOURCE TIP: critically low RAM x continuing with 1 compile job"
    elif (available_jobs is not None
          and float(resource.get("available_ram_mb") or 0) < 1408.0):
        resource_tip = "RESOURCE TIP: low RAM x continuing with minimum 1 compile job"
    elif resource.get("over_limit"):
        capacity = (f"current resource headroom up to {available_jobs} jobs (10 max)"
                    if available_jobs is not None else "job capacity unavailable")
        usual = f"usual build size {usual_jobs} job(s) x " if usual_jobs is not None else ""
        resource_tip = f"RESOURCE TIP: host pressure may slow builds x {usual}{capacity}"
    elif available_jobs is not None and resource.get("cpu_percent") is None:
        usual = f"usual build size {usual_jobs} x " if usual_jobs is not None else ""
        resource_tip = (f"RESOURCE TIP: CPU sample warming up x "
                        f"{usual}current headroom up to {available_jobs} jobs (10 max)")
    elif available_jobs is not None:
        cpu_percent = float(resource["cpu_percent"])
        ram_mb = float(resource["available_ram_mb"])
        usual = f"usual {usual_jobs} job(s) x " if usual_jobs is not None else ""
        resource_tip = (f"RESOURCE TIP: {usual}current headroom up to {available_jobs} jobs (10 max) x "
                        f"CPU {cpu_percent:.0f}% x {ram_mb / 1024.0:.1f} GB free")
    else:
        resource_tip = "RESOURCE TIP: compile capacity is unavailable"

    if active and scan_phase == "dependency_prepass":
        ratio = (min(1.0, max(0.0, scan_parsed / scan_total))
                 if scan_total else None)
        percent_text = f"{round(ratio * 100)}%" if ratio is not None else "percentage unavailable"
        text = (f"{scan_parsed}/{scan_total or '?'} depfiles parsed x "
                f"{percent_text} x DEPENDENCY PREPASS")
    elif ((active and source_total > 0 and phase in ("OBJECT CACHE SCAN", "COMPILE"))
          or (not active and progress_status in (
              "ok", "published", "success", "succeeded") and source_total > 0)):
        ratio = min(1.0, max(0.0, completed / source_total))
        text = (f"{completed}/{source_total} source units x {round(ratio * 100)}% x "
                f"{compiled} compiled / {skipped} reused")
    elif not active and (bool(progress.get("no_op")) or progress_status == "no_op"):
        ratio = 1.0
        text = "NO-OP generation published x 100%"
    elif active:
        text = f"{phase} x completion percentage unavailable for this phase"
    else:
        text = job_title
    text += f"\n{resource_tip}"
    return queue_summary, job_title, stamp + "\n" + text, ratio, timer
def run(status_provider: Callable[[], dict],
        control: Callable[..., dict | bool],
        title: str,
        process_provider: Callable[[], list[dict]] | None = None, *,
        start_minimized: bool = False) -> int:
    policy = _dashboard_resource_policy()
    import tkinter as tk

    if os.name == "nt":
        try:
            shell = ctypes.WinDLL("shell32", use_last_error=True)
            set_app_id = shell.SetCurrentProcessExplicitAppUserModelID
            set_app_id.argtypes = [ctypes.c_wchar_p]
            set_app_id.restype = ctypes.c_long
            result = set_app_id(APP_USER_MODEL_ID)
            if result < 0:
                raise OSError(result, "could not register dashboard app identity")
        except (AttributeError, OSError) as error:
            # The top-level WS_EX_APPWINDOW style still keeps the window in the
            # taskbar and Alt+Tab if the optional shell grouping ID is unavailable.
            app_id_error = str(error)
        else:
            app_id_error = ""
    else:
        app_id_error = ""

    font_library = _private_font()
    saved_ui_state = _load_ui_state()
    themes = _theme_presets()
    theme = next((item for item in themes if item["id"] == saved_ui_state.get("theme")),
                 themes[0])
    for key in ("BLACK", "RED", "GREEN", "ACCENT", "WHITE", "YELLOW", "BORDER",
                "HOVER", "SURFACE", "PANEL", "MUTED", "DISABLED"):
        globals()[key] = theme["colors"][key]
    saved_bounds = saved_ui_state.get("window_bounds")
    saved_geometry = str(saved_ui_state.get("geometry") or "")
    if (isinstance(saved_bounds, dict)
            and all(type(saved_bounds.get(key)) is int
                    for key in ("x", "y", "width", "height"))
            and saved_bounds["width"] >= MIN_WIDTH
            and saved_bounds["height"] >= MIN_HEIGHT):
        saved_geometry = _tk_geometry(
            saved_bounds["width"], saved_bounds["height"],
            saved_bounds["x"], saved_bounds["y"])
    elif not (re.fullmatch(r"\d+x\d+\+-?\d+\+-?\d+", saved_geometry)
              or re.fullmatch(r"\d+x\d+[+-]\d+[+-]\d+", saved_geometry)):
        saved_geometry = "880x760"
    dpi_error = ""
    if os.name == "nt":
        try:
            user32 = ctypes.WinDLL("user32", use_last_error=True)
            set_dpi = user32.SetThreadDpiAwarenessContext
            set_dpi.argtypes = [ctypes.c_void_p]
            set_dpi.restype = ctypes.c_void_p
            if not set_dpi(ctypes.c_void_p(-4)):  # PER_MONITOR_AWARE_V2
                dpi_error = str(ctypes.WinError(ctypes.get_last_error()))
        except (AttributeError, OSError) as error:
            dpi_error = str(error)
    root = tk.Tk()
    if start_minimized:
        root.withdraw()
    icon_error = ""
    try:
        if os.name == "nt":
            root.iconbitmap(default=str(DASHBOARD_ICON))
        else:
            dashboard_icon = tk.PhotoImage(file=str(DASHBOARD_ICON.with_suffix(".png")))
            root.iconphoto(True, dashboard_icon)
    except tk.TclError as error:
        icon_error = str(error)
    available_fonts = tuple(str(name) for name in tkfont.families(root))
    family = next((name for name in available_fonts
                   if name.casefold() == "mingliu"), "")
    if not family:
        family = "MingLiU" if font_library else "Courier New"
    root.option_add("*Font", (family, _scaled_size(11)))
    root.title(title)
    # Keep a normal Windows top-level frame so Win+Arrow and shell snapping work.
    root.overrideredirect(False)
    root.resizable(True, True)
    root.minsize(MIN_WIDTH, MIN_HEIGHT)
    root.geometry(saved_geometry)
    root.configure(background=BLACK)
    if os.name == "nt":
        root.after(250, lambda: _recover_disconnected_monitor_position(root))

    dashboard_session_id = (
        datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%S.%fZ")
        + f"-pid{os.getpid()}-{uuid.uuid4().hex[:8]}")
    dashboard_events_path = (
        REPO_ROOT / ".dev" / "dashboard-sessions" / dashboard_session_id
        / "events.jsonl")
    state = {
        "theme": theme["id"],
        "frozen": False,
        "after_id": None,
        "refresh_after_id": None,
        "reflow_after_id": None,
        "last_reflow_size": None,
        "last_reflow_wrap": None,
        "closing": False,
        "restart_requested": False,
        "maximized": False,
        "restore_geometry": None,
        "window_geometry": saved_geometry,
        "window_bounds": saved_bounds if isinstance(saved_bounds, dict) else None,
        "geometry_save_after": None,
        "drag": None,
        "resize": None,
        "compact": None,
        "wide": None,
        "app_id_error": app_id_error,
        "minimized": False,
        "pending_request_id": "",
        "pending_checkout_id": "main",
        "launch_started_monotonic": None,
        "launch_started_epoch": None,
        "current_events_path": "",
        "launch_events_path_before": "",
        "launch_request_id": "",
        "launch_client_started_elapsed": None,
        "launch_client_reused": False,
        "launch_readiness_elapsed": None,
        "launch_timing_status": "",
        "launch_timing_message": "",
        "launch_ack_elapsed": None,
        "control_queue": queue.Queue(),
        "control_results": queue.SimpleQueue(),
        "launch_modes": [],
        "active_mode": "",
        "latest_model": {},
        "status_refresh_queue": queue.SimpleQueue(),
        "status_refresh_in_flight": False,
        "status_refresh_requested_monotonic": 0.0,
        "status_refresh_last_completed_monotonic": 0.0,
        "status_refresh_pending": False,
        "status_refresh_coalesced_count": 0,
        "status_refresh_error": "",
        "last_user_activity_monotonic": time.monotonic(),
        "refresh_wake_pending": False,
        "last_refresh_cadence": "",
        "suite_snapshot": None,
        "suite_events": [],
        "suite_snapshot_last_monotonic": 0.0,
        "provider_control_lock": threading.RLock(),
        "last_slow_refresh_log": 0.0,
        "processes": [],
        "live_output": deque(maxlen=300),
        "last_live_message": "",
        "gutter_signature": None,
        "process_rows": {},
        "rendered_processes": [],
        "selected_process_key": "",
        "process_scan_queue": queue.SimpleQueue(),
        "process_scan_in_flight": False,
        "process_scan_last_started": 0.0,
        "process_scan_last_success": "",
        "process_scan_last_success_monotonic": 0.0,
        "process_scan_error": "",
        "checkout_rows": {},
        "dashboard_refresh_monotonic": 0.0,
        "dashboard_refresh_utc": "",
        "dashboard_refresh_count": 0,
        "game_queue_render_key": None,
        "collapsed": dict(saved_ui_state.get("collapsed", {}) or {}),
        "panel_heights": _saved_panel_heights(
            saved_ui_state.get("panel_heights")),
        "panel_widths": {
            key: max(240, min(4096, width))
            for key, width in (saved_ui_state.get("panel_widths") or {}).items()
            if key in PANEL_HEIGHT_DEFAULTS and type(width) is int
        } if isinstance(saved_ui_state.get("panel_widths"), dict) else {},
        "coordination_store": None,
        "coordination_error": "",
        "coordination_snapshot": {},
        "coordination_agent_rows": {},
        "coordination_recipient_names": (),
        "coordination_request_queue": queue.Queue(maxsize=1),
        "coordination_result_queue": queue.SimpleQueue(),
        "coordination_reader_started": False,
        "coordination_snapshot_in_flight": False,
        "coordination_request_last_monotonic": 0.0,
        "coordination_view_open": False,
        "coordination_render_in_progress": False,
        "coordination_render_after_id": None,
        "checkout_render_in_progress": False,
        "checkout_render_after_id": None,
        "checkout_render_generation": 0,
        "last_coordination_log": 0.0,
        "dashboard_event_queue": queue.Queue(
            maxsize=policy["dashboard_event_queue_capacity"]),
        "dashboard_control_event_queue": queue.SimpleQueue(),
        "dashboard_event_dropped": 0,
        "dashboard_event_dropped_lock": threading.Lock(),
        "dashboard_session_id": dashboard_session_id,
        "dashboard_events_path": str(dashboard_events_path),
        "dashboard_event_sequence": 0,
        "dashboard_event_sequence_lock": threading.Lock(),
        "dashboard_event_persist_error": "",
        "dashboard_launch_action_ids": {},
        "dashboard_launch_terminal_logged": set(),
        "coordination_send_status": "",
        "coordination_recipient": "all",
    }

    def dashboard_work_active() -> bool:
        if state["frozen"]:
            return False
        now = time.monotonic()
        if now - state["last_user_activity_monotonic"] < policy["activity_awake_seconds"]:
            return True
        if (state["status_refresh_in_flight"] or state["pending_request_id"]
                or state["launch_timing_status"] == "pending"
                or not state["control_queue"].empty()):
            return True
        model = state.get("latest_model") or {}
        phase = str(model.get("phase") or "").lower()
        build = model.get("game_build")
        build_status = (build.get("status") if isinstance(build, dict) else
                        model.get("game_build_status"))
        if phase in ("building", "pending", "queued") or str(
                build_status or "").lower() in ("building", "pending", "queued"):
            return True
        suite = state.get("suite_snapshot") or {}
        if str(suite.get("state") or "").lower() in ("running", "pending", "queued"):
            return True
        for job in model.get("jobs") or []:
            if str(job.get("status") or "").lower() in ("starting", "running", "stopping"):
                return True
        return False

    def log_dashboard_event(event: str, fields: dict, *, cooldown_key: str = "",
                            cooldown_seconds: float = 1.0) -> None:
        now = time.monotonic()
        if cooldown_key:
            last = float(state.get(cooldown_key) or 0.0)
            if now - last < cooldown_seconds:
                return
            state[cooldown_key] = now
        record = {
            "category": "DASHBOARD",
            "event": event,
            "fields": fields,
            "pid": os.getpid(),
            "dashboard_session_id": state["dashboard_session_id"],
            "wall_time": datetime.now(timezone.utc).isoformat(
                timespec="milliseconds").replace("+00:00", "Z"),
        }
        with state["dashboard_event_sequence_lock"]:
            state["dashboard_event_sequence"] += 1
            record["sequence"] = state["dashboard_event_sequence"]
            if (str(event).startswith("dashboard.control.")
                    or event in ("dashboard.session.started", "dashboard.session.ended",
                                 "dashboard.events.persist_failed")):
                state["dashboard_control_event_queue"].put(record)
                return
        event_queue = state["dashboard_event_queue"]
        while True:
            try:
                event_queue.put_nowait(record)
                return
            except queue.Full:
                try:
                    event_queue.get_nowait()
                except queue.Empty:
                    continue
                with state["dashboard_event_dropped_lock"]:
                    state["dashboard_event_dropped"] += 1

    def dashboard_event_writer() -> None:
        event_queue = state["dashboard_event_queue"]
        journal = None
        try:
            Path(state["dashboard_events_path"]).parent.mkdir(
                parents=True, exist_ok=True)
            journal = open(state["dashboard_events_path"], "a", encoding="utf-8",
                           newline="\n")
        except OSError as error:
            state["dashboard_event_persist_error"] = str(error)
        try:
            print(f"[DASHBOARD EVENTS] {state['dashboard_events_path']}", flush=True)
        except (OSError, ValueError):
            pass
        while True:
            try:
                record = state["dashboard_control_event_queue"].get_nowait()
            except queue.Empty:
                try:
                    record = event_queue.get(timeout=0.1)
                except queue.Empty:
                    continue
            if record is None:
                if journal is not None:
                    try:
                        journal.close()
                    except OSError:
                        pass
                return
            with state["dashboard_event_dropped_lock"]:
                dropped = state["dashboard_event_dropped"]
                state["dashboard_event_dropped"] = 0
            if dropped:
                dropped_record = {
                    "category": "DASHBOARD",
                    "event": "dashboard.events.dropped_oldest",
                    "fields": {"dropped_count": dropped,
                               "queue_capacity": policy[
                                   "dashboard_event_queue_capacity"]},
                    "pid": os.getpid(),
                    "dashboard_session_id": state["dashboard_session_id"],
                    "wall_time": _utc_now_iso(),
                }
            try:
                serialized = json.dumps(record, separators=(",", ":"))
                print(serialized, flush=True)
                if (journal is not None and
                        (str(record.get("event", "")).startswith("dashboard.control.")
                         or record.get("event") in ("dashboard.session.started",
                                                     "dashboard.session.ended"))):
                    journal.write(serialized + "\n")
                    journal.flush()
                if dropped:
                    print(json.dumps(dropped_record, separators=(",", ":")), flush=True)
            except (OSError, TypeError, ValueError) as error:
                if journal is not None:
                    try:
                        journal.close()
                    except OSError:
                        pass
                    journal = None
                    state["dashboard_event_persist_error"] = str(error)
                    persistence_error = {
                        "category": "DASHBOARD",
                        "event": "dashboard.events.persist_failed",
                        "fields": {"dashboard_session_id": state["dashboard_session_id"],
                                   "path": state["dashboard_events_path"],
                                   "error": str(error)[:300]},
                        "pid": os.getpid(),
                        "wall_time": _utc_now_iso(),
                    }
                    try:
                        print(json.dumps(persistence_error, separators=(",", ":")),
                              flush=True)
                    except (OSError, ValueError):
                        pass
                    log_dashboard_event("dashboard.events.persist_failed", {
                        "dashboard_session_id": state["dashboard_session_id"],
                        "path": state["dashboard_events_path"],
                        "error": str(error)[:300],
                    })
                continue

    threading.Thread(target=dashboard_event_writer,
                     name="dashboard-event-writer", daemon=True).start()
    log_dashboard_event("dashboard.session.started", {
        "dashboard_session_id": dashboard_session_id,
        "journal_path": str(dashboard_events_path),
        "font_family": family,
        "theme": theme["id"],
        "font_scale": FONT_SCALE,
        "icon_path": str(DASHBOARD_ICON),
        "icon_error": icon_error,
        "dpi_error": dpi_error,
    })
    def measure_ui_stage(name: str, operation):
        started = time.perf_counter()
        thread_started = time.thread_time()
        try:
            return operation()
        finally:
            elapsed_ms = round((time.perf_counter() - started) * 1000.0, 1)
            thread_cpu_ms = round((time.thread_time() - thread_started) * 1000.0, 1)
            if elapsed_ms >= 50.0:
                log_dashboard_event(
                    "dashboard.stage.slow",
                    {"stage": name, "duration_ms": elapsed_ms,
                     "thread_cpu_ms": thread_cpu_ms,
                     "refresh_number": state["dashboard_refresh_count"]},
                    cooldown_key=f"last_stage_log_{name}",
                    cooldown_seconds=2.0)

    def request_status_refresh() -> None:
        if state["closing"]:
            return
        started = time.monotonic()
        cadence = _dashboard_refresh_cadence(policy, dashboard_work_active())
        too_soon = started - max(
            state["status_refresh_requested_monotonic"],
            state["status_refresh_last_completed_monotonic"]
        ) < cadence["status_seconds"]
        if state["status_refresh_in_flight"] or too_soon:
            state["status_refresh_pending"] = True
            state["status_refresh_coalesced_count"] += 1
            return
        state["status_refresh_requested_monotonic"] = started
        state["status_refresh_in_flight"] = True
        had_pending = state["status_refresh_pending"]
        state["status_refresh_pending"] = False
        coalesced = state["status_refresh_coalesced_count"]
        state["status_refresh_coalesced_count"] = 0
        if coalesced:
            log_dashboard_event(
                "dashboard.work.refresh_coalesced",
                {"replaced_count": coalesced, "kept": "latest_status_request",
                 "pending_before_start": had_pending})

        def read_status() -> None:
            model = {}
            error_text = ""
            stage_metrics = {}

            def measure_status_stage(name: str, operation):
                stage_started = time.perf_counter()
                thread_started = time.thread_time()
                try:
                    return operation()
                finally:
                    stage_metrics[name] = {
                        "duration_ms": round(
                            (time.perf_counter() - stage_started) * 1000.0, 1),
                        "thread_cpu_ms": round(
                            (time.thread_time() - thread_started) * 1000.0, 1),
                    }

            try:
                def read_provider():
                    with state["provider_control_lock"]:
                        return status_provider() or {}

                value = measure_status_stage("status_provider", read_provider)
                model = value if isinstance(value, dict) else {}
                try:
                    headline, detail, progress = measure_status_stage(
                        "game_dll_progress",
                        lambda: _game_dll_progress(
                            str(model.get("checkout") or "")))
                    host_resource = measure_status_stage(
                        "host_resource_sample", _host_resource_snapshot)
                    progress_resource = (progress.get("resource")
                                         if isinstance(progress.get("resource"), dict) else {})
                    progress["resource"] = {**progress_resource, **host_resource}
                    summary, job_title, stamp, ratio, timer = measure_status_stage(
                        "game_dll_queue_view",
                        lambda: _game_dll_queue_view(model, progress))
                    model["_game_queue_snapshot"] = {
                        "headline": headline, "detail": detail, "progress": progress,
                        "summary": summary, "job_title": job_title,
                        "stamp": stamp, "ratio": ratio, "timer": timer,
                    }
                except Exception as error:  # noqa: BLE001 - game progress is ancillary
                    model["_game_queue_snapshot"] = {
                        "headline": "Game DLL: progress unavailable",
                        "detail": str(error)[:160], "progress": {},
                        "summary": "Build queue status unavailable",
                        "job_title": "Queue read failed", "stamp": "", "ratio": None,
                        "timer": "DLL build timer unavailable",
                    }
            except Exception as error:  # noqa: BLE001 - surface without blocking Tk
                error_text = str(error)
            model["_dashboard_status_stage_metrics"] = stage_metrics
            finished = time.monotonic()
            state["status_refresh_queue"].put(
                (model, error_text, started, finished))

        threading.Thread(target=read_status, name="dashboard-status-read",
                         daemon=True).start()

    def apply_status_refresh() -> None:
        try:
            model, error_text, started, finished = state["status_refresh_queue"].get_nowait()
        except queue.Empty:
            return
        state["status_refresh_in_flight"] = False
        state["status_refresh_last_completed_monotonic"] = time.monotonic()
        elapsed_ms = round(max(0.0, finished - started) * 1000.0, 1)
        if error_text:
            state["status_refresh_error"] = error_text
            log_dashboard_event(
                "dashboard.status.failed", {"duration_ms": elapsed_ms,
                                             "error": error_text[:240]},
                cooldown_key="last_status_error_log")
            return
        state["status_refresh_error"] = ""
        state["latest_model"] = model
        for stage, metrics in (model.get("_dashboard_status_stage_metrics") or {}).items():
            duration_ms = float(metrics.get("duration_ms") or 0.0)
            thread_cpu_ms = float(metrics.get("thread_cpu_ms") or 0.0)
            if duration_ms >= 50.0 or thread_cpu_ms >= 10.0:
                log_dashboard_event(
                    "dashboard.status.stage",
                    {"stage": stage, "duration_ms": duration_ms,
                     "thread_cpu_ms": thread_cpu_ms},
                    cooldown_key=f"last_status_stage_log_{stage}",
                    cooldown_seconds=2.0)
        state["dashboard_refresh_monotonic"] = finished
        state["dashboard_refresh_count"] += 1
        state["dashboard_refresh_utc"] = _utc_now_iso()
        if elapsed_ms >= 100.0:
            log_dashboard_event(
                "dashboard.status.slow",
                {"duration_ms": elapsed_ms,
                 "refresh_number": state["dashboard_refresh_count"]},
                cooldown_key="last_status_slow_log", cooldown_seconds=10.0)

    def persist_window_geometry() -> None:
        state["geometry_save_after"] = None
        if state["maximized"] or root.state() == "zoomed":
            return
        bounds = _window_bounds(root.winfo_id())
        if bounds:
            x, y, width, height = bounds
            geometry = _tk_geometry(width, height, x, y)
            saved_bounds = {"x": x, "y": y,
                            "width": width, "height": height}
        else:
            geometry = root.geometry()
            saved_bounds = state.get("window_bounds")
            if not (re.fullmatch(r"\d+x\d+\+-?\d+\+-?\d+", geometry)
                    or re.fullmatch(r"\d+x\d+[+-]\d+[+-]\d+", geometry)):
                return
        state["window_geometry"] = geometry
        state["window_bounds"] = saved_bounds
        save_ui_state(geometry=geometry, window_bounds=saved_bounds)

    def save_ui_state(*, geometry=None, window_bounds=None) -> None:
        _save_ui_state({
            "theme": state["theme"],
            "collapsed": state["collapsed"],
            "panel_heights": state["panel_heights"],
            "panel_widths": state["panel_widths"],
            "geometry": geometry if geometry is not None else state["window_geometry"],
            "window_bounds": (window_bounds if window_bounds is not None
                              else state["window_bounds"]),
        })

    def queue_geometry_save(event) -> None:
        if event.widget is not root:
            return
        native_maximized = root.state() == "zoomed"
        state["maximized"] = native_maximized
        maximize_control = state.get("maximize_button")
        if maximize_control is not None:
            maximize_control.configure(text="❐" if native_maximized else "□")
        if native_maximized:
            return
        pending = state.get("geometry_save_after")
        if pending:
            try:
                root.after_cancel(pending)
            except tk.TclError:
                pass
        state["geometry_save_after"] = root.after(400, persist_window_geometry)

    root.bind("<Configure>", queue_geometry_save, add="+")

    def control_worker() -> None:
        """Send dashboard control requests without blocking Tk's frame loop."""
        while True:
            item = state["control_queue"].get()
            if item is None:
                return
            action, fields, press_epoch, press_monotonic = item
            dashboard_action_id = str(fields.get("dashboard_action_id") or "")
            sent_monotonic = time.monotonic()
            log_dashboard_event("dashboard.control.sent", {
                "dashboard_action_id": dashboard_action_id,
                "action": action,
                "daemon_pid": (state.get("latest_model") or {}).get("daemon_pid"),
            })
            response = None
            error = ""
            try:
                with state["provider_control_lock"]:
                    response = control(action, **fields)
            except Exception as exc:  # noqa: BLE001 - surfaced in the status line
                error = str(exc)
            elapsed_ms = max(0.0, (time.monotonic() - sent_monotonic) * 1000.0)
            if error:
                log_dashboard_event("dashboard.control.failed", {
                    "dashboard_action_id": dashboard_action_id,
                    "action": action,
                    "failure_layer": "rpc_transport",
                    "reason": error[:500],
                    "elapsed_ms": round(elapsed_ms, 3),
                    "daemon_pid": (state.get("latest_model") or {}).get("daemon_pid"),
                })
            else:
                accepted = bool(response.get("accepted")) if isinstance(response, dict) else bool(response)
                request_id = str(response.get("request_id") or "") if isinstance(response, dict) else ""
                message = str(response.get("message") or "") if isinstance(response, dict) else ""
                log_dashboard_event("dashboard.control.acknowledged", {
                    "dashboard_action_id": dashboard_action_id,
                    "action": action,
                    "accepted": accepted,
                    "request_id": request_id,
                    "elapsed_ms": round(elapsed_ms, 3),
                    "message": message[:500],
                })
                if not accepted:
                    log_dashboard_event("dashboard.control.failed", {
                        "dashboard_action_id": dashboard_action_id,
                        "action": action,
                        "failure_layer": "daemon_rejected",
                        "request_id": request_id,
                        "reason": message[:500] or "daemon rejected the action",
                        "elapsed_ms": round(elapsed_ms, 3),
                    })
            state["control_results"].put(
                (action, dashboard_action_id, response, error, press_epoch, press_monotonic,
                 time.monotonic()))

    threading.Thread(target=control_worker, name="dashboard-control",
                     daemon=True).start()

    def frame(parent, *, padx=0, pady=0, **kwargs):
        return tk.Frame(parent, bg=BLACK, highlightthickness=1,
                        highlightbackground=BORDER, highlightcolor=ACCENT,
                        padx=padx, pady=pady, **kwargs)

    def label(parent, text="", *, size=11, bold=False, color=RED, **kwargs):
        weight = "bold" if bold else "normal"
        return tk.Label(parent, text=text, bg=BLACK, fg=color,
                        font=(family, _scaled_size(size), weight), anchor="w",
                        justify="left", **kwargs)

    def pointer_feedback(widget):
        """R-DASHBOARD-BUTTON-01: restore the theme background on pointer exit."""
        def set_background(color):
            if str(widget.cget("state")) != "disabled":
                widget.configure(bg=color)

        widget.bind("<Enter>", lambda _event: set_background(HOVER), add="+")
        widget.bind("<Leave>", lambda _event: set_background(BLACK), add="+")
        return widget

    def button(parent, text, callback, *, width=None):
        options = {
            "text": text,
            "command": callback,
            "bg": BLACK,
            "fg": RED,
            "activebackground": HOVER,
            "activeforeground": RED,
            "disabledforeground": DISABLED,
            "relief": "flat",
            "bd": 0,
            "highlightthickness": 2,
            "highlightbackground": BORDER,
            "highlightcolor": BORDER,
            "font": (family, _scaled_size(10), "bold"),
            "padx": 5,
            "pady": 2,
            "takefocus": True,
        }
        if width is not None:
            options["width"] = width
        class OutlinedButton(tk.Frame):
            def __init__(self):
                super().__init__(parent, bg=BORDER, padx=2, pady=2)
                self.inner = pointer_feedback(tk.Button(self, **options))
                self.inner.pack(fill="both", expand=True)
                self.inner.bind("<FocusIn>", lambda _e: self.inner.configure(underline=0), add="+")
                self.inner.bind("<FocusOut>", lambda _e: self.inner.configure(underline=-1), add="+")
                self.bind("<Button-1>", lambda _e: self.inner.invoke())
                self.bind("<Enter>", lambda _e: self.inner.configure(bg=HOVER)
                          if str(self.inner.cget("state")) != "disabled" else None)
                self.bind("<Leave>", lambda _e: self.inner.configure(bg=BLACK))

            def configure(self, **kwargs):
                return self.inner.configure(**kwargs)

            config = configure

            def invoke(self):
                return self.inner.invoke()

        return OutlinedButton()

    # R-DASHBOARD-SCROLL-01: associate each scrollbar with its viewport.
    scroll_owners = {}
    scroll_bars = {}

    class DashboardScrollbar(tk.Frame):
        def __init__(self, parent, **options):
            super().__init__(parent, bg=BLACK, padx=2, pady=2)
            self.inner = tk.Scrollbar(self, **options)
            self.inner.pack(fill="both", expand=True)
            target = options["command"].__self__
            scroll_owners[self] = scroll_owners[self.inner] = target
            scroll_owners[target] = target
            scroll_bars[target] = self
            if isinstance(target, tk.Canvas):
                target.configure(yscrollincrement=1, xscrollincrement=1)
            def remove_registration(event):
                if event.widget is self:
                    scroll_owners.pop(self, None)
                    scroll_owners.pop(self.inner, None)
                    scroll_owners.pop(target, None)
                    scroll_bars.pop(target, None)
            self.bind("<Destroy>", remove_registration, add="+")

        def set(self, first, last):
            self.inner.set(first, last)

        def highlight(self, enabled):
            self.configure(bg=BORDER if enabled else BLACK)
            self.inner.configure(activebackground=RED if enabled else BLACK)

    def make_scrollbar(parent, **options):
        return DashboardScrollbar(parent, **options)

    def collapsible_section(parent, row, title_text, key, default_open=False):
        """Wrap a section in an independently resizable scroll viewport."""
        collapsed = state.setdefault("collapsed", {})
        is_open = [not bool(collapsed.get(key, not default_open))]
        container = tk.Frame(parent, bg=BLACK)
        container.grid(row=row, column=0, sticky="ew", pady=(3, 0))
        container.grid_columnconfigure(0, weight=1)
        container.grid_rowconfigure(1, weight=1)
        header = tk.Frame(container, bg=BLACK)
        header.grid(row=0, column=0, sticky="ew")
        header.grid_columnconfigure(0, weight=1)
        tk.Label(header, text=title_text, bg=BLACK, fg=RED,
                 font=(family, _scaled_size(10), "bold"), anchor="w").grid(
            row=0, column=0, sticky="w")
        toggle_holder = {}

        body_canvas = tk.Canvas(
            container, height=state["panel_heights"].get(
                key, PANEL_HEIGHT_DEFAULTS[key]),
            background=BLACK, highlightthickness=0, bd=0)
        saved_width = state["panel_widths"].get(key)
        if saved_width:
            container.grid_configure(sticky="w")
            body_canvas.configure(width=saved_width)
        body_canvas.grid(row=1, column=0, sticky="ew", pady=(1, 0))
        body_scroll = make_scrollbar(
            container, orient="vertical", command=body_canvas.yview,
            bg=BLACK, troughcolor=BLACK, activebackground=RED,
            highlightbackground=BORDER, bd=1)
        body_scroll.grid(row=1, column=1, sticky="ns", pady=(1, 0))
        body_canvas.configure(yscrollcommand=body_scroll.set)
        body = tk.Frame(body_canvas, bg=BLACK)
        body_window = body_canvas.create_window((0, 0), window=body, anchor="nw")
        def sync_section_extent(_event=None):
            width = max(body_canvas.winfo_width(), body.winfo_reqwidth())
            body_canvas.itemconfigure(body_window, width=width)
            body_canvas.configure(scrollregion=body_canvas.bbox("all"))

        body.bind("<Configure>", sync_section_extent)
        body_canvas.bind("<Configure>", sync_section_extent)
        scroll_owners[container] = body_canvas

        resize_bar = tk.Frame(container, bg=SURFACE, height=12,
                              cursor="size_nw_se")
        resize_bar.grid(row=2, column=0, columnspan=2, sticky="ew",
                        pady=(2, 0))
        resize_bar.grid_propagate(False)
        resize_label = tk.Label(resize_bar, text="drag to resize width / height",
                                bg=SURFACE, fg=MUTED,
                                font=(family, _scaled_size(8)), cursor="size_nw_se")
        resize_label.pack()
        resize_drag = {"pointer_y": 0, "height": 0, "active": False}

        def begin_panel_resize(event):
            height = body_canvas.winfo_height()
            resize_drag.update(pointer_y=event.y_root,
                               pointer_x=event.x_root,
                               width=body_canvas.winfo_width(),
                               current_width=body_canvas.winfo_width(),
                               height=height, current_height=height, active=True)
            return "break"

        def move_panel_resize(event):
            if not resize_drag["active"]:
                return "break"
            height = max(PANEL_HEIGHT_MIN, min(
                PANEL_HEIGHT_MAX,
                resize_drag["height"] + event.y_root - resize_drag["pointer_y"]))
            resize_drag["current_height"] = height
            width = max(240, min(4096, resize_drag["width"]
                                 + event.x_root - resize_drag["pointer_x"]))
            resize_drag["current_width"] = width
            state["panel_widths"][key] = width
            container.grid_configure(sticky="w")
            body_canvas.configure(height=height, width=width)
            root.after_idle(refresh_dashboard_extent)
            return "break"

        def finish_panel_resize(_event):
            resize_drag["active"] = False
            state["panel_heights"][key] = resize_drag["current_height"]
            state["panel_widths"][key] = resize_drag["current_width"]
            save_ui_state()
            return "break"

        for widget in (resize_bar, resize_label):
            widget.bind("<ButtonPress-1>", begin_panel_resize)
            widget.bind("<B1-Motion>", move_panel_resize)
            widget.bind("<ButtonRelease-1>", finish_panel_resize)

        def apply_state():
            if is_open[0]:
                body_canvas.grid()
                body_scroll.grid()
                resize_bar.grid()
                toggle_holder["button"].configure(text="[-]")
            else:
                body_canvas.grid_remove()
                body_scroll.grid_remove()
                resize_bar.grid_remove()
                toggle_holder["button"].configure(text="[+]")

        def on_toggle():
            is_open[0] = not is_open[0]
            collapsed[key] = not is_open[0]
            save_ui_state()
            apply_state()

        toggle = button(header, "[-]", on_toggle)
        toggle.configure(font=(family, _scaled_size(11), "bold"), padx=2, pady=0)
        toggle.grid(row=0, column=1, sticky="e")
        toggle_holder["button"] = toggle
        apply_state()
        return body

    # Make a taskbar entry for the borderless custom-caption window.
    if os.name == "nt":
        def mark_as_app_window():
            try:
                hwnd = root.winfo_id()
                user32 = ctypes.WinDLL("user32", use_last_error=True)
                from ctypes import wintypes

                user32.GetAncestor.argtypes = [wintypes.HWND, wintypes.UINT]
                user32.GetAncestor.restype = wintypes.HWND
                get_long = getattr(user32, "GetWindowLongPtrW", None) or user32.GetWindowLongW
                set_long = getattr(user32, "SetWindowLongPtrW", None) or user32.SetWindowLongW
                get_long.argtypes = [wintypes.HWND, ctypes.c_int]
                get_long.restype = ctypes.c_ssize_t
                set_long.argtypes = [wintypes.HWND, ctypes.c_int, ctypes.c_ssize_t]
                set_long.restype = ctypes.c_ssize_t
                user32.SetWindowPos.argtypes = [wintypes.HWND, wintypes.HWND,
                                                ctypes.c_int, ctypes.c_int,
                                                ctypes.c_int, ctypes.c_int, wintypes.UINT]
                user32.ShowWindow.argtypes = [wintypes.HWND, ctypes.c_int]
                user32.ShowWindow.restype = wintypes.BOOL
                # winfo_id may identify Tk's client child. Shell visibility
                # belongs to the real top-level window returned by GA_ROOT.
                hwnd = user32.GetAncestor(hwnd, 2) or hwnd
                ex_style = get_long(hwnd, -20)
                app_style = (ex_style | 0x00040000) & ~0x00000080
                set_long(hwnd, -20, app_style)
                user32.SetWindowPos(hwnd, None, 0, 0, 0, 0,
                                    0x0001 | 0x0002 | 0x0004 | 0x0020)
                # Force Explorer and the task switcher to refresh the frame's
                # app-window registration after Tk's override-redirect change.
                if not start_minimized and root.state() != "iconic":
                    user32.ShowWindow(hwnd, 4)  # SW_SHOWNOACTIVATE
                if get_long(hwnd, -20) != app_style:
                    state["window_registration_error"] = (
                        "Windows did not retain the taskbar/app-switcher window style")
            except (AttributeError, OSError):
                state["window_registration_error"] = "Windows app-window registration failed"

        root.after(180, mark_as_app_window)

    shell = tk.Frame(root, bg=BLACK, highlightthickness=1,
                     highlightbackground=BORDER, highlightcolor=ACCENT)
    shell.pack(fill="both", expand=True)
    shell.grid_rowconfigure(1, weight=1)
    shell.grid_columnconfigure(0, weight=1)

    titlebar = tk.Frame(shell, bg=BLACK, height=27,
                        highlightthickness=0, bd=0)
    titlebar.grid(row=0, column=0, sticky="ew")
    titlebar.grid_columnconfigure(0, weight=1)
    app_title = label(titlebar, title, size=10, bold=True)
    app_title.grid(row=0, column=0, sticky="w", padx=(8, 4), pady=3)

    content = tk.Frame(shell, bg=BLACK, padx=7, pady=5)
    content.grid(row=1, column=0, sticky="nsew")
    content.grid_columnconfigure(0, weight=1)
    content.grid_rowconfigure(2, weight=1)

    caption_buttons = tk.Frame(titlebar, bg=BLACK)
    caption_buttons.grid(row=0, column=1, sticky="e", padx=(0, 4))

    def minimize():
        root.iconify()

    def toggle_maximize():
        if state["maximized"] or root.state() == "zoomed":
            root.state("normal")
            state["maximized"] = False
            maximize_button.configure(text="□")
            return
        root.state("zoomed")
        state["maximized"] = True
        maximize_button.configure(text="❐")

    def close_view():
        if not detach_host():
            return
        state["closing"] = True
        log_dashboard_event("dashboard.session.ended", {
            "dashboard_session_id": state["dashboard_session_id"],
            "journal_path": state["dashboard_events_path"],
        })
        persist_window_geometry()
        pending = state.get("geometry_save_after")
        if pending:
            try:
                root.after_cancel(pending)
            except tk.TclError:
                pass
        for key in ("after_id", "refresh_after_id", "reflow_after_id",
                    "coordination_render_after_id", "checkout_render_after_id"):
            pending = state.get(key)
            if pending:
                try:
                    root.after_cancel(pending)
                except tk.TclError:
                    pass
                state[key] = None
        try:
            state["coordination_request_queue"].put_nowait(None)
        except queue.Full:
            pass
        state["control_queue"].put(None)
        root.destroy()

    def restart_gui():
        state["restart_requested"] = True
        action_status.configure(text="Restarting dashboard GUI to reload updates…")
        root.after(100, close_view)

    button(caption_buttons, "_", minimize, width=2).pack(side="left", padx=1)
    maximize_button = button(caption_buttons, "□", toggle_maximize, width=2)
    maximize_button.pack(side="left", padx=1)
    state["maximize_button"] = maximize_button
    button(caption_buttons, "X", close_view, width=2).pack(side="left", padx=1)

    def start_move(event):
        if state["maximized"]:
            return
        state["drag"] = (event.x_root - root.winfo_x(),
                         event.y_root - root.winfo_y())

    def move_window(event):
        drag = state["drag"]
        if drag:
            root.geometry(_tk_geometry(
                root.winfo_width(), root.winfo_height(),
                event.x_root - drag[0], event.y_root - drag[1]))

    for widget in (titlebar, app_title):
        widget.bind("<ButtonPress-1>", start_move)
        widget.bind("<B1-Motion>", move_window)
        widget.bind("<ButtonRelease-1>", lambda _event: state.__setitem__("drag", None))

    # Custom resize edges retain the normal window's resize behavior after the
    # native title bar has been replaced with the black caption above.
    resize_edges = (
        ("n", "size_ns", {"x": 7, "y": 0, "relwidth": 1, "width": -14, "height": 6}),
        ("s", "size_ns", {"x": 7, "rely": 1, "relwidth": 1, "width": -14, "height": 6}),
        ("e", "size_we", {"relx": 1, "y": 7, "rely": 0, "width": 6, "relheight": 1, "height": -14}),
        ("w", "size_we", {"x": 0, "y": 7, "relheight": 1, "height": -14, "width": 6}),
        ("nw", "size_nw_se", {"x": 0, "y": 0, "width": 10, "height": 10}),
        ("ne", "size_ne_sw", {"relx": 1, "x": -10, "y": 0, "width": 10, "height": 10}),
        ("sw", "size_ne_sw", {"x": 0, "rely": 1, "y": -10, "width": 10, "height": 10}),
        ("se", "size_nw_se", {"relx": 1, "rely": 1, "x": -10, "y": -10, "width": 10, "height": 10}),
    )

    def begin_resize(direction, event):
        state["resize"] = {
            "direction": direction,
            "pointer_x": event.x_root,
            "pointer_y": event.y_root,
            "x": root.winfo_x(),
            "y": root.winfo_y(),
            "width": root.winfo_width(),
            "height": root.winfo_height(),
        }
        return "break"

    def resize_window(event):
        drag = state["resize"]
        if not drag:
            return
        dx = event.x_root - drag["pointer_x"]
        dy = event.y_root - drag["pointer_y"]
        direction = drag["direction"]
        x, y = drag["x"], drag["y"]
        width, height = drag["width"], drag["height"]
        if "e" in direction:
            width = max(MIN_WIDTH, width + dx)
        if "s" in direction:
            height = max(MIN_HEIGHT, height + dy)
        if "w" in direction:
            new_width = max(MIN_WIDTH, width - dx)
            x += width - new_width
            width = new_width
        if "n" in direction:
            new_height = max(MIN_HEIGHT, height - dy)
            y += height - new_height
            height = new_height
        root.geometry(f"{width}x{height}+{x}+{y}")
        return "break"

    def finish_resize(_event):
        state["resize"] = None

    for direction, cursor, placement in resize_edges:
        edge = tk.Frame(root, bg=RED, cursor=cursor, bd=0)
        edge.place(**placement)
        edge.bind("<ButtonPress-1>", lambda event, d=direction: begin_resize(d, event))
        edge.bind("<B1-Motion>", resize_window)
        edge.bind("<ButtonRelease-1>", finish_resize)

    # The red labels remain fixed; only emphasized live values cycle hue.
    header_strip = tk.Frame(content, bg=BLACK)
    header_strip.grid(row=0, column=0, sticky="ew", pady=(0, 4))
    heading = label(header_strip, "MiMITA DEV LOOP", size=10, bold=True)
    heading.pack(side="left")
    client_view_button = button(header_strip, "Client windows", lambda: toggle_client_view())
    client_view_button.pack(side="right")
    server_view_button = button(header_strip, "Server output", lambda: toggle_server_view())
    server_view_button.pack(side="right")
    subtitle = label(content, "Connecting to the build/runtime service…", size=11)
    subtitle.grid(row=1, column=0, sticky="ew", pady=(0, 4))

    body_shell = tk.Frame(content, bg=BLACK)
    body_shell.grid(row=2, column=0, sticky="nsew")
    body_shell.grid_rowconfigure(0, weight=1)
    body_shell.grid_columnconfigure(0, weight=1)
    from devscripts.dev_loop.dashboard_host import (
        ClientHost, flash_dashboard, foreground_window, is_agent_server, is_hostable_client,
        same_process_identity, server_output,
    )
    client_host = ClientHost()
    host_state = {"open": False, "choices": {}, "failed": "",
                  "seen": set() if start_minimized else None}
    client_view = tk.Frame(content, bg=BLACK)
    client_view.grid(row=2, column=0, columnspan=2, sticky="nsew")
    client_view.grid_columnconfigure(0, weight=1)
    client_view.grid_rowconfigure(2, weight=1)
    host_choice = tk.StringVar(value="No AI clients")
    host_menu = tk.OptionMenu(client_view, host_choice, "No AI clients")
    host_menu.configure(bg=BLACK, fg=RED, font=(family, _scaled_size(10)))
    host_menu["menu"].configure(bg=BLACK, fg=RED, font=(family, _scaled_size(10)))
    host_menu.grid(row=0, column=0, sticky="w")
    host_message = label(client_view, "Select an AI client to view it here.", size=10)
    host_message.grid(row=1, column=0, sticky="ew", pady=3)
    host_frame = tk.Frame(client_view, bg=BLACK, bd=0, highlightthickness=0)
    host_frame.grid(row=2, column=0, sticky="nsew")
    evidence_state = {"signature": None, "packet": None, "image": "", "photo": None,
                      "run_dir": "", "clip": ""}
    evidence_strip = tk.Frame(client_view, bg=BLACK, highlightbackground=BORDER,
                              highlightthickness=1)
    evidence_strip.grid(row=3, column=0, sticky="ew", pady=(5, 0))
    evidence_strip.grid_columnconfigure(0, weight=1)
    evidence_text = tk.Text(evidence_strip, bg=BLACK, fg=WHITE, insertbackground=WHITE,
                            font=(family, _scaled_size(9)), height=9, wrap="word",
                            state="disabled", borderwidth=0, highlightthickness=0)
    evidence_text.grid(row=0, column=0, sticky="nsew", padx=4, pady=4)
    evidence_side = tk.Frame(evidence_strip, bg=BLACK)
    evidence_side.grid(row=0, column=1, sticky="ne", padx=4, pady=4)
    evidence_image = tk.Label(evidence_side, bg=BLACK, fg=RED, text="No screenshot",
                              font=(family, _scaled_size(8)), width=34, height=11,
                              compound="center")
    evidence_image.grid(row=0, column=0)
    evidence_buttons = tk.Frame(evidence_side, bg=BLACK)
    evidence_buttons.grid(row=1, column=0, sticky="ew", pady=(3, 0))

    def open_evidence_path(which: str) -> None:
        path = evidence_state["run_dir"] if which == "run" else evidence_state[which]
        if not path:
            return
        try:
            os.startfile(path)
        except OSError as error:
            action_status.configure(text=f"Could not open evidence: {error}")

    button(evidence_buttons, "Open run", lambda: open_evidence_path("run")).pack(side="left")
    button(evidence_buttons, "Open image", lambda: open_evidence_path("image")).pack(side="left", padx=(4, 0))
    button(evidence_buttons, "Open clip", lambda: open_evidence_path("clip")).pack(side="left", padx=(4, 0))
    label(client_view, "Evidence panel is read-only. It never sends input or activates the game.",
          size=8).grid(row=4, column=0, sticky="w")
    client_view.grid_remove()

    def evidence_run_dir(row: dict) -> Path:
        for key in ("run_dir",):
            if row.get(key):
                return Path(str(row[key]))
        journal = str(row.get("journal_path") or "")
        if journal:
            return Path(journal).parent.parent
        run_id = str(row.get("run_id") or "")
        if run_id:
            matches = sorted(Path("logs").glob(f"*/{run_id}"))
            if matches:
                return matches[-1]
        return Path("")

    def refresh_evidence_panel(force: bool = False) -> None:
        if not host_state["open"]:
            return
        row = host_state["choices"].get(host_choice.get()) or {}
        run_dir = evidence_run_dir(row)
        if not str(run_dir) or not (run_dir / "run.json").is_file():
            evidence_text.configure(state="normal")
            evidence_text.delete("1.0", "end")
            evidence_text.insert("end", "No run journal yet for the selected client.\n"
                                 "Start an isolated agent run to see its action evidence here.")
            evidence_text.configure(state="disabled")
            return
        operator_path = run_dir / "evidence" / "operator.json"
        try:
            signature = (str(run_dir), operator_path.stat().st_mtime_ns if operator_path.is_file() else 0) + tuple(
                (str(path), path.stat().st_size)
                for path in sorted(run_dir.glob("*/events.jsonl"))
            ) + (len(list(run_dir.glob("*/screenshots/*.png"))),
                 len(list((run_dir / "evidence" / "clips").glob("*.mp4"))))
        except OSError:
            signature = (str(run_dir), "unavailable")
        if not force and signature == evidence_state["signature"]:
            return
        evidence_state["signature"] = signature
        evidence_state["run_dir"] = str(run_dir)
        from devscripts.dev_loop.evidence_packet import STAGES, build_packet, tail_events
        try:
            if operator_path.is_file():
                report = json.loads(operator_path.read_text(encoding="utf-8"))
                packet = report.get("packet") or build_packet(run_dir, events=tail_events(run_dir, 900))
                packet["operator_status"] = report.get("status", "")
            else:
                packet = build_packet(run_dir, events=tail_events(run_dir, 900))
        except (OSError, ValueError) as error:
            evidence_text.configure(state="normal")
            evidence_text.delete("1.0", "end")
            evidence_text.insert("end", f"Evidence unavailable: {error}")
            evidence_text.configure(state="disabled")
            return
        evidence_state["packet"] = packet
        steps = packet["steps"]
        shots = sorted(run_dir.glob("*/screenshots/*.png"), key=lambda p: p.stat().st_mtime)
        latest_image = str(shots[-1]) if shots else ""
        evidence_state["image"] = latest_image
        clips = sorted((run_dir / "evidence" / "clips").glob("*.mp4"),
                       key=lambda p: p.stat().st_mtime) if (run_dir / "evidence" / "clips").is_dir() else []
        evidence_state["clip"] = str(clips[-1]) if clips else ""
        lines = [
            f"RUN {packet['run_id']} · {packet.get('run_status') or 'unknown'} · "
            f"generation {packet['build'].get('game_generation') or 'unknown'}",
        ]
        if not steps:
            lines.append("No agent actions in the current journal window yet.")
        else:
            last = steps[-1]
            lines.append(f"CURRENT {last['id']} · {last['command']}")
            marks = []
            for name in STAGES:
                status = last["stages"][name]["status"]
                mark = "ok" if status == "present" else ("--" if status == "unchecked" else "MISSING")
                marks.append(f"{name}={mark}")
            lines.append("STAGES " + " · ".join(marks))
            if last["first_missing_stage"]:
                lines.append(f"FIRST MISSING {last['first_missing_stage']} ({last['failure_reason']})")
            else:
                lines.append("RESULT required stages evidenced; unchecked stages are not claimed")
            recent = [f"{s['id']}:{s['verdict']}" for s in steps[-5:]]
            lines.append("RECENT " + " | ".join(recent))
            lines.append(f"RAW {run_dir / 'client-01' / 'events.jsonl'}")
        evidence_text.configure(state="normal")
        evidence_text.delete("1.0", "end")
        evidence_text.insert("end", "\n".join(lines))
        evidence_text.configure(state="disabled")
        if latest_image:
            try:
                from PIL import Image, ImageTk
                image = Image.open(latest_image).convert("RGB")
                image.thumbnail((270, 160), Image.Resampling.LANCZOS)
                evidence_state["photo"] = ImageTk.PhotoImage(image)
                evidence_image.configure(image=evidence_state["photo"], text="")
            except Exception:
                evidence_image.configure(image="", text="Screenshot available")
        else:
            evidence_image.configure(image="", text="No screenshot yet")

    def poll_evidence_panel() -> None:
        try:
            if host_state["open"]:
                refresh_evidence_panel()
        finally:
            root.after(1500, poll_evidence_panel)

    root.after(1500, poll_evidence_panel)

    server_view = tk.Frame(content, bg=BLACK)
    server_view.grid(row=2, column=0, columnspan=2, sticky="nsew")
    server_view.grid_columnconfigure(0, weight=1)
    server_view.grid_rowconfigure(1, weight=1)
    server_choice = tk.StringVar(value="No AI servers")
    server_menu = tk.OptionMenu(server_view, server_choice, "No AI servers")
    server_menu.configure(bg=BLACK, fg=RED, font=(family, _scaled_size(10)))
    server_menu["menu"].configure(bg=BLACK, fg=RED, font=(family, _scaled_size(10)))
    server_menu.grid(row=0, column=0, sticky="w")
    server_text = tk.Text(server_view, bg=BLACK, fg=WHITE, insertbackground=WHITE,
                          font=(family, _scaled_size(10)), wrap="word", state="disabled")
    server_text.grid(row=1, column=0, sticky="nsew")
    server_scroll = make_scrollbar(server_view, command=server_text.yview)
    server_scroll.grid(row=1, column=1, sticky="ns")
    server_text.configure(yscrollcommand=server_scroll.set)
    server_view.grid_remove()
    server_state = {"open": False, "choices": {},
                    "seen": set() if start_minimized else None, "signature": None}

    def refresh_server_output():
        if not server_state["open"]:
            return
        row = server_state["choices"].get(server_choice.get()) or {}
        path = str(row.get("journal_path") or "")
        try:
            stat = Path(path).stat() if path else None
            signature = (path, stat.st_size, stat.st_mtime_ns) if stat else (path,)
        except OSError:
            signature = (path, "unavailable")
        if signature == server_state["signature"]:
            return
        server_state["signature"] = signature
        follow = server_text.yview()[1] >= 0.99
        server_text.configure(state="normal")
        server_text.delete("1.0", "end")
        server_text.insert("end", server_output(path) if path else "No server journal available.")
        server_text.configure(state="disabled")
        if follow:
            server_text.see("end")

    def select_server(value):
        server_choice.set(value)
        server_state["signature"] = None
        refresh_server_output()

    def toggle_server_view():
        show = not server_state["open"]
        if show and host_state["open"]:
            toggle_client_view(False)
            if host_state["open"]:
                return
        server_state["open"] = show
        if show:
            body_shell.grid_remove()
            server_view.grid()
            server_view_button.configure(text="Overview")
            refresh_server_output()
        else:
            server_view.grid_remove()
            body_shell.grid()
            server_view_button.configure(text="Server output")

    def update_server_choices(rows):
        choices = {f"{r.get('instance_id') or 'server'} x PID {r['pid']}": r
                   for r in rows if is_agent_server(r)}
        identities = {r.get("process_key") for r in choices.values()}
        if server_state["seen"] is not None and identities - server_state["seen"]:
            flash_dashboard(root.winfo_id())
        server_state["seen"] = identities
        if list(choices) != list(server_state["choices"]):
            menu = server_menu["menu"]
            menu.delete(0, "end")
            for key in choices:
                menu.add_command(label=key, command=lambda value=key: select_server(value))
            if server_choice.get() not in choices:
                server_choice.set(next(iter(choices), "No AI servers"))
            server_state["signature"] = None
        server_state["choices"] = choices
        server_view_button.configure(text=("Overview" if server_state["open"]
                                           else f"Server output ({len(choices)})"))
        refresh_server_output()

    def detach_host():
        if not client_host.window:
            return True
        pid, started = client_host.pid, client_host.started
        try:
            client_host.detach()
        except OSError as error:
            host_message.configure(text=f"Could not detach client: {error}")
            action_status.configure(text=f"Client detach failed: {error}")
            return False
        log_dashboard_event("dashboard.host.detached", {"pid": pid, "started": started})
        return True

    def sync_client_host():
        if not host_state["open"]:
            return
        if not host_frame.winfo_ismapped() or min(host_frame.winfo_width(), host_frame.winfo_height()) < 2:
            return
        selected = host_choice.get()
        row = host_state["choices"].get(selected)
        identity = (int(row["pid"]), str(row["process_started_utc"])) if row else (0, "")
        if (client_host.pid, client_host.started) == identity and client_host.window:
            return
        if not detach_host():
            return
        if not row:
            host_message.configure(text="No verified visible AI clients. Servers are listed in Overview.")
            return
        if host_state["failed"] == selected:
            return
        foreground_before = foreground_window()
        try:
            client_host.attach(*identity, host_frame.winfo_id(),
                               host_frame.winfo_width(), host_frame.winfo_height())
        except (OSError, AttributeError) as error:
            host_state["failed"] = selected
            host_message.configure(text=f"Cannot host this client yet: {error}. Use Retry.")
            return
        host_state["failed"] = ""
        host_message.configure(text="Click the game to interact. Switch to Overview to hide it.")
        log_dashboard_event("dashboard.host.attached", {
            "pid": identity[0], "started": identity[1], "client_hwnd": client_host.window,
            "foreground_before": foreground_before, "foreground_after": foreground_window(),
        })

    def select_host(value):
        host_choice.set(value)
        host_state["failed"] = ""
        evidence_state["signature"] = None
        root.after_idle(sync_client_host)
        root.after_idle(lambda: refresh_evidence_panel(force=True))

    def retry_host():
        host_state["failed"] = ""
        root.after_idle(sync_client_host)

    button(client_view, "Retry", retry_host).grid(row=0, column=1, sticky="e")

    def toggle_client_view(open_view=None):
        show = not host_state["open"] if open_view is None else bool(open_view)
        if show and server_state["open"]:
            toggle_server_view()
        if not show and not detach_host():
            return
        host_state["open"] = show
        if show:
            body_shell.grid_remove()
            client_view.grid()
            client_view_button.configure(text="Overview")
            root.after_idle(sync_client_host)
        else:
            client_view.grid_remove()
            body_shell.grid()
            client_view_button.configure(text="Client windows")

    def update_host_choices(rows):
        choices = {}
        for row in rows:
            if is_hostable_client(row):
                key = f"{row.get('instance_id') or 'client'} x PID {row['pid']} x {row['process_started_utc']}"
                choices[key] = row
        if host_state["seen"] is not None and set(choices) - host_state["seen"]:
            flash_dashboard(root.winfo_id())
        host_state["seen"] = set(choices)
        if list(choices) != list(host_state["choices"]):
            menu = host_menu["menu"]
            menu.delete(0, "end")
            for key in choices:
                menu.add_command(label=key, command=lambda value=key: select_host(value))
            host_state["choices"] = choices
            if host_choice.get() not in choices:
                host_choice.set(next(iter(choices), "No AI clients"))
                host_state["failed"] = ""
        client_view_button.configure(text=("Overview" if host_state["open"]
                                           else f"Client windows ({len(choices)})"))
        update_server_choices(rows)
        if host_state["open"]:
            root.after_idle(sync_client_host)

    def resize_host(event):
        if client_host.window:
            try:
                client_host.resize(event.width, event.height)
            except OSError as error:
                host_message.configure(text=f"Client resize failed: {error}")
        elif host_state["open"]:
            root.after_idle(sync_client_host)

    host_frame.bind("<Configure>", resize_host)
    body_canvas = tk.Canvas(body_shell, background=BLACK, highlightthickness=0, bd=0)
    body_canvas.grid(row=0, column=0, sticky="nsew")
    body_scroll = make_scrollbar(
        body_shell, orient="vertical", command=body_canvas.yview,
        bg=BLACK, troughcolor=BLACK, activebackground=RED,
        highlightbackground=BORDER, bd=1)
    body_scroll.grid(row=0, column=1, sticky="ns")
    body_canvas.configure(yscrollcommand=body_scroll.set)
    horizontal_scroll = make_scrollbar(
        body_shell, orient="horizontal", command=body_canvas.xview,
        bg=BLACK, troughcolor=BLACK, activebackground=RED,
        highlightbackground=BORDER, bd=1)
    horizontal_scroll.grid(row=1, column=0, sticky="ew")
    body_canvas.configure(xscrollcommand=horizontal_scroll.set)
    scroll_owners[body_shell] = body_canvas
    body = tk.Frame(body_canvas, bg=BLACK)
    body.grid_columnconfigure(0, weight=1)
    body_window = body_canvas.create_window((0, 0), window=body, anchor="nw")
    def refresh_dashboard_extent(_event=None):
        width = max(body_canvas.winfo_width(),
                    max(state["panel_widths"].values(), default=0) + 24)
        body_canvas.itemconfigure(body_window, width=width)
        body_canvas.configure(scrollregion=body_canvas.bbox("all"))

    body.bind("<Configure>", refresh_dashboard_extent)
    body_canvas.bind("<Configure>", refresh_dashboard_extent)
    wheel_remainder = {}
    highlighted = [None]
    highlight_pending = [False]
    pan_state = {}

    def scroll_target_at(x, y):
        try:
            widget = root.winfo_containing(x, y)
            while widget is not None:
                target = scroll_owners.get(widget)
                if target is not None and target.winfo_exists() and target.winfo_ismapped():
                    return target
                if widget.winfo_class() in ("Text", "Listbox"):
                    return widget
                widget = getattr(widget, "master", None)
        except tk.TclError:
            pass
        return None

    def update_scroll_highlight():
        highlight_pending[0] = False
        try:
            target = scroll_target_at(*root.winfo_pointerxy())
            bar = scroll_bars.get(target)
            if bar is highlighted[0]:
                return
            if highlighted[0] is not None and highlighted[0].winfo_exists():
                highlighted[0].highlight(False)
            highlighted[0] = bar
            if bar is not None and bar.winfo_exists():
                bar.highlight(True)
        except tk.TclError:
            highlighted[0] = None

    def schedule_scroll_highlight(_event=None):
        if not highlight_pending[0]:
            highlight_pending[0] = True
            root.after_idle(update_scroll_highlight)

    def scroll_under_pointer(event):
        target = scroll_target_at(event.x_root, event.y_root)
        if target is not None:
            number = getattr(event, "num", None)
            steps = (-1.0 if number == 4 else 1.0 if number == 5
                     else -float(event.delta or 0) / 120.0)
            scale = 42 if isinstance(target, tk.Canvas) else 3
            remainder = wheel_remainder.get(target, 0.0) + steps * scale
            amount = int(remainder)
            wheel_remainder[target] = remainder - amount
            if amount:
                if event.state & 0x0004:
                    target = horizontal_target(target)
                    target.xview_scroll(amount, "units")
                else:
                    target.yview_scroll(amount, "units")
            wake_dashboard_refresh(event)
        schedule_scroll_highlight()
        return "break"

    def horizontal_target(target):
        try:
            first, last = target.xview()
            if last - first < 0.999:
                return target
        except (AttributeError, tk.TclError):
            pass
        return body_canvas

    def begin_pan(event):
        target = scroll_target_at(event.x_root, event.y_root)
        if target is not None:
            pan_state.update(target=target, x=event.x_root, y=event.y_root,
                             cursor=event.widget.cget("cursor"), widget=event.widget)
            event.widget.configure(cursor="hand2")
            return "break"

    def move_pan(event):
        if not pan_state:
            return
        target = pan_state["target"]
        dx, dy = event.x_root - pan_state["x"], event.y_root - pan_state["y"]
        try:
            for axis, delta, owner in (("x", dx, horizontal_target(target)),
                                       ("y", dy, target)):
                view = getattr(owner, axis + "view")
                first, last = view()
                size = owner.winfo_width() if axis == "x" else owner.winfo_height()
                if size > 0 and last - first < 0.999:
                    getattr(owner, axis + "view_moveto")(
                        max(0.0, first - delta * (last - first) / size))
            pan_state.update(x=event.x_root, y=event.y_root)
        except (AttributeError, tk.TclError):
            end_pan(event)
        return "break"

    def end_pan(_event):
        if pan_state:
            try:
                pan_state["widget"].configure(cursor=pan_state["cursor"])
            except tk.TclError:
                pass
            pan_state.clear()
            return "break"

    # Run before Tk's Text/Listbox class bindings to avoid a second scroll.
    wheel_tag = "MiMITADashboardWheel"
    for sequence in ("<MouseWheel>", "<Button-4>", "<Button-5>"):
        root.bind_class(wheel_tag, sequence, scroll_under_pointer)
    root.bind_class(wheel_tag, "<Control-ButtonPress-1>", begin_pan)
    root.bind_class(wheel_tag, "<B1-Motion>", move_pan)
    root.bind_class(wheel_tag, "<ButtonRelease-1>", end_pan)

    def install_wheel_tag(widget):
        try:
            tags = widget.bindtags()
            if wheel_tag not in tags:
                widget.bindtags((wheel_tag, *tags))
        except (AttributeError, tk.TclError):
            pass

    def install_existing_tags(widget):
        install_wheel_tag(widget)
        for child in widget.winfo_children():
            install_existing_tags(child)

    install_existing_tags(root)
    root.bind_all("<Map>", lambda event: install_wheel_tag(event.widget), add="+")
    for sequence in ("<Motion>", "<Enter>", "<Leave>"):
        root.bind_all(sequence, schedule_scroll_highlight, add="+")

    def set_text_content(widget, value: str, cache_key: str) -> None:
        """Update a text view only when its contents change, retaining its viewport."""
        if state.get(cache_key) == value:
            return
        first, last = widget.yview()
        was_at_bottom = last >= 0.999
        state[cache_key] = value
        widget.configure(state="normal")
        widget.delete("1.0", "end")
        if value:
            widget.insert("1.0", value)
        widget.configure(state="disabled")

        def restore():
            try:
                widget.yview_moveto(1.0 if was_at_bottom else first)
            except tk.TclError:
                pass
        root.after_idle(restore)

    cards_host = collapsible_section(body, 0, "BUILD OVERVIEW", "overview", default_open=True)
    overview = frame(cards_host, padx=7, pady=4)
    overview.grid(row=0, column=0, sticky="ew")
    overview.grid_columnconfigure(0, weight=1)
    overview_status = label(overview, "Checking build status…", size=16, bold=True)
    overview_status.grid(row=0, column=0, sticky="ew")
    overview_phase = label(overview, "", size=11, bold=True)
    overview_phase.grid(row=1, column=0, sticky="ew")
    overview_bar = tk.Canvas(overview, height=28, bg=PANEL, highlightthickness=1,
                             highlightbackground=BORDER, bd=0)
    overview_bar.grid(row=2, column=0, sticky="ew", pady=(4, 2))
    overview_draw_state = {"ratio": None, "color": YELLOW, "active": False}
    overview_animation = [None]

    def draw_overview_bar(_event=None):
        width = max(1, overview_bar.winfo_width())
        height = max(1, overview_bar.winfo_height())
        ratio = overview_draw_state["ratio"]
        color = overview_draw_state["color"]
        overview_bar.delete("all")
        if ratio is not None:
            overview_bar.create_rectangle(0, 0, width * ratio, height,
                                          fill=color, outline="")
            text = f"{ratio * 100:.0f}%"
        elif overview_draw_state["active"]:
            span = max(20, width * 0.18)
            left = (time.monotonic() * 100) % (width + span) - span
            overview_bar.create_rectangle(left, 0, left + span, height,
                                          fill=color, outline="")
            text = "Working"
        else:
            text = "No progress reported"
        overview_bar.create_text(width / 2, height / 2, text=text, fill=WHITE,
                                 font=(family, _scaled_size(9), "bold"))

    def animate_overview():
        overview_animation[0] = None
        if overview_draw_state["active"] and overview_draw_state["ratio"] is None:
            draw_overview_bar()
            overview_animation[0] = root.after(100, animate_overview)

    overview_bar.bind("<Configure>", draw_overview_bar)
    queue_host = collapsible_section(body, 2, "WHOLE-GAME DLL BUILD QUEUE", "build_details")
    cards = tk.Frame(queue_host, bg=BLACK)
    cards.grid(row=0, column=0, sticky="ew")
    cards.grid_columnconfigure(0, weight=1)
    cards.grid_columnconfigure(1, weight=1)

    def make_card(title_text: str):
        card = frame(cards, padx=5, pady=3)
        card.grid_columnconfigure(0, weight=1)
        label(card, title_text.upper(), size=10, bold=True).grid(
            row=0, column=0, sticky="w")
        value = label(card, "—", size=12, bold=True, wraplength=500)
        value.grid(row=1, column=0, sticky="ew", pady=(2, 0))
        detail = label(card, "", size=10, wraplength=500)
        detail.grid(row=2, column=0, sticky="ew")
        detail.full_text = ""
        detail.short_text = ""
        return card, value, detail

    running_card, running_value, running_detail = make_card("Running build")
    latest_card, latest_value, latest_detail = make_card("Latest published")
    activity_card, phase_value, phase_detail = make_card("Build activity")
    game_build_value = label(activity_card, "Game DLL: —", size=10, bold=True,
                             wraplength=500)
    game_build_value.grid(row=3, column=0, sticky="ew", pady=(4, 0))
    game_build_detail = label(activity_card, "", size=9, wraplength=500)
    game_build_detail.grid(row=4, column=0, sticky="ew")

    host_panel = collapsible_section(body, 1, "HOST PRESSURE", "host", default_open=True)
    host_card = frame(host_panel, padx=7, pady=4)
    host_card.grid(row=0, column=0, sticky="ew")
    host_card.grid_columnconfigure(0, weight=1)
    host_summary = label(host_card, "Compile jobs: unavailable", size=12, bold=True)
    host_summary.grid(row=0, column=0, sticky="ew")
    host_usage = label(host_card, "CPU: unavailable    RAM: unavailable", size=11)
    host_usage.grid(row=1, column=0, sticky="ew")
    host_processes = label(host_card, "Process samples warming up", size=10)
    host_processes.grid(row=2, column=0, sticky="ew")

    # ── Release Publishing (root dev-loop exact-commit pipeline) ──────────
    release_host = collapsible_section(body, 12, "RELEASE PUBLISHING", "release", default_open=True)
    release_card = frame(release_host, padx=7, pady=4)
    release_card.grid(row=0, column=0, sticky="ew")
    release_card.grid_columnconfigure(1, weight=1)
    release_initial_commit = release_publishing.latest_pushed_commit(REPO_ROOT)
    release_state = {
        "commit": release_initial_commit,
        "mock": False,
        "after_id": None,
        "last_run_id": "",
    }
    label(release_card, "Latest pushed unstable commit", size=10, bold=True).grid(
        row=0, column=0, sticky="w", padx=(0, 8))
    release_pushed = label(release_card, release_initial_commit or "unavailable", size=11, bold=True)
    release_pushed.grid(row=0, column=1, sticky="ew")
    label(release_card, "Latest published release", size=10, bold=True).grid(
        row=1, column=0, sticky="w", padx=(0, 8))
    release_published = label(release_card, "none recorded", size=11, bold=True)
    release_published.grid(row=1, column=1, sticky="ew")
    label(release_card, "Selected commit", size=10, bold=True).grid(
        row=2, column=0, sticky="w", padx=(0, 8))
    release_commit_entry = tk.Entry(release_card, bg=PANEL, fg=WHITE, insertbackground=WHITE,
                                    relief="flat", highlightthickness=1,
                                    highlightbackground=BORDER)
    release_commit_entry.grid(row=2, column=1, sticky="ew")
    release_commit_entry.insert(0, release_initial_commit)
    label(release_card, "Channel", size=10, bold=True).grid(
        row=3, column=0, sticky="w", padx=(0, 8))
    release_channel = label(release_card, "unstable (published releases only)", size=10)
    release_channel.grid(row=3, column=1, sticky="w")

    release_controls = tk.Frame(release_card, bg=BLACK)
    release_controls.grid(row=4, column=0, columnspan=2, sticky="ew", pady=(5, 2))
    release_progress = label(release_card, "Idle", size=11, bold=True, wraplength=1050)
    release_progress.grid(row=5, column=0, columnspan=2, sticky="ew")
    release_elapsed = label(release_card, "Current step: —    Elapsed: 0.0s", size=10,
                            wraplength=1050)
    release_elapsed.grid(row=6, column=0, columnspan=2, sticky="ew")
    release_bar = tk.Canvas(release_card, height=22, bg=PANEL, highlightthickness=1,
                            highlightbackground=BORDER, bd=0)
    release_bar.grid(row=7, column=0, columnspan=2, sticky="ew", pady=(2, 3))
    release_message = label(release_card, "No release build started in this dashboard session.",
                            size=10, wraplength=1050)
    release_message.grid(row=8, column=0, columnspan=2, sticky="ew")
    release_error = label(release_card, "", size=10, bold=True, color=RED, wraplength=1050)
    release_error.grid(row=9, column=0, columnspan=2, sticky="ew")
    release_stage_labels = {}
    for stage_index, (stage_id, stage_title) in enumerate(release_publishing.STAGES):
        stage_label = label(release_card, f"{stage_index + 1}. {stage_title}: waiting",
                            size=9, wraplength=1050)
        stage_label.grid(row=10 + stage_index, column=0, columnspan=2, sticky="w")
        release_stage_labels[stage_id] = stage_label

    def refresh_release_panel() -> None:
        status = release_publishing.read_status(REPO_ROOT)
        if status:
            run_id = str(status.get("run_id") or "")
            release_state["last_run_id"] = run_id
            commit = str(status.get("commit") or "")
            release_pushed.configure(text=commit or "unavailable")
            published = str(status.get("latest_published") or "")
            release_published.configure(text=published or "none recorded")
            step_id = str(status.get("step") or "")
            step_title = next((title for sid, title in release_publishing.STAGES if sid == step_id), step_id or "—")
            release_elapsed.configure(
                text=f"Current step: {step_title}    Elapsed: {float(status.get('elapsed_seconds') or 0.0):.1f}s"
                     f"    Run: {run_id}")
            release_progress.configure(text=f"{str(status.get('status') or 'idle').upper()}: {step_id or 'idle'}")
            release_message.configure(text=str(status.get("message") or ""))
            error_text = str(status.get("error") or "")
            release_error.configure(text=("ERROR: " + error_text) if error_text else "")
            step_index = int(status.get("step_index") or 0)
            total = max(1, int(status.get("total_steps") or len(release_publishing.STAGES)))
            release_bar.delete("all")
            width = max(1, release_bar.winfo_width())
            height = max(1, release_bar.winfo_height())
            ratio = max(0.0, min(1.0, step_index / total))
            color = GREEN if status.get("status") == "passed" else (
                RED if status.get("status") == "failed" else YELLOW)
            release_bar.create_rectangle(0, 0, width * ratio, height, fill=color, outline="")
            release_bar.create_text(width / 2, height / 2,
                                    text=f"{step_index}/{total} {status.get('status', '')}",
                                    fill=WHITE, font=(family, _scaled_size(9), "bold"))
            latest_stage_state = {}
            for event in release_publishing.read_events(REPO_ROOT):
                fields = event.get("fields") or {}
                if str(fields.get("run_id") or "") != run_id:
                    continue
                stage = str(fields.get("stage") or "")
                state_name = str(event.get("event") or "").rsplit(".", 1)[-1]
                latest_stage_state[stage] = state_name
            for stage_id, stage_title in release_publishing.STAGES:
                state_name = latest_stage_state.get(stage_id, "waiting")
                release_stage_labels[stage_id].configure(text=f"{stage_title}: {state_name}")
        else:
            current_commit = release_publishing.latest_pushed_commit(REPO_ROOT)
            if current_commit:
                release_pushed.configure(text=current_commit)
        release_state["after_id"] = root.after(500, refresh_release_panel)

    def start_release_publish(mock: bool):
        commit = release_commit_entry.get().strip().lower()
        if len(commit) != 40:
            release_error.configure(text="ERROR: selected commit must be a full 40-character SHA")
            return
        release_state["commit"] = commit
        release_state["mock"] = mock
        try:
            release_publishing.start_publish(REPO_ROOT, commit, "unstable", mock=mock)
        except Exception as error:  # noqa: BLE001 - show safe bounded error
            release_error.configure(text="ERROR: " + release_publishing.safe_error_text(str(error)))
            return
        release_error.configure(text="")
        release_progress.configure(text="STARTING: " + ("local mock publish" if mock else "root dev-loop publish"))

    publish_button = button(release_controls, "Build & Publish Unstable",
                            lambda: start_release_publish(False))
    publish_button.pack(side="left", padx=(0, 6))
    mock_publish_button = button(release_controls, "Mock Publish (local test key)",
                                 lambda: start_release_publish(True))
    mock_publish_button.pack(side="left", padx=(0, 6))
    retry_button = button(release_controls, "Retry last",
                          lambda: start_release_publish(bool(release_state.get("mock"))))
    retry_button.pack(side="left", padx=(0, 6))
    refresh_publish_button = button(
        release_controls, "Refresh commit",
        lambda: release_commit_entry.delete(0, "end") or release_commit_entry.insert(
            0, release_publishing.latest_pushed_commit(REPO_ROOT)))
    refresh_publish_button.pack(side="left")
    refresh_release_panel()

    game_queue_card = frame(queue_host, padx=7, pady=5)
    game_queue_card.grid(row=1, column=0, sticky="ew")
    game_queue_card.grid_columnconfigure(0, weight=1)
    game_queue_title = label(game_queue_card,
                             "Queue detail", size=11, bold=True)
    game_queue_title.grid(row=0, column=0, sticky="w")
    game_queue_timer = label(game_queue_card, "DLL build timer…",
                             size=20, bold=True)
    game_queue_timer.grid(row=1, column=0, sticky="ew", pady=(2, 0))
    game_queue_summary = label(game_queue_card, "Checking build queue…",
                               size=11, bold=True)
    game_queue_summary.grid(row=2, column=0, sticky="ew", pady=(1, 0))
    game_queue_time = label(game_queue_card, "", size=9)
    game_queue_time.grid(row=3, column=0, sticky="ew")
    game_queue_bar = tk.Canvas(game_queue_card, height=58, background=PANEL,
                               highlightthickness=1, highlightbackground=BORDER, bd=0)
    game_queue_bar.grid(row=4, column=0, sticky="ew", pady=(4, 3))
    game_queue_exit = label(game_queue_card, "LAST GAME CLIENT EXIT: no exit recorded",
                            size=10, bold=True, color=MUTED, wraplength=1100)
    game_queue_exit.grid(row=5, column=0, sticky="ew", pady=(1, 3))

    def request_stop_build():
        target = (state.get("latest_model") or {}).get("build_stop_target") or {}
        token = target.get("token")
        if not token:
            action_status.configure(text="No active build to stop")
            return
        send("stop-build", build_stop_token=token, requested_by="dashboard")

    stop_build_button = button(game_queue_card, "Request stop build", request_stop_build)
    stop_build_button.grid(row=0, column=1, sticky="e", padx=(6, 0))

    def open_build_events():
        target = (state.get("latest_model") or {}).get("build_stop_target") or {}
        path = target.get("journal_path") or target.get("last_journal_path")
        if not path or not Path(path).is_file():
            action_status.configure(text="No build journal available")
            return
        try:
            os.startfile(path)
        except OSError as error:
            action_status.configure(text=f"Could not open build journal: {error}")

    button(game_queue_card, "Build events", open_build_events).grid(
        row=1, column=1, sticky="e", padx=(6, 0))
    crash_display_state = {"report": {}, "window": None}

    def open_crash_details():
        existing = crash_display_state.get("window")
        try:
            if existing is not None and existing.winfo_exists():
                existing.deiconify()
                existing.lift()
                existing.focus_set()
                return
        except tk.TclError:
            pass
        # Keep the Toplevel reference; a discarded Tk wrapper closes the window.
        crash_display_state["window"] = show_crash_details(
            root, crash_display_state["report"])

    crash_details_button = button(game_queue_card, "Crash details",
                                  open_crash_details)
    crash_details_button.grid(row=7, column=0, sticky="w", pady=(3, 1))
    game_queue_rows = tk.Text(
        game_queue_card, height=12, wrap="word", bg=BLACK, fg=WHITE,
        insertbackground=WHITE, relief="flat", bd=0, highlightthickness=0,
        font=(family, _scaled_size(10)), state="disabled", padx=3, pady=2)
    game_queue_rows.grid(row=6, column=0, sticky="ew")
    game_queue_scroll = make_scrollbar(
        game_queue_card, orient="vertical", command=game_queue_rows.yview,
        bg=BLACK, troughcolor=BLACK, activebackground=RED,
        highlightbackground=BORDER, bd=1)
    game_queue_scroll.grid(row=6, column=1, sticky="ns")
    game_queue_rows.configure(yscrollcommand=game_queue_scroll.set)
    request_history_card = frame(queue_host, padx=7, pady=5)
    request_history_card.grid(row=1, column=0, sticky="ew", pady=(4, 0))
    request_history_card.grid_columnconfigure(0, weight=1)
    label(request_history_card, "BUILD REQUEST ATTEMPTS", size=12, bold=True).grid(
        row=0, column=0, sticky="w")
    request_history_rows = tk.Text(request_history_card, height=10, wrap="word",
        bg=BLACK, fg=WHITE, relief="flat", bd=0, state="disabled",
        font=(family, _scaled_size(10)), padx=3, pady=2)
    request_history_rows.grid(row=1, column=0, sticky="ew")
    request_history_scroll = make_scrollbar(request_history_card, orient="vertical",
        command=request_history_rows.yview)
    request_history_scroll.grid(row=1, column=1, sticky="ns")
    request_history_rows.configure(yscrollcommand=request_history_scroll.set)
    runtime_card, runtime_value, runtime_detail = make_card("Runtime and mode/map")
    scenario_card, scenario_value, scenario_detail = make_card("Scenario evidence")

    regression_host = collapsible_section(body, 3, "REGRESSION SUITE", "regression")
    regression_card = frame(regression_host, padx=7, pady=5)
    regression_card.grid(row=0, column=0, sticky="ew")
    regression_card.grid_columnconfigure(0, weight=1)
    regression_title = label(regression_card, "Suite status", size=11, bold=True)
    regression_title.grid(row=0, column=0, sticky="w")
    regression_rows = tk.Text(
        regression_card, height=12, wrap="word", bg=BLACK, fg=WHITE,
        insertbackground=WHITE, relief="flat", bd=0, highlightthickness=0,
        font=(family, _scaled_size(9)), state="disabled", padx=3, pady=2)
    regression_rows.grid(row=1, column=0, sticky="ew")
    checkout_host = collapsible_section(body, 4, "CHECKOUTS AND AGENT LANES", "checkouts")
    checkout_card = frame(checkout_host, padx=5, pady=3)
    checkout_card.grid(row=0, column=0, sticky="ew")
    checkout_card.grid_columnconfigure(0, weight=1)
    label(checkout_card, "Checkout detail", size=10, bold=True).grid(
        row=0, column=0, sticky="w")
    checkout_canvas = tk.Canvas(checkout_card, height=126, background=BLACK,
                                highlightthickness=0, bd=0)
    checkout_canvas.grid(row=1, column=0, sticky="ew")
    checkout_scroll = make_scrollbar(
        checkout_card, orient="vertical", command=checkout_canvas.yview,
        bg=BLACK, troughcolor=BLACK, activebackground=RED,
        highlightbackground=BORDER, bd=1)
    checkout_scroll.grid(row=1, column=1, sticky="ns")
    checkout_canvas.configure(yscrollcommand=checkout_scroll.set)
    checkout_rows_frame = tk.Frame(checkout_canvas, bg=BLACK)
    checkout_rows_window = checkout_canvas.create_window(
        (0, 0), window=checkout_rows_frame, anchor="nw")
    checkout_rows_frame.bind(
        "<Configure>", lambda _event: checkout_canvas.configure(
            scrollregion=checkout_canvas.bbox("all")))
    checkout_canvas.bind(
        "<Configure>", lambda event: checkout_canvas.itemconfigure(
            checkout_rows_window, width=event.width))

    process_host = collapsible_section(body, 5, "MIMITA PROCESSES", "processes")
    process_card = frame(process_host, padx=5, pady=3)
    process_card.grid(row=0, column=0, sticky="ew")
    process_card.grid_columnconfigure(0, weight=1)
    process_card.grid_columnconfigure(1, weight=0)
    label(process_card, "Process detail", size=10, bold=True).grid(
        row=0, column=0, sticky="w")
    display_choices = {agent_windows.AUTO: "Automatic (secondary)"}
    for display in agent_windows.displays():
        display_choices[display["device"]] = (
            display["device"] + (" (primary)" if display["primary"] else ""))
    display_keys = {label_text: key for key, label_text in display_choices.items()}
    display_selection = tk.StringVar(value=display_choices.get(
        agent_windows.selected_display(), "Unavailable display"))

    def select_agent_display(value):
        agent_windows.save_display(display_keys[value])

    process_summary = label(process_card, "Checking for running MiMITA processes…",
                            size=10, wraplength=700)
    process_summary.grid(row=1, column=0, columnspan=2, sticky="ew", pady=(1, 2))
    process_canvas = tk.Canvas(process_card, height=190, background=BLACK,
                               highlightthickness=0, bd=0)
    process_canvas.grid(row=2, column=0, sticky="ew")
    process_scroll = make_scrollbar(
        process_card, orient="vertical", command=process_canvas.yview,
        bg=BLACK, troughcolor=BLACK, activebackground=RED,
        highlightbackground=BORDER, bd=1)
    process_scroll.grid(row=2, column=1, sticky="ns")
    process_canvas.configure(yscrollcommand=process_scroll.set)
    process_rows_frame = tk.Frame(process_canvas, bg=BLACK)
    process_rows_window = process_canvas.create_window(
        (0, 0), window=process_rows_frame, anchor="nw")
    process_rows_frame.bind(
        "<Configure>",
        lambda _event: process_canvas.configure(
            scrollregion=process_canvas.bbox("all")))
    process_canvas.bind(
        "<Configure>",
        lambda event: process_canvas.itemconfigure(
            process_rows_window, width=event.width))

    runtimes_host = collapsible_section(body, 6, "RUNTIMES", "runtimes")
    runtimes_card = frame(runtimes_host, padx=5, pady=3)
    runtimes_card.grid(row=0, column=0, sticky="ew")
    runtimes_card.grid_columnconfigure(0, weight=1)
    runtimes_summary = label(runtimes_card, "No independent runtimes.", size=10)
    runtimes_summary.grid(row=0, column=0, sticky="w")
    runtimes_rows = tk.Frame(runtimes_card, bg=BLACK)
    runtimes_rows.grid(row=1, column=0, sticky="ew")

    def start_runtime_dialog():
        runtime_id = simpledialog.askstring(
            "Start runtime", "Runtime id (for example juggernaut-a):", parent=root)
        if not runtime_id:
            return
        mode = simpledialog.askstring(
            "Start runtime", "Launch mode:", initialvalue="9", parent=root)
        if not mode:
            return
        send("start-runtime", runtime_id=runtime_id.strip(),
             runtime_launch_mode=mode.strip())

    button(runtimes_card, "Start runtime", start_runtime_dialog, width=12).grid(
        row=0, column=1, sticky="e")

    last_runtime_rows_signature = None

    def render_runtimes(model: dict) -> None:
        nonlocal last_runtime_rows_signature
        rows = list(model.get("runtimes") or [])[:8]
        signature = tuple((str(row.get("runtime_id") or ""),
                           str(row.get("launch_mode") or ""),
                           str(row.get("map") or ""),
                           bool(row.get("server_alive")),
                           bool(row.get("client_alive")),
                           str(row.get("port") or "")) for row in rows)
        if signature == last_runtime_rows_signature:
            return
        last_runtime_rows_signature = signature
        runtimes_summary.configure(
            text=f"{len(rows)} runtime(s)" if rows else "No independent runtimes.")
        for child in runtimes_rows.winfo_children():
            child.destroy()
        for row in rows:
            runtime_id = str(row.get("runtime_id") or "")
            alive = bool(row.get("server_alive"))
            client_alive = bool(row.get("client_alive"))
            line = tk.Frame(runtimes_rows, bg=BLACK)
            line.grid(sticky="ew", pady=1)
            line.grid_columnconfigure(0, weight=1)
            label(line,
                  f"{runtime_id}  mode={row.get('launch_mode')} "
                  f"map={row.get('map')} "
                  f"server={'alive' if alive else 'dead'} "
                  f"client={'alive' if client_alive else 'dead'} "
                  f"port={row.get('port') or '-'}", size=9).grid(
                row=0, column=0, sticky="w")
            button(line, "Stop",
                   lambda rid=runtime_id: send("stop-runtime", runtime_id=rid),
                   width=6).grid(row=0, column=1, padx=(4, 0))
            button(line, "Reload",
                   lambda rid=runtime_id: send("reload-runtime", runtime_id=rid),
                   width=7).grid(row=0, column=2, padx=(4, 0))

    jobs_host = collapsible_section(body, 7, "SCRIPT JOBS", "jobs")
    jobs_card = frame(jobs_host, padx=5, pady=3)
    jobs_card.grid(row=0, column=0, sticky="ew")
    jobs_card.grid_columnconfigure(0, weight=1)
    jobs_summary = label(jobs_card, "No dev-loop-owned script jobs.", size=10)
    jobs_summary.grid(row=0, column=0, sticky="w")
    jobs_rows = tk.Frame(jobs_card, bg=BLACK)
    jobs_rows.grid(row=1, column=0, sticky="ew")
    jobs_log_label = label(
        jobs_card, "Job output (stdout + stderr) appears here.", size=9,
        color=WHITE, wraplength=680)
    jobs_log_label.grid(row=2, column=0, sticky="w", pady=(4, 1))
    jobs_log_frame = tk.Frame(jobs_card, bg=BLACK)
    jobs_log_frame.grid(row=3, column=0, sticky="ew")
    jobs_log_frame.grid_columnconfigure(0, weight=1)
    jobs_log = tk.Text(
        jobs_log_frame, height=9, wrap="word", bg=BLACK, fg=WHITE,
        insertbackground=WHITE, relief="flat", bd=0, highlightthickness=0,
        font=(family, _scaled_size(9)), state="disabled", padx=3, pady=2)
    jobs_log.grid(row=0, column=0, sticky="ew")
    jobs_log_scroll = make_scrollbar(
        jobs_log_frame, orient="vertical", command=jobs_log.yview,
        bg=BLACK, troughcolor=BLACK, activebackground=RED,
        highlightbackground=BORDER, bd=1)
    jobs_log_scroll.grid(row=0, column=1, sticky="ns")
    jobs_log.configure(yscrollcommand=jobs_log_scroll.set)
    selected_job_id = [""]
    last_job_rows_signature = [None]
    last_job_log_signature = [None]

    def render_jobs(model: dict) -> None:
        rows = list(model.get("jobs") or [])[:8]
        ids = [str(row.get("job_id") or "") for row in rows]
        if selected_job_id[0] not in ids:
            selected_job_id[0] = ids[0] if ids else ""
        signature = tuple(
            (str(row.get("job_id") or ""), str(row.get("owner") or ""),
             str(row.get("status") or ""), row.get("pid"),
             row.get("exit_code"), str(row.get("label") or ""),
             str(row.get("command_line") or ""),
             str(row.get("output_updated_utc") or ""))
            for row in rows)
        if signature != last_job_rows_signature[0]:
            last_job_rows_signature[0] = signature
            jobs_summary.configure(
                text=(f"{len(rows)} job(s) (newest first; selected="
                      f"{selected_job_id[0] or '-'})")
                if rows else "No dev-loop-owned script jobs.")
            for child in jobs_rows.winfo_children():
                child.destroy()
            for row in rows:
                job_id = str(row.get("job_id") or "")
                status = str(row.get("status") or "")
                line = tk.Frame(jobs_rows, bg=BLACK)
                line.grid(sticky="ew", pady=1)
                line.grid_columnconfigure(0, weight=1)
                started = str(row.get("started_utc") or "")
                exit_code = row.get("exit_code")
                detail = (
                    f"{job_id}  [{status}]  owner={row.get('owner') or '-'}  "
                    f"pid={row.get('pid') or '-'}  "
                    f"start={started[11:19] if started else '-'}  "
                    f"exit={exit_code if exit_code is not None else '-'}\n"
                    f"cmd: {row.get('command_line') or ''}"
                )
                label(line, detail, size=9).grid(row=0, column=0, sticky="w")
                button(
                    line, "Log",
                    lambda jid=job_id: (
                        selected_job_id.__setitem__(0, jid),
                        last_job_rows_signature.__setitem__(0, None),
                        render_jobs(state.get("latest_model") or {})),
                    width=5).grid(row=0, column=1, padx=(4, 0))
                if status in ("starting", "running", "stopping"):
                    button(
                        line, "Stop",
                        lambda jid=job_id: send("stop-job", job_id=jid),
                        width=6).grid(row=0, column=2, padx=(4, 0))
        selected = next(
            (row for row in rows
             if str(row.get("job_id") or "") == selected_job_id[0]), None)
        if selected is None:
            log_text = ""
            log_label = "Job output (stdout + stderr) appears here."
        else:
            tail = selected.get("output_tail") or []
            log_text = "\n".join(str(line) for line in tail)
            log_label = (
                f"{selected.get('job_id')}  [{selected.get('status')}]  "
                f"saved log: {selected.get('log_path') or '-'}")
        log_signature = (selected_job_id[0], log_text)
        if log_signature != last_job_log_signature[0]:
            last_job_log_signature[0] = log_signature
            jobs_log_label.configure(text=log_label)
            jobs_log.configure(state="normal")
            jobs_log.delete("1.0", "end")
            if log_text:
                jobs_log.insert("end", log_text)
            jobs_log.configure(state="disabled")
            jobs_log.see("end")

    coordination_host = collapsible_section(
        body, 8, "COORDINATION", "coordination", default_open=False)
    coordination_card = frame(coordination_host, padx=5, pady=3)
    coordination_card.grid(row=0, column=0, sticky="ew")
    coordination_card.grid_columnconfigure(0, weight=1)
    coordination_summary = label(
        coordination_card, "Checking agent coordination…", size=10, bold=True)
    coordination_summary.grid(row=0, column=0, sticky="w")
    coordination_focus = label(coordination_card, "", size=9, color=WHITE)
    coordination_focus.grid(row=1, column=0, sticky="w", pady=(0, 3))

    agent_canvas = tk.Canvas(coordination_card, height=120, background=BLACK,
                             highlightthickness=0, bd=0)
    agent_canvas.grid(row=2, column=0, sticky="ew")
    agent_scroll = make_scrollbar(
        coordination_card, orient="vertical", command=agent_canvas.yview,
        bg=BLACK, troughcolor=BLACK, activebackground=RED,
        highlightbackground=BORDER, bd=1)
    agent_scroll.grid(row=2, column=1, sticky="ns")
    agent_canvas.configure(yscrollcommand=agent_scroll.set)
    agent_rows_frame = tk.Frame(agent_canvas, bg=BLACK)
    agent_rows_window = agent_canvas.create_window(
        (0, 0), window=agent_rows_frame, anchor="nw")
    agent_rows_frame.bind(
        "<Configure>", lambda _event: agent_canvas.configure(
            scrollregion=agent_canvas.bbox("all")))
    agent_canvas.bind(
        "<Configure>", lambda event: agent_canvas.itemconfigure(
            agent_rows_window, width=event.width))

    label(coordination_card, "RECENT MESSAGES", size=9, bold=True).grid(
        row=3, column=0, sticky="w", pady=(3, 1))
    coordination_messages = tk.Text(
        coordination_card, height=8, wrap="word", bg=BLACK, fg=WHITE,
        insertbackground=WHITE, relief="flat", bd=0, highlightthickness=0,
        font=(family, _scaled_size(9)), state="disabled", padx=3, pady=2)
    coordination_messages.grid(row=4, column=0, sticky="ew")
    coordination_messages_scroll = make_scrollbar(
        coordination_card, orient="vertical", command=coordination_messages.yview,
        bg=BLACK, troughcolor=BLACK, activebackground=RED,
        highlightbackground=BORDER, bd=1)
    coordination_messages_scroll.grid(row=4, column=1, sticky="ns")
    coordination_messages.configure(
        yscrollcommand=coordination_messages_scroll.set)

    label(coordination_card, "OPEN ISSUES", size=9, bold=True).grid(
        row=5, column=0, sticky="w", pady=(3, 1))
    coordination_issues = tk.Text(
        coordination_card, height=5, wrap="word", bg=BLACK, fg=RED,
        insertbackground=RED, relief="flat", bd=0, highlightthickness=0,
        font=(family, _scaled_size(9)), state="disabled", padx=3, pady=2)
    coordination_issues.grid(row=6, column=0, sticky="ew")
    coordination_issues_scroll = make_scrollbar(
        coordination_card, orient="vertical", command=coordination_issues.yview,
        bg=BLACK, troughcolor=BLACK, activebackground=RED,
        highlightbackground=BORDER, bd=1)
    coordination_issues_scroll.grid(row=6, column=1, sticky="ns")
    coordination_issues.configure(
        yscrollcommand=coordination_issues_scroll.set)
    label(coordination_card, "ATTEMPT TIMELINE", size=9, bold=True).grid(
        row=7, column=0, sticky="w", pady=(3, 1))
    coordination_attempts = tk.Text(
        coordination_card, height=5, wrap="word", bg=BLACK, fg=WHITE,
        insertbackground=WHITE, relief="flat", bd=0, highlightthickness=0,
        font=(family, _scaled_size(9)), state="disabled", padx=3, pady=2)
    coordination_attempts.grid(row=8, column=0, sticky="ew")
    coordination_attempts_scroll = make_scrollbar(
        coordination_card, orient="vertical", command=coordination_attempts.yview,
        bg=BLACK, troughcolor=BLACK, activebackground=RED,
        highlightbackground=BORDER, bd=1)
    coordination_attempts_scroll.grid(row=8, column=1, sticky="ns")
    coordination_attempts.configure(
        yscrollcommand=coordination_attempts_scroll.set)

    composer = tk.Frame(coordination_card, bg=BLACK)
    composer.grid(row=9, column=0, sticky="ew", pady=(4, 0))
    composer.grid_columnconfigure(1, weight=1)
    label(composer, "TO", size=9, bold=True).grid(row=0, column=0, sticky="w")
    recipient_var = tk.StringVar(value="all")
    recipient_menu = tk.OptionMenu(composer, recipient_var, "all")
    recipient_menu.configure(
        bg=BLACK, fg=RED, activebackground=HOVER, activeforeground=RED,
        highlightthickness=2, highlightbackground=BORDER, highlightcolor=BORDER,
        bd=0, relief="flat",
        font=(family, _scaled_size(10)), width=18)
    recipient_menu["menu"].configure(
        bg=BLACK, fg=RED, activebackground=HOVER,
        activeforeground=WHITE, font=(family, _scaled_size(10)))
    recipient_menu.grid(row=0, column=1, sticky="w", padx=(4, 8))
    subject_entry = tk.Entry(
        composer, bg=BLACK, fg=WHITE, insertbackground=WHITE,
        highlightthickness=1, highlightbackground=BORDER, relief="flat",
        font=(family, _scaled_size(10)))
    subject_entry.grid(row=0, column=2, sticky="ew", padx=(0, 4))
    composer.grid_columnconfigure(2, weight=1)
    message_entry = tk.Text(
        composer, height=3, wrap="word", bg=BLACK, fg=WHITE,
        insertbackground=WHITE, highlightthickness=1, highlightbackground=BORDER,
        relief="flat", font=(family, _scaled_size(10)), padx=3, pady=2)
    message_entry.grid(row=1, column=0, columnspan=3, sticky="ew",
                       pady=(4, 2))
    composer_footer = tk.Frame(composer, bg=BLACK)
    composer_footer.grid(row=2, column=0, columnspan=3, sticky="ew")
    composer_footer.grid_columnconfigure(0, weight=1)
    coordination_send_status = label(composer_footer, "", size=9, color=GREEN)
    coordination_send_status.grid(row=0, column=0, sticky="w")

    def coordination_store():
        if state["coordination_store"] is not None:
            return state["coordination_store"]
        try:
            from devscripts.agent_coord import CoordStore
            state["coordination_store"] = CoordStore(publish_docs=False)
        except Exception as error:  # noqa: BLE001 - dashboard must stay usable
            state["coordination_error"] = str(error)
        return state["coordination_store"]

    def start_coordination_reader() -> None:
        if state["coordination_reader_started"]:
            return
        state["coordination_reader_started"] = True

        def read_coordination() -> None:
            reader = None
            while True:
                request = state["coordination_request_queue"].get()
                if request is None:
                    break
                started = time.monotonic()
                snapshot = None
                error_text = ""
                try:
                    if reader is None:
                        from devscripts.agent_coord import CoordStore
                        reader = CoordStore(publish_docs=False)
                    snapshot = reader.coordination_snapshot(limit_messages=80)
                except Exception as error:  # noqa: BLE001 - dashboard stays responsive
                    error_text = str(error)
                finished = time.monotonic()
                state["coordination_result_queue"].put(
                    (snapshot, error_text, started, finished))
            if reader is not None:
                try:
                    reader.close()
                except Exception:
                    pass

        threading.Thread(target=read_coordination,
                         name="dashboard-coordination-read", daemon=True).start()

    def request_coordination_snapshot() -> None:
        if state["coordination_snapshot_in_flight"] or state["closing"]:
            return
        if not coordination_card.winfo_ismapped():
            state["coordination_view_open"] = False
            return
        if not state["coordination_view_open"]:
            state["coordination_view_open"] = True
            state["coordination_request_last_monotonic"] = 0.0
        now = time.monotonic()
        if now - state["coordination_request_last_monotonic"] < 30.0:
            return
        start_coordination_reader()
        try:
            state["coordination_request_queue"].put_nowait(True)
        except queue.Full:
            return
        state["coordination_request_last_monotonic"] = now
        state["coordination_snapshot_in_flight"] = True

    def send_coordination_message():
        store = coordination_store()
        if store is None:
            coordination_send_status.configure(
                text="Coordination unavailable: " + state["coordination_error"],
                fg=RED)
            return
        recipient = recipient_var.get().strip() or "all"
        subject = subject_entry.get().strip()
        body = message_entry.get("1.0", "end").strip()
        if not body:
            coordination_send_status.configure(
                text="Message body is empty", fg=RED)
            return
        try:
            result = store.send_human(recipient, subject, body)
        except Exception as error:  # noqa: BLE001 - show the human the reason
            coordination_send_status.configure(text=str(error), fg=RED)
            return
        coordination_send_status.configure(
            text=f"Sent to {result['recipient']} x {result['message']}", fg=GREEN)
        subject_entry.delete(0, "end")
        message_entry.delete("1.0", "end")
        render_coordination()

    send_button = button(composer_footer, "Send", send_coordination_message,
                         width=8)
    send_button.grid(row=0, column=1, sticky="e")

    def finish_coordination_render(snapshot, agent_scroll_position):
        if state["closing"]:
            return
        message_lines = []
        for item in snapshot.get("messages") or []:
            created = str(item.get("created_utc") or "")
            stamp = created[11:19] if len(created) >= 19 else created
            sender = str(item.get("sender") or "?")
            recipient = str(item.get("recipient") or "?")
            kind = str(item.get("kind") or "message")
            receipts = item.get("read_receipts") or []
            unread = " *" if not receipts else ""
            read_by = ", ".join(
                f"{entry.get('agent')}@{str(entry.get('read_at') or '')[11:19]}"
                for entry in receipts)
            receipt_label = f" read by {read_by}" if read_by else ""
            header = (f"{stamp} {sender} → {recipient} [{kind}]"
                      f"{unread}{receipt_label}")
            subject = str(item.get("subject") or "")
            body = str(item.get("body") or "")
            message_lines.append(header)
            if subject:
                message_lines.append(f"  {subject}")
            if body:
                message_lines.append("  " + body)
            message_lines.append("")
        measure_ui_stage(
            "coordination_messages",
            lambda: set_text_content(coordination_messages, "\n".join(message_lines),
                                     "coordination_messages_text"))
        state["coordination_render_after_id"] = root.after(
            1, lambda: finish_coordination_issues(snapshot, agent_scroll_position))

    def finish_coordination_issues(snapshot, agent_scroll_position):
        if state["closing"]:
            return
        invariants = list(snapshot.get("invariants") or [])
        red = [item for item in invariants
               if str(item.get("severity") or "") in ("critical", "high")
               and not item.get("stale")]
        stale = [item for item in invariants
                 if str(item.get("severity") or "") in ("critical", "high")
                 and item.get("stale")]
        issue_lines = []
        if red:
            issue_lines.append(
                "RED INVARIANTS: " + ", ".join(
                    str(item.get("id")) for item in red[:6]))
            for item in red[:4]:
                issue_lines.append(
                    f"  {item.get('id')} [{item.get('severity')}] "
                    f"{item.get('detail') or ''} "
                    f"owner={item.get('owner') or '-'} "
                    f"gen={item.get('generation') or '?'} "
                    f"run={item.get('run_id') or '-'}")
        if stale:
            issue_lines.append(
                "STALE INVARIANT ALERTS (not the newest run): " + ", ".join(
                    str(item.get("id")) for item in stale[:6]))
        for item in snapshot.get("issues") or []:
            issue_lines.extend((
                f"{item.get('id')} {item.get('state')} {item.get('kind')} "
                f"{item.get('priority')} owner={item.get('owner') or '-'}",
                f"  {item.get('title') or item.get('summary') or ''}"))
        measure_ui_stage(
            "coordination_issues",
            lambda: set_text_content(coordination_issues, "\n".join(issue_lines),
                                     "coordination_issues_text"))
        attempt_lines = []
        for item in snapshot.get("attempts") or []:
            stamp = str(item.get("created_utc") or "")
            stamp = stamp[5:16].replace("T", " ") if len(stamp) >= 16 else stamp
            attempt_lines.append(
                f"{stamp} {item.get('issue_id')} "
                f"[{item.get('source') or 'manual'}] "
                f"{item.get('result') or '?'} {item.get('agent') or '?'}")
            detail = (item.get("hypothesis") or item.get("lesson") or
                      item.get("first_error") or "")
            if detail:
                attempt_lines.append("  " + _short_text(detail))
        measure_ui_stage(
            "coordination_attempts",
            lambda: set_text_content(coordination_attempts,
                                     "\n".join(attempt_lines),
                                     "coordination_attempts_text"))
        state["coordination_render_after_id"] = None
        state["coordination_render_in_progress"] = False
        root.after_idle(lambda: agent_canvas.yview_moveto(agent_scroll_position))
        request_coordination_snapshot()

    def render_coordination_agent_chunk(snapshot, agents, work_by_agent,
                                        index, rendered, agent_scroll_position):
        if state["closing"]:
            return
        started = time.perf_counter()
        stop = min(index + 1, len(agents))
        try:
            for item in agents[index:stop]:
                activity = item.get("activity") or {}
                status = str(item.get("status") or "unknown")
                color = (GREEN if status == "active" else
                         YELLOW if status == "stale" else MUTED)
                agent_name = str(item.get("agent") or "?")
                task = _short_text(item.get("task") or activity.get("activity"), 120)
                issue = _short_text(activity.get("issue_id") or "", 80)
                phase = _short_text(activity.get("phase") or "", 80)
                paths = activity.get("paths") or ""
                try:
                    parsed_paths = json.loads(paths) if isinstance(paths, str) else paths
                    paths_text = ", ".join(str(path) for path in (parsed_paths or [])[:3])
                except (TypeError, json.JSONDecodeError):
                    paths_text = str(paths)
                work = work_by_agent.get(agent_name) or {}
                work_ms = int(work.get("elapsed_ms") or 0)
                detail = " x ".join(part for part in (
                    f"issue {issue}" if issue else "",
                    f"phase {phase}" if phase else "",
                    f"work {work.get('phase')} {work_ms}ms" if work else "",
                    f"paths {paths_text}" if paths_text else "",
                    f"build {activity.get('build_id')}" if activity.get('build_id') else "",
                    f"run {activity.get('run_id')}" if activity.get('run_id') else "",
                    f"blocker {activity.get('blocker')}" if activity.get('blocker') else "",
                    f"wait {activity.get('wait_reason')}" if activity.get('wait_reason') else "",
                    f"next {activity.get('next_step')}" if activity.get('next_step') else "",
                ) if part)
                rendered.add(agent_name)
                widgets = state["coordination_agent_rows"].get(agent_name)
                if widgets is None:
                    row = tk.Frame(agent_rows_frame, bg=BLACK)
                    row.grid(sticky="ew", pady=1)
                    row.grid_columnconfigure(0, weight=1)
                    title_widget = label(row, size=9, bold=True)
                    title_widget.grid(row=0, column=0, sticky="w")
                    task_widget = label(row, size=9, color=WHITE)
                    task_widget.grid(row=1, column=0, sticky="w")
                    detail_widget = label(row, size=8, wraplength=760)
                    detail_widget.grid(row=2, column=0, sticky="w")
                    widgets = {"row": row, "title": title_widget,
                               "task": task_widget, "detail": detail_widget}
                    state["coordination_agent_rows"][agent_name] = widgets
                title_text = (f"{agent_name}  {status.upper()}  "
                              f"{_age_text(item.get('last_seen_utc'))}")
                if widgets["title"].cget("text") != title_text:
                    widgets["title"].configure(text=title_text, fg=color)
                if widgets["task"].cget("text") != task:
                    widgets["task"].configure(text=task)
                if widgets["detail"].cget("text") != detail:
                    widgets["detail"].configure(text=detail, fg=color)
        finally:
            elapsed_ms = round((time.perf_counter() - started) * 1000.0, 1)
            if elapsed_ms >= 50.0:
                log_dashboard_event(
                    "dashboard.stage.slow",
                    {"stage": "coordination_agent_chunk", "duration_ms": elapsed_ms,
                     "agent_count": stop - index,
                     "refresh_number": state["dashboard_refresh_count"]},
                    cooldown_key="last_stage_log_coordination_agent_chunk",
                    cooldown_seconds=2.0)
        if stop < len(agents):
            state["coordination_render_after_id"] = root.after(
                1, lambda: render_coordination_agent_chunk(
                    snapshot, agents, work_by_agent, stop, rendered,
                    agent_scroll_position))
            return
        for agent_name in list(state["coordination_agent_rows"]):
            if agent_name not in rendered:
                state["coordination_agent_rows"].pop(agent_name)["row"].destroy()
        state["coordination_render_after_id"] = root.after(
            1, lambda: finish_coordination_render(snapshot, agent_scroll_position))

    def render_coordination() -> None:
        if state["coordination_render_in_progress"]:
            return
        if not coordination_card.winfo_ismapped():
            state["coordination_view_open"] = False
            return
        if not state["coordination_view_open"]:
            state["coordination_view_open"] = True
            state["coordination_request_last_monotonic"] = 0.0
        try:
            snapshot, error_text, started, finished = (
                state["coordination_result_queue"].get_nowait())
        except queue.Empty:
            snapshot = None
            error_text = ""
            started = finished = 0.0
        if finished:
            state["coordination_snapshot_in_flight"] = False
            elapsed_ms = round(max(0.0, finished - started) * 1000.0, 1)
            if elapsed_ms >= 100.0:
                log_dashboard_event(
                    "dashboard.coordination.slow", {"duration_ms": elapsed_ms},
                    cooldown_key="last_coordination_log")
        if error_text:
            state["coordination_error"] = error_text
            coordination_summary.configure(
                text="Coordination unavailable: " + error_text[:160], fg=RED)
            request_coordination_snapshot()
            return
        if snapshot is not None:
            state["coordination_snapshot"] = snapshot
            state["coordination_error"] = ""
        else:
            request_coordination_snapshot()
            snapshot = state.get("coordination_snapshot") or {}
            if not snapshot:
                coordination_summary.configure(
                    text="Loading coordination data…", fg=WHITE)
                return
        snapshot_signature = dict(snapshot)
        snapshot_signature.pop("generated_utc", None)
        if snapshot_signature == state.get("coordination_snapshot_signature"):
            request_coordination_snapshot()
            return
        agent_scroll_position = agent_canvas.yview()[0]
        state["coordination_snapshot"] = snapshot
        state["coordination_snapshot_signature"] = snapshot_signature
        state["coordination_error"] = ""
        agents = list(snapshot.get("agents") or [])
        issues = list(snapshot.get("issues") or [])
        leases = list(snapshot.get("leases") or [])
        work_by_agent = {
            str(item.get("agent")): item
            for item in (snapshot.get("work") or [])
            if item.get("agent")}
        active = [item for item in agents if item.get("status") == "active"]
        invariants = list(snapshot.get("invariants") or [])
        red_invariants = [
            item for item in invariants
            if str(item.get("severity") or "") in ("critical", "high")
            and not item.get("stale")]
        stale_invariants = [
            item for item in invariants
            if str(item.get("severity") or "") in ("critical", "high")
            and item.get("stale")]
        metrics = snapshot.get("metrics") or {}
        metric_text = ""
        if metrics.get("issues_with_attempts"):
            metric_text = (f" x first-try "
                           f"{metrics.get('first_attempt_success_rate', 0):.0%}"
                           f" x {metrics.get('attempts_per_issue', 0):.1f} "
                           f"attempt(s)/issue"
                           f" x reopen {metrics.get('reopen_rate', 0):.0%}")
        if red_invariants:
            coordination_summary.configure(
                text=(f"RED: {len(red_invariants)} invariant(s) failing x "
                      f"{len(active)} active x {len(issues)} open issue(s) x "
                      f"{len(leases)} lease(s) x {snapshot.get('unread', 0)} unread"
                      f"{metric_text}"),
                fg=RED)
        elif stale_invariants:
            coordination_summary.configure(
                text=(f"STALE: {len(stale_invariants)} old invariant alert(s) x "
                      f"{len(active)} active x {len(issues)} open issue(s) x "
                      f"{len(leases)} lease(s) x {snapshot.get('unread', 0)} unread"
                      f"{metric_text}"),
                fg=YELLOW)
        else:
            coordination_summary.configure(
                text=(f"{len(active)} active x {len(issues)} open issue(s) x "
                      f"{len(leases)} lease(s) x {snapshot.get('unread', 0)} unread"
                      f"{metric_text}"),
                fg=GREEN if active else RED)
        focus = snapshot.get("focus") or {}
        if focus:
            coordination_focus.configure(
                text=f"FOCUS {focus.get('id')} x {focus.get('state')} x "
                     f"{focus.get('priority')} x {_short_text(focus.get('title'))}")
        else:
            coordination_focus.configure(text="FOCUS none x no open issue")
        names = ["all"] + [str(item.get("agent")) for item in agents
                           if item.get("agent")]
        if recipient_var.get() not in names:
            recipient_var.set("all")
        names_signature = tuple(names)
        if names_signature != state["coordination_recipient_names"]:
            menu = recipient_menu["menu"]
            menu.delete(0, "end")
            for name in names:
                menu.add_command(label=name,
                                 command=lambda value=name: recipient_var.set(value))
            state["coordination_recipient_names"] = names_signature
        state["coordination_render_in_progress"] = True
        render_coordination_agent_chunk(
            snapshot, agents, work_by_agent, 0, set(), agent_scroll_position)

    process_buttons = tk.Frame(content, bg=BLACK)
    process_buttons.grid(row=3, column=0, sticky="ew", pady=(3, 0))
    for column in range(4):
        process_buttons.grid_columnconfigure(column, weight=1)

    process_header_controls = tk.Frame(process_card, bg=BLACK)
    process_header_controls.grid(row=0, column=1, sticky="e")
    button(process_header_controls, "Select all", lambda: select_all_processes(),
           width=10).pack(side="left", padx=(0, 3))
    button(process_header_controls, "Refresh", lambda: manual_process_refresh(),
           width=8).pack(side="left")

    details_host = collapsible_section(body, 9, "LIVE BUILD AND LOOP OUTPUT", "output")
    details = frame(details_host, padx=5, pady=3)
    details.grid(row=0, column=0, sticky="ew")
    details.grid_columnconfigure(0, weight=1)
    label(details, "FOLLOWING LATEST",
          size=10, bold=True).pack(anchor="w", pady=(0, 2))
    refresh_indicator = label(details, "", size=9, color=GREEN)
    refresh_indicator.pack(anchor="w", pady=(0, 1))
    source_summary = label(details, "", size=9, color=RED, wraplength=460)
    source_summary.pack(anchor="w", pady=(0, 2))
    output_frame = tk.Frame(details, bg=BLACK)
    output_frame.pack(fill="both", expand=True)
    gutter = tk.Canvas(output_frame, width=28, bg=BLACK, highlightthickness=0,
                       bd=0, takefocus=False)
    gutter.pack(side="left", fill="y")
    output = tk.Text(output_frame, height=5, wrap="word", state="disabled",
                     background=BLACK, foreground=RED, insertbackground=RED,
                     selectbackground=DISABLED, selectforeground=WHITE,
                     relief="flat", bd=0, highlightthickness=0,
                     font=(family, _scaled_size(11)), padx=1, pady=1)
    output.pack(side="left", fill="both", expand=True)
    output_scroll = make_scrollbar(output_frame, orient="vertical", command=output.yview,
                                 bg=BLACK, troughcolor=BLACK, activebackground=RED,
                                 highlightbackground=BORDER, bd=1)
    output_scroll.pack(side="right", fill="y")

    def update_gutter(first=None, last=None):
        if first is not None:
            output_scroll.set(first, last)
        try:
            line_height = max(1, int(output.tk.call("font", "metrics", output.cget("font"), "-linespace")))
            line_height += 1
            height = max(1, output.winfo_height())
            y = 1
            visible_lines = []
            while y < height:
                index = output.index(f"@1,{y}")
                line_number = int(index.split(".", 1)[0])
                visible_lines.append((line_number, y))
                y += line_height
            signature = (height, tuple(visible_lines))
            if signature == state["gutter_signature"]:
                return
            state["gutter_signature"] = signature
            gutter.delete("all")
            for line_number, line_y in visible_lines:
                gutter.create_text(25, line_y, text=f"{line_number:02d}", anchor="ne",
                                   fill=RED, font=(family, _scaled_size(11)))
        except (tk.TclError, ValueError):
            pass

    output.configure(yscrollcommand=lambda first, last: measure_ui_stage(
        "gutter", lambda: update_gutter(first, last)))
    output.bind("<Configure>", lambda _event: update_gutter())

    event_status = label(
        content, f"Dashboard event journal: {dashboard_events_path.relative_to(REPO_ROOT)}",
        size=8, color=WHITE)
    event_status.grid(row=5, column=0, sticky="ew", pady=(3, 0))
    action_status = label(content, "Ready", size=10)
    action_status.grid(row=6, column=0, sticky="ew", pady=(1, 1))
    if state.get("window_registration_error"):
        action_status.configure(text=state["window_registration_error"])
    elif state.get("app_id_error"):
        action_status.configure(text="Windows app identity unavailable; taskbar window still enabled")
    controls = tk.Frame(content, bg=BLACK)
    controls.grid(row=7, column=0, sticky="ew")
    controls.grid_columnconfigure(0, weight=3)
    controls.grid_columnconfigure(1, weight=1)
    controls.grid_columnconfigure(2, weight=1)
    controls.grid_columnconfigure(3, weight=1)

    def send(action: str, **fields) -> None:
        if action == "build-or-launch" and state["launch_timing_status"] == "pending":
            action_status.configure(
                text="Launch already in progress x duplicate request ignored")
            return
        state["pending_checkout_id"] = str(fields.get("checkout_id") or "main")
        dashboard_action_id = f"dashboard-action-{uuid.uuid4().hex[:12]}"
        fields["dashboard_action_id"] = dashboard_action_id
        launch_start = time.monotonic() if action == "build-or-launch" else None
        press_epoch = time.time()
        log_dashboard_event("dashboard.control.requested", {
            "dashboard_action_id": dashboard_action_id,
            "action": action,
            "checkout_id": state["pending_checkout_id"],
            "press_utc": datetime.fromtimestamp(press_epoch, timezone.utc).isoformat(
                timespec="milliseconds").replace("+00:00", "Z"),
            "launch_mode": fields.get("launch_mode"),
        })
        if launch_start is not None:
            state["launch_started_monotonic"] = launch_start
            state["launch_started_epoch"] = press_epoch
            state["launch_events_path_before"] = state["current_events_path"]
            state["launch_request_id"] = ""
            state["launch_client_started_elapsed"] = None
            state["launch_client_reused"] = False
            state["launch_readiness_elapsed"] = None
            state["launch_ack_elapsed"] = None
            state["launch_timing_status"] = "pending"
            state["launch_timing_message"] = "Waiting for the dev loop"
            fields["dashboard_press_epoch"] = press_epoch
            action_status.configure(text="Launch request queued x waiting for acknowledgement")
        else:
            action_status.configure(text=f"{action}: queued")
        state["control_queue"].put(
            (action, dict(fields), press_epoch, launch_start))

    def render_checkout_row(checkout, index):
        checkout_id = str(checkout.get("checkout_id") or "")
        if not checkout_id:
            return
        widgets = state["checkout_rows"].get(checkout_id)
        if widgets is None:
            row_frame = tk.Frame(checkout_rows_frame, bg=BLACK)
            row_frame.grid_columnconfigure(1, weight=1)
            name = label(row_frame, size=10, bold=True)
            name.grid(row=0, column=0, sticky="w", padx=(2, 10))
            detail = label(row_frame, size=10)
            detail.grid(row=0, column=1, sticky="ew")
            action_frame = tk.Frame(row_frame, bg=BLACK)
            action_frame.grid(row=0, column=2, sticky="e", padx=(6, 2))
            for action, caption in (("build", "Build"), ("launch", "Launch"),
                                    ("start-server", "Server"), ("start-client", "Client")):
                button(action_frame, caption,
                       lambda selected=checkout_id, verb=action:
                       send(verb, checkout_id=selected,
                            **({"server_instance_id": ""}
                               if verb == "start-client" else {})),
                       width=8).pack(side="left", padx=1)
            widgets = {"frame": row_frame, "name": name, "detail": detail,
                       "row": None, "name_text": None, "detail_text": None,
                       "detail_color": None}
            state["checkout_rows"][checkout_id] = widgets
        status = checkout.get("state") or {}
        if not checkout.get("available"):
            availability = str(checkout.get("availability") or "unavailable").upper()
            headline, color = (f"{availability} x status not available", MUTED)
        else:
            try:
                updated = datetime.fromisoformat(
                    str(status.get("updated_at") or "").replace("Z", "+00:00"))
                age = max(0.0, (datetime.now(timezone.utc) - updated).total_seconds())
            except (TypeError, ValueError):
                age = None
            if age is None or age > 6.0:
                headline, color = "STALE x status has not refreshed", YELLOW
            else:
                build = str(status.get("build_status") or "build unknown").upper()
                phase = str(status.get("active_build_phase") or "").replace("_", " ")
                elapsed = status.get("active_build_elapsed_seconds")
                elapsed_text = f" {int(float(elapsed))}s" if elapsed is not None else ""
                instances = status.get("instances") or []
                servers = sum(1 for item in instances if item.get("role") == "server"
                              and item.get("state") not in ("offline", "stopped", "failed"))
                clients = sum(1 for item in instances if item.get("role") == "client"
                              and item.get("state") not in ("offline", "stopped", "failed"))
                headline = (f"{build}{(' x ' + phase) if phase else ''}{elapsed_text}"
                            f" x {servers} server(s) / {clients} client(s)")
                color = RED if build in ("BUILDING", "FAILED", "ERROR") else GREEN
        name_text = str(checkout.get("name") or checkout_id)
        if widgets["name_text"] != name_text:
            widgets["name"].configure(text=name_text)
            widgets["name_text"] = name_text
        if (widgets["detail_text"], widgets["detail_color"]) != (headline, color):
            widgets["detail"].configure(text=headline, fg=color)
            widgets["detail_text"], widgets["detail_color"] = headline, color
        if widgets["row"] != index:
            widgets["frame"].grid(row=index, column=0, sticky="ew", pady=1)
            widgets["row"] = index

    def render_checkout_chunk(checkouts, index, generation):
        if state["closing"] or generation != state["checkout_render_generation"]:
            return
        started = time.perf_counter()
        if index < len(checkouts):
            render_checkout_row(checkouts[index], index)
        elapsed_ms = round((time.perf_counter() - started) * 1000.0, 1)
        if elapsed_ms >= 50.0:
            log_dashboard_event(
                "dashboard.stage.slow",
                {"stage": "checkout_row", "duration_ms": elapsed_ms,
                 "refresh_number": state["dashboard_refresh_count"]},
                cooldown_key="last_stage_log_checkout_row", cooldown_seconds=2.0)
        next_index = index + 1
        if next_index < len(checkouts):
            state["checkout_render_after_id"] = root.after(
                1, lambda: render_checkout_chunk(checkouts, next_index, generation))
            return
        state["checkout_render_after_id"] = None
        state["checkout_render_in_progress"] = False
        checkout_rows_frame.grid_columnconfigure(0, weight=1)

    def render_checkout_rows(model: dict) -> None:
        if state["checkout_render_in_progress"]:
            return
        checkouts = list(model.get("checkouts") or [])
        checkout_ids = {str(item.get("checkout_id") or "") for item in checkouts}
        for checkout_id in list(state["checkout_rows"]):
            if checkout_id not in checkout_ids:
                state["checkout_rows"].pop(checkout_id)["frame"].destroy()
        state["checkout_render_generation"] += 1
        generation = state["checkout_render_generation"]
        state["checkout_render_in_progress"] = True
        render_checkout_chunk(checkouts, 0, generation)

    def selected_process() -> dict | None:
        selected_key = state.get("selected_process_key")
        return next((row for row in state.get("rendered_processes", [])
                     if row.get("process_key") == selected_key), None)

    def selected_instance() -> str:
        process = selected_process()
        if not process or process.get("source") != "managed":
            return ""
        return str(process.get("instance_id") or "")

    def send_instance(action: str) -> None:
        iid = selected_instance()
        if not iid:
            action_status.configure(text="Select a running dev-loop instance first")
            return
        send(action, instance_id=iid)

    def select_all_processes() -> None:
        rows = state.get("rendered_processes", [])
        row_states = state.get("process_rows", {})
        checked = 0
        for row in rows:
            row_state = row_states.get(row.get("process_key"))
            if row_state:
                row_state["variable"].set(True)
                checked += 1
        state["selected_process_key"] = (
            rows[0]["process_key"] if len(rows) == 1 and checked == 1 else "")
        action_status.configure(text=f"Selected {checked} displayed MiMITA process(es)")
        log_dashboard_event("dashboard.processes.select_all", {
            "displayed_count": len(rows), "checked_count": checked})

    def stop_selected() -> None:
        targets = []
        for row in state.get("rendered_processes", []):
            row_state = state.get("process_rows", {}).get(row.get("process_key"))
            if not row_state or not row_state["variable"].get():
                continue
            targets.append({key: row.get(key) for key in (
                "source", "instance_id", "pid", "role", "executable",
                "command_line", "process_started_utc")})
        if not targets:
            action_status.configure(text="Check one or more running processes first")
            return
        send("stop-selected", targets=targets)

    def start_client() -> None:
        clients = {int(row["pid"]) for row in state.get("rendered_processes", [])
                   if row.get("role") == "client" and row.get("pid")}
        client_count = len(clients)
        send("start-client", name=f"Client {client_count + 1}",
             server_instance_id="")

    button(process_buttons, "Start server", lambda: send("start-server")).grid(
        row=0, column=0, sticky="ew", padx=(0, 3))
    button(process_buttons, "Start client (solo if no server)", start_client).grid(
        row=0, column=1, sticky="ew", padx=(0, 3))
    button(process_buttons, "Stop selected", stop_selected).grid(
        row=0, column=2, sticky="ew", padx=(0, 3))
    button(process_buttons, "Restart selected",
           lambda: send_instance("restart-instance")).grid(
        row=0, column=3, sticky="ew")

    def watch_selected_agent():
        row = selected_process()
        if not row or row.get("role") != "client" or not str(
                row.get("launch_owner") or "").startswith("AI x "):
            action_status.configure(text="Select an agent test client to watch")
            return
        choice = next((key for key, item in host_state["choices"].items()
                       if item["pid"] == row["pid"]), None)
        if choice:
            select_host(choice)
            toggle_client_view(True)
            return
        action_status.configure(text="This client was launched before dashboard hosting. "
                                     "Restart it to use Client windows.")

    button(process_buttons, "Watch agent client", watch_selected_agent).grid(
        row=1, column=0, columnspan=2, sticky="ew", pady=(3, 0))

    launch_button = button(controls, "Launch latest stable MiMITA.exe",
                           lambda: send("build-or-launch"))
    launch_button.grid(row=0, column=0, sticky="ew", padx=(0, 3))
    button(controls, "Build", lambda: send("build")).grid(
        row=0, column=1, sticky="ew", padx=2)

    # Optional control-path smoke hook: invoke the same Tk button callback used
    # by a person, which makes dashboard launch wiring verifiable in a GUI run.
    if os.environ.pop("MIMITA_DEV_LOOP_GUI_TEST_ACTION", "") == "launch_latest":
        root.after(250, launch_button.invoke)

    options_button = button(controls, "More", lambda: show_options())
    options_button.grid(row=0, column=2, sticky="ew", padx=(3, 0))
    button(controls, "Restart GUI", restart_gui).grid(
        row=0, column=3, sticky="ew", padx=(3, 0))

    # Direct Vehicle Match launch presets. Each button selects the matching
    # launch mode and immediately sends the normal dashboard launch request;
    # the server-side preset config initializes AI/teams without commands.
    preset_controls = tk.Frame(content, bg=BLACK)
    preset_controls.grid(row=8, column=0, sticky="ew", pady=(3, 0))
    for column in range(3):
        preset_controls.grid_columnconfigure(column, weight=1)

    def launch_vehicle_preset(mode_id: str, label: str) -> None:
        action_status.configure(text=f"{label}: selecting preset and launching")
        send("set-launch-mode", launch_mode=mode_id)
        send("build-or-launch")

    for column, (mode_id, preset_label) in enumerate((
            ("83", "Vehicle Match 1v1"),
            ("84", "Vehicle Match 2v2"),
            ("85", "Vehicle Match 3v3"))):
        preset_button = button(
            preset_controls, preset_label,
            lambda selected=mode_id, text=preset_label:
            launch_vehicle_preset(selected, text))
        preset_button.grid(row=0, column=column, sticky="ew",
                           padx=(0 if column == 0 else 2,
                                 0 if column == 2 else 2))
        if os.environ.get("MIMITA_DEV_LOOP_GUI_TEST_ACTION") == f"launch_preset_{mode_id}":
            os.environ.pop("MIMITA_DEV_LOOP_GUI_TEST_ACTION", None)
            root.after(250, preset_button.invoke)
    options_menu = tk.Menu(root, tearoff=False, bg=BLACK, fg=RED,
                           activebackground=HOVER, activeforeground=WHITE,
                           bd=1, relief="raised", font=(family, _scaled_size(10)))
    theme_menu = tk.Menu(options_menu, tearoff=False, bg=BLACK, fg=RED,
                         activebackground=HOVER, activeforeground=WHITE)
    theme_selection = tk.StringVar(value=theme["id"])

    def select_theme():
        selected = theme_selection.get()
        if selected == theme["id"]:
            return
        state["theme"] = selected
        save_ui_state()
        restart_gui()

    for preset in themes:
        theme_menu.add_radiobutton(label=preset["name"], variable=theme_selection,
                                   value=preset["id"], command=select_theme)
    options_menu.add_cascade(label="Theme", menu=theme_menu)
    external_menu = tk.Menu(options_menu, tearoff=False, bg=BLACK, fg=RED,
                            activebackground=HOVER, activeforeground=WHITE)
    for display_label in display_choices.values():
        external_menu.add_radiobutton(label=display_label, variable=display_selection,
                                      value=display_label, command=lambda value=display_label:
                                      select_agent_display(value))
    options_menu.add_cascade(label="External watch display", menu=external_menu)
    behavior_menu = tk.Menu(options_menu, tearoff=False, bg=BLACK, fg=RED,
                            activebackground=HOVER, activeforeground=WHITE)
    allow_watcher_restart = tk.BooleanVar(value=allow_restart_while_game_running())

    def save_watcher_behavior():
        try:
            set_allow_restart_while_game_running(bool(allow_watcher_restart.get()))
            action_status.configure(text="Watcher behavior saved")
        except OSError as error:
            allow_watcher_restart.set(allow_restart_while_game_running())
            action_status.configure(text=f"Could not save watcher behavior: {error}")

    behavior_menu.add_checkbutton(
        label="Allow restarting dev loop watcher if game running",
        variable=allow_watcher_restart, command=save_watcher_behavior)

    def restart_watcher_from_dashboard():
        action_status.configure(text="Restarting watcher…")

        def worker():
            try:
                result = _run_restart_watcher_command()
                message = (result.stdout or result.stderr).strip() or f"Exit {result.returncode}"
            except (OSError, subprocess.SubprocessError) as error:
                message = f"Watcher restart failed: {error}"
            try:
                root.after(0, lambda: action_status.configure(text=message))
            except tk.TclError:
                pass

        threading.Thread(target=worker, daemon=True).start()

    options_menu.add_cascade(label="Behavior", menu=behavior_menu)
    _add_restart_watcher_menu_item(options_menu, restart_watcher_from_dashboard)
    options_menu.add_command(label="Toggle game visibility", command=lambda: send("toggle-visibility"))
    options_menu.add_command(label="Toggle auto-restart", command=lambda: send("toggle-auto-restart"))
    options_menu.add_separator()
    def show_mode_picker() -> None:
        modes = state["launch_modes"] or _configured_launch_modes()
        active_mode = str(state["active_mode"] or "")
        popup = tk.Toplevel(root)
        popup.title("Select launch mode")
        popup.configure(bg=BLACK)
        popup.transient(root)
        popup.resizable(True, True)
        popup.minsize(300, 280)
        popup.geometry("340x390")
        popup.grid_columnconfigure(0, weight=1)
        popup.grid_rowconfigure(1, weight=1)

        label(popup, "SELECT LAUNCH MODE", size=10, bold=True).grid(
            row=0, column=0, sticky="ew", padx=8, pady=(8, 4))
        list_frame = tk.Frame(popup, bg=BLACK)
        list_frame.grid(row=1, column=0, sticky="nsew", padx=8, pady=4)
        list_frame.grid_rowconfigure(0, weight=1)
        list_frame.grid_columnconfigure(0, weight=1)
        mode_list = tk.Listbox(
            list_frame, bg=BLACK, fg=RED, selectbackground=HOVER,
            selectforeground=WHITE, activestyle="none", selectmode="browse",
            exportselection=False, relief="flat", bd=0, highlightthickness=1,
            highlightbackground=BORDER, highlightcolor=ACCENT,
            font=(family, _scaled_size(10)), height=14)
        scrollbar = make_scrollbar(
            list_frame, orient="vertical", command=mode_list.yview,
            bg=BLACK, troughcolor=BLACK, activebackground=RED,
            highlightbackground=BORDER, bd=1)
        mode_list.configure(yscrollcommand=scrollbar.set)
        mode_list.grid(row=0, column=0, sticky="nsew")
        scrollbar.grid(row=0, column=1, sticky="ns")

        selected_index = None
        for index, item in enumerate(modes):
            mode_id = str(item.get("id", ""))
            name = str(item.get("name", "unnamed"))
            marker = "✓" if mode_id == active_mode else " "
            mode_list.insert("end", f"{marker}  {mode_id}  x  {name}")
            if mode_id == active_mode:
                selected_index = index
        if selected_index is not None:
            mode_list.selection_set(selected_index)
            mode_list.activate(selected_index)
            mode_list.see(selected_index)
        if not modes:
            mode_list.insert("end", "No launch modes available")
            mode_list.configure(state="disabled")

        actions = tk.Frame(popup, bg=BLACK)
        actions.grid(row=2, column=0, sticky="ew", padx=8, pady=(4, 8))
        actions.grid_columnconfigure(0, weight=1)
        actions.grid_columnconfigure(1, weight=1)

        def select_mode() -> None:
            selection = mode_list.curselection()
            if not selection or not modes:
                action_status.configure(text="Select a configured launch mode")
                return
            mode_id = str(modes[int(selection[0])].get("id", ""))
            send("set-launch-mode", launch_mode=mode_id)
            popup.destroy()

        button(actions, "Select mode", select_mode).grid(
            row=0, column=0, sticky="ew", padx=(0, 3))
        button(actions, "Cancel", popup.destroy).grid(
            row=0, column=1, sticky="ew", padx=(3, 0))
        mode_list.bind("<Double-Button-1>", lambda _event: select_mode())
        popup.bind("<Return>", lambda _event: select_mode())
        popup.bind("<Escape>", lambda _event: popup.destroy())
        popup.protocol("WM_DELETE_WINDOW", popup.destroy)
        popup.update_idletasks()
        x = root.winfo_rootx() + max(0, (root.winfo_width() - popup.winfo_width()) // 2)
        y = root.winfo_rooty() + max(0, (root.winfo_height() - popup.winfo_height()) // 2)
        popup.geometry(f"+{x}+{y}")
        popup.grab_set()
        mode_list.focus_set()

    options_menu.add_command(label="Launch mode…", command=show_mode_picker)
    options_menu.add_separator()

    def toggle_freeze():
        state["frozen"] = not state["frozen"]
        options_menu.entryconfigure(pause_menu_index, label="Resume dashboard view" if state["frozen"]
                                    else "Pause dashboard view")
        action_status.configure(text=("Dashboard paused; game and daemon continue"
                                      if state["frozen"] else "Dashboard view resumed"))
        if not state["frozen"]:
            refresh()

    pause_menu_index = options_menu.index("end") + 1
    options_menu.add_command(label="Pause dashboard view", command=toggle_freeze)
    options_menu.add_separator()
    options_menu.add_command(label="Stop daemon", command=lambda: send("stop"))

    def show_options():
        options_menu.tk_popup(options_button.winfo_rootx(),
                              options_button.winfo_rooty() + options_button.winfo_height())

    def copy_build_identity(event, artifact, digest):
        text = f"{artifact}  SHA-256 {digest}"
        root.clipboard_clear()
        root.clipboard_append(text)
        action_status.configure(text="Build identity copied")
        return "break"

    for value in (running_value, latest_value):
        value.configure(cursor="hand2")

    def reflow(_event=None):
        state["reflow_after_id"] = None
        if state["closing"]:
            return
        started = time.perf_counter()
        try:
            width, height = root.winfo_width(), root.winfo_height()
            size = (width, height)
            if size == state["last_reflow_size"]:
                return
            state["last_reflow_size"] = size
            wide = width >= 760
            expanded = width >= 620 or height >= 650
            layout_changed = (wide, expanded) != (
                state["wide"], not state["compact"])
            state["wide"], state["compact"] = wide, not expanded
            card_wrap = max(240, (width - 36) // (2 if wide else 1) - 16)
            if card_wrap != state["last_reflow_wrap"]:
                for _card, value, detail in (
                        (running_card, running_value, running_detail),
                        (latest_card, latest_value, latest_detail),
                        (activity_card, phase_value, phase_detail),
                        (runtime_card, runtime_value, runtime_detail),
                        (scenario_card, scenario_value, scenario_detail)):
                    value.configure(wraplength=card_wrap)
                    detail.configure(wraplength=card_wrap)
                state["last_reflow_wrap"] = card_wrap
            subtitle.configure(wraplength=max(240, width - 30))
            action_status.configure(wraplength=max(240, width - 30))
            if not layout_changed:
                return
            for card in (running_card, latest_card, activity_card,
                         runtime_card, scenario_card):
                card.grid_forget()
            if wide:
                running_card.grid(row=0, column=0, sticky="ew", padx=(0, 3), pady=(0, 3))
                latest_card.grid(row=0, column=1, sticky="ew", padx=(3, 0), pady=(0, 3))
                activity_card.grid(row=1, column=0, sticky="ew", padx=(0, 3), pady=(0, 3))
                runtime_card.grid(row=1, column=1, sticky="ew", padx=(3, 0), pady=(0, 3))
            else:
                running_card.grid(row=0, column=0, sticky="ew", pady=(0, 3))
                latest_card.grid(row=1, column=0, sticky="ew", pady=(0, 3))
                activity_card.grid(row=2, column=0, sticky="ew", pady=(0, 3))
                runtime_card.grid(row=3, column=0, sticky="ew", pady=(0, 3))
            if expanded:
                scenario_card.grid(row=2 if wide else 4, column=0,
                                   columnspan=2 if wide else 1, sticky="ew")
            for detail in (running_detail, latest_detail):
                detail.configure(text=detail.full_text if expanded else detail.short_text)
            if state["after_id"] is not None:
                try:
                    root.after_cancel(state["after_id"])
                except tk.TclError:
                    pass
                state["after_id"] = None
            if state["refresh_after_id"] is None:
                state["refresh_after_id"] = root.after_idle(refresh)
        except tk.TclError as error:
            log_dashboard_event("dashboard.reflow.failed", {"error": str(error)[:200]},
                                cooldown_key="last_reflow_error_log")
        finally:
            elapsed_ms = round((time.perf_counter() - started) * 1000.0, 1)
            if elapsed_ms >= 50.0:
                log_dashboard_event("dashboard.reflow.slow",
                                    {"duration_ms": elapsed_ms, "size": state["last_reflow_size"]},
                                    cooldown_key="last_reflow_slow_log")

    def schedule_reflow(event=None):
        if state["closing"] or (event is not None and event.widget is not root):
            return
        if (event is not None and
                (int(event.width), int(event.height)) == state["last_reflow_size"]):
            return
        pending = state["reflow_after_id"]
        if pending is not None:
            try:
                root.after_cancel(pending)
            except tk.TclError:
                pass
        state["reflow_after_id"] = root.after(50, reflow)

    def queue_process_scan_result(processes=None, error=""):
        state["process_scan_queue"].put((processes, error))

    def request_process_scan(force=False):
        now = time.monotonic()
        if state["process_scan_in_flight"]:
            if force:
                state["process_scan_force_pending"] = True
            return
        cadence = _dashboard_refresh_cadence(policy, dashboard_work_active())
        if not force and now - state["process_scan_last_started"] < cadence[
                "process_scan_seconds"]:
            return
        state["process_scan_in_flight"] = True
        state["process_scan_last_started"] = now

        def scan():
            try:
                if process_provider is not None:
                    processes = process_provider()
                else:
                    processes = [dict(row) for row in
                                 (state.get("latest_model", {}).get("instances") or [])
                                 if row.get("pid") and row.get("state") not in
                                 ("offline", "stopped", "failed")]
                queue_process_scan_result(processes=processes or [])
            except Exception as error:
                queue_process_scan_result(error=str(error))

        threading.Thread(target=scan, name="mimita-process-scan", daemon=True).start()

    def apply_process_scan_result():
        try:
            processes, error = state["process_scan_queue"].get_nowait()
        except queue.Empty:
            return
        state["process_scan_in_flight"] = False
        if state.pop("process_scan_force_pending", False):
            state["process_scan_last_started"] = 0.0
        if error:
            state["process_scan_error"] = error
            return
        state["process_scan_error"] = ""
        state["processes"] = processes if isinstance(processes, list) else []
        state["process_scan_last_success"] = _utc_now_iso()
        state["process_scan_last_success_monotonic"] = time.monotonic()

    def manual_process_refresh():
        process_summary.configure(text="Scanning running MiMITA processes…")
        action_status.configure(text="Refreshing process list…")
        request_process_scan(force=True)

    def live_process_rows(model):
        def command_option(command_line: str, name: str) -> str:
            pattern = (rf"(?:^|\s)--{re.escape(name)}(?:=|\s+)"
                       rf"(?:\"([^\"]*)\"|'([^']*)'|([^\s]+))")
            matches = re.findall(pattern, command_line)
            return next((value for value in matches[-1] if value), "") if matches else ""

        managed_by_pid = {}
        for checkout in model.get("checkouts", []) or []:
            checkout_state = checkout.get("state") or {}
            try:
                update_time = datetime.fromisoformat(
                    str(checkout_state.get("updated_at") or "").replace("Z", "+00:00"))
                checkout_stale = (datetime.now(timezone.utc) - update_time).total_seconds() > 6
            except (TypeError, ValueError):
                checkout_stale = True
            for instance in (checkout.get("state") or {}).get("instances", []) or []:
                try:
                    pid = int(instance.get("pid", 0) or 0)
                except (TypeError, ValueError):
                    pid = 0
                if pid and instance.get("state") not in ("offline", "stopped", "failed"):
                    managed_by_pid[pid] = dict(
                        instance, checkout_id=checkout.get("checkout_id"),
                        checkout_name=checkout.get("name"),
                        checkout_run_id=(checkout_state.get("run_id") or
                                         checkout_state.get("active_run_id")),
                        checkout_mode_name=(checkout_state.get("launch_mode_name") or
                                            checkout_state.get("mode_name") or ""),
                        checkout_available=checkout.get("available", False),
                        checkout_stale=checkout_stale)

        rows = []
        for process in state.get("processes", []):
            try:
                pid = int(process.get("pid", 0) or 0)
            except (TypeError, ValueError):
                pid = 0
            if pid <= 0:
                continue
            command_line = str(process.get("command_line") or "")
            command_flags = {
                token.strip("\"'").casefold()
                for token in command_line.split()
            }
            instance = managed_by_pid.get(pid)
            role = str(instance.get("role") or "unknown") if instance else (
                process.get("role") or
                ("server" if "--server" in command_flags else
                 "client" if command_flags.intersection({"--connect", "--room"}) else
                 "unverified"))
            started = str(process.get("process_started_utc") or "")
            row = dict(instance or {})
            if instance and (not instance.get("checkout_available", False)
                             or instance.get("checkout_stale", False)):
                row["state"] = "stale x daemon status unavailable"
            row.update({
                "host_identity_verified": (same_process_identity(process, instance) if instance
                                           else process.get("agent_identity_verified") is True),
                "source": "managed" if instance else "external",
                "process_key": f"{pid}:{started}",
                "pid": pid,
                "role": role,
                "state": str((instance or {}).get("state") or "running"),
                "executable": str(process.get("executable") or
                                   (instance or {}).get("executable") or ""),
                "command_line": command_line,
                "process_started_utc": started,
                "launch_owner": process.get("launch_owner") or row.get("launch_owner") or "",
                "window_placement": process.get("window_placement") or
                                    row.get("window_placement") or {},
                "presentation_policy": process.get("presentation_policy") or
                                       row.get("presentation_policy") or "",
                "journal_path": process.get("journal_path") or row.get("journal_path") or "",
                "run_id": (process.get("run_id") or row.get("run_id") or
                           row.get("checkout_run_id") or ""),
                "mode": (process.get("mode") or row.get("mode") or
                         command_option(command_line, "gamemode") or
                         command_option(command_line, "mode")),
                "mode_name": (process.get("mode_name") or row.get("mode_name") or
                              row.get("checkout_mode_name") or ""),
                "map": (process.get("map") or row.get("map") or
                        command_option(command_line, "map")),
                "launch_reason": (process.get("launch_reason") or
                                  row.get("launch_reason") or ""),
                "startup_command": command_option(command_line, "startup-command"),
            })
            row["purpose"] = (process.get("purpose") or row.get("purpose") or
                              row.get("label") or "")
            try:
                relative = Path(row["executable"]).resolve().relative_to(
                    Path(__file__).resolve().parents[2])
                if len(relative.parts) > 2 and relative.parts[:2] == (".dev", "agent-lanes"):
                    row["checkout_id"] = relative.parts[2]
            except (OSError, ValueError):
                pass
            if not instance:
                row["instance_id"] = process.get("instance_id") or f"external-{pid}"
                row["label"] = (f"agent test {role}" if process.get("run_id")
                                else f"external {role}")
            purpose_parts = []
            if row.get("purpose") and row["purpose"] != row.get("label"):
                purpose_parts.append(str(row["purpose"]))
            mode_purpose = row.get("mode_name") or row.get("mode")
            if mode_purpose:
                purpose_parts.append(f"mode={mode_purpose}")
            if (row.get("mode") and row.get("mode_name") and
                    str(row["mode"]) != str(row["mode_name"])):
                purpose_parts.append(f"mode_id={row['mode']}")
            if row.get("map"):
                purpose_parts.append(f"map={row['map']}")
            if row.get("startup_command"):
                purpose_parts.append(f"startup={row['startup_command']}")
            if not purpose_parts and row.get("label"):
                purpose_parts.append(str(row["label"]))
            if row.get("launch_reason"):
                purpose_parts.insert(0, f"reason={row['launch_reason']}")
            elif not instance and not process.get("run_id"):
                purpose_parts.append("launch reason unknown; external to active run")
            row["purpose_display"] = " x ".join(purpose_parts) or "purpose not recorded"
            rows.append(row)
        return sorted(rows, key=lambda row: (
            row.get("role") != "server", row.get("source") != "managed", row.get("pid", 0)))

    def render_process_rows(model):
        rows = live_process_rows(model)
        state["rendered_processes"] = rows
        update_host_choices(rows)
        count = len(rows)
        daemon_count = model.get("daemon_count")
        if daemon_count is None:
            daemon_summary = "main dev-loop daemon count unknown"
        else:
            daemon_pids = model.get("daemon_pids") or []
            pid_text = ",".join(str(pid) for pid in daemon_pids) or "none"
            duplicate = " x DUPLICATE DAEMONS" if int(daemon_count) > 1 else ""
            daemon_summary = (
                f"main dev-loop daemons: {int(daemon_count)} (expected 1; PID {pid_text})"
                f"{duplicate}")
        daemon_error = str(model.get("daemon_inventory_error") or "")
        if daemon_error:
            daemon_summary += f" x daemon scan: {daemon_error[:100]}"
        if state.get("process_scan_error"):
            summary = (f"{daemon_summary} x PROCESS SCAN FAILED x showing stale list x "
                       f"{state['process_scan_error'][:100]}")
        else:
            servers = sum(1 for row in rows if row.get("role") == "server")
            clients = sum(1 for row in rows if row.get("role") == "client")
            unverified = count - servers - clients
            summary = (f"{daemon_summary} x {count} live x {servers} server(s) x "
                       f"{clients} client(s) x {unverified} unverified")
            if state.get("process_scan_in_flight"):
                summary += " x scan in progress"
        if process_summary.cget("text") != summary:
            process_summary.configure(text=summary)

        current_keys = {row["process_key"] for row in rows}
        for key in list(state["process_rows"]):
            if key in current_keys:
                continue
            widget = state["process_rows"].pop(key)["widget"]
            widget.destroy()
            if state.get("selected_process_key") == key:
                state["selected_process_key"] = ""

        for index, row in enumerate(rows):
            key = row["process_key"]
            row_state = state["process_rows"].get(key)
            started = str(row.get("process_started_utc") or "")
            started_text = "start time unknown"
            if started:
                try:
                    parsed_started = datetime.fromisoformat(
                        started.replace("Z", "+00:00"))
                    if parsed_started.tzinfo is None:
                        parsed_started = parsed_started.replace(tzinfo=timezone.utc)
                    started_text = parsed_started.astimezone(timezone.utc).strftime(
                        "started=%Y-%m-%d %H:%M:%S UTC")
                except ValueError:
                    started_text = f"started={started}"
            uptime = row.get("uptime_seconds")
            uptime_text = (f"up={int(uptime) // 60:02d}:{int(uptime) % 60:02d}"
                           if uptime is not None else "")
            snapshot_age = row.get("snapshot_age_ms")
            snapshot_text = (f"snap={snapshot_age / 1000.0:.1f}s"
                             if snapshot_age is not None else "")
            target = (row.get("connected_to") or row.get("server_instance_id") or
                      row.get("connection_target") or "")
            shown_state = ("stale x scan failed" if state.get("process_scan_error")
                           else str(row.get("state") or "running"))
            identity = [str(row.get("checkout_id") or "main"),
                        str(row.get("instance_id") or "MiMITA"),
                        str(row.get("role") or "unknown"), shown_state,
                        f"pid={row['pid']}"]
            runtime_details = [started_text]
            runtime_details.append(f"started by={row.get('launch_owner') or 'unknown'}")
            placement = row.get("window_placement") or {}
            if placement:
                runtime_details.append("window=" + str(placement.get("display") or
                                                       placement.get("reason") or
                                                       placement.get("result")))
            if row.get("run_id"):
                runtime_details.append(f"run={row['run_id']}")
            runtime_details.extend(value for value in (uptime_text, snapshot_text) if value)
            if target:
                runtime_details.append(f"-> {target}")
            text = ("  ".join(identity) + "\n  " + " x ".join(runtime_details) +
                    f"\nPurpose: {row.get('purpose_display') or 'purpose not recorded'}")
            wraplength = max(360, process_canvas.winfo_width() - 48)
            if row_state is None:
                variable = tk.BooleanVar(value=False)
                widget = tk.Checkbutton(
                    process_rows_frame, text=text, variable=variable, anchor="w",
                    bg=BLACK, fg=RED, activebackground=HOVER, activeforeground=RED,
                    selectcolor=BLACK, disabledforeground=DISABLED, relief="flat",
                    bd=0, highlightthickness=2, highlightbackground=BORDER,
                    highlightcolor=BORDER, font=(family, _scaled_size(11)),
                    wraplength=wraplength, justify="left",
                    command=lambda process_key=key:
                    state.__setitem__("selected_process_key", process_key))
                pointer_feedback(widget)
                row_state = {"variable": variable, "widget": widget,
                             "text": text, "row": None}
                state["process_rows"][key] = row_state
            else:
                widget = row_state["widget"]
                if widget.cget("wraplength") != wraplength:
                    widget.configure(wraplength=wraplength)
                if row_state.get("text") != text:
                    widget.configure(text=text)
                    row_state["text"] = text
            if row_state.get("row") != index:
                widget.grid(row=index, column=0, sticky="ew")
                row_state["row"] = index
        process_rows_frame.grid_columnconfigure(0, weight=1)
        if not rows:
            if state.get("process_scan_error"):
                empty_text = "Process scan unavailable"
            elif state.get("process_scan_in_flight"):
                empty_text = "Scanning running MiMITA processes…"
            else:
                empty_text = "0 running MiMITA processes found"
            if not state.get("process_empty_label"):
                state["process_empty_label"] = label(process_rows_frame, empty_text, size=10)
            else:
                if state["process_empty_label"].cget("text") != empty_text:
                    state["process_empty_label"].configure(text=empty_text)
            if not state.get("process_empty_visible"):
                state["process_empty_label"].grid(row=0, column=0, sticky="w")
                state["process_empty_visible"] = True
        elif state.get("process_empty_label"):
            if state.get("process_empty_visible"):
                state["process_empty_label"].grid_forget()
                state["process_empty_visible"] = False

    def update_build_overview(model, snapshot):
        progress = snapshot.get("progress") or {}
        build = model.get("game_build") or {}
        active, health = _game_build_activity(
            progress.get("status"), build.get("status"),
            progress.get("progress_age_s"), model.get("active_build_generation"))
        title = str(snapshot.get("job_title") or "")
        published = progress.get("published_generation")
        generation = progress.get("generation") or build.get("generation")
        if active:
            status, color = "BUILDING", YELLOW
        elif "FAILED" in title:
            status, color = "FAILED", RED
        elif title.startswith("PUBLISHED"):
            status, color = "PUBLISHED", GREEN
        else:
            status, color = ("INCOMPLETE" if health == "STALE" else "IDLE"), MUTED
        overview_status.configure(
            text=f"Published G{published if published is not None else '—'}"
                 f"    |    {status} G{generation if generation is not None else '—'}",
            fg=color)
        phase = str(progress.get("phase") or "unknown").replace("_", " ").upper()
        age = progress.get("progress_age_s")
        elapsed = _observed_build_seconds(progress.get("elapsed_s"), age, active)
        phase_elapsed = _observed_build_seconds(
            progress.get("phase_elapsed_ms"), age, active, 1000.0)
        elapsed_text = _format_duration(elapsed) if elapsed is not None else "unknown"
        phase_text = (_format_duration(phase_elapsed)
                      if phase_elapsed is not None else "unknown")
        overview_text = f"Elapsed {elapsed_text}    |    Phase {phase} ({phase_text})"
        if phase == "COMPILE" or status == "PUBLISHED":
            overview_text += "\n" + _compile_overview_text(progress)
        overview_phase.configure(text=overview_text)
        ratio = snapshot.get("ratio")
        if status == "PUBLISHED":
            ratio = 1.0
        elif not active:
            ratio = None
        overview_draw_state.update(ratio=ratio, color=color, active=active)
        draw_overview_bar()
        if active and ratio is None and overview_animation[0] is None:
            overview_animation[0] = root.after(100, animate_overview)

        load = _dashboard_compile_load(progress, model)
        count = load["active"] if load["active"] is not None else "?"
        capacity = load["capacity"] if load["capacity"] is not None else "—"
        resource = progress.get("resource") or {}
        host_summary.configure(
            text=f"Active C++ jobs {count} / {load['maximum']}    |    "
                 f"Admitted capacity {capacity}")
        def percent_text(value):
            return f"{value:.0f}%" if isinstance(value, (int, float)) else "unavailable"
        host_usage.configure(
            text=f"Host CPU usage {percent_text(resource.get('cpu_percent'))}    |    "
                 f"RAM usage {percent_text(resource.get('ram_percent'))}",
            fg=YELLOW if resource.get("over_limit") else WHITE)
        processes = resource.get("top_processes") or {}
        rows = []
        for kind, field in (("CPU", "cpu_percent"), ("RAM", "ram_mb")):
            entries = processes.get(kind.lower()) or []
            values = []
            for entry in entries:
                value = entry.get(field)
                unit = "%" if kind == "CPU" else " MB"
                values.append(f"{entry.get('name')} (PID {entry.get('pid')}) {value:.1f}{unit}")
            rows.append(f"Top {kind}: " + (values[0] if values else "unavailable / warming up"))
            rows.extend("    " + value for value in values[1:])
        host_processes.configure(text="\n".join(rows))

    def update_game_queue_panel(model: dict) -> None:
        events = recent_events(100)
        attempts = {}
        status_rank = {"attempting": 0, "acknowledged": 1, "accepted": 2,
                       "in_progress": 2, "completed": 3, "failed": 3,
                       "rejected": 3, "unknown": 3, "unavailable": 3, "retrying": 3}
        for event in events:
            key = (event.get("request_id"), event.get("attempt"))
            if key not in attempts:
                attempts[key] = {}
            previous = attempts[key]
            if status_rank.get(event.get("status"), 0) >= status_rank.get(previous.get("status"), 0):
                previous.update(event)
        lines = []
        now = datetime.now(timezone.utc)
        for event in reversed(list(attempts.values())):
            stamp = str(event.get("attempt_utc") or "")
            elapsed = event.get("elapsed_s")
            if elapsed is None:
                try:
                    start = datetime.fromisoformat(stamp.replace("Z", "+00:00"))
                    end = now if event.get("status") == "attempting" else datetime.fromisoformat(
                        str(event.get("utc") or "").replace("Z", "+00:00"))
                    elapsed = max(0, (end - start).total_seconds())
                except (ValueError, TypeError):
                    pass
            duration = f"{elapsed:.1f}s" if elapsed is not None else "unknown"
            lines.append(f"{event.get('action', '')}  attempt {event.get('attempt', '?')}  {stamp}  ({duration})")
            lines.append(f"  {event.get('status', '')} | {event.get('reason', '')}")
            lines.append(f"  {event.get('request_id', '')}")
        set_text_content(request_history_rows, "\n".join(lines) or "No build requests recorded.", "request_history_text")
        snapshot = model.get("_game_queue_snapshot") or {}
        update_build_overview(model, snapshot)
        # Keep the Crash details control bound to the newest persisted exit
        # report even when the visible queue panel itself did not re-render.
        crash_display_state["report"] = (
            (snapshot.get("progress") or {}).get("last_game_client_exit") or {})
        width = max(1, game_queue_bar.winfo_width())
        height = max(18, game_queue_bar.winfo_height())
        render_key = _dashboard_queue_panel_render_key(snapshot, width, height)
        if render_key == state.get("game_queue_render_key"):
            return
        state["game_queue_render_key"] = render_key
        game_headline = str(snapshot.get("headline") or "Game DLL: checking…")
        game_detail = str(snapshot.get("detail") or "Reading root dev-loop game-build state")
        progress = snapshot.get("progress") or {}
        game_build_value.configure(text=game_headline)
        game_build_detail.configure(text=game_detail)
        summary = str(snapshot.get("summary") or "Checking build queue…")
        job_title = str(snapshot.get("job_title") or "Queue detail")
        stamp = str(snapshot.get("stamp") or "")
        ratio = snapshot.get("ratio")
        timer = str(snapshot.get("timer") or "DLL build timer unavailable")
        timer_color = (RED if "FAILED" in job_title else
                       (YELLOW if "BUILDING" in job_title else GREEN))
        game_queue_timer.configure(text=timer, fg=timer_color)
        game_queue_summary.configure(text=summary)
        job_color = RED if ("FAILED" in job_title or "NO PROGRESS" in job_title) else (
            YELLOW if "SLOW" in job_title else (GREEN if "IDLE" in job_title else WHITE))
        if job_title.startswith("PUBLISHED"):
            job_color = GREEN
        game_queue_title.configure(text=job_title, fg=job_color)
        game_queue_time.configure(text=stamp)
        exit_report = progress.get("last_game_client_exit") or {}
        if exit_report:
            last_event = exit_report.get("last_event") or {}
            event_name = (last_event.get("event")
                          if isinstance(last_event, dict) else "")
            exit_code = exit_report.get("exit_code")
            code_text = (f"{exit_code}/{exit_report.get('exit_code_hex') or '?'}"
                         if exit_code is not None else "unavailable")
            exit_text = (
                "LAST GAME CLIENT EXIT x "
                f"{exit_report.get('instance_id') or 'client'} "
                f"PID {exit_report.get('pid') or '?'} x "
                f"{exit_report.get('classification') or 'cause unknown'} x "
                f"exit {code_text} x {crash_summary(exit_report)}")
            exit_color = (RED if exit_report.get("exit_kind") != "normal_exit"
                          else YELLOW)
        else:
            exit_text = "LAST GAME CLIENT EXIT x no client exit report yet"
            exit_color = MUTED
        game_queue_exit.configure(text=exit_text, fg=exit_color)

        game_queue_bar.delete("all")
        game_queue_bar.create_rectangle(1, 1, width - 1, height - 1,
                                        fill=PANEL, outline=RED)
        if ratio is not None:
            progress_fill = "#008000" if ratio >= 1.0 else RED
            game_queue_bar.create_rectangle(2, 2, max(2, int((width - 2) * ratio)),
                                            height - 2, fill=progress_fill, outline="")
        status_lines = [line for line in stamp.splitlines() if line.strip()]
        if len(status_lines) >= 2:
            game_queue_bar.create_text(
                width // 2, height * 0.32, text=status_lines[-2],
                fill=WHITE, font=(family, _scaled_size(8), "bold"),
                width=max(1, width - 12), justify="center")
            game_queue_bar.create_text(
                width // 2, height * 0.70, text=status_lines[-1],
                fill=WHITE, font=(family, _scaled_size(8), "bold"),
                width=max(1, width - 12), justify="center")
        elif status_lines:
            game_queue_bar.create_text(width // 2, height // 2, text=status_lines[-1],
                                       fill=WHITE, font=(family, _scaled_size(8), "bold"),
                                       width=max(1, width - 12), justify="center")

        lines = []
        attempt = str(progress.get("build_attempt_id") or
                      progress.get("attempt_id") or "")
        if attempt:
            lines.append(f"attempt {attempt}")
        request_id = str(progress.get("request_id") or
                         ", ".join(progress.get("request_ids") or []) or "")
        if request_id:
            lines.append(
                f"request {request_id} x status "
                f"{progress.get('request_status') or 'unknown'} x result "
                f"{progress.get('request_result') or 'unknown'}")
        if progress.get("timer_display"):
            lines.append(str(progress.get("timer_display")))
        last_completed = progress.get("last_completed_entry") or {}
        if isinstance(last_completed, dict) and last_completed.get("path"):
            lines.append(
                f"last completed file {last_completed.get('path')} x duration "
                f"{last_completed.get('duration_ms')} ms x age "
                f"{progress.get('last_completion_age_s')}s")
        else:
            lines.append("last completed file unknown / none reported")
        lines.append(
            f"worker heartbeat age {progress.get('heartbeat_age_s')}s x "
            f"snapshot age {progress.get('progress_age_s')}s"
            + (" x SNAPSHOT STALE" if progress.get("snapshot_stale") else ""))
        lines.append(
            f"reported in-flight sources {progress.get('reported_in_flight_count', 0)}")
        source_generation = progress.get("source_generation")
        if source_generation is not None:
            lines.append(f"source generation {source_generation}")
        health = str(progress.get("build_health") or "UNKNOWN")
        age_value = progress.get("progress_age_s")
        age_text = (f"{float(age_value):.0f}s"
                    if isinstance(age_value, (int, float)) else "unknown")
        lines.append(f"live health {health}  x  progress age {age_text}")
        if progress.get("published_generation") is not None:
            lines.append(f"published generation {progress.get('published_generation')}")
        activation = progress.get("latest_live_activation")
        if isinstance(activation, dict) and activation.get("generation") is not None:
            lines.append(
                f"LATEST LIVE ACTIVATION: G{activation.get('generation')} x "
                f"{activation.get('time_utc') or 'time unknown'} x "
                f"{activation.get('dll') or 'DLL path unknown'}")
            if activation.get("generation") != progress.get("published_generation"):
                lines.append("  published generation is newer; runtime activation is not proven yet")
        elif isinstance(activation, dict) and activation.get("scan_pending"):
            lines.append("LATEST LIVE ACTIVATION: scanning recent server journal history…")
        else:
            lines.append("LATEST LIVE ACTIVATION: no activation event found in the current server journal")
        revision = str(progress.get("revision") or "")
        if revision:
            lines.append(f"source revision {revision}")
        if progress.get("build_mode"):
            lines.append(f"build mode {progress['build_mode']}")
        if progress.get("started_utc"):
            lines.append(f"attempt started {progress['started_utc']}")
        active_sources = progress.get("active_sources")
        if isinstance(active_sources, list) and active_sources:
            lines.append("currently compiling:")
            active_started = progress.get("active_source_started") or {}
            for path in active_sources[:4]:
                started = active_started.get(path, {}) if isinstance(active_started, dict) else {}
                destination = str(started.get("object_path") or "object destination unknown")
                lines.append(f"  {path} -> {destination}  queued "
                             f"{float(started.get('queue_wait_ms') or 0):.0f} ms")

        notes = progress.get("notes") if isinstance(progress.get("notes"), list) else []
        if notes:
            lines.append("CHANGES:")
            for note in notes:
                if isinstance(note, dict):
                    lines.append("  " + str(note.get("changes") or "(empty note)"))
                    if note.get("files"):
                        lines.append("    files: " + ", ".join(map(str, note["files"])))
        elif progress.get("status") in ("preparing", "running"):
            lines.append("CHANGES: no agent note attached; run python devscripts/build-note.py --changes \"...\"")
        pending_notes = progress.get("pending_notes")
        if isinstance(pending_notes, list) and pending_notes:
            lines.append("NEXT BUILD NOTES:")
            lines.extend("  " + str(note.get("changes", "")) for note in pending_notes
                         if isinstance(note, dict))

        paths = progress.get("changed_paths")
        if isinstance(paths, list) and paths:
            lines.append("changed inputs: " + ", ".join(map(str, paths[:12])))

        timeline = progress.get("timeline")
        if isinstance(timeline, list) and timeline:
            phase_durations = [item for item in timeline
                               if isinstance(item, dict) and item.get("state") == "completed"]
            if phase_durations:
                lines.append("phase timeline:")
                lines.extend(
                    f"  {item.get('stage')}: {float(item.get('duration_ms') or 0):.0f} ms"
                    for item in phase_durations[-6:])

        recent = progress.get("file_events")
        if isinstance(recent, list) and recent:
            lines.append("LATEST SOURCE RESULTS:")
            for item in recent[-10:]:
                if not isinstance(item, dict):
                    continue
                result = {"compiled": "CXX", "skipped": "SKIP", "failed": "FAIL"}.get(
                    str(item.get("status")), str(item.get("status", "?")).upper())
                detail = (f"{float(item.get('compile_ms') or 0):.0f} ms compiler time"
                          if result == "CXX" else
                          f"{float(item.get('dependency_check_ms') or 0):.1f} ms for this TU dep check")
                queue_wait = float(item.get("queue_wait_ms") or 0)
                if queue_wait:
                    detail += f"  x  {queue_wait:.0f} ms queued"
                destination = str(item.get("object_path") or "object destination unknown")
                lines.append(f"  {result}  {item.get('path', '')} -> "
                             f"{destination}  x  {detail}")

        phase = str(progress.get("phase") or "")
        phase_elapsed = float(progress.get("phase_elapsed_ms") or 0) / 1000.0
        elapsed = progress.get("elapsed_s")
        subphase = str(progress.get("subphase") or "")
        if subphase:
            subphase_elapsed = float(progress.get("subphase_elapsed_ms") or 0) / 1000.0
            lines.append(f"active substep: {subphase} x {subphase_elapsed:.2f}s")
        if phase == "no_op" or progress.get("no_op"):
            lines.append(f"NO-OP: reusing published generation "
                         f"{progress.get('generation') or '?'}; no identity, compile, link, or publish")
        elif phase == "changed_source_preflight":
            candidates = int(progress.get("preflight_candidates") or 0)
            lines.append(f"changed-source compile preflight in progress: "
                         f"{phase_elapsed:.3f}s x {candidates} source(s)")
        elif phase == "object_cache_scan":
            scanned = int(progress.get("scan_scanned") or 0)
            total = int(progress.get("total") or 0)
            stale = int(progress.get("stale_count") or 0)
            lines.append(f"object/dependency scan in progress: {phase_elapsed:.3f}s x "
                         f"{scanned}/{total} checked x {stale} stale")
        elif isinstance(progress.get("object_scan_s"), (int, float)):
            lines.append(f"object/dependency scan: {float(progress['object_scan_s']):.3f}s")
        for key, phase_name, label_text in (
                ("compile_s", "compile", "compile wall time"),
                ("link_s", "link", "link"),
                ("publish_s", "publish", "publish")):
            value = progress.get(key)
            if phase == phase_name:
                lines.append(f"{label_text} in progress: {phase_elapsed:.3f}s")
            elif isinstance(value, (int, float)) and float(value) > 0:
                lines.append(f"{label_text}: {float(value):.3f}s")
        if isinstance(elapsed, (int, float)):
            total_text = "whole attempt" if progress.get("status") != "running" else "attempt elapsed"
            lines.append(f"{total_text}: {float(elapsed):.3f}s")
        if isinstance(progress.get("worker_elapsed_s"), (int, float)):
            lines.append(f"worker entry elapsed: {float(progress['worker_elapsed_s']):.3f}s")
        if progress.get("dependency_check_ms") is not None:
            lines.append(f"dependency checks sum: {float(progress['dependency_check_ms']):.1f} ms")
        if progress.get("scan_parse_ms") is not None or progress.get("scan_stat_ms") is not None:
            lines.append(
                f"scan detail: parse {float(progress.get('scan_parse_ms') or 0):.1f} ms x "
                f"stat {float(progress.get('scan_stat_ms') or 0):.1f} ms x "
                f"{int(progress.get('scan_unique_dependencies') or 0)} unique deps")
        if progress.get("dependency_prepass_ms") is not None:
            lines.append(
                "scan subtimers: prepass "
                f"{float(progress.get('dependency_prepass_ms') or 0) / 1000:.2f}s x "
                "path/fanout "
                f"{float(progress.get('dependency_path_and_fanout_ms') or 0) / 1000:.2f}s x "
                "other prepass "
                f"{float(progress.get('dependency_prepass_other_ms') or 0) / 1000:.2f}s x "
                "stat prewarm "
                f"{float(progress.get('stat_prewarm_ms') or 0) / 1000:.2f}s x "
                "object checks "
                f"{float(progress.get('object_check_wall_ms') or 0) / 1000:.2f}s")
        if progress.get("dependency_path_normalization_ms") is not None:
            lines.append(
                "dependency path normalization (includes filesystem resolve): "
                f"{float(progress.get('dependency_path_normalization_ms') or 0) / 1000:.2f}s x "
                "external path classification "
                f"{float(progress.get('external_dependency_classification_ms') or 0) / 1000:.2f}s")
        check_count = progress.get("dependency_check_count")
        if isinstance(check_count, int) and check_count:
            lines.append(
                f"per-TU dependency checks: {check_count} x min "
                f"{float(progress.get('dependency_check_min_ms') or 0):.2f} ms x "
                f"avg {float(progress.get('dependency_check_avg_ms') or 0):.2f} ms x "
                f"max {float(progress.get('dependency_check_max_ms') or 0):.2f} ms")
        invalidations = progress.get("cache_invalidations")
        if isinstance(invalidations, list) and invalidations:
            lines.append("REBUILD REASONS:")
            lines.extend(
                f"  {item.get('path')}: {item.get('reason')}"
                for item in invalidations[:12] if isinstance(item, dict))
        compile_sum_ms = progress.get("compile_sum_ms")
        if isinstance(compile_sum_ms, (int, float)) and compile_sum_ms:
            lines.append(
                f"compiler time summed across TUs {float(compile_sum_ms) / 1000:.2f}s x "
                f"min {float(progress.get('compile_min_ms') or 0) / 1000:.2f}s x "
                f"max {float(progress.get('compile_max_ms') or 0) / 1000:.2f}s")
        if progress.get("object_input_count") is not None:
            lines.append(
                f"link inputs: {int(progress.get('object_input_count') or 0)} objects x "
                f"{int(progress.get('linker_argument_count') or 0)} response-file entries x "
                f"{int(progress.get('object_input_bytes') or 0) / (1024 * 1024):.1f} MiB object data")
        if progress.get("cache_record_overhead_ms") is not None:
            lines.append(f"legacy per-skip reporting sum: {float(progress['cache_record_overhead_ms']):.1f} ms")
        if progress.get("dev_loop_output_handler_ms") is not None:
            lines.append(f"dev-loop output handling sum: {float(progress['dev_loop_output_handler_ms']):.1f} ms")
        phase_durations = progress.get("phase_durations_ms")
        if isinstance(phase_durations, dict) and phase_durations:
            lines.append("phase durations:")
            lines.extend(f"  {str(name).replace('_', ' ')}: {float(duration) / 1000:.2f}s"
                         for name, duration in list(phase_durations.items())[-8:])
        recent_generations = progress.get("generation_history")
        if isinstance(recent_generations, list) and recent_generations:
            lines.append(
                "RECENT DLL GENERATIONS (total x preflight x scan x "
                "compile x validation x link x publish):")
            for item in recent_generations:
                metrics = item.get("worker_metrics") if isinstance(item.get("worker_metrics"), dict) else {}
                phases = item.get("phase_durations_ms") if isinstance(item.get("phase_durations_ms"), dict) else {}
                total_seconds = float(item.get("total_seconds") or 0)

                def phase_text(key, metric_key):
                    value = phases.get(key)
                    if value is None:
                        value = metrics.get(metric_key)
                        if value is None:
                            return "n/a" if item.get("no_op") else "?"
                        return f"{float(value):.1f}"
                    return f"{float(value) / 1000.0:.1f}"

                result_label = (
                    (f"FAILED attempt (last published G{item.get('generation')}): "
                     if item.get("generation") is not None
                     else "FAILED attempt (no published DLL): ")
                    if item.get("success") is False
                    else f"G{item.get('generation')}: ")
                lines.append(
                    f"  {result_label}{total_seconds:.1f}s x "
                    f"{phase_text('changed_source_preflight', 'changed_source_preflight_seconds')} x "
                    f"{phase_text('object_cache_scan', 'object_scan_seconds')} x "
                    f"{phase_text('compile', 'compile_seconds')} x "
                    f"{phase_text('coherence_validation', 'validation_seconds')} x "
                    f"{phase_text('link', 'link_seconds')} x "
                    f"{phase_text('publish', 'publish_seconds')}s")
                changed = item.get("changed_paths") or []
                pending_compile_tasks = metrics.get("pending_compile_tasks")
                pending_text = (
                    f" / pending {pending_compile_tasks}"
                    if isinstance(pending_compile_tasks, int)
                    and pending_compile_tasks >= 0 else "")
                lines.append(
                    f"    changed {', '.join(map(str, changed[:2])) or 'unknown'} x "
                    f"compiled {metrics.get('compiled', '?')} / reused {metrics.get('skipped', '?')}"
                    f"{pending_text} x "
                    f"{item.get('build_attempt_id', '')}")
                postmortem = item.get("postmortem")
                postmortem = postmortem if isinstance(postmortem, dict) else {}
                request_timing = postmortem.get("request_timing")
                if isinstance(request_timing, list):
                    for request in request_timing[:3]:
                        if not isinstance(request, dict):
                            continue

                        def request_seconds(field: str) -> str:
                            value = request.get(field)
                            return (f"{float(value) / 1000.0:.3f}s"
                                    if isinstance(value, (int, float))
                                    else "unknown")

                        terminal_label = {
                            "published": "ready",
                            "no_op": "no-op",
                            "failed": "failed",
                        }.get(str(request.get("terminal_status") or ""), "unknown")
                        lines.append(
                            f"    request {request.get('request_id')}: "
                            f"created→{terminal_label} "
                            f"{request_seconds('request_created_to_terminal_ms')} x "
                            f"approval wait "
                            f"{request_seconds('request_created_to_approval_ms')}")
                        lines.append(
                            f"      approved→queued "
                            f"{request_seconds('approval_to_queued_ms')} x "
                            f"queued→building "
                            f"{request_seconds('queued_to_building_ms')} x "
                            f"building→attempt "
                            f"{request_seconds('building_to_attempt_started_ms')} x "
                            f"approved→{terminal_label} "
                            f"{request_seconds('approved_to_terminal_ms')}")
                resources = postmortem.get("resource")
                resources = resources if isinstance(resources, dict) else {}
                mean_cpu = resources.get("mean_host_cpu_percent")
                peak_cpu = resources.get("peak_host_cpu_percent")
                min_free_mb = resources.get("minimum_available_memory_mb")
                if all(isinstance(value, (int, float)) for value in
                       (mean_cpu, peak_cpu, min_free_mb)):
                    lines.append(
                        f"    resources: host CPU mean {float(mean_cpu):.1f}% / "
                        f"peak {float(peak_cpu):.1f}% x minimum free RAM "
                        f"{float(min_free_mb):.0f} MB")
                else:
                    lines.append("    resources: unavailable")
                stage_durations = postmortem.get("stage_durations_seconds")
                manifest_snapshot_s = (
                    stage_durations.get("manifest_snapshot")
                    if isinstance(stage_durations, dict) else None)
                if isinstance(manifest_snapshot_s, (int, float)):
                    source_label = (
                        " (reconstructed from attempt timeline)"
                        if postmortem.get("stage_durations_source") == (
                            "attempt_timeline_reconstructed") else "")
                    lines.append(
                        f"    manifest snapshot {float(manifest_snapshot_s):.3f}s"
                        f"{source_label}")
                slow_tus = postmortem.get("slowest_translation_units")
                if isinstance(slow_tus, list) and slow_tus:
                    if postmortem.get("slowest_translation_units_source") == (
                            "attempt_timeline_reconstructed"):
                        lines.append(
                            "    per-TU rows reconstructed from this attempt's timeline")
                    lines.append("    slowest TUs (compile x queue):")
                    for tu in slow_tus[:5]:
                        if not isinstance(tu, dict):
                            continue
                        compile_value = tu.get("compile_seconds")
                        queue_value = tu.get("queue_wait_ms")
                        compile_text = (
                            f"{float(compile_value):.2f}s"
                            if isinstance(compile_value, (int, float)) else "?")
                        queue_text = (
                            f"{float(queue_value):.1f} ms"
                            if isinstance(queue_value, (int, float)) else "?")
                        lines.append(
                            f"      {tu.get('path') or 'source unknown'} x "
                            f"{compile_text} compile x {queue_text} queued")
                        compiler_timing = tu.get("compiler_timing")
                        timing_rows = (compiler_timing.get("rows")
                                       if isinstance(compiler_timing, dict) else None)
                        if isinstance(timing_rows, list) and timing_rows:
                            profile = " x ".join(
                                f"{str(row.get('phase') or 'phase')} "
                                f"{float(row.get('wall_seconds') or 0):.1f}s"
                                for row in timing_rows[:3]
                                if isinstance(row, dict))
                            if profile:
                                lines.append(
                                    f"        compiler profile, non-additive: {profile}"
                                    + (" (partial)" if compiler_timing.get("truncated")
                                       else ""))
                if metrics.get("metrics_source") == "attempt_timeline":
                    lines.append("    partial metrics reconstructed from this attempt's timeline")
                header_fanout = metrics.get("changed_header_fanout")
                if isinstance(header_fanout, dict) and header_fanout:
                    entries = [f"{path} ({count})" for path, count in
                               list(header_fanout.items())[:5]]
                    if len(header_fanout) > 5:
                        entries.append(f"+{len(header_fanout) - 5} headers")
                    lines.append("    measured header fanout: " + " x ".join(entries))
                else:
                    changed_headers = metrics.get("changed_headers")
                    if changed_headers == []:
                        lines.append("    header fanout: none (no changed headers)")
                    else:
                        notes = item.get("notes") if isinstance(item.get("notes"), list) else []
                        estimate = next((note.get("header_fanout") for note in notes
                                         if isinstance(note, dict)
                                         and isinstance(note.get("header_fanout"), int)), None)
                        if estimate is not None:
                            lines.append(
                                f"    header fanout estimate (build note): {estimate}")
                        else:
                            lines.append("    header fanout: unavailable")
                subphases = item.get("subphase_durations_ms")
                if isinstance(subphases, dict) and subphases:
                    nested = [f"{str(name).replace('_', ' ')} {float(duration) / 1000:.2f}s"
                              for name, duration in subphases.items()
                              if str(name).startswith(("publish.", "link."))]
                    if nested:
                        lines.append("    link/publish subtimers: " + " x ".join(nested))
                invalidations = item.get("cache_invalidations")
                if isinstance(invalidations, list) and invalidations:
                    reason_counts: dict[str, int] = {}
                    for invalidation in invalidations:
                        reason = str(invalidation.get("reason") or "unknown")
                        reason_counts[reason] = reason_counts.get(reason, 0) + 1
                    reasons = ", ".join(
                        f"{count}× {reason}" for reason, count in
                        sorted(reason_counts.items(), key=lambda pair: (-pair[1], pair[0])))
                    lines.append(f"    stale reasons: {reasons}")

        if not lines:
            lines.extend(["No active game DLL build.",
                          "Agents can annotate the next build with:",
                          "python devscripts/build-note.py --changes \"short explanation\""])
        set_text_content(game_queue_rows, "\n".join(lines),
                         "game_queue_rows_text")

    def apply_control_results() -> None:
        while True:
            try:
                (action, dashboard_action_id, response, error, press_epoch,
                 press_monotonic, completed) = state["control_results"].get_nowait()
            except queue.Empty:
                return
            if press_monotonic is not None:
                state["launch_ack_elapsed"] = max(0.0, completed - press_monotonic)
            if error:
                action_status.configure(text=f"{action}: {error}")
                if press_monotonic is not None:
                    state["launch_timing_status"] = "failed"
                    state["launch_timing_message"] = error
                continue
            if isinstance(response, dict):
                accepted = bool(response.get("accepted"))
                message = response.get("message")
                request_id = str(response.get("request_id") or "")
            else:
                accepted = bool(response)
                message = None
                request_id = ""
            if accepted:
                state["pending_request_id"] = request_id
                if press_monotonic is not None:
                    state["launch_request_id"] = request_id
                    if request_id:
                        state["dashboard_launch_action_ids"][request_id] = dashboard_action_id
                action_status.configure(text=message or (
                    f"{action}: queued x request {request_id}" if request_id
                    else f"{action}: accepted"))
            else:
                action_status.configure(text=str(message or f"{action}: not accepted"))
                if press_monotonic is not None:
                    state["launch_timing_status"] = "failed"
                    state["launch_readiness_elapsed"] = state["launch_ack_elapsed"]
                    state["launch_timing_message"] = str(
                        message or "Launch request was not accepted")

    def refresh() -> None:
        state["refresh_after_id"] = None
        state["after_id"] = None
        if state["closing"]:
            return
        refresh_started = time.perf_counter()
        refresh_thread_started = time.thread_time()
        measure_ui_stage("control_results", apply_control_results)
        if not state["frozen"]:
            measure_ui_stage("status_result_apply", apply_status_refresh)
            request_status_refresh()
            dashboard_scroll_position = body_canvas.yview()[0]
            try:
                measure_ui_stage("process_scan_apply", apply_process_scan_result)
                model = state.get("latest_model") or {}
                measure_ui_stage("checkout_rows", lambda: render_checkout_rows(model))
                measure_ui_stage("runtime_rows", lambda: render_runtimes(model))
                measure_ui_stage("job_rows", lambda: render_jobs(model))
                measure_ui_stage("coordination_render", render_coordination)
                measure_ui_stage("process_scan_request", request_process_scan)
                modes = measure_ui_stage("configured_modes", _configured_launch_modes)
                modes_changed = modes != state["launch_modes"]
                if modes_changed:
                    state["launch_modes"] = modes
                active_mode = str(model.get("launch_mode") or "")
                state["active_mode"] = active_mode

                events_path = str(model.get("journal") or "")
                state["current_events_path"] = events_path
                launch = (
                    _launch_timing_from_journal(
                        events_path, state["launch_request_id"],
                        float(state["launch_started_epoch"] or time.time()),
                        allow_unmatched=bool(
                            events_path and events_path != state["launch_events_path_before"]))
                    if state["launch_timing_status"] == "pending" else {}
                )
                pending_checkout_id = state.get("pending_checkout_id") or "main"
                pending_checkout = next((item for item in model.get("checkouts", []) or []
                                         if str(item.get("checkout_id") or "") == pending_checkout_id), {})
                pending_state = pending_checkout.get("state") or {}
                last_control = (pending_state.get("last_control")
                                if pending_checkout_id != "main" else model.get("last_control")) or {}
                if (state["launch_request_id"]
                        and last_control.get("request_id") == state["launch_request_id"]
                        and last_control.get("status") in ("failed", "rejected")
                        and not launch.get("status")):
                    launch = {
                        "status": "failed",
                        "readiness_seconds": max(
                            0.0, time.monotonic() - state["launch_started_monotonic"]),
                        "message": str(last_control.get("message") or "Launch request failed"),
                    }
                if state["launch_request_id"] and launch:
                    client_started = launch.get("client_start_seconds")
                    client_reused = bool(launch.get("client_reused"))
                    readiness = launch.get("readiness_seconds")
                    if client_started is not None and state["launch_client_started_elapsed"] is None:
                        state["launch_client_started_elapsed"] = float(client_started)
                    if readiness is not None and state["launch_readiness_elapsed"] is None:
                        state["launch_readiness_elapsed"] = float(readiness)
                    state["launch_client_reused"] = client_reused
                    state["launch_timing_status"] = str(launch.get("status") or "pending")
                    state["launch_timing_message"] = str(launch.get("message") or "")
                elif (state["launch_timing_status"] == "pending"
                      and str(model.get("phase") or "").lower() in ("failed", "build_failed")
                      and str(model.get("artifact_id") or "—") == "—"):
                    state["launch_timing_status"] = "failed"
                    state["launch_readiness_elapsed"] = max(
                        0.0, time.monotonic() - state["launch_started_monotonic"])
                    state["launch_timing_message"] = str(
                        model.get("message") or "Build failed before a client could launch")

                if state["launch_timing_status"] == "pending" and state["launch_started_monotonic"] is not None:
                    elapsed = max(0.0, time.monotonic() - state["launch_started_monotonic"])
                    client = state["launch_client_started_elapsed"]
                    ready = state["launch_readiness_elapsed"]
                    ack = state["launch_ack_elapsed"]
                    ack_text = f"ack {ack * 1000.0:.0f} ms  x  " if ack is not None else ""
                    if ready is not None:
                        client_text = (f"client {client:.2f}s" if client is not None else
                                       "client reused" if state["launch_client_reused"] else
                                       "client not started")
                        launch_text = f"Launch: {ack_text}{client_text}  x  readiness {ready:.2f}s"
                    elif client is not None:
                        launch_text = f"Launch: {ack_text}client {client:.2f}s  x  readiness {elapsed:.2f}s…"
                    elif state["launch_client_reused"]:
                        launch_text = f"Launch: {ack_text}client reused  x  readiness {elapsed:.2f}s…"
                    else:
                        launch_text = f"Launch: {ack_text}waiting for client  x  {elapsed:.2f}s"
                    action_status.configure(text=launch_text)
                elif state["launch_timing_status"] in ("succeeded", "failed"):
                    request_id = str(state.get("launch_request_id") or "")
                    action_id = state["dashboard_launch_action_ids"].get(request_id, "")
                    if (action_id and request_id
                            and request_id not in state["dashboard_launch_terminal_logged"]):
                        terminal_status = state["launch_timing_status"]
                        log_dashboard_event(
                            "dashboard.control.completed" if terminal_status == "succeeded"
                            else "dashboard.control.failed", {
                                "dashboard_action_id": action_id,
                                "request_id": request_id,
                                "action": "build-or-launch",
                                "failure_layer": str(launch.get("failure_stage") or "launch_pipeline")
                                    if terminal_status == "failed" else "",
                                "reason": state["launch_timing_message"][:500],
                                "launch_id": launch.get("launch_id", ""),
                                "run_id": launch.get("run_id", ""),
                                "report_path": launch.get("report_path", ""),
                                "events_path": events_path,
                            })
                        state["dashboard_launch_terminal_logged"].add(request_id)
                    client = state["launch_client_started_elapsed"]
                    ready = state["launch_readiness_elapsed"]
                    ack = state["launch_ack_elapsed"]
                    ack_text = f"ack {ack * 1000.0:.0f} ms  x  " if ack is not None else ""
                    client_text = (f"client {client:.2f}s" if client is not None else
                                   "client reused" if state["launch_client_reused"] else
                                   "client not started")
                    ready_text = f"readiness {ready:.2f}s" if ready is not None else "readiness unavailable"
                    message = state["launch_timing_message"]
                    message_text = f"  x  {message[:100]}" if (
                        state["launch_timing_status"] == "failed" and message) else ""
                    action_status.configure(text=(
                        f"Launch {state['launch_timing_status']}: {ack_text}{client_text}  x  "
                        f"{ready_text}{message_text}"))

                persist_error = str(state.get("dashboard_event_persist_error") or "")
                if persist_error:
                    event_status.configure(
                        text=f"EVENT JOURNAL FAILED: {persist_error[:140]}", fg=YELLOW)

                artifact = str(model.get("artifact_id") or "—")
                latest_hash = str(model.get("sha256") or "—")
                latest_id = str(model.get("build_id") or "—")
                running_artifact = str(model.get("running_artifact_id") or "—")
                running_hash = str(model.get("running_sha256") or "—")
                running_id = str(model.get("running_build_id") or "—")
                latest_artifact_key = _artifact_key(artifact)
                running_artifact_key = _artifact_key(running_artifact)
                same_build = bool(
                    (latest_id != "—" and latest_id == running_id)
                    or (latest_hash != "—" and latest_hash == running_hash
                        and latest_artifact_key == running_artifact_key)
                )

                running_value.configure(text=running_artifact)
                latest_value.configure(text=artifact)
                running_full = f"SHA-256 {running_hash}\nBuild ID {running_id}"
                latest_full = f"SHA-256 {latest_hash}\nBuild ID {latest_id}"
                running_short = f"SHA-256 {running_hash[:12]}…  x  click to copy"
                latest_short = f"SHA-256 {latest_hash[:12]}…  x  click to copy"
                running_detail.full_text, running_detail.short_text = running_full, running_short
                latest_detail.full_text, latest_detail.short_text = latest_full, latest_short
                expanded = state["wide"] or not state["compact"]
                running_detail.configure(text=running_full if expanded else running_short)
                latest_detail.configure(text=latest_full if expanded else latest_short)
                running_value.bind("<Button-1>", lambda event, a=running_artifact, h=running_hash:
                                   copy_build_identity(event, a, h))
                latest_value.bind("<Button-1>", lambda event, a=artifact, h=latest_hash:
                                  copy_build_identity(event, a, h))
                running_detail.bind("<Button-1>", lambda event, a=running_artifact, h=running_hash:
                                    copy_build_identity(event, a, h))
                latest_detail.bind("<Button-1>", lambda event, a=artifact, h=latest_hash:
                                   copy_build_identity(event, a, h))
                match_color = GREEN if same_build else ACCENT
                running_value.configure(fg=match_color)
                latest_value.configure(fg=match_color)
                running_detail.configure(fg=match_color)
                latest_detail.configure(fg=match_color)

                phase = str(model.get("phase") or "unknown").lower()
                if model.get("stale") and phase == "published_current":
                    phase_text = "SOURCE CHANGED x BUILD NEEDED"
                    phase_detail.configure(text=model.get("phase_detail") or "Current source is newer than the published build")
                    phase_color = ACCENT
                elif phase == "published_current" and not model.get("identity_valid", True):
                    phase_text = "BUILD IDENTITY INVALID"
                    phase_detail.configure(text=model.get("phase_detail") or
                                           "The latest artifact identity could not be verified")
                    phase_color = RED
                elif phase == "published_current":
                    phase_text = "UP TO DATE"
                    phase_detail.configure(text=f"Most recent build: {artifact}")
                    phase_color = GREEN
                elif phase in ("building", "pending", "queued"):
                    phase_text = f"{phase.upper()}  x  {model.get('elapsed') or '00:00:00'}"
                    phase_detail.configure(text=model.get("phase_detail") or "Build is active")
                    phase_color = ACCENT
                elif "fail" in phase or "error" in phase:
                    phase_text = phase.upper()
                    phase_detail.configure(text=model.get("phase_detail") or "Build failed")
                    phase_color = RED
                else:
                    phase_text = phase.replace("_", " ").upper()
                    phase_detail.configure(text=model.get("phase_detail") or "Waiting for build activity")
                    phase_color = ACCENT
                phase_value.configure(text=phase_text, fg=phase_color)

                measure_ui_stage("game_queue_panel",
                                 lambda: update_game_queue_panel(model))

                runtime_value.configure(text=model.get("runtime", "Not running"),
                                         fg=GREEN if same_build else ACCENT)
                instance_lines = []
                for inst in model.get("instances", []) or []:
                    age = inst.get("snapshot_age_ms")
                    age_text = f"{age / 1000.0:.1f}s" if age is not None else "-"
                    instance_lines.append(
                        f"{inst.get('instance_id', '?')} {inst.get('role', '?')} "
                        f"{inst.get('state', '?')} pid={inst.get('pid') or '-'} "
                        f"snap={age_text}")
                runtime_detail.configure(text=(
                    f"{model.get('server_status', 'server unknown')}  x  "
                    f"{model.get('client_status', 'client unknown')}  x  "
                    f"builds {'MATCH' if same_build else 'DIFFER'}"
                    + ("\n" + "\n".join(instance_lines) if instance_lines else "")
                ))
                measure_ui_stage("process_rows", lambda: render_process_rows(model))
                mode = str(model.get("mode") or "—")
                map_name = str(model.get("map") or "—")
                mode_value.configure(text=mode, fg=ACCENT)
                map_value.configure(text=map_name, fg=ACCENT)

                scenario = model.get("scenario") or {}
                scenario_value.configure(
                    text=f"{scenario.get('verdict', '—')}  x  {scenario.get('id', '—')}",
                    fg=ACCENT)
                scenario_detail.configure(text=(
                    f"{scenario.get('state', 'No scenario recorded')}  x  "
                    f"frame {scenario.get('frame', '—')}  x  tick {scenario.get('tick', '—')}  x  "
                    f"checkpoint {scenario.get('checkpoint', '—')} "
                    f"{scenario.get('checkpoint_progress', '')}  x  "
                    f"capture {scenario.get('complete', 'unknown')}\n"
                    f"map {scenario.get('map', '—')}  x  "
                    f"build {scenario.get('build_id', latest_id)}\n"
                    f"journal {model.get('journal') or '(none)'}\n"
                    f"{scenario.get('log_usage', '')}"
                ))

                cadence = _dashboard_refresh_cadence(policy, dashboard_work_active())
                suite_now = time.monotonic()
                if (suite_now - state["suite_snapshot_last_monotonic"]
                        >= cadence["suite_scan_seconds"]):
                    suite, suite_events = measure_ui_stage(
                        "suite_evidence_scan",
                        lambda: (_latest_suite_status(), _latest_suite_events()))
                    state["suite_snapshot"] = suite
                    state["suite_events"] = suite_events
                    state["suite_snapshot_last_monotonic"] = suite_now
                suite = state.get("suite_snapshot")
                suite_lines = []
                if suite is None:
                    suite_lines.append("No suite run recorded yet.")
                else:
                    suite_lines.append(
                        f"{suite.get('suite', '—')}  x  {suite.get('state', '—')}  x  "
                        f"{suite.get('index', 0)}/{suite.get('total', 0)}  x  "
                        f"current {suite.get('current', '—')}  x  "
                        f"mode {suite.get('mode', 'headless')}"
                        + (f" ({suite.get('visible_reason')})"
                           if suite.get('visible_reason') else ""))
                    results = suite.get("results") or {}
                    for scenario_id, entry in results.items():
                        entry = entry if isinstance(entry, dict) else {}
                        suite_lines.append(
                            f"{scenario_id:38s} {str(entry.get('verdict', '—')):11s} "
                            f"{entry.get('mode', 'visible')}")
                events = state.get("suite_events") or []
                if events:
                    suite_lines.append("— live scenario events —")
                    suite_lines.extend(events)
                regression_text = "\n".join(suite_lines[-28:])
                if regression_text != state.get("regression_text"):
                    state["regression_text"] = regression_text
                    regression_rows.configure(state="normal")
                    regression_rows.delete("1.0", "end")
                    regression_rows.insert("1.0", regression_text)
                    regression_rows.configure(state="disabled")

                subtitle.configure(text=(
                    f"Single coordinator dashboard  x  {len(model.get('checkouts') or [])} checkout(s)/lane(s)  x  "
                    f"main daemon {model.get('daemon_pid', '—')}"
                ))
                refreshed = state.get("dashboard_refresh_monotonic") or time.monotonic()
                refresh_age = int(max(0.0, time.monotonic() - refreshed))
                journal_path = str(model.get("journal") or "(no active run journal)")
                checkout_path = str(model.get("checkout") or "")
                if checkout_path and journal_path != "(no active run journal)":
                    try:
                        journal_path = Path(journal_path).resolve().relative_to(
                            Path(checkout_path).resolve()).as_posix()
                    except (OSError, ValueError):
                        pass
                refresh_indicator.configure(
                    text=((f"Status read failed x {state['status_refresh_error'][:100]}  x  "
                           if state["status_refresh_error"] else "")
                          + f"Updated {refresh_age}s ago  x  "
                          f"{state['dashboard_refresh_utc']}  x  "
                          f"GUI refresh #{state['dashboard_refresh_count']:06d}"))
                source_summary.configure(
                    text=("Build input: main dev-loop status RPC "
                          "(build_output_tail/message)\n"
                          f"Loop input: {journal_path}  x  "
                          f"daemon status timestamp: {model.get('updated_at') or '—'}"))
                build_output = [str(line) for line in (model.get("build_output") or [])]
                build_lines = [f"[BUILD] {line}" for line in build_output]
                message = str(model.get("message") or "")
                if message and message != state["last_live_message"]:
                    if message not in build_output:
                        state["live_output"].append(f"[LIVE] {message}")
                    state["last_live_message"] = message
                activity_lines = [f"[LOOP] {line}" for line in (model.get("recent") or [])]
                source_line = model.get("source_activity")
                if source_line:
                    activity_lines.append(f"[SOURCE] {source_line}")
                lines = build_lines + list(state["live_output"]) + activity_lines
                if not lines:
                    lines = ["Waiting for build or contributor activity…"]
                measure_ui_stage(
                    "output_text",
                    lambda: set_text_content(output, "\n".join(lines), "output_text"))
                measure_ui_stage("gutter", update_gutter)
                last_control = (pending_state.get("last_control")
                                if pending_checkout_id != "main" else model.get("last_control")) or {}
                pending_request = state.get("pending_request_id")
                if (pending_request and last_control.get("request_id") == pending_request
                        and last_control.get("status") in ("completed", "failed", "rejected")):
                    results = last_control.get("results") or []
                    result_text = " x ".join(
                        f"pid={result.get('pid', '?')} "
                        f"{'stopped' if result.get('stopped') else 'failed'}"
                        for result in results[:6] if isinstance(result, dict))
                    if not (pending_request == state["launch_request_id"]
                            and state["launch_timing_status"] in ("succeeded", "failed")):
                        action_status.configure(text=last_control.get("message") or
                                                 f"{last_control.get('action', 'action')}: "
                                                 f"{last_control.get('status')}"
                                                 + (f" x {result_text}" if result_text else ""))
                    state["pending_request_id"] = ""
                root.after_idle(lambda: body_canvas.yview_moveto(
                    dashboard_scroll_position))
            except Exception as error:
                try:
                    action_status.configure(text=f"Status refresh failed: {error}")
                except tk.TclError:
                    pass
        refresh_ms = round((time.perf_counter() - refresh_started) * 1000.0, 1)
        refresh_thread_cpu_ms = round(
            (time.thread_time() - refresh_thread_started) * 1000.0, 1)
        if refresh_ms >= 100.0:
            log_dashboard_event(
                "dashboard.refresh.slow", {"duration_ms": refresh_ms,
                                            "thread_cpu_ms": refresh_thread_cpu_ms,
                                            "refresh_number": state["dashboard_refresh_count"]},
                cooldown_key="last_slow_refresh_log")
        if not state["closing"]:
            cadence = _dashboard_refresh_cadence(policy, dashboard_work_active())
            mode = str(cadence["mode"])
            if mode != state["last_refresh_cadence"]:
                state["last_refresh_cadence"] = mode
                log_dashboard_event(
                    "dashboard.refresh.cadence",
                    {"mode": mode,
                     "ui_seconds": cadence["ui_seconds"],
                     "status_seconds": cadence["status_seconds"],
                     "process_scan_seconds": cadence["process_scan_seconds"],
                     "suite_scan_seconds": cadence["suite_scan_seconds"]})
            state["after_id"] = root.after(
                max(50, round(float(cadence["ui_seconds"]) * 1000)), refresh)

    def wake_dashboard_refresh(_event=None):
        if state["closing"]:
            return None
        state["last_user_activity_monotonic"] = time.monotonic()
        if state["refresh_wake_pending"]:
            return None
        state["refresh_wake_pending"] = True
        pending = state.get("after_id")
        if pending is not None:
            try:
                root.after_cancel(pending)
            except tk.TclError:
                pass

        def run_woken_refresh():
            state["refresh_wake_pending"] = False
            state["after_id"] = None
            refresh()

        state["after_id"] = root.after_idle(run_woken_refresh)
        return None

    root.bind_all("<ButtonPress>", wake_dashboard_refresh, add="+")
    root.bind_all("<KeyPress>", wake_dashboard_refresh, add="+")
    root.bind_all("<MouseWheel>", wake_dashboard_refresh, add="+")

    mode_map = tk.Frame(runtime_card, bg=BLACK)
    mode_map.grid(row=3, column=0, sticky="ew")
    label(mode_map, "Mode:", size=10).grid(row=0, column=0, sticky="w")
    mode_value = label(mode_map, "—", size=10, bold=True)
    mode_value.grid(row=0, column=1, sticky="w", padx=(3, 12))
    label(mode_map, "Map:", size=10).grid(row=0, column=2, sticky="w")
    map_value = label(mode_map, "—", size=10, bold=True)
    map_value.grid(row=0, column=3, sticky="w", padx=(3, 0))

    root.bind("<Configure>", schedule_reflow, add="+")
    def on_map(_event):
        state["minimized"] = False
        if os.name == "nt":
            root.after_idle(mark_as_app_window)

    root.bind("<Map>", on_map, add="+")
    root.bind("<Key-1>", lambda _event: send("build-or-launch"))
    root.bind("<Key-b>", lambda _event: send("build"))
    root.bind("<Key-v>", lambda _event: send("toggle-visibility"))
    root.bind("<Key-a>", lambda _event: send("toggle-auto-restart"))
    root.bind("<Key-p>", lambda _event: toggle_freeze())
    root.bind("<Key-x>", lambda _event: close_view())

    def cleanup():
        for key in ("after_id",):
            if state[key] is not None:
                try:
                    root.after_cancel(state[key])
                except tk.TclError:
                    pass
        coordination_store_value = state.get("coordination_store")
        if coordination_store_value is not None:
            try:
                coordination_store_value.close()
            except Exception:  # noqa: BLE001 - view shutdown must not raise
                pass
            state["coordination_store"] = None
        if font_library:
            try:
                font_library.RemoveFontResourceExW.argtypes = [ctypes.c_wchar_p,
                                                               ctypes.c_uint,
                                                               ctypes.c_void_p]
                font_library.RemoveFontResourceExW.restype = ctypes.c_int
                font_library.RemoveFontResourceExW(str(FONT_PATH), 0x10, None)
            except (AttributeError, OSError):
                pass

    root.protocol("WM_DELETE_WINDOW", close_view)
    root.bind("<Destroy>", lambda event: cleanup() if event.widget is root else None, add="+")
    schedule_reflow()
    if start_minimized:
        root.iconify()
    state["refresh_after_id"] = root.after(0, refresh)
    root.mainloop()
    return GUI_RESTART_REQUESTED if state["restart_requested"] else 0
