#!/usr/bin/env python3
# Rules: R-DEVLOOP-STATUS-01, R-DEVLOOP-BUILD-VERIFY-01, R-DEVLOOP-HOTSWAP-ROLLBACK-01, R-DEVLOOP-EXIT-REPORT-01, R-DEVLOOP-BUILD-DEDUPE-01.
"""MiMITA's small external development loop.

This tool deliberately owns development orchestration only. The existing
build.py remains responsible for dependency tracking, PCH use, parallel
compilation, and linking. The game remains responsible for gameplay.

Usage:
    python devscripts/dev-loop.py --profile npc-navigation
    python devscripts/dev-loop.py --profile npc-navigation --auto-restart

The loop uses ccache automatically when build_toolchain.py can find it. It
never kills arbitrary mimita.exe processes; only children that it launched.
"""

# R-LAUNCH-STABLE-STAGE-01: preserve artifact identity through stable-path staging.
from __future__ import annotations

import argparse
import atexit
import builtins
import colorsys
import ctypes
import datetime
from decimal import Decimal, InvalidOperation
import filecmp
from collections import deque
import hashlib
import json
import math
import os
import random
import re
import secrets
import shutil
import socket
import struct
import subprocess
import sys
import tempfile
import threading
import time
import traceback
import uuid
from queue import Empty, Queue
from pathlib import Path

# Running this file as `python devscripts/dev-loop.py` puts `devscripts/`
# first on sys.path; add the repository root for the shared toolchain owner.
ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
from build_toolchain import compiler as resolve_compiler
from build_toolchain import glfw_lib as resolve_glfw_lib
from jsonc import load as load_jsonc
from devscripts.module_ownership import module_source_paths, read_catalog
from devscripts.dev_loop.build_stop import BuildStopController
from devscripts.dev_loop.control_retry import BuildControlRetry, record_result as record_build_control_result
from devscripts.dev_loop.batch_targets import (
    can_share_source_generation_baseline,
    filter_reverted_batch_paths,
    restore_pending_batch,
)
from devscripts.source_manifest import OwnerResolver
from devscripts.dev_loop.incident_evidence import incident_evidence, with_crash_artifact
from devscripts.dev_loop.control_transport import receive_control_message
from devscripts.path_containment import (
    repository_temp_dir,
    resolve_coordinator_root,
    resolve_within,
)
from devscripts.process_identity import (
    checkout_dev_loop_processes,
    pid_alive as _process_pid_alive,
    windows_process_inventory,
)

COORDINATOR_ROOT = resolve_coordinator_root(ROOT)
os.environ["MIMITA_COORDINATOR_ROOT"] = str(COORDINATOR_ROOT)

DEV_ROOT = ROOT / ".dev"
RUNTIME_ROOT = DEV_ROOT / "runtime"
if ("--daemon" in sys.argv and
        os.environ.get("MIMITA_BUILD_SCHEDULER_DIR", "").strip()):
    try:
        from devscripts.build_scheduler import scheduler_root as _scheduler_root
        DEV_ROOT.mkdir(parents=True, exist_ok=True)
        (DEV_ROOT / "build-scheduler-root.txt").write_text(
            str(_scheduler_root()) + "\n", encoding="utf-8")
    except (OSError, ImportError):
        pass
ROOM_ROOT = RUNTIME_ROOT / "rooms"
BUILD_ROOT = DEV_ROOT / "builds"
STABLE_LAUNCH_DIR = DEV_ROOT / "current"
STABLE_LAUNCH_EXE = STABLE_LAUNCH_DIR / "mimita.exe"
STATE_PATH = DEV_ROOT / "state.json"
SERVER_MARKER_PATH = DEV_ROOT / "server-owner.json"
LOCK_PATH = DEV_ROOT / "dev-loop.lock"
# Written when a user/dashboard explicitly stops the dev-loop daemon (key Q or
# --request stop). The watchdog honors it so an explicit shutdown is not
# immediately undone; a later explicit start (dashboard open or --ensure-running)
# clears it. See dev-loop spec sections 19.4 and 22.2.
STOP_INTENT_PATH = DEV_ROOT / "dev-loop-stop-intent"
PROFILE_ROOT = ROOT / "devscripts" / "dev-profiles"
LAUNCH_MODE_PATH = ROOT / "devscripts" / "dev-launch-modes.json"
# The canonical dev-loop entry/daemon script. Its hash is the daemon source
# identity used by the always-on watcher (dev-loop-watch.py) to detect a stale
# daemon and perform a controlled replacement.
DEV_LOOP_SCRIPT = Path(__file__).resolve()
WATCH_LOCK_PATH = DEV_ROOT / "dev-loop-watch.lock"
WATCH_STATE_PATH = DEV_ROOT / "dev-loop-watch.json"
WATCH_SCRIPT = ROOT / "devscripts" / "dev-loop-watch.py"
WATCH_LOG_PATH = DEV_ROOT / "dev-loop-watch.log"
DASHBOARD_LOCK_PATH = DEV_ROOT / "dev-loop-dashboard.lock"
DASHBOARD_START_LOCK_PATH = DEV_ROOT / "dev-loop-dashboard-start.lock"
DASHBOARD_LOG_PATH = DEV_ROOT / "dev-loop-dashboard.log"
DASHBOARD_POLICY_PATH = DEV_ROOT / "dashboard-policy.json"
DAEMON_LOG_PATH = DEV_ROOT / "dev-loop-console.log"
DAEMON_READY_TIMEOUT_SECONDS = 60.0
DAEMON_READY_STATUS_TIMEOUT_SECONDS = 8.0
DASHBOARD_FRAME_SECONDS = 0.05
DASHBOARD_STATUS_REFRESH_SECONDS = 1.0
# Any build/test wait above this budget becomes a concrete issue and wakes one
# reviewer automatically. Override only for a deliberate test.
WAIT_ISSUE_SECONDS = max(
    10.0, float(os.environ.get("MIMITA_WAIT_ISSUE_SECONDS", "60") or 60))
ORPHAN_PROGRESS_FRESH_SECONDS = max(
    5.0, float(os.environ.get("MIMITA_BUILD_ORPHAN_FRESH_SECONDS", "30") or 30))
ORPHAN_PROGRESS_STALE_SECONDS = max(
    ORPHAN_PROGRESS_FRESH_SECONDS + 30.0,
    float(os.environ.get("MIMITA_BUILD_ORPHAN_STALE_SECONDS", "120") or 120))
STATE_WRITE_FAILURE_THRESHOLD = max(
    1, int(os.environ.get("MIMITA_STATE_WRITE_FAILURE_THRESHOLD", "3") or 3))
RESOURCE_WAIT_BUDGET_SECONDS = max(
    5.0, float(os.environ.get(
        "MIMITA_BUILD_RESOURCE_WAIT_BUDGET_SECONDS", "60") or 60))
DEGRADED_RESOURCE_MIN_RAM_MB = max(
    0.0, float(os.environ.get(
        "MIMITA_BUILD_DEGRADED_MIN_RAM_MB", "512") or 512))
ROLE_NAMES = {
    "watchdog": "MiMITA Dev Loop Watchdog",
    "daemon": "MiMITA Dev Loop Daemon",
    "dashboard": "MiMITA Dev Loop Dashboard",
}
# Make the sibling terminal helper importable when this file is launched by path
# (for example through the desktop shortcut's `.py` association).
_SCRIPT_DIR = str(Path(__file__).resolve().parent)
if _SCRIPT_DIR not in sys.path:
    sys.path.insert(0, _SCRIPT_DIR)

from dev_loop.artifacts import (
    build_artifact_id as make_build_artifact_id,
    identity_for_folder as published_identity_for_folder,
    newest_valid_build,
    published_builds as discover_published_builds,
)
from dev_loop.build import run_build as run_build_worker
from dev_loop.build_resource_sampler import BuildResourceAdmission
from dev_loop.game_build import new_attempt_id as new_game_build_attempt_id
from dev_loop.game_build import run_game_build as run_game_build_worker
from dev_loop.launch import select_launch_artifact
from dev_loop.jobs import JobManager
from dev_loop.runtimes import RuntimeManager
from dev_loop.process import hidden_creationflags, hidden_startupinfo
from dev_loop.instances import (
    RunLayout,
    create_run_layout as runtime_create_run_layout,
    write_run_manifest,
)
from dev_loop.runtime import (
    create_shared_events_path as runtime_create_shared_events_path,
    executable_identity as runtime_executable_identity,
    executable_snapshot_is_valid as runtime_executable_snapshot_is_valid,
    invalidate_executable_identity,
    utc_now as runtime_utc_now,
)
from dev_loop.status import duration_text as format_duration
from dev_loop import launch_report
from dev_loop import hotswap, post_build_verify
from dev_loop.state import (
    read_json,
    read_json_safe,
    read_termination_intent,
    write_json,
    write_termination_intent,
)


def script_sha256(path: Path) -> str:
    try:
        digest = hashlib.sha256()
        sources = ([path, ROOT / "devscripts" / "process_identity.py",
                    *sorted((ROOT / "devscripts" / "dev_loop").glob("*.py"),
                                  key=lambda source: source.name)]
                   if path.resolve() == DEV_LOOP_SCRIPT.resolve() else [path])
        for source in sources:
            digest.update(source.name.encode("utf-8"))
            digest.update(b"\0")
            digest.update(source.read_bytes())
            digest.update(b"\0")
        return digest.hexdigest()
    except OSError:
        return ""
DEFAULT_MAP_POOL_PATH = ROOT / "config" / "gamemode-good-maps.json"

# Directory notifications keep broad compiler-input coverage without walking
# every source tree twice a second. The bounded poll also checks the small set
# of standalone build/configuration inputs and is the non-Windows fallback.
POLL_SECONDS = 0.50
WATCH_FALLBACK_SCAN_SECONDS = 2.0
DEBOUNCE_SECONDS = 0.20
KEEP_BUILDS = 5
RAINBOW_SECONDS = 5.0

# ── Helper subprocess console hygiene (dev-loop spec section 10.1) ───────────
# The daemon runs detached with no console. A plain subprocess.run of a console
# helper (powershell, taskkill, ...) then allocates a NEW console window, so a
# status render that queries process identity can flash windows several times a
# second. Every short-lived helper must be created hidden. The game server and
# client are launched separately with their own console policy (section 10).
_CREATE_NO_WINDOW = getattr(subprocess, "CREATE_NO_WINDOW", 0)


def _hidden_startupinfo():
    if os.name != "nt":
        return None
    info = subprocess.STARTUPINFO()
    info.dwFlags |= subprocess.STARTF_USESHOWWINDOW
    info.wShowWindow = 0  # SW_HIDE
    return info


def run_hidden(args, **kwargs):
    """subprocess.run with no visible console window for helper processes."""
    kwargs.setdefault("creationflags", _CREATE_NO_WINDOW)
    if os.name == "nt":
        kwargs.setdefault("startupinfo", _hidden_startupinfo())
        kwargs.setdefault("close_fds", True)
    return subprocess.run(args, **kwargs)


# Short-TTL cache so bursty status renders do not spawn a helper per render
# (dev-loop spec section 5.1 process-identity polling cost). Negative results
# are cached too, so a query for a dead PID is not repeated in the window.
_PROCESS_IDENTITY_CACHE: dict[int, tuple[float, dict | None]] = {}
_PROCESS_IDENTITY_TTL_SECONDS = 1.5
RUNTIME_DLLS = (
    "libgcc_s_seh-1.dll",
    "libstdc++-6.dll",
    "libwinpthread-1.dll",
    "glfw3.dll",
)

WATCH_EXTENSIONS = {
    ".c", ".cc", ".cpp", ".cxx", ".h", ".hh", ".hpp", ".hxx",
    ".inl", ".ipp", ".tcc", ".inc", ".rc", ".a", ".lib",
}
WATCH_DIRECTORIES = (
    ROOT / "src",
    ROOT / "include",
    ROOT / "external" / "libjuice",
    ROOT / "external" / "recastnavigation",
    ROOT / "external" / "manifold-prebuilt",
)
WATCH_FILES = (
    ROOT / "mimita.rc",
    ROOT / "CMakeLists.txt",
    ROOT / "build.py",
    ROOT / "build_game_dll.py",
    ROOT / "build_lock.py",
    ROOT / "build_toolchain.py",
    ROOT / "tools" / "build_manifold.py",
    DEFAULT_MAP_POOL_PATH,
    LAUNCH_MODE_PATH,
)


def _rainbow_enabled() -> bool:
    forced = os.environ.get("MIMITA_DASHBOARD_ANSI", "").strip().lower()
    if forced in ("1", "true", "yes"):
        return True
    if forced in ("0", "false", "no"):
        return False
    return bool(getattr(sys.stdout, "isatty", lambda: False)())


def _rainbowize(value: str) -> str:
    if not value or not _rainbow_enabled():
        return value
    phase = (time.monotonic() % RAINBOW_SECONDS) / RAINBOW_SECONDS
    visible = max(1, sum(1 for char in value if char not in "\r\n"))
    index = 0
    output = []
    for char in value:
        if char in "\r\n":
            output.append(char)
            continue
        hue = (phase + (index / visible) * 0.72) % 1.0
        red, green, blue = (round(channel * 255) for channel in colorsys.hsv_to_rgb(hue, 0.86, 1.0))
        output.append(f"\x1b[38;2;{red};{green};{blue}m{char}")
        index += 1
    output.append("\x1b[0m")
    return "".join(output)


_status_clear_hook = None
_status_rendering = False


def dev_print(*values, sep=" ", end="\n", file=None, flush=False):
    global _status_clear_hook
    output = sep.join(str(value) for value in values)
    target = sys.stdout if file is None else file
    if target is sys.stdout and not _status_rendering and _status_clear_hook is not None:
        _status_clear_hook()
    if target in (sys.stdout, sys.stderr):
        output = _rainbowize(output)
    builtins.print(output, end=end, file=target, flush=flush)


def _windows_launch_snapshot(process_ids: list[int] | None = None) -> dict:
    """Return bounded foreground/window evidence for the active launch.

    This is intentionally a read-only observation. It records windows owned by
    the dev-loop children plus the current foreground/cursor windows, and only
    includes other visible windows when their title looks like a Windows
    Firewall consent dialog. It does not accept or dismiss security prompts.
    """
    if os.name != "nt":
        return {
            "platform": os.name,
            "foreground": None,
            "cursor_window": None,
            "windows": [],
            "firewall_windows": [],
        }

    import ctypes
    from ctypes import wintypes

    user32 = ctypes.windll.user32
    tracked_pids = {int(pid) for pid in (process_ids or []) if pid}
    foreground_hwnd = int(user32.GetForegroundWindow() or 0)
    point = wintypes.POINT()
    user32.GetCursorPos(ctypes.byref(point))
    cursor_hwnd = int(user32.WindowFromPoint(point) or 0)
    firewall_terms = (
        "windows security alert",
        "windows defender firewall",
        "windows firewall",
        "allow public and private",
        "allow access",
    )

    def title_for(hwnd: int) -> str:
        length = int(user32.GetWindowTextLengthW(hwnd))
        if length <= 0:
            return ""
        buffer = ctypes.create_unicode_buffer(min(length + 1, 512))
        user32.GetWindowTextW(hwnd, buffer, len(buffer))
        return buffer.value[:200]

    def pid_for(hwnd: int) -> int:
        pid = wintypes.DWORD()
        user32.GetWindowThreadProcessId(hwnd, ctypes.byref(pid))
        return int(pid.value)

    def record(hwnd: int) -> dict:
        title = title_for(hwnd)
        return {
            "hwnd": hwnd,
            "pid": pid_for(hwnd),
            "title": title,
            "visible": bool(user32.IsWindowVisible(hwnd)),
            "foreground": hwnd == foreground_hwnd,
            "under_cursor": hwnd == cursor_hwnd,
        }

    records: list[dict] = []

    @ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
    def enum_window(hwnd, _lparam):
        hwnd_value = int(hwnd)
        title = title_for(hwnd_value)
        if not title:
            return True
        pid = pid_for(hwnd_value)
        title_lower = title.lower()
        is_firewall = any(term in title_lower for term in firewall_terms)
        tracked_or_active = pid in tracked_pids or hwnd_value in (foreground_hwnd, cursor_hwnd)
        visible_or_foreground = bool(user32.IsWindowVisible(hwnd)) or hwnd_value == foreground_hwnd
        if (tracked_or_active and visible_or_foreground) or is_firewall:
            records.append(record(hwnd_value))
        return True

    user32.EnumWindows(enum_window, 0)
    by_hwnd = {item["hwnd"]: item for item in records}

    def selected(hwnd: int) -> dict | None:
        if not hwnd:
            return None
        return by_hwnd.get(hwnd) or record(hwnd)

    firewall_windows = [
        item for item in records
        if any(term in item["title"].lower() for term in firewall_terms)
    ]
    return {
        "platform": "windows",
        "foreground": selected(foreground_hwnd),
        "cursor_window": selected(cursor_hwnd),
        "cursor_position": {"x": int(point.x), "y": int(point.y)},
        "windows": sorted(records, key=lambda item: item["hwnd"]),
        "firewall_windows": firewall_windows,
    }


def _terminal_file_link(path: str | None) -> str:
    """Render a terminal hyperlink when the host terminal supports OSC 8."""
    if not path:
        return "(none)"
    absolute = Path(path).resolve()
    target = absolute.as_uri()
    return f"\x1b]8;;{target}\x1b\\{absolute}\x1b]8;;\x1b\\"


def launch_owner(requester: str) -> str:
    """Describe the known caller of a launch without guessing for CLI requests."""
    requester = requester.strip()
    if requester == "dashboard":
        return "human · dashboard"
    if not requester or requester in ("cli", "dev-loop-daemon"):
        return "unknown"
    return f"AI · {requester}"


def _set_process_windows_visible(pid: int, visible: bool) -> list[dict]:
    """Hide or show top-level windows owned by one launched child process."""
    if os.name != "nt" or not pid:
        return []
    import ctypes
    from ctypes import wintypes
    from devscripts.dev_loop.agent_windows import is_game_window

    user32 = ctypes.windll.user32
    user32.GetWindowThreadProcessId.argtypes = [
        wintypes.HWND, ctypes.POINTER(wintypes.DWORD)]
    user32.IsWindowVisible.argtypes = [wintypes.HWND]
    user32.GetWindowLongW.argtypes = [wintypes.HWND, ctypes.c_int]
    user32.GetWindowLongW.restype = ctypes.c_long
    user32.GetWindowTextLengthW.argtypes = [wintypes.HWND]
    user32.GetWindowTextW.argtypes = [wintypes.HWND, wintypes.LPWSTR, ctypes.c_int]
    user32.GetClassNameW.argtypes = [wintypes.HWND, wintypes.LPWSTR, ctypes.c_int]
    user32.ShowWindow.argtypes = [wintypes.HWND, ctypes.c_int]
    user32.ShowWindow.restype = wintypes.BOOL
    windows: list[dict] = []
    # Show/restore the game window without activating it, or hide it entirely
    # for headless launches. Never call SetForegroundWindow here.
    show_command = 4 if visible else 0  # SW_SHOWNOACTIVATE / SW_HIDE

    @ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
    def enum_window(hwnd, _lparam):
        hwnd_value = int(hwnd)
        owner = wintypes.DWORD()
        user32.GetWindowThreadProcessId(hwnd, ctypes.byref(owner))
        if int(owner.value) != int(pid):
            return True
        class_name = ctypes.create_unicode_buffer(256)
        title = ctypes.create_unicode_buffer(512)
        user32.GetClassNameW(hwnd, class_name, len(class_name))
        user32.GetWindowTextW(hwnd, title, len(title))
        if not is_game_window(class_name.value, title.value):
            return True
        if visible:
            ex_style = user32.GetWindowLongW(hwnd, -20)  # GWL_EXSTYLE
            if ex_style & 0x00000080:  # WS_EX_TOOLWINDOW
                return True
            if user32.GetWindowTextLengthW(hwnd) <= 0:
                return True
        elif not user32.IsWindowVisible(hwnd):
            return True
        visible_before = bool(user32.IsWindowVisible(hwnd))
        user32.ShowWindow(hwnd, show_command)
        windows.append({
            "hwnd": hwnd_value,
            "pid": int(pid),
            "visible_before": visible_before,
            "visible_requested": bool(visible),
            "visible_after": bool(user32.IsWindowVisible(hwnd)),
        })
        return True

    user32.EnumWindows(enum_window, 0)
    return windows


def _client_main_window(pid: int, require_visible: bool = True) -> tuple[int, str]:
    """Return the largest titled top-level window owned by pid."""
    if os.name != "nt" or not pid:
        return 0, ""
    import ctypes
    from ctypes import wintypes
    from devscripts.dev_loop.agent_windows import is_game_window

    user32 = ctypes.windll.user32
    user32.GetWindowThreadProcessId.argtypes = [wintypes.HWND, ctypes.POINTER(wintypes.DWORD)]
    user32.IsWindowVisible.argtypes = [wintypes.HWND]
    user32.GetWindowLongW.argtypes = [wintypes.HWND, ctypes.c_int]
    user32.GetWindowLongW.restype = ctypes.c_long
    user32.GetWindowTextLengthW.argtypes = [wintypes.HWND]
    user32.GetWindowTextW.argtypes = [wintypes.HWND, wintypes.LPWSTR, ctypes.c_int]
    user32.GetClassNameW.argtypes = [wintypes.HWND, wintypes.LPWSTR, ctypes.c_int]
    user32.GetWindowRect.argtypes = [wintypes.HWND, ctypes.POINTER(wintypes.RECT)]
    candidates: list[tuple[int, int, str]] = []

    @ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
    def enum_window(hwnd, _lparam):
        owner = wintypes.DWORD()
        user32.GetWindowThreadProcessId(hwnd, ctypes.byref(owner))
        if int(owner.value) != int(pid) or (
                require_visible and not user32.IsWindowVisible(hwnd)):
            return True
        ex_style = user32.GetWindowLongW(hwnd, -20)  # GWL_EXSTYLE
        if require_visible and ex_style & 0x00000080:  # WS_EX_TOOLWINDOW
            return True
        length = user32.GetWindowTextLengthW(hwnd)
        if length <= 0:
            return True
        title = ctypes.create_unicode_buffer(length + 1)
        user32.GetWindowTextW(hwnd, title, length + 1)
        class_name = ctypes.create_unicode_buffer(256)
        user32.GetClassNameW(hwnd, class_name, len(class_name))
        if not is_game_window(class_name.value, title.value):
            return True
        rect = wintypes.RECT()
        if not user32.GetWindowRect(hwnd, ctypes.byref(rect)):
            return True
        area = max(0, rect.right - rect.left) * max(0, rect.bottom - rect.top)
        if area > 0:
            candidates.append((area, int(hwnd), title.value))
        return True

    user32.EnumWindows(enum_window, 0)
    if not candidates:
        return 0, ""
    _, hwnd, title = max(candidates)
    return hwnd, title


def focus_client_window(pid: int, show_hidden: bool = False) -> dict:
    """Bring one checkout-owned client window to the foreground.

    Read-only callers (the sampler) never do this; this is launch-side desktop
    control used only when a scenario explicitly asks for a focused acceptance
    run, because an unfocused or occluded client cannot prove the frame gate.
    """
    if os.name != "nt" or not pid:
        return {"focused": False, "reason": "windows only"}
    import ctypes
    from ctypes import wintypes

    user32 = ctypes.windll.user32
    kernel32 = ctypes.windll.kernel32
    user32.IsIconic.argtypes = [wintypes.HWND]
    user32.ShowWindow.argtypes = [wintypes.HWND, ctypes.c_int]
    user32.GetForegroundWindow.restype = wintypes.HWND
    user32.SetForegroundWindow.argtypes = [wintypes.HWND]
    user32.BringWindowToTop.argtypes = [wintypes.HWND]
    user32.SetFocus.argtypes = [wintypes.HWND]
    user32.AttachThreadInput.argtypes = [wintypes.DWORD, wintypes.DWORD, wintypes.BOOL]
    hwnd, title = _client_main_window(pid, require_visible=not show_hidden)
    if not hwnd:
        return {"focused": False, "reason": "no titled window"}
    if show_hidden:
        # Explicit focus_client scenario only: reveal the checkout-owned hidden
        # client without activation, then let the focus guard foreground it.
        user32.SetWindowLongW.argtypes = [wintypes.HWND, ctypes.c_int, ctypes.c_long]
        user32.SetWindowLongW.restype = ctypes.c_long
        ex_style = user32.GetWindowLongW(hwnd, -20)
        user32.SetWindowLongW(hwnd, -20, (ex_style | 0x40000) & ~0x80)
        user32.ShowWindow(hwnd, 4)  # SW_SHOWNOACTIVATE
    if user32.IsIconic(hwnd):
        user32.ShowWindow(hwnd, 9)  # SW_RESTORE
    foreground = user32.GetForegroundWindow()
    if int(foreground or 0) == hwnd:
        return {"focused": True, "hwnd": hwnd, "title": title, "reason": "already foreground"}
    focused = bool(user32.SetForegroundWindow(hwnd))
    if not focused or int(user32.GetForegroundWindow() or 0) != hwnd:
        # Windows can refuse a foreground change from a background process.
        # First share the foreground thread's input state; if that is still
        # refused, a single Alt keystroke resets the foreground lock, which is
        # the documented unattended workaround.
        current_thread = kernel32.GetCurrentThreadId()
        foreground_thread = user32.GetWindowThreadProcessId(foreground, None) if foreground else 0
        attached = False
        if foreground_thread and foreground_thread != current_thread:
            attached = bool(user32.AttachThreadInput(current_thread, foreground_thread, True))
        try:
            user32.SetForegroundWindow(hwnd)
        finally:
            if attached:
                user32.AttachThreadInput(current_thread, foreground_thread, False)
    if int(user32.GetForegroundWindow() or 0) != hwnd:
        try:
            user32.keybd_event(0x12, 0, 0, 0)  # VK_MENU down
            user32.keybd_event(0x12, 0, 2, 0)  # VK_MENU up
            user32.SetForegroundWindow(hwnd)
        except Exception:
            pass
    if show_hidden and int(user32.GetForegroundWindow() or 0) != hwnd:
        try:
            # Explicit focused-acceptance scenario only: activate a client that
            # was created hidden for background agents.
            user32.ShowWindow(hwnd, 5)  # SW_SHOW
            user32.BringWindowToTop(hwnd)
            switch = getattr(user32, "SwitchToThisWindow", None)
            if switch is not None:
                switch.argtypes = [wintypes.HWND, wintypes.BOOL]
                switch(hwnd, True)
            target_thread = user32.GetWindowThreadProcessId(hwnd, None)
            current_thread = kernel32.GetCurrentThreadId()
            attached = False
            if target_thread and target_thread != current_thread:
                attached = bool(user32.AttachThreadInput(
                    current_thread, target_thread, True))
            try:
                user32.SetForegroundWindow(hwnd)
                user32.SetFocus(hwnd)
            finally:
                if attached:
                    user32.AttachThreadInput(current_thread, target_thread, False)
        except Exception:
            pass
    focused = int(user32.GetForegroundWindow() or 0) == hwnd
    return {"focused": focused, "hwnd": hwnd, "title": title,
            "reason": "SetForegroundWindow" if focused else "foreground refused"}


def start_focus_guard(pid: int, interval: float = 0.25, show_hidden: bool = False):
    """Keep the client window in the foreground until the returned event is set."""
    stop = threading.Event()
    state: dict = {"pid": pid, "attempts": 0, "refocuses": 0,
                   "focused_once_utc": None, "title": "", "hwnd": 0}
    if os.name != "nt" or not pid:
        return None, stop, state

    def run() -> None:
        while not stop.is_set():
            try:
                hwnd, title = _client_main_window(pid, require_visible=not show_hidden)
                if hwnd and int(ctypes.windll.user32.GetForegroundWindow() or 0) != hwnd:
                    state["attempts"] += 1
                    outcome = focus_client_window(pid, show_hidden=show_hidden)
                    state["last_reason"] = str(outcome.get("reason", ""))
                    if outcome.get("focused"):
                        state["refocuses"] += 1
                        state["hwnd"] = outcome.get("hwnd", 0)
                        state["title"] = outcome.get("title", "")
                        if not state["focused_once_utc"]:
                            state["focused_once_utc"] = utc_now()
                elif hwnd and not state["focused_once_utc"]:
                    state["hwnd"] = hwnd
                    state["title"] = title
                    state["focused_once_utc"] = utc_now()
            except Exception:
                pass
            stop.wait(interval)

    thread = threading.Thread(target=run, name="perf-gate-focus", daemon=True)
    thread.start()
    return thread, stop, state


# All development-loop and build-child output uses the same five-second
# moving rainbow when attached to a real terminal.
print = dev_print


def allowed_dev_maps(profile: dict) -> list[str]:
    configured = profile.get("allowed_maps_file", str(DEFAULT_MAP_POOL_PATH))
    path = Path(configured)
    if not path.is_absolute():
        path = ROOT / path
    try:
        data = read_json(path)
    except (OSError, json.JSONDecodeError) as error:
        raise RuntimeError(f"cannot read allowed map pool {path}: {error}") from error
    maps = data.get("maps") if isinstance(data, dict) else None
    if not isinstance(maps, list):
        raise RuntimeError(f"allowed map pool has no maps array: {path}")
    result = [str(item).strip() for item in maps if isinstance(item, str) and item.strip()]
    if not result:
        raise RuntimeError(f"allowed map pool is empty: {path}")
    return result


def create_shared_events_path() -> str:
    return runtime_create_shared_events_path()


def utc_now() -> str:
    return runtime_utc_now()


def _utc_age_seconds(stamp: object, now: datetime.datetime | None = None) -> float | None:
    try:
        text = str(stamp or "").strip()
        if not text:
            return None
        parsed = datetime.datetime.fromisoformat(text.replace("Z", "+00:00"))
        if parsed.tzinfo is None:
            parsed = parsed.replace(tzinfo=datetime.timezone.utc)
        current = now or datetime.datetime.now(datetime.timezone.utc)
        return max(0.0, (current - parsed).total_seconds())
    except (TypeError, ValueError):
        return None


def executable_identity(path: Path) -> dict:
    return runtime_executable_identity(path)


def select_dev_map(profile: dict, requested_map: str = "") -> str:
    maps = allowed_dev_maps(profile)
    if requested_map:
        requested_map = requested_map.strip()
        # A launch mode's explicit map is an operator choice, so it may be
        # outside the generic rotation pool. Keep the safety check by requiring
        # the actual map asset to exist before allowing the override.
        requested_asset = ROOT / "assets" / "maps" / f"{requested_map}.glb"
        if requested_map in maps or requested_asset.is_file():
            return requested_map
        print(f"[DEV] launch-mode map {requested_map} has no map asset; using {maps[0]}")
        return maps[0]
    selection = str(profile.get("map_selection", "configured")).lower()
    configured = str(profile.get("map", "")).strip()
    if selection == "random":
        return random.choice(maps)
    if configured in maps:
        return configured
    print(f"[DEV] configured map {configured or '(empty)'} is not allowed; using {maps[0]}")
    return maps[0]


def file_signature(path: Path):
    try:
        stat = path.stat()
        return (stat.st_mtime_ns, stat.st_size)
    except OSError:
        return None


_MODULE_WATCH_CACHE: dict[str, object] = {"signature": None, "paths": frozenset()}


def watched_module_source_paths() -> frozenset[Path]:
    """Module-owned translation units that the running ModuleHost builds.

    The catalog, not a filename suffix, decides what the cold EXE watcher
    ignores. A shared-with-host migration source stays in this set too: its
    edits must still start a module generation, not an EXE build.
    """
    catalog_path = ROOT / "config" / "modules" / "modules.json"
    signature = file_signature(catalog_path)
    if _MODULE_WATCH_CACHE["signature"] != signature:
        try:
            catalog = read_catalog(ROOT)
            paths = module_source_paths(ROOT, catalog, watch_excluded=True)
        except (OSError, ValueError):
            paths = set()
        _MODULE_WATCH_CACHE["signature"] = signature
        _MODULE_WATCH_CACHE["paths"] = frozenset(path.resolve() for path in paths)
    return _MODULE_WATCH_CACHE["paths"]  # type: ignore[return-value]


def snapshot_inputs() -> dict[str, tuple[int, int] | None]:
    result = {}
    result.update(snapshot_watch_files())
    result.update(snapshot_watch_directories())
    return result


def changed_input_paths(previous: dict[str, tuple[int, int] | None],
                        current: dict[str, tuple[int, int] | None]) -> list[str]:
    """Return paths whose signature changed, including additions/removals."""
    paths = [path for path, signature in current.items()
             if previous.get(path) != signature]
    paths.extend(path for path in previous if path not in current)
    return sorted(set(paths))


_OWNER_RESOLVER: OwnerResolver | None = None


def source_target_for_path(path_text: str) -> str:
    """Classify one watched file as a cold EXE input or a game-DLL input.

    .cpp files use the same owner resolver as source_manifest.py. Headers under
    src/host are ABI/cold until the boundary is versioned; other game headers
    rebuild the game generation. External, build, and resource inputs are cold.
    """
    global _OWNER_RESOLVER
    path = Path(path_text)
    try:
        relative = path.resolve().relative_to(ROOT.resolve()).as_posix()
    except (OSError, ValueError):
        return "cold"
    if relative.startswith(("external/", "include/", "tools/")):
        return "cold"
    if relative.startswith("src/host/"):
        return "cold"
    if path.suffix.lower() in {".h", ".hh", ".hpp", ".hxx", ".inl", ".ipp"}:
        return "game" if relative.startswith("src/") else "cold"
    if path.suffix.lower() in {".c", ".rc"}:
        return "cold"
    if path.suffix.lower() not in {".cc", ".cpp", ".cxx"}:
        return "cold"
    try:
        if _OWNER_RESOLVER is None:
            _OWNER_RESOLVER = OwnerResolver(ROOT)
        owner, _ = _OWNER_RESOLVER.resolve(relative)
    except (OSError, ValueError):
        owner = ""
    if owner == "game":
        return "game"
    if owner == "unresolved" and relative.startswith("src/"):
        return "game"
    return "cold"


def classify_changed_paths(paths: list[str]) -> tuple[set[str], list[dict]]:
    """Return targets and a compact build-decision record for changed files."""
    targets: set[str] = set()
    rows: list[dict] = []
    for path_text in paths:
        target = source_target_for_path(path_text)
        targets.add(target)
        try:
            relative = Path(path_text).resolve().relative_to(ROOT.resolve()).as_posix()
        except (OSError, ValueError):
            relative = path_text
        rows.append({"path": relative, "target": target})
    return targets, rows


def snapshot_watch_files() -> dict[str, tuple[int, int] | None]:
    return {str(path): file_signature(path) for path in WATCH_FILES}


def snapshot_watch_directories() -> dict[str, tuple[int, int] | None]:
    result = {}
    module_sources = watched_module_source_paths()
    for directory in WATCH_DIRECTORIES:
        if not directory.is_dir():
            continue
        for path in directory.rglob("*"):
            if path.is_file() and path.suffix.lower() in WATCH_EXTENSIONS:
                # Module-owned translation units are excluded from the EXE by
                # the module catalog and are watched by the running ModuleHost
                # instead. The suffix check remains a safety net for entry
                # files that are not yet cataloged.
                if path.resolve() in module_sources:
                    continue
                result[str(path)] = file_signature(path)
    return result


def snapshot_watch_subtree(directory: Path) -> dict[str, tuple[int, int] | None]:
    """Index only a newly-created subtree reported by the OS watcher."""
    result: dict[str, tuple[int, int] | None] = {}
    if not directory.is_dir():
        return result
    module_sources = watched_module_source_paths()
    for path in directory.rglob("*"):
        if not path.is_file() or path.suffix.lower() not in WATCH_EXTENSIONS:
            continue
        resolved = path.resolve()
        if resolved in module_sources:
            continue
        result[str(path)] = file_signature(path)
    return result


class DirectoryChangeNotifications:
    """Path-level Windows subtree notifications for build-input directories.

    FindFirstChangeNotification only says that *something* changed. The old
    consumer responded by recursively statting every watched directory. Use
    ReadDirectoryChangesW instead so ordinary edits update only their paths;
    a full rescan is reserved for notification overflow or watcher failure.
    """

    FILE_NOTIFY_CHANGE_FILE_NAME = 0x00000001
    FILE_NOTIFY_CHANGE_DIR_NAME = 0x00000002
    FILE_NOTIFY_CHANGE_SIZE = 0x00000008
    FILE_NOTIFY_CHANGE_LAST_WRITE = 0x00000010
    FILE_ACTION_ADDED = 1
    FILE_ACTION_REMOVED = 2
    FILE_ACTION_MODIFIED = 3
    FILE_ACTION_RENAMED_OLD_NAME = 4
    FILE_ACTION_RENAMED_NEW_NAME = 5
    WAIT_OBJECT_0 = 0
    INVALID_HANDLE_VALUE = ctypes.c_void_p(-1).value
    FILE_LIST_DIRECTORY = 0x0001
    FILE_SHARE_READ = 0x0001
    FILE_SHARE_WRITE = 0x0002
    FILE_SHARE_DELETE = 0x0004
    OPEN_EXISTING = 3
    FILE_FLAG_BACKUP_SEMANTICS = 0x02000000
    ERROR_OPERATION_ABORTED = 995
    ERROR_NOTIFY_ENUM_DIR = 1022

    def __init__(self, directories: tuple[Path, ...]):
        self.changed = threading.Event()
        self.stop_event = threading.Event()
        self.threads: list[threading.Thread] = []
        self.available = os.name == "nt"
        self.failed = threading.Event()
        self.directories = directories
        self._lock = threading.Lock()
        self._pending_paths: set[tuple[str, int]] = set()
        self._rescan_required = False
        self._handles: list[int] = []
        self.failure_details: list[str] = []

    def start(self) -> None:
        if not self.available:
            return
        try:
            kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
            from ctypes import wintypes

            kernel32.CreateFileW.argtypes = [
                wintypes.LPCWSTR, wintypes.DWORD, wintypes.DWORD,
                ctypes.c_void_p, wintypes.DWORD, wintypes.DWORD,
                wintypes.HANDLE]
            kernel32.CreateFileW.restype = wintypes.HANDLE
            kernel32.ReadDirectoryChangesW.argtypes = [
                wintypes.HANDLE, ctypes.c_void_p, wintypes.DWORD,
                wintypes.BOOL, wintypes.DWORD,
                ctypes.POINTER(wintypes.DWORD), ctypes.c_void_p,
                ctypes.c_void_p]
            kernel32.ReadDirectoryChangesW.restype = wintypes.BOOL
            kernel32.CancelIoEx.argtypes = [wintypes.HANDLE, ctypes.c_void_p]
            kernel32.CancelIoEx.restype = wintypes.BOOL
            kernel32.CloseHandle.argtypes = [wintypes.HANDLE]
            kernel32.CloseHandle.restype = wintypes.BOOL
            self.kernel32 = kernel32
        except (AttributeError, ImportError, OSError) as error:
            self.available = False
            self.failure_details.append(f"ReadDirectoryChangesW unavailable: {error}")
            return

        started = 0
        for directory in self.directories:
            if not directory.is_dir():
                continue
            thread = threading.Thread(
                target=self._watch_directory,
                args=(directory,),
                name=f"dev-loop-watch-{directory.name}",
                daemon=True,
            )
            thread.start()
            self.threads.append(thread)
            started += 1
        self.available = started > 0

    def _watch_directory(self, directory: Path) -> None:
        flags = (self.FILE_NOTIFY_CHANGE_FILE_NAME | self.FILE_NOTIFY_CHANGE_DIR_NAME
                 | self.FILE_NOTIFY_CHANGE_SIZE | self.FILE_NOTIFY_CHANGE_LAST_WRITE)
        handle = self.kernel32.CreateFileW(
            str(directory), self.FILE_LIST_DIRECTORY,
            self.FILE_SHARE_READ | self.FILE_SHARE_WRITE | self.FILE_SHARE_DELETE,
            None, self.OPEN_EXISTING, self.FILE_FLAG_BACKUP_SEMANTICS, None)
        if not handle or handle == self.INVALID_HANDLE_VALUE:
            self.failure_details.append(
                f"cannot watch {directory}: WinError {ctypes.get_last_error()}")
            self.failed.set()
            return
        with self._lock:
            self._handles.append(handle)
        try:
            from ctypes import wintypes

            buffer = ctypes.create_string_buffer(64 * 1024)
            bytes_returned = wintypes.DWORD()
            while not self.stop_event.is_set():
                ok = self.kernel32.ReadDirectoryChangesW(
                    handle, ctypes.byref(buffer), len(buffer), True, flags,
                    ctypes.byref(bytes_returned), None, None)
                if not ok:
                    error = ctypes.get_last_error()
                    if self.stop_event.is_set() or error == self.ERROR_OPERATION_ABORTED:
                        return
                    if error == self.ERROR_NOTIFY_ENUM_DIR:
                        self._require_rescan()
                        self.changed.set()
                        continue
                    self.failure_details.append(
                        f"watch failed for {directory}: WinError {error}")
                    self.failed.set()
                    return
                if bytes_returned.value == 0:
                    # Windows reports a zero-byte completion when the change
                    # buffer overflowed; reconstruct the index before building.
                    self._require_rescan()
                    self.changed.set()
                    continue
                offset = 0
                while offset + 12 <= bytes_returned.value:
                    next_offset, action, name_bytes = struct.unpack_from(
                        "<III", buffer.raw, offset)
                    if name_bytes % 2 or offset + 12 + name_bytes > bytes_returned.value:
                        self._require_rescan()
                        break
                    relative_name = ctypes.wstring_at(
                        ctypes.addressof(buffer) + offset + 12, name_bytes // 2)
                    changed_path = str(directory / relative_name)
                    with self._lock:
                        self._pending_paths.add((changed_path, int(action)))
                    if next_offset == 0:
                        break
                    if next_offset < 12 or offset + next_offset > bytes_returned.value:
                        self._require_rescan()
                        break
                    offset += next_offset
                self.changed.set()
        finally:
            with self._lock:
                if handle in self._handles:
                    self._handles.remove(handle)
            self.kernel32.CloseHandle(handle)

    def _require_rescan(self) -> None:
        with self._lock:
            self._rescan_required = True

    def take_changes(self) -> tuple[list[tuple[str, int]], bool]:
        with self._lock:
            paths = sorted(self._pending_paths)
            self._pending_paths.clear()
            rescan = self._rescan_required
            self._rescan_required = False
        return paths, rescan

    def close(self) -> None:
        self.stop_event.set()
        with self._lock:
            handles = list(self._handles)
        for handle in handles:
            try:
                self.kernel32.CancelIoEx(handle, None)
            except (AttributeError, OSError):
                pass
        for thread in self.threads:
            thread.join(timeout=2.0)


def find_ccache() -> str | None:
    configured = os.environ.get("MIMITA_CCACHE")
    if configured and Path(configured).is_file():
        return configured
    found = shutil.which("ccache")
    return found


def dev_loop_process_inventory(checkout_root: Path = ROOT) -> list[dict]:
    """Find live daemon processes for one checkout using native Win32 data."""
    return checkout_dev_loop_processes(
        checkout_root, Path(sys.executable).resolve().parent)


def existing_dev_loop_pids(checkout_root: Path = ROOT) -> list[int]:
    """Find other dev-loop processes for this checkout; fail closed on scan errors."""
    if os.name != "nt":
        return []
    try:
        processes = dev_loop_process_inventory(checkout_root)
    except (OSError, RuntimeError) as error:
        raise SystemExit(
            f"[DEV] cannot verify whether a dev-loop daemon already runs: {error}; "
            "refusing to start a duplicate") from error
    return [int(process["pid"]) for process in processes
            if int(process.get("pid") or 0) != os.getpid()]


def existing_dashboard_pid() -> int:
    """Find an already-visible dashboard for this checkout."""
    if os.name != "nt":
        return 0
    script_text = str(Path(__file__).resolve()).replace("/", "\\").lower()
    try:
        processes = windows_process_inventory({"python.exe", "pythonw.exe"})
    except OSError:
        return 0
    for process in processes:
        pid = int(process.get("pid") or 0)
        command_line = process.get("command_line")
        if command_line is None:
            continue
        normalized_command = str(command_line).replace("/", "\\").casefold()
        if (pid != os.getpid() and script_text in normalized_command
                and "--daemon" not in normalized_command
                and ("--dashboard" in normalized_command
                     or "--dev-loop-role=dashboard" in normalized_command
                     or "--dev-loop-role dashboard" in normalized_command)):
            return pid
    return 0


def windows_process_identity(pid: int, fresh: bool = False,
                             timeout_seconds: float = 3.0) -> dict | None:
    """Read identity data for one Windows process without changing it.

    Results are cached for a short TTL so that bursty status renders do not spawn
    a helper process per render (see the process-identity polling-cost contract).
    Pass ``fresh=True`` to bypass the cache, for example right after a stop.
    """
    if os.name != "nt" or not pid:
        return None
    now = time.monotonic()
    cached = None if fresh else _PROCESS_IDENTITY_CACHE.get(pid)
    if cached is not None and now - cached[0] < _PROCESS_IDENTITY_TTL_SECONDS:
        return cached[1]
    try:
        matches = windows_process_inventory(pids={int(pid)})
        value = matches[0] if matches else None
    except (OSError, ValueError):
        value = None
    identity = value if isinstance(value, dict) else None
    _PROCESS_IDENTITY_CACHE[pid] = (now, identity)
    return identity


def checkout_mimita_processes(*, strict: bool = False) -> list[dict]:
    """List MiMITA executables under this checkout with stable process identity."""
    if os.name != "nt":
        if strict:
            raise RuntimeError("MiMITA process discovery is available on Windows only")
        return []
    try:
        import psutil
    except ImportError:
        psutil = None
    if psutil is not None:
        checkout_root = ROOT.resolve()
        processes = []
        try:
            for process in psutil.process_iter(("pid", "name")):
                try:
                    info = process.info
                    if str(info.get("name") or "").casefold() != "mimita.exe":
                        continue
                    executable = process.exe()
                    if not executable:
                        continue
                    try:
                        Path(executable).resolve().relative_to(checkout_root)
                    except (OSError, ValueError):
                        continue
                    command_line = process.cmdline()
                    processes.append({
                        "pid": int(info["pid"]),
                        "executable": executable,
                        "command_line": subprocess.list2cmdline(command_line),
                        "process_started_utc": datetime.datetime.fromtimestamp(
                            process.create_time(), datetime.timezone.utc
                        ).isoformat(timespec="microseconds").replace("+00:00", "Z"),
                    })
                except psutil.NoSuchProcess:
                    continue
                except psutil.ZombieProcess:
                    continue
                except psutil.AccessDenied as error:
                    if strict:
                        raise RuntimeError(
                            f"MiMITA process identity unavailable for PID "
                            f"{process.pid}: {error}"
                        ) from error
            return processes
        except psutil.Error as error:
            if strict:
                raise RuntimeError(f"MiMITA process scan failed: {error}") from error
            return []
    try:
        checkout_root = ROOT.resolve()
        processes = []
        for item in windows_process_inventory():
            executable = str(item.get("executable") or "")
            try:
                Path(executable).resolve().relative_to(checkout_root)
            except (OSError, ValueError):
                continue
            processes.append(item)
        return processes
    except OSError as error:
        if strict:
            raise RuntimeError(f"MiMITA process scan failed: {error}") from error
        return []


def acquire_dev_loop_lock() -> int:
    """Allow exactly one dev-loop daemon for this checkout."""
    DEV_ROOT.mkdir(parents=True, exist_ok=True)
    existing = existing_dev_loop_pids()
    if existing:
        joined = ", ".join(str(pid) for pid in existing)
        raise SystemExit(
            f"[DEV] another dev-loop is already running for this checkout "
            f"(PID {joined}); close it before starting a new one"
        )
    try:
        descriptor = os.open(
            str(LOCK_PATH), os.O_CREAT | os.O_EXCL | os.O_WRONLY
        )
    except FileExistsError:
        owner = "unknown"
        try:
            owner = LOCK_PATH.read_text(encoding="ascii").strip() or owner
            owner_pid = int(owner)
        except (OSError, ValueError):
            raise SystemExit(
                f"[DEV] cannot verify the owner of {LOCK_PATH}; preserving it"
            )
        if pid_alive(owner_pid):
            raise SystemExit(
                f"[DEV] dev-loop already running for this checkout (PID {owner_pid})"
            )
        else:
            try:
                LOCK_PATH.unlink()
            except OSError as error:
                raise SystemExit(
                    f"[DEV] another dev-loop owns {LOCK_PATH}: {error}"
                ) from error
            return acquire_dev_loop_lock()
    os.write(descriptor, str(os.getpid()).encode("ascii"))
    os.close(descriptor)
    return os.getpid()


def release_dev_loop_lock(owner_pid: int) -> None:
    try:
        if LOCK_PATH.read_text(encoding="ascii").strip() == str(owner_pid):
            LOCK_PATH.unlink()
    except (FileNotFoundError, OSError):
        pass


def load_profile(name: str) -> dict:
    path = Path(name)
    if path.suffix.lower() != ".json":
        path = PROFILE_ROOT / (name + ".json")
    if not path.is_absolute():
        path = ROOT / path
    if not path.is_file():
        raise SystemExit(f"[DEV] profile not found: {path}")
    profile = read_json(path)
    profile["_path"] = str(path)
    return profile


def load_launch_mode(mode_id: str) -> dict:
    """Load the small JSON table that maps dev-loop mode numbers to args."""
    try:
        config = read_json(LAUNCH_MODE_PATH)
    except (OSError, json.JSONDecodeError) as error:
        raise SystemExit(f"[DEV] launch-mode config invalid {LAUNCH_MODE_PATH}: {error}") from error
    modes = config.get("modes") if isinstance(config, dict) else None
    mode = modes.get(str(mode_id)) if isinstance(modes, dict) else None
    if not isinstance(mode, dict):
        available = ", ".join(sorted(modes.keys())) if isinstance(modes, dict) else "(none)"
        raise SystemExit(f"[DEV] unknown launch mode {mode_id}; available: {available}")
    for key in ("server_args", "client_args"):
        if not isinstance(mode.get(key, []), list) or not all(
            isinstance(value, (str, int, float)) for value in mode.get(key, [])
        ):
            raise SystemExit(f"[DEV] launch mode {mode_id} has invalid {key}")
    return mode


def launch_mode_table() -> list[tuple[str, str]]:
    """Return `(id, name)` launch modes in display order for the dashboard picker."""
    try:
        config = read_json(LAUNCH_MODE_PATH)
    except (OSError, json.JSONDecodeError):
        return []
    modes = config.get("modes") if isinstance(config, dict) else None
    if not isinstance(modes, dict):
        return []
    ordered = sorted(
        modes,
        key=lambda value: (
            not bool(modes[value].get("clients")) if isinstance(modes[value], dict) else True,
            not str(value).isdigit(),
            int(str(value)) if str(value).isdigit() else str(value),
        ),
    )
    table: list[tuple[str, str]] = []
    for mode_id in ordered:
        mode = modes[mode_id]
        name = str(mode.get("name", "unnamed")) if isinstance(mode, dict) else "unnamed"
        table.append((str(mode_id), name))
    return table


def published_builds() -> list[Path]:
    return discover_published_builds(BUILD_ROOT)


def newest_valid_published_build() -> str | None:
    """Return the folder selector for the newest fully verified artifact."""
    selected = newest_valid_build(BUILD_ROOT, executable_identity)
    return selected[1] if selected else None


def newest_published_build() -> str | None:
    """Return the newest disk artifact even when identity validation fails."""
    candidates = published_builds()
    return candidates[0].name if candidates else None


def build_artifact_id(now: datetime.datetime | None = None) -> tuple[str, str]:
    """Return a canonical UTC ID and its Windows-safe artifact folder name."""
    return make_build_artifact_id(now, BUILD_ROOT)


def _executable_snapshot_is_valid(path: Path) -> tuple[bool, str, str]:
    return runtime_executable_snapshot_is_valid(path)


def _copy_verified_executable(source: Path, destination: Path) -> None:
    """Copy a linked EXE atomically and reject an unstable/zero-filled copy."""
    last_reason = "unknown"
    for attempt in range(10):
        source_ok, source_reason, source_hash = _executable_snapshot_is_valid(source)
        if source_ok:
            # A second read catches a linker/antivirus still changing the file
            # after the build process reports success.
            _, _, source_hash_again = _executable_snapshot_is_valid(source)
            if source_hash_again != source_hash:
                last_reason = "source executable changed while being copied"
            else:
                temporary = destination.with_suffix(destination.suffix + ".tmp")
                shutil.copyfile(source, temporary)
                destination_ok, destination_reason, destination_hash = (
                    _executable_snapshot_is_valid(temporary)
                )
                if destination_ok and destination_hash == source_hash:
                    os.replace(temporary, destination)
                    return
                last_reason = (
                    f"published copy invalid ({destination_reason}) or hash mismatch"
                )
                try:
                    temporary.unlink()
                except FileNotFoundError:
                    pass
        else:
            last_reason = f"source executable invalid ({source_reason})"
        time.sleep(0.2 * (attempt + 1))
    raise RuntimeError(f"refusing to publish unstable executable: {last_reason}")


def stable_launch_matches(build_exe: Path) -> bool:
    """Return true when the fixed launch path is the exact published bundle."""
    try:
        if not os.path.samefile(STABLE_LAUNCH_EXE, build_exe):
            return False
        return all(
            os.path.samefile(STABLE_LAUNCH_DIR / name, build_exe.parent / name)
            for name in RUNTIME_DLLS
        )
    except OSError:
        return False


def stage_stable_launch(build_exe: Path,
                        expected_sha256: str) -> tuple[Path, dict]:
    """Stage one immutable artifact, copying only hardlink-denied files."""
    source_root = BUILD_ROOT.resolve()
    resolved_exe = build_exe.resolve()
    if not resolved_exe.is_relative_to(source_root):
        raise RuntimeError(f"refusing stable launch from outside published builds: {build_exe}")

    valid, reason, digest = _executable_snapshot_is_valid(resolved_exe)
    if not valid or digest != expected_sha256:
        raise RuntimeError(
            f"published artifact changed before stable launch staging ({reason})"
        )

    DEV_ROOT.mkdir(parents=True, exist_ok=True)
    stage_dir = DEV_ROOT / f".current-stage-{os.getpid()}-{uuid.uuid4().hex[:8]}"
    stage_dir.mkdir()
    copy_fallback_files: list[str] = []
    copy_fallback_bytes = 0

    def stage_file(source: Path, destination: Path) -> None:
        nonlocal copy_fallback_bytes
        try:
            os.link(source, destination)
            return
        except OSError as error:
            if os.name != "nt" or getattr(error, "winerror", None) != 5:
                raise
        shutil.copyfile(source, destination)
        if (source.stat().st_size != destination.stat().st_size
                or not filecmp.cmp(source, destination, shallow=False)):
            raise RuntimeError(
                f"stable launch copy failed byte verification: {source.name}"
            )
        copy_fallback_files.append(source.name)
        copy_fallback_bytes += source.stat().st_size

    try:
        stage_file(resolved_exe, stage_dir / "mimita.exe")
        for name in RUNTIME_DLLS:
            source_dll = resolved_exe.parent / name
            if not source_dll.is_file():
                raise RuntimeError(f"published artifact is missing runtime DLL: {source_dll}")
            stage_file(source_dll, stage_dir / name)

        staged_identity = executable_identity(stage_dir / "mimita.exe")
        if not staged_identity.get("valid") or staged_identity.get("sha256") != expected_sha256:
            raise RuntimeError("stable launch staging failed executable identity verification")
        return stage_dir, {
            "staging_strategy": ("verified_copy_fallback" if copy_fallback_files
                                 else "hardlink"),
            "copy_fallback_files": copy_fallback_files,
            "copy_fallback_bytes": copy_fallback_bytes,
            "sha256": staged_identity.get("sha256", ""),
        }
    except Exception:
        try:
            if stage_dir.resolve().parent == DEV_ROOT.resolve():
                shutil.rmtree(stage_dir, ignore_errors=True)
        except OSError:
            pass
        raise


def _replace_with_retry(source: Path, destination: Path,
                        timeout: float = 10.0) -> None:
    """Rename while Windows releases handles held by a just-finished build."""
    deadline = time.monotonic() + timeout
    while True:
        try:
            os.replace(source, destination)
            return
        except PermissionError:
            if time.monotonic() >= deadline:
                raise
            time.sleep(0.25)


def activate_stable_launch(stage_dir: Path) -> Path:
    """Atomically point the constant firewall path at a staged build."""
    resolved_dev_root = DEV_ROOT.resolve()
    resolved_stage = stage_dir.resolve()
    if resolved_stage.parent != resolved_dev_root:
        raise RuntimeError(f"refusing to activate launch staging outside {DEV_ROOT}")
    if STABLE_LAUNCH_DIR.is_symlink() or (
            STABLE_LAUNCH_DIR.exists() and
            STABLE_LAUNCH_DIR.resolve().parent != resolved_dev_root):
        raise RuntimeError(f"refusing to replace unexpected stable launch path: {STABLE_LAUNCH_DIR}")

    backup_dir = DEV_ROOT / f".current-previous-{os.getpid()}-{uuid.uuid4().hex[:8]}"
    moved_old = False
    try:
        if STABLE_LAUNCH_DIR.exists():
            # Windows can keep the executable directory locked briefly after
            # taskkill reports success or while AV scans the new bundle. Retry
            # both swaps while the OS releases those handles; never fall back
            # to deleting the live path.
            _replace_with_retry(STABLE_LAUNCH_DIR, backup_dir)
            moved_old = True
        _replace_with_retry(stage_dir, STABLE_LAUNCH_DIR)
    except Exception:
        if moved_old and backup_dir.exists() and not STABLE_LAUNCH_DIR.exists():
            os.replace(backup_dir, STABLE_LAUNCH_DIR)
        raise

    invalidate_executable_identity(STABLE_LAUNCH_EXE)
    if moved_old and backup_dir.resolve().parent == resolved_dev_root:
        shutil.rmtree(backup_dir, ignore_errors=True)
    return STABLE_LAUNCH_EXE


def publish_build(artifact_id: str, folder_name: str, source_generation: int,
                  mode: str, source_at_start: dict | None = None,
                  source_at_publish: dict | None = None,
                  request_ids: list[str] | None = None) -> Path:
    source_exe = ROOT / "mimita.exe"
    if not source_exe.is_file():
        raise RuntimeError("build succeeded but mimita.exe was not produced")

    destination = BUILD_ROOT / folder_name
    destination.mkdir(parents=True, exist_ok=False)
    try:
        _copy_verified_executable(source_exe, destination / "mimita.exe")

        runtime_sources = {name: ROOT / name for name in RUNTIME_DLLS}
        try:
            compiler_dir = Path(resolve_compiler()).parent
            runtime_sources.update({
                "libgcc_s_seh-1.dll": compiler_dir / "libgcc_s_seh-1.dll",
                "libstdc++-6.dll": compiler_dir / "libstdc++-6.dll",
                "libwinpthread-1.dll": compiler_dir / "libwinpthread-1.dll",
            })
            runtime_sources["glfw3.dll"] = Path(resolve_glfw_lib()) / "glfw3.dll"
        except FileNotFoundError:
            pass

        for name in RUNTIME_DLLS:
            source = runtime_sources[name]
            if source.is_file():
                shutil.copy2(source, destination / name)
            else:
                print(f"[DEV] published build missing runtime DLL: {source}")

        published_identity = executable_identity(destination / "mimita.exe")
        metadata = {
            "artifact_id": artifact_id,
            "build_id": f"{artifact_id}:{published_identity.get('sha256', '')}",
            "created_utc": artifact_id,
            "sha256": published_identity.get("sha256", ""),
            "source_generation": source_generation,
            "build_mode": mode,
            "executable": str(destination / "mimita.exe"),
            "source_at_build_start": source_at_start or {},
            "source_at_publish": source_at_publish or {},
            "source_changed_during_build": (source_at_start or {}) != (source_at_publish or {}),
            "request_ids": list(request_ids or []),
        }
        if not published_identity.get("valid"):
            raise RuntimeError(
                "refusing to publish invalid executable: "
                f"{published_identity.get('validation') or 'identity validation failed'}"
            )
        (destination / "build-identity.json").write_text(
            json.dumps(metadata, indent=2) + "\n", encoding="utf-8"
        )
    except Exception:
        shutil.rmtree(destination, ignore_errors=True)
        raise

    for old in published_builds()[KEEP_BUILDS:]:
        shutil.rmtree(old, ignore_errors=True)
    return destination


class DevLoop:
    def __init__(
        self,
        profile: dict,
        auto_restart: bool,
        launch_mode: str | None = None,
        launch_visibility: str | None = None,
        hot_client: bool = False,
    ):
        self.profile = profile
        self.hot_client = bool(hot_client)
        self.build_trigger_mode = str(
            os.environ.get("MIMITA_BUILD_TRIGGER_MODE", "batch")
        ).strip().lower()
        if self.build_trigger_mode not in {"batch", "auto"}:
            raise SystemExit(
                "MIMITA_BUILD_TRIGGER_MODE must be 'batch' or 'auto'"
            )
        try:
            self.max_mimita_processes = max(1, int(profile.get("max_mimita_processes", 1)))
        except (TypeError, ValueError):
            self.max_mimita_processes = 1
        self.launch_mode_id = str(
            launch_mode if launch_mode is not None
            else profile.get("launch_mode", 1)
        )
        self.launch_mode = load_launch_mode(self.launch_mode_id)
        self.runtime_manager = RuntimeManager(ROOT, self._resolve_runtime_build)
        self.job_manager = JobManager(
            ROOT, event_sink=lambda event, fields, reason:
            self.record_runtime_event(event, fields, reason))
        configured_visibility = str(
            launch_visibility if launch_visibility is not None
            else profile.get("launch_visibility", "visible")
        ).strip().lower()
        if configured_visibility not in {"visible", "headless"}:
            raise SystemExit(
                f"[DEV] launch_visibility must be visible or headless, got {configured_visibility!r}"
            )
        self.launch_visibility = configured_visibility
        # Builds always run while this loop is open. Auto-start only controls
        # whether a successful build or an exited child may launch the EXE.
        self.auto_restart = bool(auto_restart)
        # One-shot map override for the next launch, set by a scenario launch
        # request so a scenario can target a specific authoritative map.
        self.override_map = ""
        # Weapon-set override for scenario launches (server --weapon-set).
        self.override_weapon_set = ""
        # Daemon source identity, surfaced in the status record so a stale daemon
        # (whose loaded implementation predates the on-disk source) is detectable.
        self.daemon_started_utc = utc_now()
        # Capture the implementation identity once. Recomputing this in state()
        # would report newly edited files as loaded even though this interpreter
        # is still executing the functions imported at startup.
        self.daemon_script_hash = script_sha256(DEV_LOOP_SCRIPT)
        # The last real build/lifecycle status written to the status record.
        # Read-only status queries reuse it instead of reporting the literal
        # query label as the build phase.
        self.last_status_value = "idle"
        self.last_state_snapshot: dict | None = None
        self.stop_event = threading.Event()
        self.change_event = threading.Event()
        self.lock = threading.Lock()
        self.generation = 0
        self.last_snapshot = snapshot_inputs()
        self.last_changed_paths: list[dict] = []
        self.batch_pending = False
        self.batch_generation = 0
        self.batch_targets: set[str] = set()
        self.batch_changed_paths: dict[str, dict] = {}
        self.batch_started_utc: str | None = None
        self.active_batch: dict | None = None
        self.last_batch_result: dict = {}
        try:
            persisted_batch = restore_pending_batch(read_json(STATE_PATH))
        except (OSError, ValueError, TypeError):
            persisted_batch = None
        if persisted_batch is not None:
            self.batch_pending = True
            self.batch_generation = persisted_batch["generation"]
            self.batch_targets = persisted_batch["targets"]
            self.batch_changed_paths = persisted_batch["changed_paths"]
            self.batch_started_utc = persisted_batch["started_utc"]
        self.processes: list[subprocess.Popen] = []
        # Durable independent-server record, mirroring the GUI external-server
        # contract. This is intentionally NOT part of self.processes (which is
        # daemon-owned and terminated on shutdown). Only an explicit server-stop
        # action may end the server.
        self.server_process: subprocess.Popen | None = None
        self.server_pid: int | None = None
        self.server_exe: str | None = None
        self.server_build_id = ""
        # Identity and journal ownership belong to the server process. A later
        # GUI launch can create a new client run while retaining this server.
        self.server_run_metadata: dict = {}
        self._launch_journal_cursors: dict[str, _JournalCursor] = {}
        self.server_local_port = 0
        self.server_args: list[str] = []
        self.server_adopted = False
        self.build_mismatch_reason = ""
        self.firewall_result = "NOT_CHECKED"
        self.server_launch_ms: float = 0.0
        self.client_launch_ms: float = 0.0
        self.server_unavailable = False
        self.running_build = None
        # A failed/interrupted publication may leave a timestamped directory
        # without a complete identity sidecar. Never let that directory prevent
        # daemon startup when an older verified artifact is available.
        self.latest_build_folder = newest_valid_published_build()
        initial_identity = (
            published_identity_for_folder(BUILD_ROOT / self.latest_build_folder,
                                          executable_identity)
            if self.latest_build_folder else None
        )
        initial_metadata = (read_json(BUILD_ROOT / self.latest_build_folder /
                                      "build-identity.json")
                            if self.latest_build_folder else {})
        self.latest_build = str(
            (initial_identity or {}).get("artifact_id")
            or (initial_metadata or {}).get("artifact_id")
            or self.latest_build_folder
        ) if self.latest_build_folder else None
        self.latest_generation = 0
        # A disk-restored artifact is not proven against this loop's current
        # source snapshot. Keep it marked stale and wait for a source change or
        # explicit build/launch request instead of compiling just because the
        # daemon started. Launch requests below queue validation before use.
        self.latest_stale = self.latest_build is not None
        self.build_pending = self.latest_build is None
        self.build_status = "published_stale" if self.latest_stale else "pending"
        self.active_build_generation: int | None = None
        self.active_build_started_utc: str | None = None
        self.active_build_started_monotonic: float | None = None
        self.active_build_detail = (
            "waiting for initial build" if self.latest_build is None else
            "idle; waiting for explicit batch-build or launch request"
        )
        self.active_build_phase = ""
        self.active_build_progress: dict = {}
        self.build_output_tail: deque[str] = deque(maxlen=10)
        self.build_last_progress_save = 0.0
        self.pending_build_since_monotonic = (
            time.monotonic() if self.build_pending else None)
        self.reported_wait_ids: set[str] = set()
        self.last_wait_check_monotonic = 0.0
        self.build_stop = BuildStopController(ROOT)
        self.build_worker: threading.Thread | None = None
        self.build_completions: Queue[dict] = Queue()
        self.pending_build_request_ids: list[str] = []
        self.active_build_request_ids: list[str] = []
        self.pending_build_request_modes: dict[str, str] = {}
        self.active_build_mode = "debug"
        self.pending_build_mode = "debug"
        self.latest_build_mode = "unknown"
        self.build_requests: dict[str, str] = {}
        self.last_build_result = ""
        self.last_build_duration_seconds: float | None = None
        self.last_build_timing: dict = {}
        self.game_build_worker: threading.Thread | None = None
        self.game_build_completions: Queue[dict] = Queue()
        self.pending_game_build_request_ids: list[str] = []
        self.active_game_build_request_ids: list[str] = []
        self.game_build_requests: dict[str, str] = {}
        self.game_build_request_meta: dict[str, dict] = {}
        self.game_build_request_revisions: dict[str, str] = {}
        self.game_build_request_snapshots: dict[str, str] = {}
        self.game_build_desired_revision = ""
        self.game_build_pending_revision = ""
        self.game_build_active_revision = ""
        self.game_build_pending_snapshot = ""
        self.game_build_active_snapshot = ""
        self.game_build_last_success_revision = ""
        self.game_build_last_success_snapshot = ""
        self.game_build_failed_revision = ""
        self.game_build_failed_snapshot = ""
        self.game_build_failed_signature = ""
        self.game_build_retry_counts: dict[str, int] = {}
        self.game_build_superseded = 0
        self.game_build_status = "idle"
        self.game_build_detail = ""
        self.build_resource_admission = None
        self.game_build_started_utc: str | None = None
        self.game_build_generation: int | None = None
        self.game_build_source_generation: int | None = None
        self.last_game_build_result = ""
        self.last_game_build_duration_seconds: float | None = None
        self.game_build_active_attempt_id = ""
        self.game_build_request_details: dict[str, dict] = {}
        self.pending_release_builds: dict[str, dict] = {}
        self.release_publish_threads: dict[str, threading.Thread] = {}
        self.adopted_game_build_attempts: dict[str, dict] = {}
        self.state_write_failures = 0
        self.state_write_last_error = ""
        self.durable_storage_unavailable = False
        self._last_state_write_error_event = 0.0
        self._orphan_scan_cache: dict[str, dict] = {}
        self._resource_wait_started_monotonic: float | None = None
        self.launch_after_build = False
        self.shutting_down = False
        self.last_message = (
            f"restored published build {self.latest_build}; source not yet validated; idle"
            if self.latest_build is not None
            else "starting; no published build found; initial build queued"
        )
        self.last_status_line = None
        self.last_state_save_monotonic = 0.0
        self.room_file_path: Path | None = None
        self.room_code = None
        # Run layout: one run folder with a dev-loop journal and one canonical
        # journal per game executable.
        self.run_layout: RunLayout | None = None
        self.manifest_path: str | None = None
        self.server_journal_path: str | None = None
        self.client_journal_path: str | None = None
        self.launch_id: str | None = None
        self.launch_executable: str | None = None
        self.client_instances: dict[str, dict] = {}
        self.crash_dirs: dict[int, str] = {}
        self.reported_exit_pids: set[int] = set()
        self.instances: list[dict] = []
        # Legacy alias: the dev-loop journal. Kept for control/status readers.
        self.events_path: str | None = None
        self.run_id: str | None = None
        self.run_started_utc: str | None = None
        self.run_metadata: dict = {}
        self.control_token = secrets.token_urlsafe(24)
        self.control_socket: socket.socket | None = None
        self.control_thread: threading.Thread | None = None
        self.control_requests: Queue[dict] = Queue()
        self.control_event_lock = threading.Lock()
        self.control_port: int | None = None
        self.loop_heartbeat_monotonic = time.monotonic()
        self.loop_heartbeat_utc = utc_now()
        self.last_status_read_error = ""
        self._status_progress_error = ""
        self._status_progress_error_logged_monotonic = 0.0
        self._status_progress_cache: dict = {}
        self.termination_reason = ""
        self._current_control_requested_by = ""
        self.post_build_verification_status = "idle"
        self.post_build_verification_generation: int | None = None
        self.post_build_verification_attempt_id = ""
        self.post_build_verification_report = ""
        self.post_build_verification_failures: list[str] = []
        self.post_build_verification_thread: threading.Thread | None = None
        self.post_build_verification_result: dict = {}
        self.post_build_verification_completions: Queue[dict] = Queue()
        self.pending_post_build_verifications: list[dict] = []
        self.current_map = ""
        self.client_args: list[str] = []
        self.command_queue_path: str | None = None
        self.server_ready = False
        self.client_ready = False
        self.builds_match = False
        self.status_visible = False
        self.status_line_count = 0
        self.preserve_clients_on_shutdown = False
        self.adopt_persisted_server()
        self.adopt_handoff_clients()

    def prepare_client_handoff(self) -> tuple[bool, str]:
        from dev_loop import client_handoff, parallel_test_runs
        try:
            import psutil  # required to manage a reattached process
            clients = []
            for record in self.client_instances.values():
                process = record.get("process")
                if process is None or process.poll() is not None:
                    continue
                identity = parallel_test_runs._process_identity(process.pid)
                executable = str(record.get("executable") or self.launch_executable or "")
                if not executable or not Path(executable).resolve().is_relative_to(ROOT):
                    return False, f"client {process.pid} is outside this checkout"
                saved = {key: value for key, value in record.items() if key != "process"}
                saved.update(executable=executable,
                             process_started_utc=identity.get("process_started_utc", ""))
                if not client_handoff.identity_matches(saved, identity):
                    return False, f"client {process.pid} identity could not be verified"
                clients.append(saved)
            if len(clients) != sum(p.poll() is None for p in self.processes):
                return False, "a live client has no instance record"
            context = {key: getattr(self, key) for key in (
                "run_id", "run_metadata", "events_path", "manifest_path", "launch_id",
                "launch_executable", "server_journal_path", "client_journal_path",
                "command_queue_path", "client_args", "client_launch_ms")}
            client_handoff.write_handoff({"root": str(ROOT), "clients": clients,
                                        "context": context})
            self.preserve_clients_on_shutdown = True
            return True, "verified clients prepared for handoff"
        except (ImportError, OSError, ValueError, TypeError) as error:
            return False, str(error)

    def adopt_handoff_clients(self) -> None:
        from dev_loop import client_handoff, parallel_test_runs
        if not client_handoff.HANDOFF_PATH.is_file():
            return
        try:
            data = json.loads(client_handoff.HANDOFF_PATH.read_text(encoding="utf-8"))
            if data.get("root") != str(ROOT):
                return
            adopted = []
            for record in data.get("clients", []):
                pid = int(record.get("pid") or 0)
                executable = str(record.get("executable") or "")
                identity = parallel_test_runs._process_identity(pid)
                if (not executable or not Path(executable).resolve().is_relative_to(ROOT)
                        or not client_handoff.identity_matches(record, identity)):
                    continue
                process = client_handoff.AdoptedClient(pid)
                record["process"] = process
                self.processes.append(process)
                self.client_instances[record["instance_id"]] = record
                adopted.append(pid)
            if adopted:
                for key, value in data.get("context", {}).items():
                    if key in ("run_id", "run_metadata", "events_path", "manifest_path",
                               "launch_id", "launch_executable", "server_journal_path",
                               "client_journal_path", "command_queue_path", "client_args",
                               "client_launch_ms"):
                        setattr(self, key, value)
                self.client_ready = True
                run_dir = str(self.run_metadata.get("run_dir") or "")
                if run_dir and self.run_layout is None:
                    folder = Path(run_dir)
                    self.run_layout = RunLayout(
                        run_dir=folder, run_id=self.run_id or folder.name,
                        manifest_path=Path(self.manifest_path or folder / "run.json"),
                        dev_loop_journal=Path(self.events_path or folder / "dev-loop/events.jsonl"),
                        server_journal=Path(self.server_journal_path or folder / "server-01/events.jsonl"),
                        client_journal=Path(self.client_journal_path or folder / "client-01/events.jsonl"))
                self.record_runtime_event("dev-loop.client.handoff", {"pids": adopted},
                                          "verified clients reattached after restart")
            client_handoff.HANDOFF_PATH.unlink(missing_ok=True)
        except (ImportError, OSError, ValueError, TypeError, KeyError) as error:
            self.last_message = f"client handoff could not be restored: {error}"

    def adopt_persisted_server(self) -> None:
        """Adopt only a previously recorded server that still proves its identity."""
        if not SERVER_MARKER_PATH.is_file():
            return
        try:
            marker = read_json(SERVER_MARKER_PATH)
        except (OSError, json.JSONDecodeError):
            return
        if not isinstance(marker, dict) or marker.get("root") != str(ROOT):
            return
        try:
            pid = int(marker.get("pid", 0))
        except (TypeError, ValueError):
            return
        identity = windows_process_identity(pid)
        expected_exe = str(marker.get("executable", ""))
        command_line = str((identity or {}).get("command_line", ""))
        actual_exe = str((identity or {}).get("executable", ""))
        if not identity or not expected_exe:
            return
        if os.path.normcase(actual_exe) != os.path.normcase(expected_exe):
            return
        if "--server" not in command_line.lower():
            return
        self.server_pid = pid
        self.server_exe = expected_exe
        # A reattached client must use the exact executable that owns the
        # adopted server. Without restoring this path, start-client rejects
        # after a daemon restart even when the server marker proves identity.
        self.launch_executable = expected_exe
        self.server_build_id = str(marker.get("build_id", ""))
        self.server_local_port = int(marker.get("local_port", 0) or 0)
        self.room_code = str(marker.get("room_code", "")) or None
        self.server_args = list(marker.get("args", []))
        for index, value in enumerate(self.server_args[:-1]):
            if value == "--room-file":
                self.room_file_path = Path(self.server_args[index + 1])
                break
        persisted_metadata = marker.get("run_metadata")
        if isinstance(persisted_metadata, dict):
            self.run_metadata = dict(persisted_metadata)
        server_metadata = marker.get("server_run_metadata")
        self.server_run_metadata = (dict(server_metadata)
                                    if isinstance(server_metadata, dict)
                                    else dict(persisted_metadata or {}))
        self.server_run_metadata.setdefault("run_id", str(marker.get("run_id", "")))
        self.server_run_metadata.setdefault("launch_id", str(marker.get("launch_id", "")))
        self.server_run_metadata.setdefault(
            "server_journal_path", str(marker.get("server_journal_path", "")))
        self.server_adopted = True
        self.server_ready = bool(marker.get("server_ready", False))
        self.server_launch_ms = float(marker.get("launch_ms", 0.0) or 0.0)
        self.run_id = str(marker.get("run_id", "")) or self.run_id
        self.events_path = str(marker.get("events_path", "")) or self.events_path
        self.manifest_path = str(marker.get("manifest_path", "")) or self.manifest_path
        self.server_journal_path = (str(marker.get("server_journal_path", "")) or
                                    self.server_journal_path)
        self.client_journal_path = (str(marker.get("client_journal_path", "")) or
                                    self.client_journal_path)
        self.launch_id = str(marker.get("launch_id", "")) or self.launch_id
        run_dir = str(marker.get("run_dir", "")) or ""
        if run_dir:
            self.run_layout = RunLayout(
                run_dir=Path(run_dir),
                run_id=self.run_id or Path(run_dir).name,
                manifest_path=Path(self.manifest_path or (Path(run_dir) / "run.json")),
                dev_loop_journal=Path(self.events_path or (Path(run_dir) / "dev-loop" / "events.jsonl")),
                server_journal=Path(self.server_journal_path or (Path(run_dir) / "server-01" / "events.jsonl")),
                client_journal=Path(self.client_journal_path or (Path(run_dir) / "client-01" / "events.jsonl")),
            )
        self.last_message = f"adopted verified dev-loop server pid={pid}"
        self.record_runtime_event(
            "dev-loop.process.adopted",
            {
                "role": "server",
                "pid": pid,
                "executable": expected_exe,
                "build_id": marker.get("build_id", ""),
                "run_id": marker.get("run_id", ""),
            },
            "persisted server marker and live process identity matched",
        )

    def write_server_marker(self) -> None:
        server_metadata = self.server_run_metadata or self.run_metadata
        server_run_id = str(server_metadata.get("run_id") or self.run_id or "")
        server_run_dir = str(server_metadata.get("run_dir") or "")
        write_json(SERVER_MARKER_PATH, {
            "root": str(ROOT),
            "pid": self.server_pid,
            "executable": self.server_exe,
            "args": list(self.server_args),
            "build_id": server_metadata.get("build_id", ""),
            "build_identity": server_metadata.get("build_identity", {}),
            "build_number": server_metadata.get("build_number"),
            "source_generation": server_metadata.get("source_generation"),
            "run_metadata": dict(server_metadata),
            "server_run_metadata": dict(server_metadata),
            "local_port": self.server_local_port,
            "room_code": self.room_code or "",
            "run_id": server_run_id,
            "events_path": server_metadata.get("events_path", self.events_path),
            "run_dir": server_run_dir or (str(self.run_layout.run_dir) if self.run_layout else ""),
            "manifest_path": server_metadata.get("manifest_path", self.manifest_path),
            "server_journal_path": server_metadata.get("server_journal_path", self.server_journal_path),
            "client_journal_path": server_metadata.get("client_journal_path", self.client_journal_path),
            "launch_id": server_metadata.get("launch_id", self.launch_id),
            "server_ready": self.server_ready,
            "launch_ms": self.server_launch_ms,
            "updated_utc": utc_now(),
        })

    def clear_server_marker(self) -> None:
        try:
            marker = read_json(SERVER_MARKER_PATH)
        except (OSError, json.JSONDecodeError):
            marker = None
        try:
            marker_pid = int(marker.get("pid", 0) or 0) if isinstance(marker, dict) else 0
        except (TypeError, ValueError):
            marker_pid = 0
        if not isinstance(marker, dict) or marker_pid == int(self.server_pid or 0):
            try:
                SERVER_MARKER_PATH.unlink()
            except FileNotFoundError:
                pass

    def _ensure_run_layout(self) -> RunLayout:
        if self.run_layout is None:
            layout = runtime_create_run_layout()
            self.run_layout = layout
            self.events_path = str(layout.dev_loop_journal)
            self.manifest_path = str(layout.manifest_path)
            self.server_journal_path = str(layout.server_journal)
            self.client_journal_path = str(layout.client_journal)
            self.run_id = layout.run_id
        return self.run_layout

    def _journal_read_paths(self) -> list[str]:
        paths = [self.server_journal_path, self.client_journal_path,
                 self.events_path]
        paths.extend(str(record.get("journal_path") or "")
                     for record in self.client_instances.values())
        return [path for path in dict.fromkeys(paths) if path]

    def _crash_artifacts(self, pid: int) -> list[str]:
        crash_dir = self.crash_dirs.get(pid)
        directories = [Path(crash_dir)] if crash_dir else []
        if not directories:
            # The dashboard may have restarted after this process crashed. In
            # that case recover its run-local dump by the PID embedded in the
            # crash filename, without consulting LocalAppData.
            directories = list((DEV_ROOT / "crashes").glob("*"))
        artifacts = []
        try:
            for directory in directories:
                if directory.is_symlink() or not directory.is_dir():
                    continue
                for path in directory.glob(f"crash-*-{pid}.*"):
                    if (path.suffix.lower() not in {".dmp", ".txt"} or
                            path.is_symlink() or not path.is_file()):
                        continue
                    artifacts.append(str(path.resolve().relative_to(ROOT.resolve())))
        except (OSError, ValueError):
            return []
        return sorted(artifacts)

    def _active_generation_identity(self) -> tuple[int, str]:
        current, _ = read_json_safe(ROOT / "build" / "game" / "current.json", {})
        if not isinstance(current, dict):
            current = {}
        try:
            resolved = hotswap.resolve_launch_generation(ROOT, current)
        except Exception:
            resolved = dict(current)
        try:
            generation = int(resolved.get("generation") or current.get("generation") or 0)
        except (TypeError, ValueError):
            generation = 0
        dll = str(resolved.get("dll") or current.get("dll") or "")
        return generation, dll

    def record_termination_intent(self, pid: int, role: str, instance_id: str,
                                  reason: str, executable: str = "") -> dict:
        generation, dll = self._active_generation_identity()
        return write_termination_intent(
            DEV_ROOT / "termination-intents",
            pid=pid, role=role, instance_id=instance_id,
            reason=reason, requested_by="dev-loop-daemon",
            daemon_pid=os.getpid(), generation=generation, dll=dll,
            run_id=str(self.run_id or ""), executable=executable)

    def publish_daemon_exit_report(self, error: BaseException,
                                   traceback_text: str) -> dict:
        """Write a self-describing daemon crash report before finally cleanup."""
        generation, dll = self._active_generation_identity()
        recent = self._tail_records(self.events_path, max_bytes=256 * 1024)
        recent_events = []
        for row in recent[-12:]:
            fields = row.get("fields") if isinstance(row.get("fields"), dict) else {}
            recent_events.append({
                "event": str(row.get("event") or "")[:160],
                "wall_time": str(row.get("wall_time") or "")[:40],
                "reason": str(row.get("reason") or "")[:240],
                "generation": fields.get("generation"),
            })
        stamp = datetime.datetime.now(datetime.timezone.utc).strftime("%Y%m%dT%H%M%S%fZ")
        report_path = DEV_ROOT / "exit-reports" / f"daemon-crash-{os.getpid()}-{stamp}.json"
        last_path = DEV_ROOT / "last-dev-loop-exit.json"
        reason = f"unhandled_exception:{type(error).__name__}: {error}"
        report = {
            "schema_version": 1,
            "role": "dev-loop-daemon",
            "pid": os.getpid(),
            "daemon_pid": os.getpid(),
            "executable": sys.executable,
            "command_line": " ".join(str(item) for item in sys.argv),
            "script_path": str(DEV_LOOP_SCRIPT),
            "script_hash": self.daemon_script_hash,
            "profile": self.profile.get("name", "unnamed"),
            "launch_mode": str(self.launch_mode_id),
            "run_id": str(self.run_id or ""),
            "active_generation": generation,
            "active_dll": dll,
            "exit_code": 1,
            "exit_code_hex": "0x00000001",
            "classification": f"daemon unhandled exception: {type(error).__name__}",
            "exit_kind": "daemon_exception",
            "cause_status": "observed",
            "exit_reason": reason,
            "exception_type": type(error).__name__,
            "exception_message": str(error),
            "traceback": traceback_text,
            "last_control": dict(getattr(self, "last_control", {})),
            "last_lifecycle_event": recent_events[-1] if recent_events else {},
            "recent_events": recent_events,
            "log_paths": {
                "events": str(self.events_path or ""),
                "server_journal": str(self.server_journal_path or ""),
                "client_journals": [
                    str(item.get("journal_path") or "")
                    for item in self.client_instances.values()
                ] + ([str(self.client_journal_path)]
                     if self.client_journal_path else []),
                "daemon_console": str(DAEMON_LOG_PATH),
                "watch_log": str(WATCH_LOG_PATH),
            },
            "crash_artifacts": [],
            "observed_utc": utc_now(),
            "observed_by": "dev-loop-daemon",
            "report_path": str(report_path),
        }
        try:
            write_json(report_path, report)
        except OSError:
            pass
        try:
            write_json(last_path, report)
        except OSError:
            pass
        return report

    def _record_child_exit(self, pid: int, role: str, exit_code: int | None,
                           reason: str) -> list[str]:
        artifacts = self._crash_artifacts(pid)
        if pid in self.reported_exit_pids:
            return artifacts
        self.reported_exit_pids.add(pid)
        instance_id = next((str(item.get("instance_id", ""))
                            for item in self.client_instances.values()
                            if int(item.get("pid", 0) or 0) == pid),
                           "server-01" if role == "server" else "")
        generation, dll = self._active_generation_identity()
        intent = read_termination_intent(DEV_ROOT / "termination-intents", pid)
        journal = next((str(item.get("journal_path") or "") for item in self.client_instances.values()
                        if int(item.get("pid", 0) or 0) == pid),
                       str(self.server_journal_path or "") if role == "server" else "")
        evidence = with_crash_artifact(incident_evidence(journal), artifacts, pid) if not intent and exit_code not in (None, 0) else {}
        self.record_runtime_event(
            "dev-loop.instance.exited",
            {"role": role, "instance_id": instance_id, "pid": pid,
             "exit_code": exit_code, "crash_artifacts": artifacts, "incident_evidence": evidence,
             "active_generation": generation, "active_dll": dll,
             "exit_reason": (f"terminated_by_daemon:{intent.get('reason')}"
                             if intent else str(reason)),
             "termination_intent": intent or {},
             "observed_utc": utc_now(), "observed_by": "dev-loop-daemon"},
            reason)
        if artifacts:
            self.last_message = (
                f"{role} pid={pid} exited (code={exit_code}); crash artifacts: "
                + ", ".join(artifacts))
        elif exit_code not in (None, 0):
            self.last_message = (
                f"{role} pid={pid} exited (code={exit_code}); no crash dump was written")
        return artifacts

    @staticmethod
    def _tail_records(path: str | None, max_bytes: int = 1048576) -> list[dict]:
        if not path:
            return []
        try:
            with open(path, "rb") as handle:
                handle.seek(0, os.SEEK_END)
                size = handle.tell()
                handle.seek(max(0, size - max_bytes))
                raw = handle.read()
        except (OSError, MemoryError):
            return []
        try:
            text = raw.decode("utf-8", errors="replace")
        except MemoryError:
            return []
        records: list[dict] = []
        try:
            for line in text.splitlines():
                try:
                    value = json.loads(line)
                except (json.JSONDecodeError, MemoryError):
                    continue
                if isinstance(value, dict):
                    records.append(value)
                    # Status readers only need the newest records; never let
                    # a dense journal turn a tail read into an unbounded parse.
                    if len(records) >= 4096:
                        break
        except MemoryError:
            return records
        return records

    def _journal_last(self, path: str | None, events: set[str] | None = None,
                      max_bytes: int = 1048576) -> dict | None:
        # Journals rotate; the active file may not contain the newest event of
        # the requested type. Scan the newest segments, bounded per segment.
        for segment in reversed(_journal_segment_paths(path)):
            for record in reversed(self._tail_records(str(segment), max_bytes)):
                if events is None or str(record.get("event", "")) in events:
                    return record
        return None

    @staticmethod
    def _age_ms(record: dict | None, now_ms: float) -> float | None:
        if not record:
            return None
        value = record.get("wall_time")
        if not isinstance(value, str):
            return None
        try:
            from datetime import datetime, timezone
            stamp = datetime.fromisoformat(value.replace("Z", "+00:00"))
            return max(0.0, now_ms - stamp.timestamp() * 1000.0)
        except ValueError:
            return None

    def _next_client_instance_id(self) -> str:
        index = 1
        while f"client-{index:02d}" in self.client_instances:
            index += 1
        return f"client-{index:02d}"

    def start_client_instance(self, name: str, badconn_preset: str = "",
                              instance_id: str | None = None,
                              server_instance_id: str | None = "server-01",
                              hot_client: bool | None = None) -> dict | None:
        """Start a managed client, connecting when its server is available."""
        server_alive = self.server_health()
        if server_instance_id in (None, ""):
            server_instance_id = "server-01" if server_alive else None
        if server_instance_id not in (None, "server-01"):
            self.last_message = f"unknown server instance {server_instance_id}"
            return None
        if server_instance_id and not server_alive:
            self.last_message = "start-client requires a running server"
            return None
        identity = self.latest_build_identity() or {}
        artifact_id = str(self.run_metadata.get("artifact_id") or
                          identity.get("artifact_id") or self.latest_build or "")
        candidate = BUILD_ROOT / artifact_id / "mimita.exe" if artifact_id else None
        if candidate is None or not candidate.is_file():
            candidate = self.latest_executable()
        executable = (str(candidate) if candidate is not None and candidate.is_file()
                      else self.launch_executable)
        if not executable:
            self.last_message = "start-client requires a published build"
            return None
        self._ensure_run_layout()
        if not self.run_metadata:
            self.run_metadata = dict(identity)
        self.run_metadata.setdefault("artifact_id", artifact_id)
        self.run_metadata.setdefault("build_id", self.build_id(identity))
        self.run_metadata.setdefault("client_build_id", self.build_id(identity))
        self.run_metadata.setdefault("source_generation", identity.get("source_generation"))
        self.run_metadata.setdefault("run_id", self.run_id or "")
        iid = instance_id or self._next_client_instance_id()
        if iid in self.client_instances:
            self.last_message = f"duplicate client instance {iid}"
            return None
        journal = self.run_layout.journal_for(iid)
        journal.parent.mkdir(parents=True, exist_ok=True)
        queue = DEV_ROOT / f"agent-command-{self.run_id}-{iid}.jsonl"
        queue.write_text("", encoding="utf-8")
        args = [executable]
        if server_instance_id:
            if self.room_code:
                args.extend(["--room", self.room_code])
            else:
                args.extend(["--connect", f"127.0.0.1:{self.server_local_port}"])
                if self.room_file_path is not None:
                    args.extend(["--room-code-file", str(self.room_file_path)])
        args.extend(["--map", self.current_map or "",
                     "--name", name, "--unlock-cursor"])
        if badconn_preset:
            args.extend(["--badconn-preset", str(badconn_preset)])
        args.extend(["--agent-command-file", str(queue)])
        env = {
            **os.environ,
            "MIMITA_EVENTS_FILE": str(journal),
            "MIMITA_INSTANCE_ID": iid,
            "MIMITA_LAUNCH_ID": self.launch_id or "",
            "MIMITA_DEV_LOOP_SERVER": "1",
            "MIMITA_RUN_ID": self.run_id or "",
            "MIMITA_CRASH_DIR": str(DEV_ROOT / "crashes" / (self.run_id or "unknown")),
            "MIMITA_EXPECTED_RUN_ID": (
                self.server_run_metadata.get("run_id") or self.run_id or ""),
            "MIMITA_EXPECTED_BUILD_ID": self.run_metadata.get("build_id", ""),
            "MIMITA_BUILD_ID": self.run_metadata.get("build_id", ""),
            "MIMITA_RUN_METADATA": json.dumps(self.run_metadata, separators=(",", ":")),
            "MIMITA_PROCESS_ROLE": "client",
        }
        requester = self._current_control_requested_by.strip()
        owner = launch_owner(requester)
        agent_owner = owner[5:] if owner.startswith("AI · ") else ""
        if agent_owner:
            env["MIMITA_AGENT_HEADLESS_GUI"] = "1"
            env["MIMITA_SUPPRESS_WINDOW_FOCUS"] = "1"
        from devscripts.dev_loop.agent_windows import apply_agent_policy
        apply_agent_policy(env, agent=requester != "dashboard")
        if bool(self.hot_client if hot_client is None else hot_client):
            env["MIMITA_GAME_HOT_CLIENT"] = "1"
        try:
            process = subprocess.Popen(
                args, cwd=ROOT, env=env,
                creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
        except OSError as error:
            self.last_message = f"could not start {iid}: {error}"
            return None
        crash_dir = env["MIMITA_CRASH_DIR"]
        self.crash_dirs[process.pid] = crash_dir
        self.processes.append(process)
        record = {
            "instance_id": iid,
            "name": name,
            "process": process,
            "pid": process.pid,
            "journal_path": str(journal),
            "command_queue": str(queue),
            "badconn_preset": badconn_preset,
            "server_instance_id": server_instance_id,
            "executable": executable,
            "started_ms": time.time() * 1000.0,
            "crash_dir": crash_dir,
            "launch_owner": owner,
        }
        if agent_owner:
            from dev_loop import parallel_test_runs
            record["process_started_utc"] = parallel_test_runs._process_identity(
                process.pid).get("process_started_utc", "")
        self.client_instances[iid] = record
        ready = self.wait_for_logger_started("client", process.pid, process=process)
        if agent_owner and ready and self.launch_visibility == "visible":
            from dev_loop import parallel_test_runs
            if parallel_test_runs._wait_event(
                    journal, "game.generation.first_tick", process.pid, 30.0):
                record["window_placement"] = {"result": "dashboard_pending"}
                self.record_runtime_event("dev-loop.agent-window.placement",
                                          {"pid": process.pid, **record["window_placement"]},
                                          "managed agent window placement")
        self.client_ready = self.client_ready or ready
        self.record_runtime_event(
            "dev-loop.instance.started",
            {"instance_id": iid, "role": "client", "pid": process.pid,
             "journal_path": str(journal), "badconn_preset": badconn_preset,
             "ready": ready},
            "additional client instance started")
        self.last_message = f"started {iid} pid={process.pid} ready={ready}"
        self.save_state("client_started")
        return record

    def stop_client_instance(self, instance_id: str) -> bool:
        record = self.client_instances.get(instance_id)
        if not record:
            self.last_message = f"unknown client instance {instance_id}"
            return False
        process = record.get("process")
        if process is not None and process.poll() is None:
            self.record_termination_intent(
                process.pid, "client", instance_id, "stop_client_instance",
                str(record.get("executable") or ""))
            try:
                process.terminate()
                process.wait(timeout=5)
            except subprocess.TimeoutExpired:
                try:
                    process.kill()
                    process.wait(timeout=3)
                except (OSError, subprocess.TimeoutExpired) as error:
                    self.last_message = f"could not stop {instance_id} pid={process.pid}: {error}"
                    return False
            except OSError as error:
                self.last_message = f"could not stop {instance_id} pid={process.pid}: {error}"
                return False
            if process.poll() is None:
                self.last_message = f"could not stop {instance_id} pid={process.pid}: process remains alive"
                return False
        self.client_instances.pop(instance_id, None)
        self.processes = [p for p in self.processes if p is not process]
        if not self.client_instances:
            self.client_ready = False
        self.record_runtime_event(
            "dev-loop.instance.stopped",
            {"instance_id": instance_id, "role": "client"},
            "client instance stopped")
        self.last_message = f"stopped {instance_id}"
        self.save_state("client_stopped")
        return True

    def apply_configured_client_teams(self, configured_clients: list[dict]) -> None:
        """Force the launch mode's client teams through the host command path."""
        if len(configured_clients) < 2:
            return
        host = self.client_instances.get("client-01")
        if not host:
            return
        entries = []
        for index, client_cfg in enumerate(configured_clients, start=1):
            try:
                team = int(client_cfg.get("team", 0) or 0)
            except (TypeError, ValueError):
                team = 0
            if team not in (1, 2):
                continue
            iid = f"client-{index:02d}"
            record = self.client_instances.get(iid)
            if not record:
                continue
            actor_id = 0
            deadline = time.time() + 30.0
            while time.time() < deadline:
                event = self._journal_last(
                    record.get("journal_path"),
                    {"client.local.spawn_applied"})
                if event:
                    fields = event.get("fields") or {}
                    try:
                        actor_id = int(fields.get("actor_id", 0) or 0)
                    except (TypeError, ValueError):
                        actor_id = 0
                    if actor_id:
                        break
                time.sleep(0.2)
            if actor_id:
                entries.append({"command": "team_assign",
                                "args": [str(actor_id), str(team)]})
        if not entries:
            return
        self._queue_agent_requests(
            {"client_id": "client-01",
             "request_id": f"team-assign-{uuid.uuid4().hex[:8]}"},
            entries)

    def restart_client_instance(self, instance_id: str) -> bool:
        record = self.client_instances.get(instance_id)
        if not record:
            return False
        name = str(record.get("name", instance_id))
        preset = str(record.get("badconn_preset", ""))
        if not self.stop_client_instance(instance_id):
            return False
        return self.start_client_instance(name, preset, instance_id) is not None

    def _instance_records(self) -> list[dict]:
        now_ms = time.time() * 1000.0
        server_alive = bool(self.server_pid and self.server_health())
        server_last = self._journal_last(self.server_journal_path)
        server_event_age = self._age_ms(server_last, now_ms)
        if not server_alive:
            server_state = "stopped" if self.server_unavailable else "offline"
        elif not self.server_ready:
            server_state = "starting"
        elif self.build_mismatch_reason:
            server_state = "mismatch"
        else:
            server_state = "online"
        server_uptime = (max(0.0, (now_ms - self.server_launch_ms) / 1000.0)
                         if self.server_launch_ms and server_alive else None)
        server = {
            "instance_id": "server-01",
            "role": "server",
            "label": self.profile.get("server_name", "server"),
            "pid": self.server_pid,
            "executable": self.server_exe,
            "build_id": self.server_build_id or self.run_metadata.get("server_build_id"),
            "launch_id": (self.server_run_metadata.get("launch_id")
                          or self.launch_id),
            "runtime_run_id": self.server_run_metadata.get("run_id") or self.run_id,
            "state": server_state,
            "bind": (f"127.0.0.1:{self.server_local_port}"
                     if self.server_local_port else ""),
            "room_code": self.room_code or "",
            "map": self.current_map,
            "mode": self.launch_mode.get("name", self.launch_mode_id),
            "journal_path": self.server_journal_path,
            "last_event_utc": (server_last or {}).get("wall_time"),
            "event_age_ms": server_event_age,
            "uptime_seconds": server_uptime,
            "roster_count": len(self.client_instances) if server_alive else 0,
            "build_match": bool(self.builds_match),
            "launch_owner": getattr(self, "server_launch_owner", ""),
        }
        clients = []
        for iid, record in sorted(self.client_instances.items()):
            process = record.get("process")
            alive = bool(process is not None and process.poll() is None)
            journal = record.get("journal_path")
            last = self._journal_last(journal)
            snap = self._journal_last(
                journal, {"network.client.snapshot.applied"},
                max_bytes=1024 * 1024)
            event_age = self._age_ms(last, now_ms)
            snap_age = self._age_ms(snap, now_ms)
            snap_tick = (snap or {}).get("fields", {}).get("server_tick") \
                if isinstance((snap or {}).get("fields"), dict) else None
            if not alive:
                state = "offline"
            elif snap_age is not None and snap_age <= 3000.0:
                state = "online"
            elif not server_alive and record.get("server_instance_id"):
                state = "frozen"
            else:
                state = "stale"
            clients.append({
                "instance_id": iid,
                "role": "client",
                "label": record.get("name", iid),
                "pid": process.pid if alive else record.get("pid"),
                "executable": record.get("executable") or self.launch_executable,
                "build_id": self.run_metadata.get("client_build_id"),
                "launch_id": self.launch_id,
                "state": state,
                "server_instance_id": record.get("server_instance_id"),
                "connected_address": (
                    f"127.0.0.1:{self.server_local_port}"
                    if record.get("server_instance_id") and self.server_local_port else ""),
                "badconn_preset": record.get("badconn_preset", ""),
                "journal_path": journal,
                "last_event_utc": (last or {}).get("wall_time"),
                "event_age_ms": event_age,
                "last_snapshot_tick": snap_tick,
                "snapshot_age_ms": snap_age,
                "uptime_seconds": (max(0.0, (now_ms - float(record.get("started_ms", now_ms))) / 1000.0)
                                   if alive else None),
                "command_queue": record.get("command_queue"),
                "launch_owner": record.get("launch_owner", ""),
                "window_placement": record.get("window_placement") or {},
                "process_started_utc": record.get("process_started_utc", ""),
                "build_match": (bool(self.builds_match)
                                if record.get("server_instance_id") else None),
            })
        if not clients and self.processes:
            # Backward-compatible single-client view for a run adopted from old state.
            clients.append({
                "instance_id": "client-01", "role": "client",
                "label": self.profile.get("client_name", "client"),
                "pid": self.processes[-1].pid,
                "state": "stale" if not server_alive else "online",
                "server_instance_id": "server-01",
                "journal_path": self.client_journal_path,
                "snapshot_age_ms": None, "uptime_seconds": None,
                "build_match": bool(self.builds_match),
            })
        return [server, *clients]

    def _write_manifest(self, snapshot: dict | None = None) -> None:
        layout = self.run_layout
        if layout is None:
            return
        manifest = {
            "checkout_root": str(ROOT),
            "created_utc": self.run_started_utc,
            "build_id": self.run_metadata.get("build_id"),
            "artifact_id": self.run_metadata.get("artifact_id"),
            "source_generation": self.run_metadata.get("source_generation"),
            # save_state already built the instance rows, including their
            # latest journal events. Reuse those rows instead of rereading and
            # decoding every journal a second time for the run manifest.
            "instances": (snapshot.get("instances")
                          if snapshot is not None else self._instance_records()),
        }
        try:
            write_run_manifest(layout, manifest)
        except OSError as error:
            print(f"[DEV] manifest write failed: {error}")

    def _resolve_runtime_build(self) -> tuple[Path, Path | None, str]:
        exe = ROOT / ".dev" / "current" / "mimita.exe"
        identity = self.latest_build_identity() or {}
        artifact = Path(str(identity.get("artifact_executable")
                             or identity.get("executable") or ""))
        if artifact.is_file():
            exe = artifact
        dll: Path | None = None
        ready, _ = read_json_safe(ROOT / "build" / "game" / "ready.json", {})
        if not isinstance(ready, dict):
            ready = {}
        dll_value = str(ready.get("dll") or "")
        if dll_value:
            candidate = Path(dll_value)
            if not candidate.is_absolute():
                candidate = ROOT / candidate
            if candidate.is_file():
                dll = candidate
        build_id = str(identity.get("build_id") or "")
        return exe, dll, build_id

    def state(self, status: str = "idle") -> dict:
        client_executable = self.client_args[0] if self.client_args else None
        latest_identity = self.latest_build_identity()
        runtime_identity = dict(self.run_metadata.get("build_identity") or {})
        with self.lock:
            build_snapshot = {
                "build_status": self.build_status,
                "build_pending": self.build_pending,
                "build_trigger_mode": self.build_trigger_mode,
                "batch_pending": self.batch_pending,
                "batch_generation": self.batch_generation,
                "batch_targets": sorted(self.batch_targets),
                "batch_changed_paths": list(self.batch_changed_paths.values()),
                "batch_started_utc": self.batch_started_utc,
                "last_batch_result": dict(self.last_batch_result),
                "active_batch": ({
                    "request_id": self.active_batch.get("request_id"),
                    "requested_by": self.active_batch.get("requested_by"),
                    "generation": self.active_batch.get("generation"),
                    "targets": sorted(self.active_batch.get("targets", set())),
                    "completed": sorted(self.active_batch.get("completed", set())),
                    "failed": bool(self.active_batch.get("failed")),
                } if self.active_batch else None),
                "active_build_generation": self.active_build_generation,
                "active_build_mode": self.active_build_mode,
                "pending_build_mode": self.pending_build_mode,
                "latest_build_mode": self.latest_build_mode,
                "active_build_started_utc": self.active_build_started_utc,
                "active_build_started_monotonic": self.active_build_started_monotonic,
                "active_build_detail": self.active_build_detail,
                "active_build_phase": self.active_build_phase,
                "active_build_progress": dict(self.active_build_progress),
                "build_output_tail": list(self.build_output_tail),
                "last_build_result": self.last_build_result,
                "last_build_duration_seconds": self.last_build_duration_seconds,
                "last_build_timing": dict(self.last_build_timing),
                "build_requests": dict(self.build_requests),
                "game_build_status": self.game_build_status,
                "game_build_detail": self.game_build_detail,
                "game_build_started_utc": self.game_build_started_utc,
                "game_build_generation": self.game_build_generation,
                "game_build_source_generation": self.game_build_source_generation,
                "game_build_requests": dict(self.game_build_requests),
                "last_game_build_result": self.last_game_build_result,
                "last_game_build_duration_seconds": self.last_game_build_duration_seconds,
                "game_build_active_attempt_id": self.game_build_active_attempt_id,
                "game_build_request_details": {
                    key: dict(value) for key, value in
                    list(self.game_build_request_details.items())[-32:]},
                "adopted_game_build_attempts": [
                    {"build_attempt_id": key,
                     "pid": value.get("pid"),
                     "request_ids": list(value.get("request_ids") or []),
                     "status": value.get("status", "adopted")}
                    for key, value in self.adopted_game_build_attempts.items()],
                "durable_storage_unavailable": bool(self.durable_storage_unavailable),
                "state_write_failures": int(self.state_write_failures),
                "state_write_last_error": str(self.state_write_last_error),
            }
        identities_match = bool(
            self.server_exe and client_executable and
            os.path.normcase(self.server_exe) == os.path.normcase(client_executable) and
            self.run_metadata.get("build_id") == self.run_metadata.get("client_build_id") and
            self.run_metadata.get("build_id") == self.run_metadata.get("server_build_id") and
            self.server_build_id == self.run_metadata.get("server_build_id") and
            runtime_identity.get("valid")
        )
        mismatch_reason = self.build_mismatch_reason
        if not mismatch_reason and self.server_exe and client_executable:
            if os.path.normcase(self.server_exe) != os.path.normcase(client_executable):
                mismatch_reason = "server_client_executable_path"
            elif not identities_match:
                mismatch_reason = "server_client_build_identity"
        now_ms = time.time() * 1000.0
        run_uptime = None
        if self.run_started_utc:
            try:
                started = datetime.datetime.fromisoformat(
                    self.run_started_utc.replace("Z", "+00:00")
                ).timestamp()
                run_uptime = max(0.0, time.time() - started)
            except ValueError:
                run_uptime = None
        # Query server liveness once per state() and reuse it, so a single status
        # render cannot trigger several identity helper processes (section 5.1).
        server_alive = self.server_health()
        server_uptime = (
            max(0.0, (now_ms - self.server_launch_ms) / 1000.0)
            if self.server_launch_ms and server_alive else None
        )
        client_alive = [p for p in self.processes if p.poll() is None]
        client_uptime = (
            max(0.0, (now_ms - self.client_launch_ms) / 1000.0)
            if self.client_launch_ms and client_alive else None
        )
        build_elapsed = (max(0.0, time.monotonic() - build_snapshot["active_build_started_monotonic"])
                         if build_snapshot["active_build_started_monotonic"] is not None
                         else build_snapshot["last_build_duration_seconds"])
        latest_identity = self.latest_build_identity()
        effective_launch = _effective_launch_identity(list(self.server_args))
        if not effective_launch["map"]:
            effective_launch["map"] = self.current_map or ""
        return {
            "profile": self.profile.get("name", "unnamed"),
            "lane_id": os.environ.get("MIMITA_LANE_ID", ""),
            "build_authority": "dev-loop",
            "build_policy": "one_exe_two_modules_machine_wide",
            "effective_map": effective_launch["map"],
            "effective_mode": effective_launch["mode"],
            "effective_gamemode": effective_launch["gamemode"],
            "effective_weapon_set": effective_launch["weapon_set"],
            "effective_npcs": effective_launch["npcs"],
            "launch_mode": self.launch_mode_id,
            "running_build": self.running_build,
            "running_build_id": (self.run_metadata.get("build_id")
                                 or self.server_build_id or None),
            "latest_successful_build": self.latest_build,
            "latest_artifact_folder": self.latest_build_folder,
            "latest_artifact_id": (latest_identity or {}).get("artifact_id"),
            "latest_successful_build_id": self.build_id(latest_identity),
            "source_generation": self.generation,
            "latest_successful_source_generation": (latest_identity or {}).get(
                "source_generation", self.latest_generation),
            "latest_build_stale": self.latest_stale,
            "auto_restart": self.auto_restart,
            "client_handoff_supported": True,
            "launch_visibility": self.launch_visibility,
            "hot_client": self.hot_client,
            "headless": self.launch_visibility == "headless",
            "status": status,
            "build_status": build_snapshot["build_status"],
            "build_pending": build_snapshot["build_pending"],
            "build_trigger_mode": build_snapshot["build_trigger_mode"],
            "batch_pending": build_snapshot["batch_pending"],
            "batch_generation": build_snapshot["batch_generation"],
            "batch_targets": build_snapshot["batch_targets"],
            "batch_changed_paths": build_snapshot["batch_changed_paths"],
            "batch_started_utc": build_snapshot["batch_started_utc"],
            "last_batch_result": build_snapshot["last_batch_result"],
            "active_batch": build_snapshot["active_batch"],
            "active_build_generation": build_snapshot["active_build_generation"],
            "active_build_mode": build_snapshot["active_build_mode"],
            "pending_build_mode": build_snapshot["pending_build_mode"],
            "latest_build_mode": build_snapshot["latest_build_mode"],
            "active_build_started_utc": build_snapshot["active_build_started_utc"],
            "active_build_elapsed_seconds": build_elapsed,
            "active_build_detail": build_snapshot["active_build_detail"],
            "active_build_phase": build_snapshot["active_build_phase"],
            "active_build_progress": build_snapshot["active_build_progress"],
            "build_stop_target": self.build_stop.snapshot(),
            "build_output_tail": build_snapshot["build_output_tail"],
            "last_build_result": build_snapshot["last_build_result"],
            "last_build_duration_seconds": build_snapshot["last_build_duration_seconds"],
            "last_build_timing": build_snapshot["last_build_timing"],
            "build_requests": build_snapshot["build_requests"],
            "game_build": {
                "status": build_snapshot["game_build_status"],
                "detail": build_snapshot["game_build_detail"],
                "started_utc": build_snapshot["game_build_started_utc"],
                "generation": build_snapshot["game_build_generation"],
                "source_generation": build_snapshot["game_build_source_generation"],
                "requests": build_snapshot["game_build_requests"],
                "last_result": build_snapshot["last_game_build_result"],
                "last_duration_seconds": build_snapshot["last_game_build_duration_seconds"],
                "attempt_id": build_snapshot["game_build_active_attempt_id"],
                "request_details": build_snapshot["game_build_request_details"],
                "adopted_attempts": build_snapshot["adopted_game_build_attempts"],
            },
            "durable_storage_unavailable": build_snapshot["durable_storage_unavailable"],
            "state_write_failures": build_snapshot["state_write_failures"],
            "state_write_last_error": build_snapshot["state_write_last_error"],
            "post_build_verification": {
                "status": self.post_build_verification_status,
                "generation": self.post_build_verification_generation,
                "attempt_id": self.post_build_verification_attempt_id,
                "report_path": self.post_build_verification_report,
                "failures": list(self.post_build_verification_failures),
            },
            "loop_heartbeat_utc": self.loop_heartbeat_utc,
            "last_status_read_error": self.last_status_read_error,
            "message": self.last_message,
            "last_control": dict(getattr(self, "last_control", {})),
            "updated_at": utc_now(),
            "run_id": self.run_id,
            "run_started_utc": self.run_started_utc,
            "run_metadata": dict(self.run_metadata),
            "run_dir": str(self.run_layout.run_dir) if self.run_layout else None,
            "manifest_path": self.manifest_path,
            "server_journal_path": self.server_journal_path,
            "client_journal_path": self.client_journal_path,
            "instances": self._instance_records(),
            "runtimes": self.runtime_manager.list(),
            "jobs": self.job_manager.snapshot(),
            "events_path": self.events_path,
            "control_port": self.control_port,
            "control_token": self.control_token if self.control_port else None,
            "server_pid": self.server_pid,
            "server_executable": self.server_exe,
            "server_build_id": self.server_build_id,
            "room_code": self.room_code or "",
            "server_adopted": self.server_adopted,
            "server_args": list(self.server_args),
            "server_alive": server_alive,
            "server_uptime_seconds": server_uptime,
            "server_ready": self.server_ready,
            "client_pids": [p.pid for p in client_alive],
            "client_executables": [client_executable] if self.processes and client_executable else [],
            "client_args": list(self.client_args),
            "command_queue_path": self.command_queue_path,
            "client_ready": self.client_ready,
            "client_uptime_seconds": client_uptime,
            "run_alive": bool(server_alive or client_alive),
            "run_uptime_seconds": run_uptime,
            "builds_match": bool(self.builds_match and identities_match),
            "build_mismatch_reason": mismatch_reason,
            "firewall_result": self.firewall_result,
            "map": self.current_map,
            "build_identity": latest_identity,
            "launch_mode_name": self.launch_mode.get("name", "unnamed"),
            "launch_mode_config": str(LAUNCH_MODE_PATH),
            "daemon_pid": os.getpid(),
            "daemon_script_hash": self.daemon_script_hash,
            "daemon_started_utc": self.daemon_started_utc,
        }

    def health_state(self) -> dict:
        """Constant-time authenticated liveness data for watcher probes."""
        try:
            pending_control = int(self.control_requests.qsize())
        except Exception:
            pending_control = 0
        try:
            client_pids = [int(p.pid) for p in list(self.processes)
                           if p.poll() is None]
        except Exception:
            client_pids = []
        with self.lock:
            build_status = self.build_status
            game_build_status = self.game_build_status
            active_build_generation = self.active_build_generation
            active_build_phase = self.active_build_phase
            game_build_generation = self.game_build_generation
            post_verify = self.post_build_verification_status
        heartbeat_monotonic = float(self.loop_heartbeat_monotonic or 0.0)
        heartbeat_age_ms = (round(max(0.0, time.monotonic() - heartbeat_monotonic)
                                  * 1000.0, 1)
                            if heartbeat_monotonic else None)
        try:
            server_pid_alive = bool(
                self.server_process.poll() is None
                if self.server_process is not None else self.server_pid)
        except Exception:
            server_pid_alive = bool(self.server_pid)
        return {
            "ok": True,
            "daemon_pid": os.getpid(),
            "loop_heartbeat_utc": self.loop_heartbeat_utc,
            "heartbeat_age_ms": heartbeat_age_ms,
            "pending_control_count": pending_control,
            "build_status": build_status,
            "active_build_generation": active_build_generation,
            "active_build_phase": active_build_phase,
            "game_build_status": game_build_status,
            "game_build_generation": game_build_generation,
            "post_build_verification": post_verify,
            "active_run": bool(server_pid_alive or client_pids),
            "server_pid": self.server_pid,
            "client_pids": client_pids,
            "last_status_read_error": self.last_status_read_error,
            "daemon_script_hash": self.daemon_script_hash,
        }

    def save_state(self, status: str = "idle", *, snapshot: dict | None = None) -> None:
        self.last_status_value = status
        if snapshot is None:
            snapshot = self.state(status)
        self.last_state_snapshot = snapshot
        try:
            write_json(STATE_PATH, snapshot)
            manifest_error = ""
            try:
                self._write_manifest(snapshot)
            except Exception as error:  # manifest is secondary to atomic state
                manifest_error = f"{type(error).__name__}: {error}"
            if self.state_write_failures or self.durable_storage_unavailable:
                self.record_runtime_event(
                    "dev-loop.state.persist-recovered",
                    {"failures": int(self.state_write_failures),
                     "manifest_error": manifest_error[:240]},
                    "dev-loop state persistence recovered")
            self.state_write_failures = 0
            self.state_write_last_error = manifest_error
            self.durable_storage_unavailable = False
            self._storage_blocked_reported = False
        except Exception as error:  # never let state IO kill the daemon
            self.state_write_failures = int(self.state_write_failures or 0) + 1
            self.state_write_last_error = f"{type(error).__name__}: {error}"[:480]
            if self.state_write_failures >= STATE_WRITE_FAILURE_THRESHOLD:
                self.durable_storage_unavailable = True
            now = time.monotonic()
            if now - float(self._last_state_write_error_event or 0.0) >= 5.0:
                self._last_state_write_error_event = now
                try:
                    self.record_runtime_event(
                        "dev-loop.state.persist-failed",
                        {"failures": self.state_write_failures,
                         "error": self.state_write_last_error,
                         "durable_storage_unavailable":
                         bool(self.durable_storage_unavailable),
                         "status": status},
                        "durable dev-loop state write failed; preserving current build")
                except Exception:
                    pass
            try:
                snapshot = dict(snapshot)
                snapshot["status"] = status
                snapshot["durable_storage_unavailable"] = bool(
                    self.durable_storage_unavailable)
                snapshot["state_write_failures"] = self.state_write_failures
                snapshot["state_write_last_error"] = self.state_write_last_error
                setattr(self, "last_state_snapshot", snapshot)
            except Exception:
                pass
        self.last_state_save_monotonic = time.monotonic()

    def record_control_event(self, request: dict, status: str, message: str) -> None:
        """Append control-plane evidence to the active canonical journal."""
        record_build_control_result(request, status, message)
        self.last_control = {
            "request_id": str(request.get("request_id", "")),
            "dashboard_action_id": str(request.get("dashboard_action_id", "")),
            "action": str(request.get("action", "")),
            "command": str(request.get("command", "")),
            "client_id": str(request.get("client_id", "")),
            "status": status,
            "message": message,
            "updated_at": utc_now(),
        }
        if isinstance(request.get("results"), list):
            self.last_control["results"] = request["results"][:32]
        if not self.events_path:
            return
        record = {
            "category": "GENERAL",
            "event": "dev-loop.control",
            "event_id": f"DEV_CONTROL_{request.get('request_id', uuid.uuid4().hex)}",
            "fields": {
                "action": request.get("action", ""),
                "command": request.get("command", ""),
                "client_id": request.get("client_id", ""),
                "launch_mode": request.get("launch_mode"),
                "request_id": request.get("request_id", ""),
                "dashboard_action_id": request.get("dashboard_action_id", ""),
                "requested_by": request.get("requested_by", "ai"),
                "status": status,
                "message": message,
                "results": request.get("results", [])[:32]
                if isinstance(request.get("results"), list) else [],
            },
            "level": "IMPORTANT",
            "pid": os.getpid(),
            "process": "dev-loop",
            "process_role": "dev-loop",
            "reason": message,
            "run_id": self.run_id or "",
            "wall_time": utc_now(),
        }
        try:
            with self.control_event_lock:
                with open(self.events_path, "a", encoding="utf-8", newline="\n") as journal:
                    journal.write(json.dumps(record, separators=(",", ":")) + "\n")
        except OSError as error:
            print(f"[DEV CONTROL] unable to record journal event: {error}")

    def record_runtime_event(self, event: str, fields: dict, reason: str,
                             events_path: str | None = None,
                             run_id: str | None = None) -> None:
        """Append bounded dev-loop launch evidence to the canonical journal."""
        journal_path = events_path or getattr(self, "events_path", None)
        if not journal_path:
            return
        record = {
            "category": "GENERAL",
            "event": event,
            "event_id": f"DEV_RUNTIME_{uuid.uuid4().hex}",
            "fields": fields,
            "level": "IMPORTANT",
            "pid": os.getpid(),
            "process": "dev-loop",
            "process_role": "dev-loop",
            "reason": reason,
            "run_id": run_id or self.run_id or "",
            "wall_time": utc_now(),
        }
        try:
            with self.control_event_lock:
                with open(journal_path, "a", encoding="utf-8", newline="\n") as journal:
                    journal.write(json.dumps(record, separators=(",", ":")) + "\n")
        except OSError as error:
            print(f"[DEV RUNTIME] unable to record launch evidence: {error}")

    def _scenario_json(self, path_text: str) -> dict:
        path = Path(path_text).expanduser()
        if not path.is_absolute():
            path = ROOT / path
        path = resolve_within(ROOT, path, label="scenario file", must_exist=True)
        text = path.read_text(encoding="utf-8")
        if "```json" in text:
            text = text.split("```json", 1)[1].split("```", 1)[0]
        value = json.loads(text.strip())
        if not isinstance(value, dict) or not value.get("id"):
            raise ValueError("scenario must be an object with a non-empty id")
        return value

    def _queue_agent_requests(self, request: dict, entries: list[dict]) -> dict:
        requested_client = str(request.get("client_id", "") or "")
        if requested_client:
            record = self.client_instances.get(requested_client)
            process = record.get("process") if record else None
            if not record or process is None or process.poll() is not None:
                message = f"client instance {requested_client} is not alive"
                self.record_control_event(request, "rejected", message)
                self.save_state("command_rejected")
                return {"accepted": False, "queued": False, "error": message}
            live_clients = [process]
            queue_path = str(record.get("command_queue") or "")
            journal_path = str(record.get("journal_path") or self.client_journal_path)
        else:
            live_clients = [process for process in self.processes if process.poll() is None]
            if not live_clients or not self.client_ready:
                message = "client is not alive and logger-ready"
                self.record_control_event(request, "rejected", message)
                self.save_state("command_rejected")
                return {"accepted": False, "queued": False, "error": message}
            # Use the primary client's recorded queue, not only the legacy
            # run-level path. The launch path can create a client with a
            # per-instance queue; writing to the other file would be accepted
            # by the daemon but never read by the client.
            primary = self.client_instances.get("client-01") or {}
            queue_path = str(primary.get("command_queue") or
                             self.command_queue_path or "")
            journal_path = str(primary.get("journal_path") or
                               self.client_journal_path)
        if not queue_path:
            message = "client command queue is not configured"
            self.record_control_event(request, "rejected", message)
            self.save_state("command_rejected")
            return {"accepted": False, "queued": False, "error": message}

        request_id = str(request.get("request_id", "")) or f"agent-{uuid.uuid4().hex[:12]}"
        scenario_id = str(request.get("scenario_id", ""))
        queue_records = []
        not_before_ms = int(time.time() * 1000)
        for index, entry in enumerate(entries):
            command = str(entry.get("command", "")).strip()
            args = entry.get("args", [])
            if not command or not isinstance(args, list):
                raise ValueError(f"scenario entry {index} must have command and args list")
            command_text = " ".join([command, *(str(value) for value in args)]).strip()
            queue_records.append({
                "request_id": f"{request_id}:{index}",
                "command": command_text,
                "scenario_id": scenario_id,
                "step_id": str(entry.get("id", entry.get("label", index))),
                "step_index": index,
                "step_count": len(entries),
                "not_before_ms": not_before_ms,
            })
            not_before_ms += max(0, int(entry.get("delay_ms_after", 0) or 0))

        with open(queue_path, "a", encoding="utf-8", newline="\n") as queue:
            for record in queue_records:
                queue.write(json.dumps(record, separators=(",", ":")) + "\n")

        self.record_runtime_event(
            "dev-loop.command.request",
            {
                "request_id": request_id,
                "command_count": len(queue_records),
                "scenario_id": scenario_id,
                "client_pid": live_clients[0].pid,
                "client_id": requested_client or "client-01",
                "build": self.running_build,
                "events_path": journal_path,
                "queue_path": queue_path,
            },
            "dev-loop queued client command request",
        )
        self.record_control_event(request, "accepted", f"queued {len(queue_records)} client command(s)")
        self.save_state("command_queued")
        return {
            "accepted": True,
            "queued": True,
            "request_id": request_id,
            "command_count": len(queue_records),
            "client_pid": live_clients[0].pid,
            "client_id": requested_client or "client-01",
            "build": self.running_build,
            "events_path": journal_path,
            "queue_path": queue_path,
        }

    def queue_agent_command(self, request: dict) -> dict:
        command = str(request.get("command", "")).strip()
        if not command:
            return {"accepted": False, "queued": False, "error": "missing command"}
        return self._queue_agent_requests(request, [{"command": command, "args": []}])

    def queue_agent_scenario(self, request: dict) -> dict:
        try:
            scenario = self._scenario_json(str(request.get("scenario_file", "")))
            entries = []
            entries.extend(scenario.get("setup", []))
            entries.extend(scenario.get("steps", []))
            if not entries:
                raise ValueError("scenario has no setup or steps")
            request = dict(request)
            request["scenario_id"] = str(scenario["id"])
            return self._queue_agent_requests(request, entries)
        except (OSError, ValueError, json.JSONDecodeError) as error:
            message = f"scenario rejected: {error}"
            self.record_control_event(request, "rejected", message)
            self.save_state("scenario_rejected")
            return {"accepted": False, "queued": False, "error": message}

    def launch_for_control_request(self, request: dict) -> bool:
        """Keep launch exceptions visible and the daemon available for retry."""
        request_id = str(request.get("request_id", ""))
        press_epoch = request.get("dashboard_press_epoch")
        received_epoch = request.get("received_epoch")
        accept_latency_ms = None
        if isinstance(press_epoch, (int, float)) and isinstance(received_epoch, (int, float)):
            accept_latency_ms = round((float(received_epoch) - float(press_epoch)) * 1000.0, 1)
        received_perf = request.get("received_perf")
        queue_wait_ms = None
        if isinstance(received_perf, (int, float)):
            queue_wait_ms = round((time.perf_counter() - float(received_perf)) * 1000.0, 1)
        try:
            # Launch mode and profile data can change while the persistent
            # dashboard daemon is open. Resolve the current files for each new
            # launch instead of reusing the daemon's startup snapshot.
            self.profile = load_profile(self.profile.get("_path", "npc-navigation"))
            self.launch_mode = load_launch_mode(self.launch_mode_id)
            return self.launch_latest(
                request_id=request_id, accept_latency_ms=accept_latency_ms,
                queue_wait_ms=queue_wait_ms,
                dashboard_press_epoch=(float(press_epoch)
                                       if isinstance(press_epoch, (int, float)) else None))
        except Exception as error:
            details = traceback.format_exc(limit=12)
            self.last_message = f"launch failed with {type(error).__name__}: {error}"
            launch_id = str(self.launch_id or "")
            try:
                summary = launch_report.load_report(ROOT, launch_id) if launch_id else {}
                if (summary.get("request_id") != request_id or
                        summary.get("result") != "running"):
                    launch_id = utc_now()
                    self.launch_id = launch_id
                    launch_report.start_launch(
                        ROOT, launch_id, request_id=request_id, generation=0)
                prior_stages = launch_report.stages(ROOT, launch_id)
                successful_results = {
                    "succeeded", "ready", "started", "accepted", "selected",
                    "resolved", "passed", "matched", "reused", "completed",
                }
                last_completed_stage = next((
                    str(row.get("stage") or "")
                    for row in reversed(prior_stages)
                    if row.get("result") in successful_results
                ), "")
                failure = {
                    "stage": "launch_exception",
                    "result": "failed",
                    "request_id": request_id,
                    "run_id": str(self.run_id or ""),
                    "reason": self.last_message,
                    "exception_type": type(error).__name__,
                    "exception_message": str(error),
                    "last_completed_stage": last_completed_stage,
                }
                launch_report.append_stage(ROOT, launch_id, failure)
                launch_report.finish_launch(
                    ROOT, launch_id, "launch_exception", "failed",
                    self.last_message, create_issue=True,
                    exception_type=type(error).__name__,
                    last_completed_stage=last_completed_stage)
                self.record_runtime_event(
                    "dev-loop.launch.stage", failure, self.last_message)
            except Exception as report_error:
                self.record_runtime_event(
                    "dev-loop.launch.report-exception",
                    {
                        "request_id": request_id,
                        "launch_id": launch_id,
                        "exception_type": type(report_error).__name__,
                        "exception_message": str(report_error),
                    },
                    "failed to finalize launch report after launch exception",
                )
            self.record_runtime_event(
                "dev-loop.launch.exception",
                {
                    "request_id": request_id,
                    "exception_type": type(error).__name__,
                    "traceback": details[-12000:],
                },
                self.last_message,
            )
            print(f"[DEV] {self.last_message}\n{details}", file=sys.stderr)
            return False

    def observe_launch_windows(self, phase: str) -> dict:
        """Record the current child-window, focus, cursor, and firewall state."""
        pids = [os.getpid()]
        if self.server_pid:
            pids.append(self.server_pid)
        pids.extend(process.pid for process in self.processes)
        snapshot = _windows_launch_snapshot(pids)
        self.record_runtime_event(
            "dev-loop.launch.windows",
            {
                "phase": phase,
                "server_pid": self.server_pid,
                "client_pids": [process.pid for process in self.processes],
                "firewall_prompt_detected": bool(snapshot["firewall_windows"]),
                "foreground": snapshot["foreground"],
                "cursor_window": snapshot["cursor_window"],
                "cursor_position": snapshot.get("cursor_position"),
                "windows": snapshot["windows"],
                "firewall_windows": snapshot["firewall_windows"],
            },
            f"dev-loop launch window snapshot phase={phase}",
        )
        if snapshot["firewall_windows"]:
            self.record_runtime_event(
                "dev-loop.firewall_prompt",
                {
                    "phase": phase,
                    "detected": True,
                    "windows": snapshot["firewall_windows"],
                },
                "Windows Firewall consent window detected; no automatic response was sent",
            )
        return snapshot

    def monitor_launch_windows(self, duration: float = 5.0) -> dict:
        """Bound firewall/focus observation after the client becomes ready."""
        deadline = time.monotonic() + duration
        detected = False
        last_snapshot = self.observe_launch_windows("client_ready")
        while time.monotonic() < deadline:
            time.sleep(0.25)
            last_snapshot = _windows_launch_snapshot(
                [self.server_pid or 0] + [process.pid for process in self.processes]
            )
            if last_snapshot["firewall_windows"] and not detected:
                detected = True
                self.record_runtime_event(
                    "dev-loop.firewall_prompt",
                    {
                        "phase": "post_client_monitor",
                        "detected": True,
                        "windows": last_snapshot["firewall_windows"],
                    },
                    "Windows Firewall consent window detected during bounded launch monitor",
                )
        self.observe_launch_windows("post_client_monitor")
        if last_snapshot.get("firewall_windows"):
            self.firewall_result = "FIREWALL_PROMPT_DETECTED"
        elif self.firewall_result == "LOOPBACK_ONLY":
            self.firewall_result = "FIREWALL_CLEAR"
        return last_snapshot

    def restore_prelaunch_foreground(self, snapshot: dict) -> None:
        """Return focus to the user's prior window after child startup."""
        if os.name != "nt":
            return
        foreground = snapshot.get("foreground") or {}
        hwnd = int(foreground.get("hwnd") or 0)
        current = _windows_launch_snapshot()
        current_foreground = current.get("foreground") or {}
        if not hwnd or hwnd == int(current_foreground.get("hwnd") or 0):
            return
        launched_pids = {process.pid for process in self.processes}
        if int(current_foreground.get("pid") or 0) not in launched_pids:
            return  # The user switched windows during startup. Leave their focus alone.
        import ctypes

        user32 = ctypes.windll.user32
        if not user32.IsWindow(hwnd):
            self.record_runtime_event(
                "dev-loop.launch.focus_restore",
                {"requested": True, "restored": False, "reason": "prior window no longer exists"},
                "prior foreground window was unavailable",
            )
            return
        restored = bool(user32.SetForegroundWindow(hwnd))
        after = _windows_launch_snapshot().get("foreground")
        self.record_runtime_event(
            "dev-loop.launch.focus_restore",
            {
                "requested": True,
                "restored": restored,
                "prior_window": foreground,
                "after_window": after,
                "same_window": bool(after and after.get("hwnd") == hwnd),
            },
            "dev-loop attempted to restore the user's prelaunch foreground window",
        )

    def apply_launch_visibility(self) -> None:
        """Apply the profile's visible/headless policy to the client window."""
        if not self.processes:
            return
        client_pid = self.processes[-1].pid
        primary = self.client_instances.get("client-01") or {}
        if str(primary.get("launch_owner") or "") != "human · dashboard":
            from dev_loop import parallel_test_runs
            if self.launch_visibility == "visible" and parallel_test_runs._wait_event(
                    Path(self.client_journal_path), "game.generation.first_tick",
                    client_pid, 30.0):
                primary["window_placement"] = {"result": "dashboard_pending"}
            windows = []
        else:
            windows = _set_process_windows_visible(
                client_pid, self.launch_visibility == "visible")
        foreground = None
        if os.name == "nt":
            # Showing a dev-launched client must never take desktop focus.
            foreground = _windows_launch_snapshot().get("foreground")
        self.record_runtime_event(
            "dev-loop.launch.visibility",
            {
                "policy": self.launch_visibility,
                "client_pid": client_pid,
                "windows": windows,
                "foreground_after": foreground,
            },
            f"dev-loop applied {self.launch_visibility} client-window policy",
        )

    def latest_executable(self) -> Path:
        if self.latest_build_folder is None:
            return BUILD_ROOT / "(none)" / "mimita.exe"
        return BUILD_ROOT / self.latest_build_folder / "mimita.exe"

    def latest_build_identity(self) -> dict | None:
        if self.latest_build is None or self.latest_build_folder is None:
            return None
        info = published_identity_for_folder(BUILD_ROOT / self.latest_build_folder,
                                             executable_identity)
        if info is None:
            return None
        info.setdefault("source_generation", self.latest_generation)
        info["source_current"] = not self.latest_stale
        return info

    @staticmethod
    def build_id(identity: dict | None) -> str:
        if not identity:
            return ""
        return str(identity.get("build_id") or
                   f"{identity.get('artifact_id', identity.get('build_number', ''))}:{identity.get('sha256', '')}")

    def start_control_server(self) -> None:
        if self.control_socket is not None:
            return
        server = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        server.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        server.bind(("127.0.0.1", 0))
        server.listen(8)
        server.settimeout(0.5)
        self.control_socket = server
        self.control_port = int(server.getsockname()[1])
        self.control_thread = threading.Thread(
            target=self.control_loop, name="mimita-dev-control", daemon=True
        )
        self.control_thread.start()

    def stop_control_server(self) -> None:
        server = self.control_socket
        self.control_socket = None
        self.control_port = None
        if server is not None:
            try:
                server.close()
            except OSError:
                pass

    def control_loop(self) -> None:
        # Each connection is served independently so a slow full-status RPC
        # cannot block the constant-time health action (R-DEVLOOP-STATUS-01).
        while not self.stop_event.is_set():
            server = self.control_socket
            if server is None:
                return
            try:
                connection, _ = server.accept()
            except socket.timeout:
                continue
            except OSError:
                return
            threading.Thread(
                target=self._serve_control_connection,
                args=(connection,),
                name="mimita-dev-control-client",
                daemon=True,
            ).start()

    def _serve_control_connection(self, connection: socket.socket) -> None:
        try:
            connection.settimeout(3.0)
            request = receive_control_message(connection)
            if request.get("token") != self.control_token:
                response = {"accepted": False, "error": "invalid control token"}
            elif request.get("action") == "health":
                health = self.health_state()
                self.record_control_event(
                    request, "accepted",
                    f"health probe accepted heartbeat_age_ms={health.get('heartbeat_age_ms')}")
                response = {"accepted": True, "health": health}
            elif request.get("action") == "status":
                response = {"accepted": True,
                            "state": self.state(self.last_status_value)}
            else:
                request.setdefault("requested_by", "ai")
                request.setdefault("received_utc", utc_now())
                request.setdefault("received_epoch", time.time())
                request.setdefault("received_perf", time.perf_counter())
                self.control_requests.put(request)
                response = {
                    "accepted": True,
                    "queued": True,
                    "request_id": request.get("request_id", ""),
                    "state": self.state("request_queued"),
                }
            connection.sendall((json.dumps(response) + "\n").encode("utf-8"))
        except (OSError, ValueError, json.JSONDecodeError) as error:
            try:
                connection.sendall((json.dumps({"accepted": False, "error": str(error)}) + "\n").encode("utf-8"))
            except OSError:
                pass
        finally:
            try:
                connection.close()
            except OSError:
                pass

    def queue_build_request(self, request_id: str, mode: str = "debug") -> bool:
        request_id = request_id or f"build-{uuid.uuid4().hex[:12]}"
        mode = str(mode or "debug").strip().lower()
        if mode not in ("debug", "release"):
            return False
        with self.lock:
            if (self.active_build_generation is not None
                    and self.active_build_generation == self.generation
                    and self.active_build_mode == mode):
                if request_id not in self.active_build_request_ids:
                    self.active_build_request_ids.append(request_id)
                self.build_requests[request_id] = "building"
            else:
                if request_id not in self.pending_build_request_ids:
                    self.pending_build_request_ids.append(request_id)
                self.pending_build_request_modes[request_id] = mode
                self.pending_build_mode = mode
                self.build_requests[request_id] = "queued"
                self.build_pending = True
                if self.active_build_generation is None:
                    self.build_status = "pending"
                    if self.pending_build_since_monotonic is None:
                        self.pending_build_since_monotonic = time.monotonic()
            self.build_requests = dict(list(self.build_requests.items())[-32:])
        return True

    def queue_train_build(self, train_id: str,
                          mode: str = "debug") -> tuple[bool, str]:
        """Verify a sealed train manifest and queue one build for it."""
        if not train_id:
            return False, "train-build requires --train <id>"
        path = (ROOT / ".dev" / "agent-coord" / "trains" /
                f"{train_id}.json")
        try:
            train = json.loads(path.read_text(encoding="utf-8"))
        except (OSError, json.JSONDecodeError) as error:
            return False, f"train-build: cannot read {train_id}: {error}"
        if str(train.get("state") or "") != "sealed":
            return False, (
                f"train-build: {train_id} is {train.get('state') or 'missing'},"
                " not sealed")
        manifest = train.get("manifest")
        if not isinstance(manifest, dict) or not manifest:
            return False, f"train-build: {train_id} has no sealed manifest"
        for relative, record in manifest.items():
            target = ROOT / str(relative)
            try:
                data = target.read_bytes()
            except OSError as error:
                return False, (
                    f"train.snapshot.mismatch: {relative} unreadable: {error}")
            expected = str((record or {}).get("sha256") or "")
            actual = hashlib.sha256(data).hexdigest()
            if expected and actual != expected:
                return False, (
                    f"train.snapshot.mismatch: {relative} "
                    f"expected {expected[:8]} actual {actual[:8]}")
        if not self.queue_build_request(train_id, mode):
            return False, f"train-build: could not queue {train_id}"
        self.record_runtime_event(
            "dev-loop.train-build.queued",
            {"train_id": train_id,
             "paths": sorted(manifest),
             "build_mode": mode},
            "sealed train manifest verified and build queued")
        return True, f"train-build queued: {train_id}"

    def queue_batch_build(self, request_id: str, linker: str = "auto",
                          build_mode: str = "debug",
                          requested_by: str = "") -> tuple[bool, str]:
        """Seal saved inputs and queue one explicit Mode 3 build wave."""
        request_id = request_id or f"batch-{uuid.uuid4().hex[:12]}"
        net_delta_ms = 0.0
        reverted_paths: list[str] = []
        net_noop: dict | None = None
        with self.lock:
            if self.active_batch:
                return False, (
                    f"batch {self.active_batch.get('request_id')} is still building"
                )
            if not self.batch_pending or not self.batch_targets:
                return False, "there are no saved compiler inputs waiting in the batch"
            generation = self.batch_generation
            original_targets = set(self.batch_targets)
            original_paths = list(self.batch_changed_paths.values())
            paths = original_paths
            if original_paths:
                baseline_manifests: dict[str, Path] = {}
                if self.latest_build_folder:
                    exe_manifest = (BUILD_ROOT / self.latest_build_folder /
                                    "source-manifest.json")
                    if exe_manifest.is_file():
                        baseline_manifests["cold"] = exe_manifest
                try:
                    game_current = json.loads(
                        (ROOT / "build" / "game" / "current.json").read_text(
                            encoding="utf-8"))
                    game_attempt = json.loads(
                        (ROOT / "build" / "game" / "last-attempt.json").read_text(
                            encoding="utf-8"))
                    source_root = str(game_current.get("source_root") or "")
                    if source_root:
                        source_path = Path(source_root)
                        if not source_path.is_absolute():
                            source_path = ROOT / source_path
                        game_manifest = source_path.parent / "source-manifest.json"
                        if game_manifest.is_file():
                            baseline_manifests["game"] = game_manifest
                            exe_identity = self.latest_build_identity() or {}
                            if can_share_source_generation_baseline(
                                    exe_identity.get("source_generation"),
                                    game_attempt.get("source_generation"),
                                    game_current.get("revision"),
                                    game_attempt.get("revision"),
                                    exe_identity.get("request_ids"),
                                    game_attempt.get("request_ids")):
                                # Same-batch request IDs prove provenance across
                                # daemon restarts; old artifacts without IDs fail open.
                                baseline_manifests["cold"] = game_manifest
                except (OSError, json.JSONDecodeError, TypeError, ValueError):
                    pass  # Missing/stale baseline manifests fail open.

                net_delta_started = time.monotonic()
                paths, reverted_paths = filter_reverted_batch_paths(
                    ROOT, original_paths, baseline_manifests)
                net_delta_ms = round(
                    (time.monotonic() - net_delta_started) * 1000.0, 3)
                targets = {
                    str(row.get("target")) for row in paths
                    if isinstance(row, dict) and row.get("target") in {"cold", "game"}
                }
                # Malformed or incomplete batch records must preserve their
                # original target set instead of silently dropping work.
                if paths and not targets:
                    paths = original_paths
                    targets = original_targets
                    reverted_paths = []
                if not paths and reverted_paths:
                    self.batch_pending = False
                    self.batch_targets.clear()
                    self.batch_changed_paths.clear()
                    self.batch_started_utc = None
                    net_noop = {
                        "request_id": request_id,
                        "generation": generation,
                        "status": "no_net_source_changes",
                        "original_targets": sorted(original_targets),
                        "reverted_paths": list(reverted_paths),
                        "net_delta_ms": net_delta_ms,
                    }
                    self.last_batch_result = dict(net_noop)
                    self.last_message = (
                        f"Mode 3 generation {generation} has no content changes "
                        "relative to the published artifacts; build skipped"
                    )
            else:
                # A target with no path record is unexpected; fail open.
                targets = original_targets

            if net_noop is None:
                targets = targets or original_targets
                paths = paths or original_paths
                self.active_batch = {
                    "request_id": request_id,
                    "requested_by": str(requested_by or "unknown"),
                    "generation": generation,
                    "targets": targets,
                    "completed": set(),
                    "failed": False,
                    "paths": paths,
                }
                self.batch_pending = False
                self.batch_targets.clear()
                self.batch_changed_paths.clear()
                self.batch_started_utc = None
                self.last_batch_result = {
                    "request_id": request_id, "status": "building",
                    "generation": generation, "targets": sorted(targets),
                }

        if net_noop is not None:
            self.record_runtime_event(
                "dev-loop.batch.no_net_changes", net_noop,
                "reverted saved inputs match their published target snapshots")
            self.save_state("batch_no_net_source_changes")
            return True, self.last_message

        cold_request = f"{request_id}:mode3:cold"
        game_request = f"{request_id}:mode3:game"
        queued = True
        if "cold" in targets:
            queued = self.queue_build_request(cold_request, build_mode) and queued
        if "game" in targets:
            queued = self.queue_game_dll_request(
                game_request,
                {"linker": linker, "batch_id": request_id,
                 "batch_generation": generation, "changed_paths": paths},
                revision=generation, force=True,
            ) and queued

        if not queued:
            with self.lock:
                batch = self.active_batch
                if batch and batch.get("request_id") == request_id:
                    self._restore_batch_locked(batch)
                    self.active_batch = None
                    self.last_batch_result = {
                        "request_id": request_id, "status": "failed",
                        "generation": generation, "targets": sorted(targets),
                    }
            return False, "the root dev-loop could not queue every target in the batch"

        if "game" in targets and "cold" not in targets:
            self.start_game_build_worker()
        target_text = "+".join(sorted(targets))
        message = (
            f"Mode 3 sealed generation {generation} ({target_text}); "
            f"queued {len(paths)} changed compiler input(s)"
        )
        self.last_message = message
        self.record_runtime_event(
            "dev-loop.batch.sealed",
            {"request_id": request_id,
             "requested_by": str(requested_by or "unknown"),
             "generation": generation,
             "targets": sorted(targets), "changed_paths": paths,
             "reverted_paths": list(reverted_paths),
             "net_delta_ms": net_delta_ms},
            "explicit root-dev-loop Mode 3 batch request",
        )
        self.save_state("batch_build_queued")
        return True, message

    def _restore_batch_locked(self, batch: dict,
                              targets: set[str] | None = None) -> None:
        """Return a failed sealed batch to the visible pending batch."""
        restore_targets = set(targets or batch.get("targets") or set())
        self.batch_pending = True
        self.batch_generation = max(
            self.batch_generation, int(batch.get("generation") or 0), self.generation)
        self.batch_targets.update(restore_targets)
        for row in batch.get("paths") or []:
            path = str(row.get("path") or "")
            if path and str(row.get("target") or "") in restore_targets:
                self.batch_changed_paths[path] = dict(row)
        if self.batch_started_utc is None:
            self.batch_started_utc = utc_now()

    def finish_batch_target(self, request_ids: list[str], target: str,
                            success: bool, generation: int) -> None:
        expected_suffix = f":mode3:{target}"
        with self.lock:
            batch = self.active_batch
            if not batch:
                return
            expected_request = f"{batch.get('request_id')}{expected_suffix}"
            if expected_request not in request_ids:
                return
            batch_generation = int(batch.get("generation") or 0)
            if generation != batch_generation or not success:
                batch["failed"] = True
                if not success:
                    batch.setdefault("failed_targets", set()).add(target)
            batch.setdefault("completed", set()).add(target)
            if batch["completed"] >= batch.get("targets", set()):
                if batch.get("failed"):
                    self._restore_batch_locked(
                        batch, set(batch.get("failed_targets") or batch["targets"]))
                    self.last_batch_result = {
                        "request_id": batch.get("request_id"), "status": "failed",
                        "generation": batch_generation,
                        "targets": sorted(batch.get("targets", set())),
                    }
                    self.last_message = (
                        f"Mode 3 batch {batch.get('request_id')} failed; "
                        "saved inputs remain pending for an explicit retry"
                    )
                else:
                    self.last_batch_result = {
                        "request_id": batch.get("request_id"), "status": "success",
                        "generation": batch_generation,
                        "targets": sorted(batch.get("targets", set())),
                    }
                    self.last_message = (
                        f"Mode 3 batch {batch.get('request_id')} completed "
                        f"generation {batch_generation}"
                    )
                self.active_batch = None
        self.save_state("batch_build_failed" if not success else "batch_target_completed")

    def _retry_transient_game_build(self, revision: str, error: str) -> None:
        if self.build_trigger_mode == "batch":
            return
        text = str(error or "").lower()
        transient = any(token in text for token in (
            "permissionerror", "access is denied", "publish",
            "file is being used", "sharing violation"))
        if not transient or not revision:
            return
        with self.lock:
            if int(self.game_build_retry_counts.get(revision) or 0) >= 1:
                return
            self.game_build_retry_counts[revision] = 1
        try:
            free = shutil.disk_usage(ROOT).free
            required = max(0, int(os.environ.get(
                "MIMITA_GAME_BUILD_MIN_FREE_MB", "2048") or 2048)) * 1024 * 1024
        except (OSError, ValueError):
            return
        if free < required:
            return
        self.queue_game_dll_request(
            f"retry-{revision}", revision=revision, force=True)

    def _queue_build_if_needed(self) -> None:
        with self.lock:
            if (self.active_build_generation is None
                    or self.active_build_generation != self.generation):
                self.build_pending = True
                if self.active_build_generation is None:
                    self.build_status = "pending"
                    if self.pending_build_since_monotonic is None:
                        self.pending_build_since_monotonic = time.monotonic()

    def _remember_request_detail(self, meta: dict, status: str, *,
                                 wait_reason: str = "",
                                 build_attempt_id: str = "",
                                 generation: int = 0) -> None:
        request_id = str((meta or {}).get("request_id") or "")
        if not request_id:
            return
        with self.lock:
            details = getattr(self, "game_build_request_details", None)
            if not isinstance(details, dict):
                details = {}
                self.game_build_request_details = details
            previous = dict(details.get(request_id) or {})
            attempt = str(build_attempt_id or previous.get("build_attempt_id") or "")
            previous.update({
                "request_id": request_id,
                "agent": str((meta or {}).get("agent") or previous.get("agent") or ""),
                "kind": str((meta or {}).get("kind") or previous.get("kind") or "integration"),
                "issue_id": str((meta or {}).get("issue_id") or previous.get("issue_id") or ""),
                "status": status,
                "wait_reason": str(wait_reason),
                "build_attempt_id": attempt,
                "generation": int(generation or previous.get("generation") or 0),
                "updated_utc": utc_now(),
            })
            details[request_id] = previous
            self.game_build_request_details = dict(
                list(details.items())[-32:])

    def _coord_update_request(self, meta: dict, status: str, **fields) -> bool:
        request_id = str((meta or {}).get("request_id") or "")
        if not request_id:
            return False
        payload = {**meta, "agent": str(meta.get("agent") or "dev-loop")}
        ok = _coord_build_update(payload, status, **fields)
        self._remember_request_detail(
            meta, status, wait_reason=str(fields.get("wait_reason") or ""),
            build_attempt_id=str(fields.get("build_attempt_id") or ""),
            generation=int(fields.get("generation") or 0))
        return bool(ok)

    def _release_descriptor(self, request_id: str) -> dict | None:
        request_id = str(request_id or "")
        if not request_id:
            return None
        descriptor = self.pending_release_builds.get(request_id)
        if descriptor:
            return descriptor
        try:
            from dev_loop.release_build import load_descriptor
            descriptor = load_descriptor(ROOT, request_id)
        except Exception:
            descriptor = None
        if descriptor:
            self.pending_release_builds[request_id] = descriptor
            return descriptor
        return None

    def _start_release_publish(self, request_id: str, result: dict) -> None:
        if not self._release_descriptor(request_id):
            return
        with self.lock:
            existing = self.release_publish_threads.get(request_id)
            if existing is not None and existing.is_alive():
                return
            worker = threading.Thread(
                target=self._run_release_publish_job,
                args=(str(request_id), dict(result or {})),
                name=f"dev-loop-release-publish-{request_id}",
                daemon=True,
            )
            self.release_publish_threads[request_id] = worker
        worker.start()

    def _run_release_publish_job(self, request_id: str, result: dict) -> None:
        try:
            from dev_loop import release_build
            from dev_loop.launcher_build import run_launcher_build

            config = release_build.load_env_config()

            def coord_update(rid: str, status: str, **fields) -> None:
                brain = _coord_build_request(rid) or {}
                meta = {
                    "request_id": rid,
                    "agent": str(brain.get("agent") or "release-builder"),
                    "cohort": str(brain.get("cohort") or ""),
                    "issue_id": str(brain.get("issue_id") or ""),
                    "kind": str(brain.get("kind") or "integration"),
                    "base_generation": int(brain.get("base_generation") or 0),
                }
                self._coord_update_request(meta, status, **fields)

            def launcher_builder(rid: str) -> dict:
                return run_launcher_build(
                    ROOT, rid, "release-builder", log=self._record_build_output,
                    allowed_statuses=("approved", "queued", "building", "published"),
                )

            status = release_build.run_after_game_build(
                repo=ROOT, request_id=str(request_id), build_result=result,
                config=config, launcher_builder=launcher_builder,
                coord_update=coord_update,
            )
            status = dict(status or {})
            published = str(status.get("status") or "") == "published"
            with self.lock:
                self.last_message = (
                    f"release {request_id} published {status.get('build_id') or ''}".strip()
                    if published else
                    f"release {request_id} failed: {status.get('error') or 'unknown error'}"
                )
                self.pending_release_builds.pop(str(request_id), None)
                self.release_publish_threads.pop(str(request_id), None)
            self.record_runtime_event(
                "dev-loop.release-build.published" if published
                else "dev-loop.release-build.failed",
                {
                    "request_id": str(request_id),
                    "commit": status.get("commit") or "",
                    "build_id": status.get("build_id") or "",
                    "manifest_sha256": status.get("manifest_sha256") or "",
                    "release_id": status.get("release_id"),
                    "release_url": status.get("release_url") or "",
                    "discord_delivered_now": status.get("discord_delivered_now", 0),
                    "generation": status.get("generation") or result.get("generation") or 0,
                    "build_attempt_id": result.get("build_attempt_id") or "",
                    "error": status.get("error") or "",
                },
                "root dev-loop release publication finished"
                if published else "root dev-loop release publication failed",
            )
            self.save_state("release_published" if published else "release_failed")
        except Exception as error:  # noqa: BLE001 - never kill the daemon
            with self.lock:
                self.release_publish_threads.pop(str(request_id), None)
            self.record_runtime_event(
                "dev-loop.release-build.failed",
                {"request_id": str(request_id), "error": str(error)},
                "root dev-loop release publication crashed",
            )

    def queue_game_dll_request(self, request_id: str,
                               metadata: dict | None = None, *,
                               revision: int | str | None = None,
                               force: bool = False) -> bool:
        request_id = request_id or f"game-dll-{uuid.uuid4().hex[:12]}"
        revision_text = str(
            revision if revision not in (None, "") else
            (metadata or {}).get("revision") or self.generation)
        metadata = dict(metadata or {})
        metadata.setdefault("revision", revision_text)
        snapshot_text = str(
            metadata.get("snapshot_fingerprint")
            or metadata.get("snapshot_revision")
            or "").strip()
        if snapshot_text:
            metadata["snapshot_fingerprint"] = snapshot_text
        with self.lock:
            if not hasattr(self, "game_build_request_snapshots"):
                self.game_build_request_snapshots = {}
            if not hasattr(self, "game_build_pending_snapshot"):
                self.game_build_pending_snapshot = ""
            if not hasattr(self, "game_build_active_snapshot"):
                self.game_build_active_snapshot = ""
            if (not force and
                    self.game_build_failed_revision == revision_text):
                self.game_build_requests[request_id] = "blocked"
                self.game_build_detail = (
                    f"revision {revision_text} failed; waiting for a new "
                    "revision or explicit retry")
                return False
            if (self.game_build_worker is not None and
                    self.game_build_active_revision == revision_text):
                if request_id not in self.active_game_build_request_ids:
                    self.active_game_build_request_ids.append(request_id)
                self.game_build_requests[request_id] = "building"
            else:
                if (self.game_build_pending_revision and
                        self.game_build_pending_revision != revision_text):
                    for old_request in self.pending_game_build_request_ids:
                        self.game_build_requests[old_request] = "superseded"
                    self.game_build_superseded += len(
                        self.pending_game_build_request_ids)
                    self.pending_game_build_request_ids.clear()
                if request_id not in self.pending_game_build_request_ids:
                    self.pending_game_build_request_ids.append(request_id)
                self.game_build_pending_revision = revision_text
                if snapshot_text:
                    self.game_build_pending_snapshot = snapshot_text
                self.game_build_requests[request_id] = "queued"
            if snapshot_text:
                self.game_build_request_snapshots[request_id] = snapshot_text
            self.game_build_desired_revision = revision_text
            self.game_build_request_revisions[request_id] = revision_text
            self.game_build_requests = dict(list(self.game_build_requests.items())[-32:])
            self.game_build_request_meta[request_id] = metadata
            self.game_build_request_meta = dict(
                list(self.game_build_request_meta.items())[-32:])
            self.game_build_request_revisions = dict(
                list(self.game_build_request_revisions.items())[-32:])
            self.game_build_request_snapshots = dict(
                list(self.game_build_request_snapshots.items())[-32:])
        return True

    def _record_game_build_output(self, line: str) -> None:
        """Consume one worker output line without blocking on durable state IO.

        The game-build worker emits stage lines and raw test stdout while it is
        on the build critical path. Rebuilding full dev-loop state (journal tail
        reads plus fsynced state.json) for every line stalls that path by
        0.2-0.4 s per line. Keep the live text in memory and the bounded stage
        event in the journal; the main loop persists state at its normal
        cadence and drain_game_build_completions flushes the terminal state.
        """
        self.build_stop.output(line)
        detail = line.rstrip()[-240:]
        event_payload = None
        event_name = ""
        reason = ""
        for prefix, name, label in (
            ("[GAME_NOTE] ", "dev-loop.game-build.started",
             "saved compiler inputs captured for game DLL build"),
            ("[GAME_STAGE] ", "dev-loop.game-build.stage",
             "whole-game DLL build phase changed"),
            ("[GAME_FILE] ", "dev-loop.game-build.file",
             "game DLL translation unit completed"),
            ("[GAME_SCAN] ", "dev-loop.game-build.scan",
             "game DLL object cache scan progressed"),
            ("[GAME_ERROR] ", "dev-loop.game-build.error",
             "game DLL build reported an actionable failure"),
            ("[GAME_RESULT] ", "dev-loop.game-build.result",
             "game DLL build reached a terminal result"),
        ):
            if line.startswith(prefix):
                try:
                    event_payload = json.loads(line[len(prefix):])
                except (ValueError, json.JSONDecodeError):
                    event_payload = None
                event_name, reason = name, label
                break
        if isinstance(event_payload, dict) and event_name:
            self.record_runtime_event(event_name, event_payload, reason)
        if not detail:
            return
        with self.lock:
            self.game_build_detail = detail
            self.last_message = detail
            if event_name not in ("dev-loop.game-build.file",
                                  "dev-loop.game-build.scan"):
                self.last_status_value = "game_building"

    def start_game_build_worker(self) -> None:
        queued = False
        first_wait = False
        storage_blocked = False
        metas = []
        request_ids = []
        worker = None
        active_attempt_id = ""
        degraded_resource_admission = False
        degraded_snapshot = {}
        with self.lock:
            if self.game_build_worker is not None or not self.pending_game_build_request_ids:
                return
            if self.build_worker is not None or self.active_build_generation is not None:
                return
            if getattr(self, "adopted_game_build_attempts", None):
                return
            if (self.active_batch and not self.active_batch.get("failed")
                    and "cold" in self.active_batch.get("targets", set())
                    and "cold" not in self.active_batch.get("completed", set())):
                return
            if getattr(self, "durable_storage_unavailable", False):
                storage_blocked = True
                self.game_build_status = "blocked_storage"
                storage_error = str(getattr(self, "state_write_last_error", "") or
                                    "state write failed")
                self.game_build_detail = (
                    "durable storage unavailable; refusing to admit new builds "
                    f"({storage_error})")
                self.last_message = self.game_build_detail
                request_ids = list(self.pending_game_build_request_ids)
                metas = [dict(self.game_build_request_meta.get(item) or {})
                         for item in request_ids]
                queued = True
            else:
                admission = getattr(self, "build_resource_admission", None)
                if admission is None:
                    admission = BuildResourceAdmission()
                    self.build_resource_admission = admission
                    admission.start()
                if not admission.ready:
                    snapshot = admission.snapshot()
                    now_wait = time.monotonic()
                    wait_started = getattr(
                        self, "_resource_wait_started_monotonic", None)
                    if not isinstance(wait_started, (int, float)):
                        wait_started = now_wait
                        self._resource_wait_started_monotonic = wait_started
                    waited_seconds = max(0.0, now_wait - float(wait_started))
                    cpu_sample = snapshot.get("cpu_percent")
                    ram_sample = snapshot.get("available_ram_mb")
                    degraded_ok = (
                        waited_seconds >= RESOURCE_WAIT_BUDGET_SECONDS
                        and isinstance(cpu_sample, (int, float))
                        and isinstance(ram_sample, (int, float))
                        and not snapshot.get("paging_pressure")
                        and float(ram_sample) >= DEGRADED_RESOURCE_MIN_RAM_MB)
                    if degraded_ok:
                        degraded_resource_admission = True
                        degraded_snapshot = dict(snapshot)
                        degraded_snapshot["waited_seconds"] = round(
                            waited_seconds, 3)
                    else:
                        first_wait = self.game_build_status != "queued"
                        self.game_build_status = "queued"
                        reason = str(snapshot.get("reason") or "sampling")
                        self.game_build_detail = (
                            "queued for resource pressure to clear "
                            f"(CPU {snapshot.get('cpu_percent')}, RAM "
                            f"{snapshot.get('available_ram_mb')} MB; {reason})")
                        self.last_message = self.game_build_detail
                        request_ids = list(self.pending_game_build_request_ids)
                        metas = [dict(self.game_build_request_meta.get(item) or {})
                                 for item in request_ids]
                        queued = True
                if not queued:
                    request_ids = list(self.pending_game_build_request_ids)
                    active_revision = self.game_build_pending_revision or str(
                        self.generation)
                    self.pending_game_build_request_ids.clear()
                    self.game_build_pending_revision = ""
                    self.active_game_build_request_ids = request_ids
                    self.game_build_active_revision = active_revision
                    self.game_build_active_snapshot = getattr(
                        self, "game_build_pending_snapshot", "")
                    self.game_build_pending_snapshot = ""
                    active_attempt_id = new_game_build_attempt_id()
                    self.game_build_active_attempt_id = active_attempt_id
                    self.build_stop.begin("game-dll", active_attempt_id, {
                        "request_ids": request_ids, "revision": active_revision,
                        "source_snapshot": self.game_build_active_snapshot})
                    self._resource_wait_started_monotonic = None
                    self.game_build_status = "building"
                    self.game_build_started_utc = utc_now()
                    self.game_build_source_generation = (
                        int(active_revision) if active_revision.isdigit()
                        else self.generation)
                    self.game_build_detail = "starting whole-game build"
                    self.last_message = "building whole-game DLL generation"
                    for request_id in request_ids:
                        self.game_build_requests[request_id] = "building"
                        meta = dict(self.game_build_request_meta.get(request_id) or {})
                        if meta.get("request_id"):
                            metas.append(meta)
                    worker = threading.Thread(
                        target=self._run_game_build_worker,
                        args=(request_ids, self.game_build_source_generation or 0),
                        name="dev-loop-game-build",
                        daemon=False,
                    )
                    self.game_build_worker = worker
        if queued:
            # Persist queue/coordination changes outside the daemon state lock.
            if storage_blocked:
                if not getattr(self, "_storage_blocked_reported", False):
                    self._storage_blocked_reported = True
                    for meta in metas:
                        if meta.get("request_id"):
                            self._coord_update_request(
                                meta, "queued",
                                wait_reason="durable_state_unavailable")
                    self.record_runtime_event(
                        "dev-loop.build.admission-blocked",
                        {"reason": "durable_state_unavailable",
                         "failures": int(getattr(self, "state_write_failures", 0)),
                         "error": str(getattr(self, "state_write_last_error", "")),
                         "request_ids": [
                             str(meta.get("request_id") or "")
                             for meta in metas if meta.get("request_id")]},
                        self.game_build_detail)
                self.save_state("game_build_blocked_storage")
            elif first_wait:
                for meta in metas:
                    if meta.get("request_id"):
                        self._coord_update_request(
                            meta, "queued", wait_reason="resource_pressure")
                self.save_state("game_build_waiting_for_resources")
            return
        for meta in metas:
            if meta.get("request_id"):
                self._coord_update_request(
                    meta, "building", wait_reason="",
                    build_attempt_id=active_attempt_id)
        if degraded_resource_admission:
            self.record_runtime_event(
                "dev-loop.build.resource-wait-expired",
                {"build_attempt_id": active_attempt_id,
                 "request_ids": list(request_ids),
                 "waited_seconds": degraded_snapshot.get("waited_seconds"),
                 "snapshot": degraded_snapshot,
                 "admission": "single_job_degraded"},
                "resource wait budget expired; admitted one degraded compile job")
        if active_attempt_id:
            self.record_runtime_event(
                "dev-loop.build.attempt-started",
                {"build_attempt_id": active_attempt_id,
                 "request_ids": list(request_ids),
                 "source_generation": self.game_build_source_generation,
                 "revision": self.game_build_active_revision},
                "root dev-loop admitted game DLL build attempt")
        if worker is not None:
            worker.start()
        # Start the worker before the one unavoidable admission state write so
        # its snapshot/validation setup does not wait behind state IO.
        self.save_state("game_building")

    def _run_game_build_worker(self, request_ids: list[str],
                               source_generation: int) -> None:
        started = time.monotonic()
        metadata = {}
        attempt_id = str(getattr(self, "game_build_active_attempt_id", "") or "")
        try:
            with self.lock:
                for request_id in request_ids:
                    value = self.game_build_request_meta.get(request_id)
                    if value:
                        metadata[request_id] = dict(value)
            build_metadata = dict(next(
                (value for value in metadata.values()
                 if str(value.get("kind") or "") == "preview"), {}))
            for value in metadata.values():
                if value.get("linker"):
                    build_metadata["linker"] = value["linker"]
                    break
            for value in metadata.values():
                requested_priority = str(value.get("priority") or "").strip().lower()
                if requested_priority in {"idle", "below_normal", "normal", "high"}:
                    build_metadata["priority"] = requested_priority
                    break
            build_metadata["request_lifecycle"] = (
                _coord_build_request_lifecycle(request_ids))
            result = run_game_build_worker(
                ROOT, request_ids, self.pending_build_mode, source_generation,
                on_output=self._record_game_build_output,
                build_metadata=build_metadata,
                attempt_id=attempt_id or None, stop_event=self.build_stop.event)
        except Exception as error:  # noqa: BLE001 - report through dev-loop state
            result = {"success": False, "error": str(error),
                      "request_ids": request_ids,
                      "build_attempt_id": attempt_id}
        result["duration_seconds"] = time.monotonic() - started
        attempt_id = str(result.get("build_attempt_id") or attempt_id or "")
        result["build_attempt_id"] = attempt_id
        if not result.get("snapshot_fingerprint"):
            result["snapshot_fingerprint"] = str(
                result.get("revision") or result.get("source_revision") or "")
        for request_id, meta in metadata.items():
            if not meta.get("request_id"):
                continue
            brain = {"request_id": request_id, **meta}
            if result.get("success"):
                if self._release_descriptor(request_id):
                    self._coord_update_request(
                        brain, "building",
                        generation=int(result.get("generation") or 0),
                        dll_path=str(result.get("dll") or ""),
                        dll_sha256=str(result.get("code_hash") or ""),
                        build_attempt_id=attempt_id)
                else:
                    _publish_agent_pointers(result, meta)
                    self._coord_update_request(
                        brain, "published",
                        generation=int(result.get("generation") or 0),
                        dll_path=str(result.get("dll") or ""),
                        dll_sha256=str(result.get("code_hash") or ""),
                        build_attempt_id=attempt_id)
            else:
                self._coord_update_request(
                    brain, "failed",
                    wait_reason=str(result.get("error") or "build failed"),
                    build_attempt_id=attempt_id)
        self.game_build_completions.put(result)

    def drain_game_build_completions(self) -> None:
        while True:
            try:
                result = self.game_build_completions.get_nowait()
            except Empty:
                return
            with self.lock:
                success = bool(result.get("success"))
                request_ids = list(dict.fromkeys(
                    [*result.get("request_ids", []), *self.active_game_build_request_ids]
                ))
                completed_revision = self.game_build_active_revision or str(
                    result.get("source_generation") or "")
                self.active_game_build_request_ids = []
                active_snapshot = self.game_build_active_snapshot
                self.game_build_active_revision = ""
                self.game_build_active_snapshot = ""
                self.game_build_worker = None
                self.build_stop.finish(self.build_stop.event)
                completed_attempt_id = str(
                    result.get("build_attempt_id") or
                    getattr(self, "game_build_active_attempt_id", "") or "")
                result["build_attempt_id"] = completed_attempt_id
                self.game_build_active_attempt_id = ""
                self._resource_wait_started_monotonic = None
                self.last_game_build_result = "success" if success else "failed"
                self.last_game_build_duration_seconds = float(result.get("duration_seconds", 0))
                result_snapshot = str(
                    result.get("snapshot_fingerprint")
                    or result.get("revision") or active_snapshot or "")
                if success:
                    self.game_build_last_success_revision = completed_revision
                    if result_snapshot:
                        self.game_build_last_success_snapshot = result_snapshot
                    self.game_build_failed_revision = ""
                    self.game_build_failed_snapshot = ""
                    self.game_build_failed_signature = ""
                    self.game_build_retry_counts.pop(completed_revision, None)
                else:
                    self.game_build_failed_revision = completed_revision
                    if result_snapshot:
                        self.game_build_failed_snapshot = result_snapshot
                    self.game_build_failed_signature = str(
                        result.get("error") or result.get("failed_phase") or
                        "build failed")
                for request_id in request_ids:
                    self.game_build_requests[request_id] = self.last_game_build_result
                self.game_build_requests = dict(list(self.game_build_requests.items())[-32:])
                if success:
                    self.game_build_status = "published"
                    self.game_build_generation = int(result.get("generation") or 0) or None
                    if result.get("no_op"):
                        self.game_build_detail = (
                            f"no_op: generation {self.game_build_generation} already "
                            f"matches revision {str(result.get('revision') or '')[:12]}")
                    else:
                        self.game_build_detail = (
                            f"published generation {self.game_build_generation} "
                            f"{result.get('dll') or ''}")
                    self.last_message = self.game_build_detail
                else:
                    self.game_build_status = "failed"
                    self.game_build_detail = str(result.get("error") or "game build failed")
                    self.last_message = self.game_build_detail
            # Late-attached request IDs may not have been in the worker's
            # startup metadata snapshot; close every attached request with
            # the actual attempt outcome, including failure.
            for request_id in request_ids:
                brain = _coord_build_request(request_id)
                if not brain:
                    continue
                if str(brain.get("status")) not in (
                        "approved", "queued", "building"):
                    continue
                meta = {"request_id": request_id,
                        "agent": str(brain.get("agent") or ""),
                        "cohort": str(brain.get("cohort") or ""),
                        "issue_id": str(brain.get("issue_id") or ""),
                        "kind": str(brain.get("kind") or "integration"),
                        "base_generation": int(
                            brain.get("base_generation") or 0)}
                if success:
                    if self._release_descriptor(request_id):
                        # Release build requests stay in "building" until
                        # packaging/GitHub publication/Discord outbox complete.
                        continue
                    _publish_agent_pointers(result, meta)
                    self._coord_update_request(
                        meta, "published",
                        generation=int(result.get("generation") or 0),
                        dll_path=str(result.get("dll") or ""),
                        dll_sha256=str(result.get("code_hash") or ""),
                        build_attempt_id=completed_attempt_id)
                else:
                    self._coord_update_request(
                        meta, "failed",
                        wait_reason=str(result.get("error") or
                                        self.game_build_detail or "build failed"),
                        build_attempt_id=completed_attempt_id)
            for request_id in request_ids:
                if self._release_descriptor(request_id):
                    self._start_release_publish(request_id, result)
            self.finish_batch_target(
                request_ids, "game", success,
                int(completed_revision) if str(completed_revision).isdigit()
                else self.generation,
            )
            if not success and not result.get("cancelled"):
                self._retry_transient_game_build(
                    completed_revision, self.game_build_detail)
            self.save_state("game_build_succeeded" if success else "game_build_failed")
            self.record_runtime_event(
                "dev-loop.game-generation.ready" if success
                else "dev-loop.game-build.failed",
                {"generation": result.get("generation"),
                 "dll": result.get("dll") or "",
                 "build_attempt_id": result.get("build_attempt_id") or "",
                 "source_generation": result.get("source_generation"),
                 "revision": result.get("revision") or "",
                 "code_hash": result.get("code_hash") or "",
                 "success": success,
                 "no_op": bool(result.get("no_op")),
                 "duration_seconds": self.last_game_build_duration_seconds,
                 "worker_total_seconds": result.get("worker_total_seconds"),
                 "postmortem": result.get("postmortem") or {},
                 "end_to_end": (result.get("end_to_end")
                                or (result.get("postmortem") or {}).get(
                                    "end_to_end") or {}),
                 "request_ids": request_ids,
                 "notes": result.get("notes") or [],
                 "changed_paths": result.get("changed_paths") or [],
                 "timing_jsonl": result.get("timing_jsonl") or "",
                 "summary_json": result.get("summary_json") or "",
                 "last_attempt_json": result.get("last_attempt_json") or "",
                 "failed_phase": result.get("failed_phase") or "",
                 "errors": result.get("errors") or [],
                 "error": "" if success else self.game_build_detail},
                "whole-game generation published or reused" if success
                else "whole-game generation build failed",
            )
            print(f"[DEV GAME] {'published' if success else 'failed'}: {self.game_build_detail}")
            if (success and not result.get("no_op") and not self.shutting_down
                    and int(result.get("generation") or 0) > 0):
                is_preview = False
                with self.lock:
                    for request_id in request_ids:
                        meta = self.game_build_request_meta.get(request_id) or {}
                        if str(meta.get("kind") or "") == "preview":
                            is_preview = True
                            break
                if not is_preview:
                    self.start_post_build_verification(
                        int(result.get("generation") or 0),
                        str(result.get("build_attempt_id") or ""))

    def _emit_post_build_event(self, event: str, fields: dict, reason: str) -> None:
        self.record_runtime_event(event, fields, reason)

    def start_post_build_verification(self, generation: int, attempt_id: str) -> None:
        if int(generation or 0) <= 0:
            return
        with self.lock:
            if self.shutting_down:
                return
            thread = self.post_build_verification_thread
            if thread is not None and thread.is_alive():
                item = {"generation": int(generation), "attempt_id": str(attempt_id)}
                if item not in self.pending_post_build_verifications:
                    self.pending_post_build_verifications.append(item)
                return
            self.post_build_verification_status = "running"
            self.post_build_verification_generation = int(generation)
            self.post_build_verification_attempt_id = str(attempt_id)
            self.post_build_verification_report = ""
            self.post_build_verification_failures = []
            self.post_build_verification_result = {}
            thread = threading.Thread(
                target=self._run_post_build_verification,
                args=(int(generation), str(attempt_id)),
                name=f"dev-loop-post-build-verify-{generation}",
                daemon=True)
            self.post_build_verification_thread = thread
        thread.start()

    def _run_post_build_verification(self, generation: int, attempt_id: str) -> None:
        result: dict
        try:
            state, _ = read_json_safe(STATE_PATH, {})
            if not isinstance(state, dict):
                state = {}
            result = post_build_verify.verify_build_delivery(
                ROOT, generation=int(generation), attempt_id=str(attempt_id),
                state=state, emit=self._emit_post_build_event)
            result.setdefault("generation", int(generation))
            result.setdefault("attempt_id", str(attempt_id))
        except Exception as error:  # noqa: BLE001 - report, never kill daemon
            message = f"{type(error).__name__}: {error}"
            result = {
                "generation": int(generation),
                "attempt_id": str(attempt_id),
                "passed": False,
                "failures": [message],
                "report_path": "",
                "delivery_mode": "unknown",
            }
            self._emit_post_build_event(
                "dev-loop.post-build-verification.failed",
                {"generation": int(generation), "attempt_id": str(attempt_id),
                 "failures": [message], "report_path": ""},
                f"post-build verification raised {message}")
        try:
            self.post_build_verification_completions.put(result)
        except Exception:
            pass

    def drain_post_build_verification(self) -> None:
        while True:
            try:
                result = self.post_build_verification_completions.get_nowait()
            except Empty:
                return
            passed = bool(result.get("passed"))
            with self.lock:
                self.post_build_verification_status = "passed" if passed else "failed"
                self.post_build_verification_generation = result.get("generation")
                self.post_build_verification_attempt_id = str(
                    result.get("attempt_id") or "")
                self.post_build_verification_report = str(
                    result.get("report_path") or "")
                self.post_build_verification_failures = list(
                    result.get("failures") or [])
                self.post_build_verification_result = dict(result)
                self.post_build_verification_thread = None
                pending = (self.pending_post_build_verifications.pop(0)
                           if self.pending_post_build_verifications else None)
            self.last_message = (
                f"post-build delivery verification {'passed' if passed else 'failed'} "
                f"for generation {result.get('generation')}"
                + (f": {', '.join(result.get('failures') or [])[:240]}"
                   if not passed else ""))
            self.save_state("post_build_verification_passed" if passed
                            else "post_build_verification_failed")
            if (not passed and result.get("restore_requested")
                    and not self.shutting_down):
                live = [process for process in self.processes
                        if process.poll() is None]
                if not live:
                    self.control_requests.put({
                        "action": "build-or-launch",
                        "request_id": (f"post-build-restore-"
                                       f"{result.get('attempt_id') or uuid.uuid4().hex[:8]}"),
                        "requested_by": "post-build-verifier",
                        "received_utc": utc_now(),
                        "received_epoch": time.time(),
                        "received_perf": time.perf_counter(),
                    })
            if pending and not self.shutting_down:
                self.start_post_build_verification(
                    int(pending.get("generation") or 0),
                    str(pending.get("attempt_id") or ""))

    def process_control_requests(self) -> None:
        while True:
            try:
                request = self.control_requests.get_nowait()
            except Empty:
                return
            action = str(request.get("action", "")).strip().lower()
            request_id = str(request.get("request_id", ""))
            if request.get("build_control_attempt"):
                record_build_control_result(request, "in_progress", "Daemon processing request")
            self._current_control_requested_by = str(
                request.get("requested_by") or "")
            print(f"[DEV CONTROL] request={request_id or '(none)'} action={action}")
            if action in _MANUAL_BUILD_ACTIONS:
                requested_by = str(request.get("requested_by", "ai")).strip().lower()
                if not _build_request_authorized(requested_by):
                    self.last_message = (
                        "Build request is missing an agent identity; set "
                        "MIMITA_AGENT_ID or use the agent build/test surface"
                    )
                    self.record_control_event(request, "rejected", self.last_message)
                    self.record_runtime_event(
                        "dev-loop.build-request.refused",
                        {"action": action, "requested_by": requested_by},
                        self.last_message,
                    )
                    self.save_state("request_rejected")
                    continue
            # R-AGENT-WINDOW-01: an agent launch must not replace the primary
            # editor/game session. Give it its own pinned run and command queue.
            requester = str(request.get("requested_by") or "ai").strip()
            if action in ("launch", "build-or-launch") and requester != "dashboard":
                from devscripts.dev_loop import parallel_test_runs
                try:
                    run = parallel_test_runs.start_parallel_run(
                        str(self.profile.get("_path") or "npc-navigation"),
                        str(request.get("launch_mode") or self.launch_mode_id),
                        str(request.get("map") or ""), agent=requester,
                        visible=self.launch_visibility == "visible")
                    self.last_message = (f"agent launch uses isolated run {run['run_id']}; "
                                         "primary session preserved")
                    self.record_runtime_event("dev-loop.agent-launch.isolated",
                                              {"run_id": run["run_id"], "requester": requester},
                                              self.last_message)
                    self.record_control_event(request, "completed", self.last_message)
                except Exception as error:
                    self.last_message = f"agent launch failed without replacing primary: {error}"
                    self.record_control_event(request, "failed", self.last_message)
                self.save_state("agent_launch_completed")
                continue
            if action in ("launch", "build-or-launch") and not self.events_path:
                self._ensure_run_layout()
            if action == "launch":
                requested_mode = request.get("launch_mode")
                if requested_mode is not None:
                    try:
                        selected = load_launch_mode(str(requested_mode))
                    except SystemExit as error:
                        self.last_message = str(error)
                        self.record_control_event(request, "rejected", self.last_message)
                        self.save_state("request_rejected")
                        continue
                    self.launch_mode_id = str(requested_mode)
                    self.launch_mode = selected
                if "hot_client" in request:
                    self.hot_client = bool(request.get("hot_client"))
                self.override_map = str(request.get("map", "") or "").strip()
                self.override_weapon_set = str(request.get("weapon_set", "") or "").strip()
                if self.latest_build is None or self.latest_stale:
                    self.launch_after_build = True
                    self._queue_build_if_needed()
                    self.last_message = (
                        f"AI launch waiting for source validation/build, mode {self.launch_mode_id}"
                    )
                    self.record_control_event(request, "accepted", self.last_message)
                    self.save_state("launch_waiting_for_build")
                else:
                    launched = self.launch_for_control_request(request)
                    if not launched:
                        self.last_message = self.last_message or (
                            f"AI launch failed for last successful build {self.latest_build}"
                        )
                    self.record_control_event(
                        request, "completed" if launched else "failed", self.last_message
                    )
                    self.save_state("launch_latest" if launched else "launch_failed")
            elif (action == "batch-build" or
                  (action in ("build", "game-dll")
                   and self.build_trigger_mode == "batch"
                   and self.batch_pending)):
                accepted, message = self.queue_batch_build(
                    request_id,
                    str(request.get("game_dll_linker") or "auto"),
                    str(request.get("build_mode") or "debug"),
                    str(request.get("requested_by") or request.get("agent") or "ai"),
                )
                self.last_message = message
                self.record_control_event(
                    request, "accepted" if accepted else "rejected", message)
                self.save_state("batch_build_queued" if accepted else "batch_build_rejected")
            elif action == "train-build":
                accepted, message = self.queue_train_build(
                    str(request.get("train") or ""),
                    str(request.get("build_mode") or "debug"))
                self.last_message = message
                self.record_control_event(
                    request, "accepted" if accepted else "rejected", message)
                self.save_state("train_build_queued" if accepted
                                else "train_build_rejected")
            elif action == "build":
                mode = str(request.get("build_mode", "debug"))
                if not self.queue_build_request(request_id, mode):
                    self.last_message = f"unsupported build mode: {mode}"
                    self.record_control_event(request, "rejected", self.last_message)
                    self.save_state("request_rejected")
                    continue
                self.last_message = "build request queued through dev-loop"
                self.record_control_event(request, "accepted", self.last_message)
                self.save_state("build_queued")
            elif action == "agent-build":
                build_request_id = str(request.get("build_request") or "").strip()
                brain = _coord_build_request(build_request_id)
                if not brain:
                    self.last_message = "agent-build rejected: unknown build request"
                    self.record_control_event(request, "rejected", self.last_message)
                    self.save_state("request_rejected")
                    continue
                if str(brain.get("status")) not in (
                        "approved", "queued", "building"):
                    self.last_message = (
                        f"agent-build rejected: request status is "
                        f"{brain.get('status') or 'missing'}")
                    self.record_control_event(request, "rejected", self.last_message)
                    self.save_state("request_rejected")
                    continue
                kind = str(brain.get("kind") or "integration")
                try:
                    overlay_paths = json.loads(
                        brain.get("overlay_paths") or "[]")
                except json.JSONDecodeError:
                    overlay_paths = []
                if kind == "preview" and (
                        int(brain.get("base_generation") or 0) <= 0
                        or not overlay_paths):
                    self.last_message = (
                        "agent-build rejected: preview requires a base generation "
                        "and overlay paths")
                    _coord_build_update(brain, "rejected",
                                        wait_reason=self.last_message)
                    self.record_control_event(request, "rejected", self.last_message)
                    self.save_state("request_rejected")
                    continue
                snapshot_fingerprint = str(
                    brain.get("snapshot_fingerprint") or "").strip()
                if (snapshot_fingerprint and kind != "preview"
                        and str(brain.get("status")) not in ("queued", "building")):
                    published_current, _ = read_json_safe(
                        ROOT / "build" / "game" / "current.json", {})
                    if not isinstance(published_current, dict):
                        published_current = {}
                    published_generation = int(
                        published_current.get("generation") or 0)
                    if (str(published_current.get("revision") or "")
                            == snapshot_fingerprint and published_generation > 0):
                        self.last_message = (
                            f"agent-build rejected: snapshot already published as "
                            f"generation {published_generation}")
                        _coord_build_update(
                            brain, "rejected",
                            wait_reason="snapshot_already_published")
                        self.record_runtime_event(
                            "dev-loop.build.duplicate-rejected",
                            {"request_id": build_request_id,
                             "existing_generation": published_generation,
                             "snapshot_fingerprint": snapshot_fingerprint,
                             "reason": "snapshot_already_published"},
                            self.last_message)
                        self.record_control_event(
                            request, "rejected", self.last_message)
                        self.save_state("request_rejected")
                        continue
                # The coordination record is the queue. Reconciliation owns
                # dispatch and preserves older distinct revisions until the slot is free.
                try:
                    queued, detail = persist_agent_build_submission(
                        build_request_id, str(brain.get("agent") or "dev-loop"))
                except Exception as error:
                    queued, detail = False, str(error)
                if not queued:
                    self.last_message = f"agent-build queue failed: {detail}"
                    self.record_control_event(request, "rejected", self.last_message)
                    self.save_state("request_rejected")
                    continue
                self.reconcile_queued_builds()
                self.last_message = (
                    f"agent build {build_request_id}: {detail} through dev-loop")
                self.record_control_event(request, "accepted", self.last_message)
                self.save_state("game_build_queued")
            elif action == "release-build":
                if (self.active_build_generation is not None
                        or self.game_build_worker is not None
                        or self.build_worker is not None
                        or getattr(self, "active_batch", None)):
                    self.last_message = (
                        "release-build rejected: another build is active; wait for it to finish")
                    self.record_control_event(request, "rejected", self.last_message)
                    self.save_state("request_rejected")
                    continue
                build_request_id = str(request.get("build_request") or "").strip()
                requester = str(
                    request.get("requested_by") or request.get("agent") or "release-builder").strip()
                brain = _coord_build_request(build_request_id)
                if not brain:
                    self.last_message = "release-build rejected: unknown build request"
                    self.record_control_event(request, "rejected", self.last_message)
                    self.save_state("request_rejected")
                    continue
                if str(brain.get("status") or "") != "approved":
                    self.last_message = (
                        "release-build rejected: request status is "
                        f"{brain.get('status') or 'missing'}")
                    self.record_control_event(request, "rejected", self.last_message)
                    self.save_state("request_rejected")
                    continue
                from dev_loop import release_build
                config = release_build.load_env_config()
                try:
                    recovered = release_build.recover_interrupted_publications(
                        repo=ROOT, config=config)
                    if recovered:
                        self.record_runtime_event(
                            "dev-loop.release-build.recovered",
                            {"results": recovered},
                            "recovered interrupted GitHub publication leases")
                    job_path = Path(str(request.get("release_job") or ""))
                    descriptor = release_build.prepare_release_build(
                        repo=ROOT, request_id=build_request_id, requester=requester,
                        commit=str(request.get("release_commit") or ""),
                        job_path=job_path, config=config)
                except Exception as error:
                    self.last_message = f"release-build rejected: {error}"
                    self.record_control_event(request, "rejected", self.last_message)
                    self.save_state("request_rejected")
                    continue
                try:
                    queued, detail = persist_agent_build_submission(build_request_id, requester)
                except Exception as error:
                    queued, detail = False, str(error)
                if not queued:
                    self.last_message = f"release-build queue failed: {detail}"
                    self.record_control_event(request, "rejected", self.last_message)
                    self.save_state("request_rejected")
                    continue
                try:
                    paths = json.loads(brain.get("paths") or "[]")
                except (TypeError, json.JSONDecodeError):
                    paths = []
                try:
                    overlay_paths = json.loads(brain.get("overlay_paths") or "[]")
                except (TypeError, json.JSONDecodeError):
                    overlay_paths = []
                snapshot_fingerprint = str(brain.get("snapshot_fingerprint") or "").strip()
                metadata = {
                    "request_id": build_request_id,
                    "agent": str(brain.get("agent") or requester),
                    "cohort": str(brain.get("cohort") or ""),
                    "issue_id": str(brain.get("issue_id") or ""),
                    "kind": str(brain.get("kind") or "integration"),
                    "base_generation": int(brain.get("base_generation") or 0),
                    "overlay_paths": overlay_paths,
                    "paths": paths,
                    "snapshot_fingerprint": snapshot_fingerprint,
                }
                self.pending_release_builds[build_request_id] = descriptor
                if not self.queue_game_dll_request(
                        build_request_id, metadata, force=True,
                        revision=snapshot_fingerprint or None):
                    self.pending_release_builds.pop(build_request_id, None)
                    self.last_message = "release-build queue rejected by game build scheduler"
                    self.record_control_event(request, "rejected", self.last_message)
                    self.save_state("request_rejected")
                    continue
                self.start_game_build_worker()
                self.last_message = (
                    f"release build {build_request_id} queued for commit "
                    f"{str(descriptor.get('commit') or '')[:12]}")
                self.record_runtime_event(
                    "dev-loop.release-build.queued",
                    {"request_id": build_request_id,
                     "commit": descriptor.get("commit"),
                     "delivery_id": descriptor.get("delivery_id", ""),
                     "requester": requester},
                    "root dev-loop exact-commit release build admitted")
                self.record_control_event(request, "accepted", self.last_message)
                self.save_state("release_build_queued")
            elif action == "launcher-build":
                if self.active_build_generation is not None or self.game_build_worker is not None:
                    self.last_message = (
                        "launcher-build rejected: another build is active; wait for it to finish")
                    self.record_control_event(request, "rejected", self.last_message)
                    self.save_state("request_rejected")
                    continue
                from devscripts.dev_loop.launcher_build import run_launcher_build
                result = run_launcher_build(
                    ROOT,
                    str(request.get("build_request") or ""),
                    str(request.get("requested_by") or request.get("agent") or ""),
                    log=self._record_build_output,
                )
                if result.get("success"):
                    self.last_message = (
                        f"launcher build succeeded: {result.get('artifact')} "
                        f"sha256={result.get('sha256')}")
                    self.record_control_event(request, "completed", self.last_message)
                    self.save_state("launcher_build_completed")
                else:
                    self.last_message = f"launcher-build failed: {result.get('error')}"
                    self.record_control_event(request, "failed", self.last_message)
                    self.save_state("launcher_build_failed")
            elif action == "game-dll":
                self.queue_game_dll_request(
                    request_id,
                    {"linker": str(request.get("game_dll_linker") or "auto")})
                self.start_game_build_worker()
                self.last_message = "game-DLL build request queued through dev-loop"
                self.record_control_event(request, "accepted", self.last_message)
                self.save_state("game_build_queued")
            elif action == "cold-link-trial":
                trial = run_hidden(
                    [sys.executable,
                     str(ROOT / "devscripts" / "exe_cold_link_trial.py"),
                     "--link"],
                    cwd=ROOT, text=True, capture_output=True, check=False,
                    env={**os.environ, "MIMITA_DEV_LOOP_BUILD": "1"})
                report = read_json(ROOT / "build" / "hot-reload" / "cold-link-trial.json")
                self.last_message = (
                    f"cold link trial undefined={report.get('undefined_symbol_count', '?')} "
                    f"removed={report.get('removed_objects', '?')}")
                self.record_runtime_event(
                    "dev-loop.cold-link-trial",
                    {"returncode": trial.returncode,
                     "undefined_symbol_count": report.get("undefined_symbol_count"),
                     "removed_objects": report.get("removed_objects")},
                    "cold-only EXE link trial completed")
                self.record_control_event(
                    request, "completed" if trial.returncode == 0 else "failed",
                    self.last_message)
                self.save_state("cold_link_trial")
            elif action == "build-or-launch":
                # Dashboard launches do not carry scenario overrides. Clear any
                # one-shot values left by a prior launch request so they cannot
                # silently override the newly selected launch mode.
                self.override_map = str(request.get("map", "") or "").strip()
                requested_weapon_set = str(
                    request.get("weapon_set", "") or "").strip()
                mode_weapon_set = str(
                    self.launch_mode.get("weapon_set", "") or "").strip().lower()
                # The dashboard exposes launch-mode selection, not a separate
                # weapon-set picker. For Auto modes, an old dashboard/profile
                # weapon value is stale state, not an explicit host selection.
                self.override_weapon_set = (
                    "" if mode_weapon_set == "auto" else requested_weapon_set)
                # This button is the fast path into the latest valid published
                # executable. Building is an explicit separate dashboard action.
                if self.launch_after_build:
                    self.launch_after_build = False
                    self.record_runtime_event(
                        "dev-loop.launch.after-build.cancelled",
                        {"request_id": str(request.get("request_id", ""))},
                        "immediate dashboard launch superseded a deferred launch",
                    )
                launched = self.launch_for_control_request(request)
                if not launched:
                    self.last_message = self.last_message or (
                        f"dashboard launch failed for build {self.latest_build or '(none)'}"
                    )
                self.record_control_event(
                    request, "completed" if launched else "failed", self.last_message
                )
                self.save_state("launch_latest" if launched else "launch_failed")
            elif action == "set-launch-mode":
                requested_mode = request.get("launch_mode")
                try:
                    selected = load_launch_mode(str(requested_mode))
                except SystemExit as error:
                    self.last_message = str(error)
                    self.record_control_event(request, "rejected", self.last_message)
                    self.save_state("request_rejected")
                    continue
                self.launch_mode_id = str(requested_mode)
                self.launch_mode = selected
                # A mode change starts a new mode-owned launch configuration;
                # scenario-specific map/weapon overrides must not leak across it.
                self.override_map = ""
                self.override_weapon_set = ""
                self.last_message = (
                    f"launch mode {self.launch_mode_id} selected: "
                    f"{selected.get('name', 'unnamed')}"
                )
                self.record_control_event(request, "accepted", self.last_message)
                self.save_state("launch_mode_selected")
            elif action == "toggle-visibility":
                self.launch_visibility = (
                    "headless" if self.launch_visibility == "visible" else "visible"
                )
                self.last_message = (
                    f"launch visibility set to {self.launch_visibility}; applies to the next launch"
                )
                self.record_control_event(request, "accepted", self.last_message)
                self.save_state("launch_visibility_toggled")
            elif action == "toggle-auto-restart":
                self.auto_restart = not self.auto_restart
                self.last_message = (
                    "auto-start enabled" if self.auto_restart else "auto-start disabled"
                )
                self.record_control_event(request, "accepted", self.last_message)
                self.save_state("auto_start_toggled")
            elif action == "start-server":
                if self.server_health():
                    self.last_message = "server is already running"
                    self.record_control_event(request, "rejected", self.last_message)
                    self.save_state("request_rejected")
                    continue
                if self.latest_build is None or self.latest_stale:
                    self.launch_after_build = True
                    self._queue_build_if_needed()
                    self.last_message = "server start waiting for source validation/build"
                    self.record_control_event(request, "accepted", self.last_message)
                    self.save_state("launch_waiting_for_build")
                    continue
                launched = self.launch_for_control_request(request)
                self.record_control_event(
                    request, "completed" if launched else "failed", self.last_message)
                self.save_state("launch_latest" if launched else "launch_failed")
            elif action == "start-client":
                name = str(request.get("name", "") or "").strip()
                if not name:
                    name = f"Client {len(self.client_instances) + 1}"
                requested_hot_client = (
                    bool(request.get("hot_client")) if "hot_client" in request
                    else self.hot_client)
                record = self.start_client_instance(
                    name, str(request.get("badconn_preset", "") or ""),
                    str(request.get("instance_id", "") or "") or None,
                    (str(request["server_instance_id"]).strip()
                     if "server_instance_id" in request else "server-01"),
                    hot_client=requested_hot_client)
                if record:
                    self.record_control_event(request, "completed", self.last_message)
                else:
                    self.record_control_event(request, "rejected", self.last_message)
            elif action == "start-runtime":
                try:
                    runtime = self.runtime_manager.start(
                        str(request.get("runtime_id", "") or ""),
                        str(request.get("runtime_launch_mode", "") or "1"),
                        str(request.get("runtime_profile", "") or "npc-navigation"),
                        str(request.get("runtime_map", "") or ""),
                        with_client=not bool(request.get("no_runtime_client")),
                    )
                except (OSError, RuntimeError, ValueError) as error:
                    self.last_message = f"runtime start failed: {error}"
                    self.record_control_event(request, "failed", self.last_message)
                    self.save_state("runtime_start_failed")
                else:
                    self.last_message = (
                        f"runtime {runtime.get('runtime_id')} started "
                        f"pid={runtime.get('pid')} mode={runtime.get('launch_mode')} "
                        f"map={runtime.get('map')} journal={runtime.get('journal')}")
                    self.record_control_event(request, "completed", self.last_message)
                    self.save_state("runtime_started")
            elif action == "stop-runtime":
                try:
                    runtime = self.runtime_manager.stop(
                        str(request.get("runtime_id", "") or ""))
                except (OSError, RuntimeError, ValueError) as error:
                    self.last_message = f"runtime stop failed: {error}"
                    self.record_control_event(request, "failed", self.last_message)
                    self.save_state("runtime_stop_failed")
                else:
                    self.last_message = (
                        f"runtime {runtime.get('runtime_id')} stopped "
                        f"pid={runtime.get('pid')}")
                    self.record_control_event(request, "completed", self.last_message)
                    self.save_state("runtime_stopped")
            elif action == "reload-runtime":
                try:
                    runtime = self.runtime_manager.reload(
                        str(request.get("runtime_id", "") or ""))
                except (OSError, RuntimeError, ValueError) as error:
                    self.last_message = f"runtime reload failed: {error}"
                    self.record_control_event(request, "failed", self.last_message)
                    self.save_state("runtime_reload_failed")
                else:
                    self.last_message = (
                        f"runtime {runtime.get('runtime_id')} reloaded "
                        f"generation={Path(str(runtime.get('game_dll') or '')).stem}")
                    self.record_control_event(request, "completed", self.last_message)
                    self.save_state("runtime_reloaded")
            elif action == "list-runtimes":
                rows = self.runtime_manager.list()
                request["results"] = rows
                self.last_message = f"runtimes={len(rows)}"
                self.record_control_event(request, "completed", self.last_message)
            elif action == "start-job":
                try:
                    job = self.job_manager.start(
                        request.get("command") or [],
                        owner=str(request.get("owner") or request.get("requested_by") or "ai"),
                        label=str(request.get("label") or ""),
                        cwd=str(request.get("cwd") or ""),
                        request_id=request_id,
                        env_extra=request.get("env") if isinstance(request.get("env"), dict) else None,
                    )
                except (OSError, ValueError, RuntimeError) as error:
                    self.last_message = f"job start failed: {error}"
                    self.record_control_event(request, "failed", self.last_message)
                    self.save_state("job_start_failed")
                else:
                    request["results"] = [job]
                    self.last_message = (
                        f"job {job.get('job_id')} started owner={job.get('owner')} "
                        f"pid={job.get('pid')} log={job.get('log_path')}")
                    self.record_control_event(request, "completed", self.last_message)
                    self.save_state("job_started")
            elif action == "stop-job":
                try:
                    job = self.job_manager.stop(str(request.get("job_id") or ""))
                except (KeyError, OSError, ValueError) as error:
                    self.last_message = f"job stop failed: {error}"
                    self.record_control_event(request, "failed", self.last_message)
                    self.save_state("job_stop_failed")
                else:
                    request["results"] = [job]
                    self.last_message = (
                        f"job {job.get('job_id')} stop requested "
                        f"status={job.get('status')} pid={job.get('pid')}")
                    self.record_control_event(request, "completed", self.last_message)
                    self.save_state("job_stop_requested")
            elif action == "list-jobs":
                rows = self.job_manager.snapshot(include_tail=False)
                request["results"] = rows
                self.last_message = f"jobs={len(rows)}"
                self.record_control_event(request, "completed", self.last_message)
            elif action == "stop-instance":
                iid = str(request.get("instance_id", "") or "")
                if iid == "server-01":
                    self.stop_server()
                    stopped = True
                else:
                    stopped = self.stop_client_instance(iid)
                self.record_control_event(
                    request, "completed" if stopped else "rejected", self.last_message)
                self.save_state("instance_stopped" if stopped else "request_rejected")
            elif action == "stop-selected":
                targets = request.get("targets")
                if not isinstance(targets, list) or not targets:
                    self.last_message = "select at least one running MiMITA process"
                    request["results"] = []
                    self.record_control_event(request, "rejected", self.last_message)
                    self.save_state("request_rejected")
                    continue
                results = []
                for target in targets[:32]:
                    if not isinstance(target, dict):
                        continue
                    try:
                        if target.get("source") == "external":
                            stopped = self.stop_external_mimita_process(target)
                        else:
                            iid = str(target.get("instance_id") or "")
                            try:
                                expected_pid = int(target.get("pid", 0) or 0)
                            except (TypeError, ValueError):
                                expected_pid = 0
                            if iid == "server-01":
                                if expected_pid and expected_pid == self.server_pid:
                                    stopped = self.stop_server()
                                else:
                                    stopped = False
                                    self.last_message = (
                                        "refused to stop server: process identity changed")
                            else:
                                record = self.client_instances.get(iid)
                                process = record.get("process") if record else None
                                same_process = bool(process and process.pid == expected_pid
                                                    and process.poll() is None)
                                stopped = bool(same_process and self.stop_client_instance(iid))
                                if not same_process:
                                    self.last_message = f"refused to stop {iid}: process identity changed"
                    except (OSError, RuntimeError, subprocess.SubprocessError) as error:
                        stopped = False
                        self.last_message = f"stop failed: {error}"
                    results.append({
                        "instance_id": target.get("instance_id"),
                        "source": target.get("source", "managed"),
                        "pid": target.get("pid"),
                        "role": target.get("role"),
                        "executable": target.get("executable"),
                        "process_started_utc": target.get("process_started_utc"),
                        "stopped": bool(stopped),
                        "message": self.last_message,
                    })
                request["results"] = results
                successes = sum(1 for item in results if item["stopped"])
                failures = len(results) - successes
                self.last_message = (f"stopped {successes} of {len(results)} selected MiMITA processes"
                                     if not failures else
                                     f"stopped {successes} of {len(results)} selected MiMITA processes; "
                                     f"{failures} failed")
                self.record_control_event(
                    request, "completed" if not failures else "failed", self.last_message)
                self.save_state("selected_processes_stopped" if not failures
                                else "selected_process_stop_failed")
            elif action == "restart-instance":
                iid = str(request.get("instance_id", "") or "")
                if iid == "server-01":
                    if self.latest_build is None or self.latest_stale:
                        self.launch_after_build = True
                        self._queue_build_if_needed()
                        self.last_message = "server restart waiting for source validation/build"
                        self.record_control_event(request, "accepted", self.last_message)
                        self.save_state("launch_waiting_for_build")
                        continue
                    restarted = self.launch_for_control_request(request)
                else:
                    restarted = self.restart_client_instance(iid)
                self.record_control_event(
                    request, "completed" if restarted else "rejected", self.last_message)
                self.save_state("instance_restarted" if restarted else "request_rejected")
            elif action == "stop-client":
                self.stop_processes(reason="control_stop_client")
                self.client_instances.clear()
                self.record_control_event(request, "completed", "client stopped")
                self.save_state("client_stopped")
            elif action == "command":
                runtime_id = str(request.get("runtime_id", "") or "").strip()
                expected_run_id = str(request.get("expected_run_id", "") or "").strip()
                if not runtime_id and request.get("client_id") and not expected_run_id:
                    self.last_message = (
                        "client command rejected: expected_run_id is required "
                        "when client_id is specified")
                    request["results"] = []
                    self.record_control_event(request, "rejected", self.last_message)
                    self.save_state("command_run_identity_required")
                    continue
                if (not runtime_id and expected_run_id
                        and expected_run_id != str(self.run_id or "")):
                    self.last_message = (
                        f"client command rejected: expected run {expected_run_id}, "
                        f"active run is {self.run_id or '(none)'}")
                    request["results"] = []
                    self.record_control_event(request, "rejected", self.last_message)
                    self.save_state("command_run_identity_mismatch")
                    continue
                if runtime_id:
                    try:
                        result = self.runtime_manager.queue_command(
                            runtime_id, str(request.get("command", "")))
                    except (OSError, RuntimeError, ValueError) as error:
                        self.last_message = f"runtime command rejected: {error}"
                        request["results"] = []
                        self.record_control_event(request, "rejected", self.last_message)
                        self.save_state("runtime_command_rejected")
                    else:
                        request["results"] = [result]
                        self.last_message = f"queued command to runtime {runtime_id} client"
                        self.record_control_event(request, "accepted", self.last_message)
                        self.save_state("runtime_command_queued")
                else:
                    self.queue_agent_command(request)
            elif action == "scenario-file":
                self.queue_agent_scenario(request)
            elif action == "stop-build":
                accepted, message, intent = self.build_stop.request(
                    str(request.get("build_stop_token") or ""))
                request["results"] = [intent] if intent else []
                self.last_message = message
                self.record_control_event(
                    request, "accepted" if accepted else "rejected", message)
                self.record_runtime_event(
                    "dev-loop.build.stop-requested" if accepted else
                    "dev-loop.build.stop-rejected", intent, message)
                self.save_state("build_stop_requested" if accepted else "build_stop_rejected")
            elif action == "stop-server":
                self.stop_server()
                self.record_control_event(request, "completed", "server stop requested")
                self.save_state("server_stopped")
            elif action == "stop":
                # An explicit dashboard/CLI stop records intent so the watchdog
                # does not immediately restart the daemon (spec section 19.4).
                # The watchdog's own replacement stop omits explicit_stop.
                if request.get("explicit_stop"):
                    write_stop_intent(str(request.get("requested_by") or "explicit"))
                if request.get("preserve_clients"):
                    prepared, detail = self.prepare_client_handoff()
                    if not prepared:
                        self.last_message = f"restart deferred: {detail}"
                        self.record_control_event(request, "rejected", self.last_message)
                        self.save_state("restart_deferred")
                        continue
                self.stop_event.set()
                self.last_message = "stop requested by AI"
                self.record_control_event(request, "accepted", self.last_message)
                self.save_state("stop_requested")
            else:
                self.last_message = f"unknown AI action: {action}"
                self.record_control_event(request, "rejected", self.last_message)
                self.save_state("request_rejected")

    def record_source_change(self, paths: list[str]) -> None:
        """Record a save and trigger a build only under the selected policy."""
        targets, rows = classify_changed_paths(paths)
        game_target = "game" in targets
        cold_target = "cold" in targets
        with self.lock:
            self.generation += 1
            self.last_changed_paths = rows
            if self.build_trigger_mode == "batch":
                self.batch_pending = True
                self.batch_generation = self.generation
                self.batch_targets.update(targets)
                for row in rows:
                    path = str(row.get("path") or "")
                    if path:
                        self.batch_changed_paths[path] = dict(row)
                if self.batch_started_utc is None:
                    self.batch_started_utc = utc_now()
            if cold_target:
                self.latest_stale = self.latest_build is not None
                if self.build_trigger_mode == "auto":
                    self.build_pending = True
                    self.build_status = "pending"
            if game_target and cold_target:
                target_message = "game + cold"
            elif game_target:
                target_message = "game DLL"
            else:
                target_message = "EXE"
            if self.build_trigger_mode == "batch":
                self.last_message = (
                    f"Mode 3 batch pending: generation {self.generation}, "
                    f"{target_message}; run --request batch-build when edits are ready")
            else:
                self.last_message = (
                    f"source changed, generation {self.generation}: {target_message}")
        self.record_runtime_event(
            "hot.build.plan",
            {
                "generation": self.generation,
                "targets": sorted(targets),
                "build_trigger_mode": self.build_trigger_mode,
                "game_auto": game_target and self.build_trigger_mode == "auto",
                "cold_auto": cold_target and self.build_trigger_mode == "auto",
                "batch_pending": self.batch_pending,
                "changed": rows[:64],
            },
            "source change build-trigger decision",
        )
        if game_target and self.build_trigger_mode == "auto":
            self.queue_game_dll_request(
                f"auto-{self.generation}", revision=self.generation)
        self.change_event.set()
        self.save_state("source_changed")

    @staticmethod
    def _utc_age_seconds(value: str | None) -> float:
        if not value:
            return 0.0
        try:
            started = datetime.datetime.fromisoformat(
                str(value).replace("Z", "+00:00")).timestamp()
            return max(0.0, time.time() - started)
        except ValueError:
            return 0.0

    def check_wait_budget(self) -> None:
        """Turn an over-budget wait into one issue and one reviewer wake."""
        now = time.monotonic()
        if now - self.last_wait_check_monotonic < 1.0:
            return
        self.last_wait_check_monotonic = now
        waits: list[dict] = []
        with self.lock:
            if (self.active_build_generation is not None and
                    self.active_build_started_monotonic is not None):
                elapsed = now - self.active_build_started_monotonic
                if elapsed >= WAIT_ISSUE_SECONDS:
                    waits.append({
                        "wait_id": (
                            f"exe-build:{self.active_build_generation}:"
                            f"{self.active_build_started_utc}"),
                        "kind": "exe-build",
                        "stage": self.active_build_phase or "building",
                        "reason": self.active_build_detail or self.last_message,
                        "elapsed_seconds": round(elapsed, 3),
                        "budget_seconds": WAIT_ISSUE_SECONDS,
                        "started_utc": self.active_build_started_utc,
                        "build_id": self.latest_build or "",
                        "generation": self.active_build_generation,
                        "source_generation": self.generation,
                        "request_ids": list(self.active_build_request_ids),
                    })
            elif (self.build_pending and
                  self.pending_build_since_monotonic is not None):
                elapsed = now - self.pending_build_since_monotonic
                if elapsed >= WAIT_ISSUE_SECONDS:
                    waits.append({
                        "wait_id": (
                            f"exe-build-queue:{self.pending_build_since_monotonic:.3f}"),
                        "kind": "exe-build-queue",
                        "stage": "build_pending",
                        "reason": self.active_build_detail or self.last_message,
                        "elapsed_seconds": round(elapsed, 3),
                        "budget_seconds": WAIT_ISSUE_SECONDS,
                        "started_utc": self.active_build_started_utc or "",
                        "build_id": self.latest_build or "",
                        "generation": self.generation,
                        "source_generation": self.generation,
                        "request_ids": list(self.pending_build_request_ids),
                    })
            if (self.game_build_status == "building" and
                    self.game_build_started_utc):
                elapsed = self._utc_age_seconds(self.game_build_started_utc)
                if elapsed >= WAIT_ISSUE_SECONDS:
                    waits.append({
                        "wait_id": f"game-dll-build:{self.game_build_started_utc}",
                        "kind": "game-dll-build",
                        "stage": "game_build",
                        "reason": self.game_build_detail or self.last_message,
                        "elapsed_seconds": round(elapsed, 3),
                        "budget_seconds": WAIT_ISSUE_SECONDS,
                        "started_utc": self.game_build_started_utc,
                        "build_id": self.latest_build or "",
                        "generation": self.game_build_generation,
                        "source_generation": self.game_build_source_generation,
                        "request_ids": list(self.active_game_build_request_ids),
                    })
        for wait in waits:
            wait_id = str(wait.get("wait_id") or "")
            if not wait_id or wait_id in self.reported_wait_ids:
                continue
            try:
                from devscripts import build_friction
                result = build_friction.record_wait_incident(
                    "dev-loop-wait", wait)
                self.reported_wait_ids.add(wait_id)
                while len(self.reported_wait_ids) > 128:
                    self.reported_wait_ids.pop()
                if result.get("created"):
                    wake = build_friction.wake_reviewer(
                        str(result.get("issue_id") or ""), wait)
                    self.record_runtime_event(
                        "dev-loop.wait.reviewer-wake",
                        {"wait_id": wait_id,
                         "issue": result.get("issue_id"),
                         "wake": wake},
                        "automatic reviewer wake for over-budget wait")
                self.record_runtime_event(
                    "dev-loop.wait.over_budget",
                    {"wait": wait, "issue": result.get("issue_id"),
                     "created": bool(result.get("created"))},
                    "over-budget wait recorded as build-friction issue")
            except Exception as error:  # noqa: BLE001 - never break the loop
                self.record_runtime_event(
                    "dev-loop.wait.issue-failed",
                    {"wait_id": wait_id, "error": str(error)},
                    "could not record over-budget wait")

    def watch(self) -> None:
        notifications = DirectoryChangeNotifications(WATCH_DIRECTORIES)
        notifications.start()

        def record_source_change(paths: list[str]) -> None:
            self.record_source_change(paths)

        # Catch any input changed between daemon initialization and watcher start.
        current = snapshot_inputs()
        changed_paths = changed_input_paths(self.last_snapshot, current)
        self.last_snapshot = current
        if changed_paths:
            record_source_change(changed_paths)
        while not self.stop_event.is_set():
            if notifications.available and not notifications.failed.is_set():
                notifications.changed.wait(POLL_SECONDS)
                notifications.changed.clear()
                events, full_rescan = notifications.take_changes()
                for path, signature in snapshot_watch_files().items():
                    if self.last_snapshot.get(path) != signature:
                        # WATCH_FILES is a small, fixed set outside the
                        # directory notifications. Compare it directly instead
                        # of copying and diffing the entire repository index on
                        # every 500 ms watcher wake.
                        changed_paths.append(path)
                        self.last_snapshot[path] = signature
                if full_rescan:
                    current = snapshot_inputs()
                    changed_paths = sorted(set(changed_paths) |
                                           set(changed_input_paths(
                                               self.last_snapshot, current)))
                    self.last_snapshot = current
                elif events:
                    module_sources = watched_module_source_paths()
                    for changed_path, action in events:
                        path = Path(changed_path)
                        key = str(path)
                        prefix = key.rstrip("\\/") + os.sep
                        if path.is_dir():
                            # Windows can report the parent directory itself
                            # as modified when a child file changes. The file
                            # event below is authoritative; rescanning that
                            # directory here would recreate the full-tree walk.
                            if action == DirectoryChangeNotifications.FILE_ACTION_MODIFIED:
                                continue
                            subtree = snapshot_watch_subtree(path)
                            existing = [name for name in self.last_snapshot
                                        if name.startswith(prefix)]
                            subtree_names = set(subtree)
                            for name in existing:
                                if name not in subtree_names:
                                    self.last_snapshot.pop(name, None)
                                    changed_paths.append(name)
                            for name, signature in subtree.items():
                                if self.last_snapshot.get(name) != signature:
                                    changed_paths.append(name)
                                    self.last_snapshot[name] = signature
                        elif path.is_file() and path.suffix.lower() in WATCH_EXTENSIONS:
                            if path.resolve() in module_sources:
                                continue
                            signature = file_signature(path)
                            if self.last_snapshot.get(key) != signature:
                                changed_paths.append(key)
                                self.last_snapshot[key] = signature
                        else:
                            removed = [name for name in self.last_snapshot
                                       if name == key or name.startswith(prefix)]
                            for name in removed:
                                self.last_snapshot.pop(name, None)
                                changed_paths.append(name)
                    changed_paths = sorted(set(changed_paths))
            else:
                if notifications.failed.is_set():
                    notifications.available = False
                    detail = "; ".join(notifications.failure_details[:4])
                    print(f"[DEV WATCH] notifications unavailable; using "
                          f"{WATCH_FALLBACK_SCAN_SECONDS:.1f}s full-scan fallback"
                          + (f": {detail}" if detail else ""))
                    notifications.failure_details.clear()
                if self.stop_event.wait(WATCH_FALLBACK_SCAN_SECONDS):
                    break
                current = snapshot_inputs()
                changed_paths = changed_input_paths(self.last_snapshot, current)
                self.last_snapshot = current

            if changed_paths:
                record_source_change(changed_paths)
                changed_paths = []
        notifications.close()

    def start_build_worker(self) -> None:
        with self.lock:
            if self.active_build_generation is not None:
                return
            if self.game_build_worker is not None:
                return
            requested_generation = self.generation
            request_ids: list[str] = []
            if self.pending_build_request_ids:
                requested_mode = self.pending_build_request_modes.get(
                    self.pending_build_request_ids[0], "debug")
                request_ids = [request_id for request_id in self.pending_build_request_ids
                               if self.pending_build_request_modes.get(request_id, "debug")
                               == requested_mode]
                self.pending_build_request_ids = [request_id for request_id in self.pending_build_request_ids
                                                  if request_id not in request_ids]
                for request_id in request_ids:
                    self.pending_build_request_modes.pop(request_id, None)
            else:
                requested_mode = self.pending_build_mode
            self.active_build_request_ids = request_ids
            self.active_build_mode = requested_mode
            self.active_build_generation = requested_generation
            self.build_stop.begin("exe", f"exe-generation-{requested_generation}", {
                "request_ids": request_ids, "generation": requested_generation,
                "mode": requested_mode})
            self.active_build_started_utc = utc_now()
            self.active_build_started_monotonic = time.monotonic()
            self.active_build_detail = "starting compiler"
            self.active_build_phase = "starting"
            self.active_build_progress = {}
            self.build_output_tail.clear()
            self.build_pending = False
            self.pending_build_since_monotonic = None
            self.build_status = "building"
            self.last_message = f"building source generation {requested_generation}"
            for request_id in request_ids:
                self.build_requests[request_id] = "building"
        self.save_state("building")
        self.build_worker = threading.Thread(
            target=self.run_build,
            args=(requested_generation, request_ids, requested_mode),
            name=f"dev-loop-build-{requested_generation}",
            daemon=False,
        )
        self.build_worker.start()

    def _record_build_output(self, line: str) -> None:
        self.build_stop.output(line)
        detail = line.rstrip()[-240:]
        now = time.monotonic()
        with self.lock:
            if detail:
                self.build_output_tail.append(detail)
                self.active_build_detail = detail
                self.last_message = detail
            save = now - self.build_last_progress_save >= 0.75
            if save:
                self.build_last_progress_save = now
        if save:
            self.save_state("building")

    def _record_build_progress(self, progress: dict) -> None:
        self.build_stop.progress(progress)
        if not isinstance(progress, dict):
            return
        phase = str(progress.get("phase") or "")
        if not phase:
            return
        current = str(progress.get("current") or "")
        detail = str(progress.get("message") or "")
        if phase == "compiling":
            compiled = progress.get("compiled", 0)
            total = progress.get("total", 0)
            detail = f"compiling {compiled}/{total}"
            if current:
                detail += f" [CXX] {current}"
        elif phase == "linking":
            detail = "linking mimita.exe"
            reason = str(progress.get("link_reason") or "")
            if reason:
                detail += f" ({reason})"
        elif phase == "pch":
            detail = "building precompiled header"
            if current:
                detail += f" ({current})"
        elif phase == "setup":
            detail = "preparing build"
        elif phase == "publishing":
            detail = "publishing validated executable"
        elif phase == "completed":
            detail = "build artifact published"
        elif phase == "build_complete":
            detail = "build worker complete"
        elif phase == "failed":
            detail = f"build failed in {progress.get('phase_name', phase)}"
        now = time.monotonic()
        with self.lock:
            self.active_build_phase = phase
            self.active_build_progress = dict(progress)
            if detail:
                self.active_build_detail = detail
                self.last_message = detail
            save = now - self.build_last_progress_save >= 0.75
            if save:
                self.build_last_progress_save = now
        if save:
            self.save_state("building")

    def run_build(self, requested_generation: int, request_ids: list[str], mode: str) -> None:
        run_build_worker(
            self, requested_generation, request_ids, mode,
            root=ROOT,
            make_artifact_id=build_artifact_id,
            publish_build=publish_build,
            find_ccache=find_ccache,
            creationflags=_CREATE_NO_WINDOW,
            hidden_startupinfo=_hidden_startupinfo,
        )

    def drain_build_completions(self) -> None:
        while True:
            try:
                result = self.build_completions.get_nowait()
            except Empty:
                return

            with self.lock:
                generation = int(result["generation"])
                request_ids = list(dict.fromkeys(
                    [*result.get("request_ids", []), *self.active_build_request_ids]
                ))
                success = bool(result.get("success"))
                self.active_build_request_ids = []
                self.active_build_generation = None
                self.build_stop.finish(self.build_stop.event)
                self.active_build_started_utc = None
                self.active_build_started_monotonic = None
                self.active_build_detail = ""
                self.active_build_phase = ""
                self.active_build_progress = {}
                self.last_build_duration_seconds = float(result.get("duration_seconds", 0))
                self.last_build_timing = dict(result.get("worker_timing") or {})
                self.last_build_timing["request_ids"] = request_ids
                self.last_build_result = "success" if success else "failed"
                if success:
                    self.latest_build_mode = str(result.get("mode") or "debug")
                for request_id in request_ids:
                    self.build_requests[request_id] = self.last_build_result

                if success:
                    self.latest_build = str(result["artifact_id"])
                    self.latest_build_folder = str(result["folder_name"])
                    self.latest_generation = generation
                    self.latest_stale = self.generation != generation
                    self.last_message = (
                        f"published build {self.latest_build} at {result['destination']}"
                    )
                    self.build_status = (
                        "pending" if self.build_pending
                        else "published_stale" if self.latest_stale
                        else "published_current"
                    )
                else:
                    self.last_message = str(result.get("error") or
                                            f"build failed with exit code {result.get('return_code')}")
                    self.build_status = "pending" if self.build_pending else "failed"
                    if self.latest_build is None and self.launch_after_build:
                        self.launch_after_build = False

                self.build_requests = dict(list(self.build_requests.items())[-32:])
                self.build_pending = self.build_pending or bool(self.pending_build_request_ids)
                if self.build_pending and self.active_build_generation is None:
                    if self.pending_build_since_monotonic is None:
                        self.pending_build_since_monotonic = time.monotonic()
                else:
                    self.pending_build_since_monotonic = None
                pending_launch = success and self.launch_after_build and not self.shutting_down
                live_process = any(process.poll() is None for process in self.processes)
                if success and not pending_launch and live_process and not self.latest_stale:
                    self.record_runtime_event(
                        "dev-loop.build.published_live_process_unchanged",
                        {"build": self.latest_build,
                         "pid": [process.pid for process in self.processes
                                 if process.poll() is None]},
                        "build published; live games remain on their current executable",
                    )
                if pending_launch:
                    self.launch_after_build = False

            self.finish_batch_target(request_ids, "cold", success, generation)
            if success:
                # Publish the required build result before optional report-only
                # scans. Do this after releasing self.lock because save_state()
                # constructs a snapshot that acquires the same non-reentrant lock.
                self.build_worker = None
                self.save_state("build_succeeded")
                report_timings = {}
                cutover_started = time.monotonic()
                try:
                    cutover = run_hidden(
                        [sys.executable,
                         str(ROOT / "devscripts" / "exe_cutover_gate.py"),
                         "--report-only"],
                        cwd=ROOT, text=True, capture_output=True,
                        check=False, timeout=4.0)
                    cutover_line = next(
                        (line for line in cutover.stdout.splitlines()
                         if "linked_game_sources=" in line), "no cutover report")
                    cutover_outcome = (
                        "reported" if cutover.returncode == 0
                        else f"failed_open_exit_{cutover.returncode}")
                    self.record_runtime_event(
                        "dev-loop.exe-cutover",
                        {"result": cutover_line,
                         "outcome": cutover_outcome,
                         "elapsed_seconds": round(
                             time.monotonic() - cutover_started, 3)},
                        "EXE cutover static link report")
                except (OSError, subprocess.SubprocessError) as error:
                    cutover_outcome = f"failed_open:{error}"
                report_timings["exe_cutover_report_seconds"] = round(
                    time.monotonic() - cutover_started, 3)
                report_timings["exe_cutover_report_outcome"] = cutover_outcome
                cap_render_started = time.monotonic()
                try:
                    cap_render = run_hidden(
                        [sys.executable,
                         str(ROOT / "devscripts" / "cap_render_gate.py"),
                         "--report-only"],
                        cwd=ROOT, text=True, capture_output=True,
                        check=False, timeout=4.0)
                    cap_line = next(
                        (line for line in cap_render.stdout.splitlines()
                         if "raw_gl_sources=" in line), "no CAP_RENDER report")
                    cap_render_outcome = (
                        "reported" if cap_render.returncode == 0
                        else f"failed_open_exit_{cap_render.returncode}")
                    self.record_runtime_event(
                        "dev-loop.cap-render",
                        {"result": cap_line,
                         "outcome": cap_render_outcome,
                         "elapsed_seconds": round(
                             time.monotonic() - cap_render_started, 3)},
                        "CAP_RENDER static coverage report")
                except (OSError, subprocess.SubprocessError) as error:
                    cap_render_outcome = f"failed_open:{error}"
                report_timings["cap_render_report_seconds"] = round(
                    time.monotonic() - cap_render_started, 3)
                report_timings["cap_render_report_outcome"] = cap_render_outcome
                self.last_build_timing.update(report_timings)

            self.build_worker = None
            self.save_state("build_succeeded" if success else "build_failed")
            self.record_runtime_event(
                "dev-loop.build.completed" if success
                else "dev-loop.build.failed",
                {"build": self.latest_build,
                 "destination": result.get("destination") or "",
                 "source_generation": generation,
                 "duration_seconds": self.last_build_duration_seconds,
                 "worker_timing": dict(self.last_build_timing),
                 "request_ids": request_ids,
                 "error": "" if success else self.last_message},
                "EXE build published" if success else "EXE build failed",
            )
            if success:
                print(f"[DEV] published build {self.latest_build}: {result['destination']}")
            else:
                print(f"[DEV] {self.last_message}; the last successful build is retained")

            if _should_relaunch_after_build(pending_launch):
                self.last_message = (
                    f"launching build {self.latest_build} after successful publication"
                )
                self.save_state("launch_after_build")
                self.launch_latest()
            else:
                self.print_status(force=True)

    def build_server_args(self, exe: Path, map_name: str,
                          room_file_path: Path) -> list[str]:
        """Dedicated-server arguments with GUI launchServerProcess semantics.

        The flag set mirrors the GUI external-server path (bind, name, map,
        mode, max players, weapon set, map rotation, password, room handshake,
        host player, NPCs, Discord, optional duel). Profile values supply the
        dev-specific settings; no listen-server path is used.
        """
        profile = self.profile
        server_bind = str(profile.get("server_bind", "0.0.0.0:1357"))
        npc_count = int(profile.get("npc_count", 1) or 0)
        max_players = max(1, int(profile.get("max_players", 999) or 999))
        rotation_minutes = max(1, min(9999, int(profile.get("map_rotation_minutes", 15) or 15)))
        password_protected = "1" if profile.get("password_protected", False) else "0"
        # Host identity falls back to the client name so host-only commands keep
        # working even when the profile omits a separate host_player_name.
        host_player = str(profile.get("host_player_name", "")).strip()
        if not host_player:
            host_player = str(profile.get("client_name", "")).strip()

        # A launch mode can request the gamemode's own weapon-set default.
        # This matters when the selected dev profile is for another mode and
        # carries an explicit --weapon-set that would otherwise override the
        # launch mode's gamemode/role loadout.
        weapon_set = self.override_weapon_set or self.launch_mode.get(
            "weapon_set", profile.get("weapon_set", 1))
        use_weapon_set_override = str(weapon_set).strip().lower() != "auto"

        args = [
            str(exe), "--server", "--bind", server_bind,
            "--name", str(profile.get("server_name", "MiMITA Dev Server")),
            "--map", map_name,
            "--mode", str(profile.get("mode", "sandbox")),
            "--max-players", str(max_players),
            "--map-rotation-minutes", str(rotation_minutes),
            "--password-protected", password_protected,
            "--password", str(profile.get("password", "")),
            "--room-file", str(room_file_path),
        ]
        if use_weapon_set_override:
            args.extend(["--weapon-set", str(weapon_set)])
        if host_player:
            args.extend(["--host-player", host_player])
        if npc_count > 0:
            args.extend(["--npcs", str(npc_count)])
        else:
            args.append("--no-npcs")
        if not profile.get("auto_map_rotation", False):
            args.append("--no-map-rotation")
        if not profile.get("discord_notification", False):
            args.append("--no-discord-notification")
        if profile.get("duel", False):
            args.extend(["--duel", "--gamemode", str(profile.get("gamemode", "duel"))])
        luau_project = str(profile.get("luau_project", "")).strip()
        if luau_project:
            args.extend(["--luau-project", luau_project])
            args.extend(["--startup-command", f"luau_project {luau_project}"])
        args.extend(str(value) for value in self.launch_mode.get("server_args", []))
        return args

    def launch_identity_error(self, server_args: list[str]) -> tuple[str, dict, dict]:
        """Compare effective launch values with the launch mode's expectations."""
        expected_keys = {
            "map": ("expect_map", "map"),
            "mode": ("expect_mode", "mode"),
            "gamemode": ("expect_gamemode", "gamemode"),
            "weapon_set": ("expect_weapon_set", "weapon_set"),
            "npcs": ("expect_npcs", "npcs"),
        }
        expected = {}
        for key, (launch_key, _) in expected_keys.items():
            if launch_key in self.launch_mode:
                expected[key] = self.launch_mode.get(launch_key)
        if not expected:
            return "", {}, {}
        actual = _effective_launch_identity(server_args)
        problems = []
        for key, want in expected.items():
            got = actual.get(key)
            if str(got) != str(want):
                problems.append(f"{key}: expected {want!r} got {got!r}")
        if not problems:
            return "", expected, actual
        return ("launch identity mismatch: " + "; ".join(problems),
                expected, actual)

    def validate_firewall_policy(self) -> bool:
        """Prevent dev servers from requesting a public inbound firewall rule."""
        bind = str(self.profile.get("server_bind", "127.0.0.1:1357")).strip()
        host = bind.rsplit(":", 1)[0].strip("[]").lower()
        loopback = host in {"127.0.0.1", "localhost", "::1"}
        if not loopback and not bool(self.profile.get("allow_external_bind", False)):
            self.firewall_result = "FIREWALL_POLICY_BLOCKED"
            self.last_message = (
                f"refusing non-loopback dev server bind {bind}; "
                "set allow_external_bind only for an intentional network test"
            )
            self.record_runtime_event(
                "dev-loop.firewall.preflight",
                {"bind": bind, "result": self.firewall_result},
                self.last_message,
            )
            self.save_state("firewall_policy_blocked")
            return False
        if not loopback:
            self.firewall_result = "EXTERNAL_BIND_REQUIRES_FIREWALL_REVIEW"
            self.record_runtime_event(
                "dev-loop.firewall.preflight",
                {"bind": bind, "result": self.firewall_result},
                "explicit external bind requested; firewall permission requires review",
            )
            return True
        self.firewall_result = "LOOPBACK_ONLY"
        self.record_runtime_event(
            "dev-loop.firewall.preflight",
            {"bind": bind, "result": self.firewall_result},
            "dev server restricted to loopback; no public inbound rule requested",
        )
        return True

    def server_health(self, fresh: bool = False) -> bool:
        """True when the durable external server process is still alive.

        ``fresh=True`` bypasses the short identity cache; use it right after a
        stop attempt so a just-killed process is not reported alive from a
        stale cached identity.
        """
        process = self.server_process
        if process is not None:
            return process.poll() is None
        if self.server_adopted and self.server_pid:
            identity = windows_process_identity(self.server_pid, fresh=fresh)
            return bool(
                identity
                and os.path.normcase(str(identity.get("executable", "")))
                == os.path.normcase(str(self.server_exe or ""))
                and "--server" in str(identity.get("command_line", "")).lower()
            )
        return False

    def server_map_name(self) -> str:
        """The --map value the running external server was launched with."""
        args = self.server_args or []
        for index, value in enumerate(args):
            if value == "--map" and index + 1 < len(args):
                return str(args[index + 1])
        return ""

    def stop_server(self) -> bool:
        """Terminate only the external dev server, leaving clients untouched.

        Used when the launch-mode map changed and the old server would otherwise
        keep serving the previous map for the whole session.
        """
        process = self.server_process
        stopped = True
        if self.server_pid and self.server_health():
            self.record_termination_intent(
                self.server_pid, "server", "server-01", "stop_server",
                str(self.server_exe or ""))
        if process is not None and process.poll() is None:
            process.terminate()
            try:
                process.wait(timeout=3.0)
            except subprocess.TimeoutExpired:
                process.kill()
                try:
                    process.wait(timeout=3.0)
                except subprocess.TimeoutExpired:
                    stopped = False
        elif self.server_adopted and self.server_pid and self.server_health():
            identity = windows_process_identity(self.server_pid)
            owned = bool(
                identity
                and os.path.normcase(str(identity.get("executable", "")))
                == os.path.normcase(str(self.server_exe or ""))
                and "--server" in str(identity.get("command_line", "")).lower()
            )
            if not owned:
                stopped = False
                self.last_message = (
                    f"refused to stop unverified server pid={self.server_pid}"
                )
            else:
                result = run_hidden(
                    ["taskkill", "/PID", str(self.server_pid), "/T", "/F"],
                    capture_output=True, text=True, timeout=5, check=False,
                )
                stopped = result.returncode == 0
                # Drop the cached identity so the post-stop liveness check is
                # not answered from the pre-kill cache entry.
                _PROCESS_IDENTITY_CACHE.pop(self.server_pid, None)
        if process is not None and process.poll() is None:
            stopped = False
        if stopped and self.server_pid and self.server_health(fresh=True):
            stopped = False
        self.record_runtime_event(
            "dev-loop.process.stop_result",
            {
                "role": "server",
                "pid": self.server_pid,
                "executable": self.server_exe,
                "owned": bool(self.server_process is not None or self.server_adopted),
                "stopped": stopped,
            },
            "server replacement or explicit server-stop completed",
        )
        if stopped:
            try:
                marker = read_json(SERVER_MARKER_PATH)
            except (OSError, json.JSONDecodeError):
                marker = None
            try:
                marker_pid = int(marker.get("pid", 0) or 0) if isinstance(marker, dict) else 0
            except (TypeError, ValueError):
                marker_pid = 0
            if isinstance(marker, dict) and marker_pid == int(self.server_pid or 0):
                try:
                    SERVER_MARKER_PATH.unlink()
                except FileNotFoundError:
                    pass
        self.server_process = None
        self.server_pid = None
        self.server_exe = None
        self.server_build_id = ""
        self.server_local_port = 0
        self.server_args = []
        self.server_unavailable = True
        self.server_ready = False
        self.builds_match = False
        self.server_adopted = False
        # Keep the run layout and journals after an explicit server stop so the
        # dashboard can still show the stopped instance and its evidence.
        self.cleanup_room_file()
        if not stopped:
            self.last_message = f"refused to replace server pid={process.pid if process else '(none)'}; process remains alive"
            print(f"[DEV SERVER] {self.last_message}")
        return stopped

    def wait_for_logger_started(self, role: str, pid: int, timeout: float = 20.0,
                                process: subprocess.Popen | None = None) -> bool:
        """Confirm the exact child wrote its own logger.started event."""
        if not self.events_path:
            return False
        wait_started = time.monotonic()
        self.record_runtime_event(
            "dev-loop.startup.wait",
            {"stage": "logger_started", "result": "started", "role": role,
             "pid": pid, "timeout_seconds": timeout,
             "child_exit_code": None},
            "waiting for the exact child process to initialize its logger",
        )

        def finish(result: str) -> bool:
            crash_artifacts = self._crash_artifacts(pid)
            if result == "child_exited" and process is not None:
                crash_artifacts = self._record_child_exit(
                    pid, role, process.returncode,
                    f"{role} pid={pid} exited before logger.started")
            last_event = None
            for journal_path in self._journal_read_paths():
                for record in self._tail_records(journal_path):
                    if record.get("pid") != pid:
                        continue
                    event_role = record.get("process_role", record.get("process"))
                    if event_role != role:
                        continue
                    if last_event is None or str(record.get("wall_time", "")) > str(
                            last_event.get("wall_time", "")):
                        last_event = record
            last_event_summary = None
            if last_event:
                last_event_summary = {
                    "event": last_event.get("event", ""),
                    "source": last_event.get("source", ""),
                    "line": last_event.get("line"),
                    "tick": last_event.get("tick"),
                    "wall_time": last_event.get("wall_time", ""),
                }
            self.record_runtime_event(
                "dev-loop.startup.wait",
                {"stage": "logger_started", "result": result, "role": role,
                 "pid": pid, "timeout_seconds": timeout,
                 "duration_ms": round((time.monotonic() - wait_started) * 1000.0, 3),
                 "child_exit_code": process.returncode if process else None,
                 "crash_artifacts": crash_artifacts,
                 "last_child_event": last_event_summary},
                "logger readiness wait completed",
            )
            return result == "ready"

        deadline = time.time() + timeout
        while time.time() < deadline:
            if process is not None and process.poll() is not None:
                self.last_message = (
                    f"{role} pid={pid} exited before logger.started "
                    f"(exit_code={process.returncode})"
                )
                return finish("child_exited")
            for journal_path in self._journal_read_paths():
                try:
                    with open(journal_path, "r", encoding="utf-8") as journal:
                        for line in journal:
                            try:
                                event = json.loads(line)
                            except json.JSONDecodeError:
                                continue
                            if event.get("event") != "logger.started":
                                continue
                            fields = event.get("fields", {})
                            if (fields.get("pid") == pid and
                                    fields.get("process_role", fields.get("process")) == role):
                                return finish("ready")
                except OSError:
                    pass
            time.sleep(0.1)
        return finish("timeout")

    def wait_for_server_local_gameplay(self, pid: int, timeout: float = 60.0) -> int:
        """Return the bound UDP port as soon as authoritative local play is ready."""
        if not self.events_path:
            return 0
        deadline = time.time() + timeout
        while time.time() < deadline:
            process = self.server_process
            if process is not None and process.poll() is not None:
                return 0
            for journal_path in self._journal_read_paths():
                try:
                    with open(journal_path, "r", encoding="utf-8") as journal:
                        for line in journal:
                            try:
                                event = json.loads(line)
                            except json.JSONDecodeError:
                                continue
                            if (event.get("event") != "network.server.local-gameplay-ready" or
                                    event.get("pid") != pid):
                                continue
                            port = int(event.get("fields", {}).get("port", 0) or 0)
                            if 0 < port <= 65535:
                                return port
                except OSError:
                    pass
            time.sleep(0.05)
        return 0

    def server_matches_executable(self, exe: Path) -> bool:
        if not self.server_health():
            self.build_mismatch_reason = "server_not_alive"
            return False
        if not self.server_exe:
            self.build_mismatch_reason = "server_executable_unknown"
            return False
        try:
            matches = Path(self.server_exe).resolve() == exe.resolve()
        except OSError:
            matches = os.path.normcase(self.server_exe) == os.path.normcase(str(exe))
        if not matches:
            self.build_mismatch_reason = "server_executable_build_number_or_hash"
        return matches

    @staticmethod
    def _normalized_server_args(args: list[str]) -> list[str]:
        """Compare launch contracts without treating the temporary room path as state."""
        normalized = []
        index = 0
        while index < len(args):
            value = str(args[index])
            normalized.append(value)
            if value == "--room-file" and index + 1 < len(args):
                normalized.append("<room-file>")
                index += 2
                continue
            index += 1
        return normalized

    def server_matches_launch_configuration(
        self, exe: Path, map_name: str, expected_build_id: str = ""
    ) -> bool:
        """Ensure a durable server belongs to the currently selected mode/profile."""
        if not self.server_matches_executable(exe):
            return False
        if expected_build_id and self.server_build_id != expected_build_id:
            self.build_mismatch_reason = "server_build_identity"
            return False
        desired = self.build_server_args(exe, map_name, Path("<room-file>"))
        matches = self._normalized_server_args(self.server_args) == self._normalized_server_args(desired)
        if not matches:
            self.build_mismatch_reason = "server_launch_configuration"
        return matches

    def check_server_after_client(self) -> None:
        """Observe and repair durable-server state after a client exits.

        The server is never terminated here; only its liveness is checked and a
        stale room code/file is cleared if it died unexpectedly.
        """
        if self.server_process is None:
            if self.server_adopted and self.server_health():
                print(f"[DEV SERVER] client exited; adopted server retained pid={self.server_pid} "
                      f"room={self.room_code}")
            return
        code = self.server_process.poll()
        if code is None:
            print(f"[DEV SERVER] health check alive=1 pid={self.server_pid} "
                  f"room={self.room_code}")
            print(f"[DEV SERVER] client exited; server retained pid={self.server_pid} "
                  f"room={self.room_code}")
            return
        print(f"[DEV SERVER] unexpected exit code={code} pid={self.server_pid} "
              f"room={self.room_code}")
        self.server_process = None
        self.server_pid = None
        self.server_exe = None
        self.server_build_id = ""
        self.server_local_port = 0
        self.server_args = []
        self.room_code = None
        self.server_unavailable = True
        self.cleanup_room_file()
        self.save_state("server_exited")

    def launch_latest(self, request_id: str = "", *,
                      accept_latency_ms: float | None = None,
                      queue_wait_ms: float | None = None,
                      dashboard_press_epoch: float | None = None) -> bool:
        launch_started = time.monotonic()
        self.last_message = ""
        self._launch_journal_cursors = {}
        # Every explicit launch starts a fresh run folder with one journal per
        # executable. Reusing a full/capped journal is what made logger.started
        # disappear and readiness time out while the replacement server stayed
        # alive.
        self.run_layout = None
        self._ensure_run_layout()
        self.launch_id = utc_now()
        try:
            launch_report.start_launch(
                ROOT, self.launch_id, request_id=request_id, generation=0)
        except Exception:
            pass
        self.run_started_utc = utc_now()
        self.run_metadata = {}
        self.client_instances = {}
        self.launch_executable = None
        launch_journal_path = self.events_path
        launch_run_id = self.run_id
        build_id = ""
        artifact_id = ""
        map_name = ""
        selected_build = ""

        def stage(name: str, result: str, reason: str = "",
                  stage_started: float | None = None, **details) -> None:
            now = time.monotonic()
            payload = {
                "stage": name,
                "result": result,
                "request_id": request_id,
                "run_id": launch_run_id,
                "build_number": (int(selected_build)
                                 if str(selected_build or "").isdigit() else None),
                "artifact_id": artifact_id,
                "build_id": build_id,
                "launch_mode": self.launch_mode_id,
                "map": map_name,
                "accept_latency_ms": accept_latency_ms,
                "queue_wait_ms": queue_wait_ms,
                "dashboard_press_epoch": dashboard_press_epoch,
                "elapsed_ms": round((now - launch_started) * 1000.0, 1),
                "stage_elapsed_ms": round(
                    (now - (stage_started if stage_started is not None else launch_started))
                    * 1000.0, 1),
                **details,
            }
            try:
                launch_report.append_stage(ROOT, self.launch_id or "", payload)
                if name == "complete":
                    launch_report.finish_launch(
                        ROOT, self.launch_id or "", name, result, reason,
                        build_id=build_id, create_issue=True,
                        generation=(int(selected_build)
                                    if str(selected_build or "").isdigit() else 0))
            except Exception:
                pass
            self.record_runtime_event(
                "dev-loop.launch.stage", payload,
                reason or f"dev-loop launch stage {name} {result}",
                events_path=launch_journal_path,
                run_id=launch_run_id,
            )

        stage("request_accepted", "accepted",
              "dashboard launch request accepted by dev-loop")

        def stop_server_for_launch() -> bool:
            stopped = self.stop_server()
            # stop_server resets its active-run state for standalone stop
            # requests. Keep this attempt's journal alive through replacement.
            self.events_path = launch_journal_path
            self.run_id = launch_run_id
            return stopped

        selection = select_launch_artifact(
            self.latest_build_folder, BUILD_ROOT, executable_identity)
        selected_build = selection["folder"]
        identity = selection["identity"]
        fell_back = bool(selection["fallback"])
        newest_validation_error = str(selection["validation_error"])
        if selected_build is None or not identity or not identity.get("valid"):
            self.last_message = (
                f"no valid published build; newest artifact "
                f"{self.latest_build or self.latest_build_folder or '(none)'} failed validation: "
                f"{newest_validation_error}"
                if newest_validation_error else
                "no successfully published build is available to launch"
            )
            stage("artifact_selection", "failed", self.last_message)
            stage("complete", "failed", self.last_message)
            return False
        build_dir = BUILD_ROOT / selected_build
        exe = build_dir / "mimita.exe"
        artifact_id = str(identity.get("artifact_id") or selected_build)
        if fell_back:
            self.last_message = (
                f"newest published build {self.latest_build} failed validation "
                f"({newest_validation_error or 'artifact identity invalid'}); "
                f"using previous valid build {artifact_id}"
            )
        if not exe.is_file():
            self.last_message = f"published executable is missing: {exe}"
            stage("artifact_validation", "failed", self.last_message,
                  artifact_executable=str(exe))
            stage("complete", "failed", self.last_message)
            self.save_state("launch_artifact_missing")
            print(f"[DEV] {self.last_message}")
            return False
        build_id = self.build_id(identity)
        launch_exe = STABLE_LAUNCH_EXE
        self.launch_executable = str(launch_exe)
        stage("artifact_selection", "selected",
              "newest valid published artifact selected" if not fell_back
              else "newest published artifact invalid; previous valid artifact selected",
              artifact_executable=str(exe), launch_executable=str(launch_exe),
              artifact_id=artifact_id,
              fallback=fell_back,
              source_generation=identity.get("source_generation", self.latest_generation),
              source_current=self.latest_generation == self.generation,
              build_pending=bool(self.build_pending or self.active_build_generation is not None))
        stage("artifact_validation", "succeeded", "published artifact identity is valid",
              artifact_executable=str(exe), sha256=identity.get("sha256", ""))

        map_override = self.override_map
        weapon_override = self.override_weapon_set
        map_name = select_dev_map(
            self.profile,
            map_override or str(self.launch_mode.get("map", "")),
        )
        self.override_map = ""
        stage("launch_configuration", "resolved", "launch mode and map resolved",
              mode_name=self.launch_mode.get("name", "unnamed"))
        print(f"[DEV] selected allowed map: {map_name}")
        stage_started = time.monotonic()
        if not self.validate_firewall_policy():
            stage("firewall_preflight", "failed", self.last_message or self.firewall_result,
                  stage_started, firewall_result=self.firewall_result)
            return False
        stage("firewall_preflight", "passed", self.firewall_result, stage_started,
              firewall_result=self.firewall_result)
        stage_started = time.monotonic()
        try:
            staged_launch, staging_evidence = stage_stable_launch(
                exe, str(identity.get("sha256", "")))
        except (OSError, RuntimeError) as error:
            self.last_message = f"could not stage stable launch path: {error}"
            stage("stable_launch_stage", "failed", self.last_message,
                  stage_started, failure_code="stable_launch_path_failed")
            try:
                launch_report.finish_launch(
                    ROOT, self.launch_id or "", "stable_launch_stage", "failed",
                    self.last_message, create_issue=True, build_id=build_id,
                    generation=int(identity.get("source_generation", 0) or 0))
            except Exception as report_error:
                self.record_runtime_event(
                    "dev-loop.launch.report-exception",
                    {"request_id": request_id, "launch_id": self.launch_id,
                     "exception_type": type(report_error).__name__,
                     "exception_message": str(report_error)},
                    "failed to finalize stable launch staging failure report",
                )
            self.save_state("stable_launch_stage_failed")
            print(f"[DEV] {self.last_message}")
            return False
        stage("stable_launch_stage", "succeeded", "stable launch bundle staged",
              stage_started, staged_path=str(staged_launch), **staging_evidence)
        # Reject an unsafe launch configuration before stopping the current
        # client. A failed preflight must not turn a launch request into a game
        # shutdown with no replacement.
        # Capture one immutable published artifact. A worker may publish a newer
        # build concurrently, but this launch keeps one server/client identity.
        self.stop_processes(reason="launch_replace")
        self.client_instances = {}
        cleanup_ok, stopped_pids = self.reap_stray_mimita_processes()
        if not cleanup_ok:
            shutil.rmtree(staged_launch, ignore_errors=True)
            stage("client_reconciliation", "failed", self.last_message,
                  stopped_pids=stopped_pids)
            stage("complete", "failed", self.last_message,
                  stopped_pids=stopped_pids)
            self.save_state("process_reconciliation_failed")
            return False
        stage("client_reconciliation", "completed",
              "previous clients exited; healthy servers retained",
              stopped_pids=stopped_pids)
        self.client_ready = False
        self.builds_match = False
        running_map = self.server_map_name()
        # Capture for every launch path; the owned server may be reused below.
        prelaunch_windows = self.observe_launch_windows("before_server_launch")
        if self.server_health() and not self.server_matches_launch_configuration(
                launch_exe, map_name, build_id):
            print(f"[DEV SERVER] launch configuration changed; replacing old server "
                  f"pid={self.server_pid} old_map={running_map} new_map={map_name}")
            self.record_runtime_event(
                "dev-loop.process.replace_requested",
                {
                    "role": "server",
                    "pid": self.server_pid,
                    "old_executable": self.server_exe,
                    "new_executable": str(launch_exe),
                    "new_build_id": build_id,
                    "reason": self.build_mismatch_reason,
                },
                "owned server does not match the selected build or launch configuration",
            )
            if not stop_server_for_launch():
                self.last_message = self.last_message or "could not stop the previous owned server"
                stage("server_reconciliation", "failed", self.last_message,
                      server_pid=self.server_pid)
                shutil.rmtree(staged_launch, ignore_errors=True)
                self.save_state("server_stop_failed")
                return False
            stage("server_reconciliation", "completed", "previous owned server stopped")
        if not self.server_health() and not stable_launch_matches(exe):
            try:
                activate_stable_launch(staged_launch)
            except (OSError, RuntimeError) as error:
                shutil.rmtree(staged_launch, ignore_errors=True)
                self.last_message = f"could not activate stable launch path: {error}"
                stage("stable_launch_activation", "failed", self.last_message)
                # The published artifact is already hash-verified and lives
                # inside BUILD_ROOT. Do not lose a valid build to a Windows
                # directory-swap failure; record and launch it directly.
                launch_exe = exe
                self.launch_executable = str(exe)
                stage("launch_fallback", "selected",
                      "launching verified published artifact after stable-path swap failure",
                      launch_executable=str(exe))
                print(f"[DEV] {self.last_message}; launching artifact directly: {exe}")
            else:
                stage("stable_launch_activation", "succeeded", "stable launch path activated")
        else:
            if stable_launch_matches(exe):
                shutil.rmtree(staged_launch, ignore_errors=True)
        if self.server_health() and not self.room_code and not self.server_local_port:
            print(f"[DEV SERVER] live server has no saved room or local port; replacing pid={self.server_pid}")
            if not stop_server_for_launch():
                self.last_message = self.last_message or "could not stop server without a saved room or local port"
                stage("server_reconciliation", "failed", self.last_message,
                      server_pid=self.server_pid)
                shutil.rmtree(staged_launch, ignore_errors=True)
                self.save_state("server_stop_failed")
                return False
            if not stable_launch_matches(exe):
                try:
                    activate_stable_launch(staged_launch)
                except (OSError, RuntimeError) as error:
                    shutil.rmtree(staged_launch, ignore_errors=True)
                    self.last_message = f"could not activate stable launch path: {error}"
                    stage("stable_launch_activation", "failed", self.last_message)
                    launch_exe = exe
                    self.launch_executable = str(exe)
                    stage("launch_fallback", "selected",
                          "launching verified published artifact after stable-path swap failure",
                          launch_executable=str(exe))
                    print(f"[DEV] {self.last_message}; launching artifact directly: {exe}")
                else:
                    stage("stable_launch_activation", "succeeded", "stable launch path activated")
        if self.server_health() and (bool(self.room_code) or self.server_local_port):
            shutil.rmtree(staged_launch, ignore_errors=True)
            # The server stays attached to the run/journal identity it was
            # started with, even though this launch gets a fresh client journal.
            if self.server_run_metadata:
                self.server_journal_path = str(
                    self.server_run_metadata.get("server_journal_path")
                    or self.server_journal_path or "") or None
            room_code = self.room_code
            local_server_port = self.server_local_port
            stage("server_reuse", "reused", "owned server already matches launch configuration",
                  server_pid=self.server_pid, local_port=local_server_port,
                  room_code_available=bool(room_code))
            print(
                f"[DEV SERVER] reusing pid={self.server_pid} room={room_code} alive=1"
            )
        else:
            # A dead server's room code must never be reused.
            self.clear_server_marker()
            if self.server_process is not None:
                code = self.server_process.poll()
                print(f"[DEV SERVER] unexpected exit code={code} pid={self.server_pid} "
                      f"room={self.room_code}")
            self.server_process = None
            self.server_pid = None
            self.server_exe = None
            self.server_build_id = ""
            self.server_run_metadata = {}
            self.server_local_port = 0
            self.server_args = []
            self.server_adopted = False
            self.room_code = None
            self.server_unavailable = True
            self.cleanup_room_file()
            room_temp_root = repository_temp_dir(
                ROOT, os.environ.get("MIMITA_LANE_ID", "dev-loop"))
            room_fd, room_file_name = tempfile.mkstemp(
                prefix="mimita-dev-room-", suffix=".txt", dir=room_temp_root)
            os.close(room_fd)
            self.room_file_path = Path(room_file_name)
            self.room_file_path.write_text("", encoding="utf-8")
            server_args = self.build_server_args(launch_exe, map_name, self.room_file_path)
            identity_error, expected_identity, actual_identity = self.launch_identity_error(server_args)
            if identity_error:
                self.last_message = identity_error
                self.record_runtime_event(
                    "dev-loop.launch.identity-mismatch",
                    {"expected": expected_identity, "actual": actual_identity},
                    identity_error,
                )
                self.save_state("launch_identity_mismatch")
                print(f"[DEV LAUNCH] BLOCKED {identity_error}", flush=True)
                return False
            if not self.events_path:
                self._ensure_run_layout()
            launch_journal_path = self.events_path
            launch_run_id = self.run_id
            self.command_queue_path = None
            self.run_started_utc = utc_now()
            self.current_map = map_name
            self.server_ready = False
            self.client_ready = False
            self.builds_match = False
            metadata = {
                "run_id": self.run_id,
                "build_number": int(selected_build) if selected_build.isdigit() else None,
                "artifact_id": artifact_id,
                "artifact_folder": selected_build,
                "build_id": build_id,
                "server_build_id": build_id,
                "client_build_id": build_id,
                "build_identity": identity,
                "source_generation": identity.get("source_generation", self.latest_generation),
                "source_current": self.latest_generation == self.generation,
                "launch_mode": self.launch_mode_id,
                "launch_mode_name": self.launch_mode.get("name", "unnamed"),
                "map": map_name,
                "events_path": self.events_path,
                "run_dir": str(self.run_layout.run_dir) if self.run_layout else None,
                "manifest_path": self.manifest_path,
                "server_journal_path": self.server_journal_path,
                "client_journal_path": self.client_journal_path,
                "executable": str(launch_exe),
                "artifact_executable": str(exe),
                "started_utc": self.run_started_utc,
                "launch_id": self.launch_id,
            }
            self.run_metadata = metadata
            self.server_run_metadata = dict(metadata)
            launch_base_env = dict(os.environ)
            if self._current_control_requested_by in (
                    "dashboard-launch-check", "post-build-verifier",
                    "dev-loop-post-build-verification"):
                launch_base_env.pop("MIMITA_RL_PHYSICS_BACKEND", None)
            common_env = {
                **launch_base_env,
                "MIMITA_EVENTS_FILE": self.server_journal_path or self.events_path,
                "MIMITA_INSTANCE_ID": "server-01",
                "MIMITA_LAUNCH_ID": self.launch_id or "",
                "MIMITA_RUN_ID": self.run_id,
                "MIMITA_CRASH_DIR": str(DEV_ROOT / "crashes" / self.run_id),
                "MIMITA_BUILD_ID": build_id,
                "MIMITA_RUN_METADATA": json.dumps(metadata, separators=(",", ":")),
            }
            if self.profile.get("luau_project"):
                common_env["MIMITA_LUAU_PROJECT"] = str(
                    self.profile.get("luau_project"))
            if (self.profile.get("ice_force_relay", False) or
                    self.launch_mode.get("ice_force_relay", False)):
                common_env["MIMITA_ICE_FORCE_RELAY"] = "1"
            # A launch mode may carry extra environment for bounded probes
            # (mode 62 sets MIMITA_ARENA_BALL_KICK).
            for key, value in (self.launch_mode.get("env") or {}).items():
                common_env[str(key)] = str(value)
            server_env = {**common_env, "MIMITA_PROCESS_ROLE": "server"}
            self.save_state("launching_server")
            version_env = {**common_env, "MIMITA_PROCESS_ROLE": "preflight"}
            try:
                stage_started = time.monotonic()
                version = run_hidden(
                    [str(launch_exe), "--versioninfo"], cwd=ROOT, env=version_env,
                    capture_output=True, text=True, timeout=20, check=False,
                )
                print(f"[DEV] versioninfo exit={version.returncode}")
                stage("versioninfo", "succeeded" if version.returncode == 0 else "failed",
                      f"versioninfo exited with code {version.returncode}", stage_started,
                      return_code=version.returncode, journal_path=self.events_path)
                if version.stdout:
                    print(version.stdout, end="")
                if version.stderr:
                    print(version.stderr, end="", file=sys.stderr)
            except (OSError, subprocess.TimeoutExpired) as error:
                self.last_message = f"versioninfo failed: {error}"
                stage("versioninfo", "failed", self.last_message,
                      journal_path=self.events_path)
                stage("complete", "failed", self.last_message)
                self.save_state("versioninfo_failed")
                print(f"[DEV] {self.last_message}")
                return False
            print(f"[DEV] launching build {selected_build} server")
            print(f"[DEV] server journal: {self.server_journal_path or self.events_path}")
            self.record_runtime_event(
                "dev-loop.launch.args",
                {
                    "role": "server",
                    "executable": str(launch_exe),
                    "args": list(server_args),
                    "console_policy": "CREATE_NO_WINDOW",
                    "server_bind": next(
                        (server_args[index + 1] for index, value in enumerate(server_args[:-1])
                         if value == "--bind"),
                        "",
                    ),
                },
                "dev-loop launching dedicated server with hidden console policy",
            )
            stage_started = time.monotonic()
            try:
                server = subprocess.Popen(
                    server_args,
                    cwd=ROOT,
                    env=server_env,
                    creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0),
                )
            except OSError as error:
                self.last_message = f"could not start server process: {error}"
                stage("server_process_start", "failed", self.last_message, stage_started)
                stage("complete", "failed", self.last_message)
                self.save_state("server_process_start_failed")
                return False
            self.server_process = server
            self.server_pid = server.pid
            self.server_launch_owner = launch_owner(self._current_control_requested_by)
            self.crash_dirs[server.pid] = common_env["MIMITA_CRASH_DIR"]
            self.server_exe = str(launch_exe)
            self.server_build_id = build_id
            self.server_args = list(server_args)
            self.server_adopted = False
            self.server_launch_ms = time.time() * 1000.0
            self.server_unavailable = False
            stage("server_process_start", "started", "server process created",
                  stage_started, server_pid=server.pid)
            stage_started = time.monotonic()
            self.server_ready = self.wait_for_logger_started(
                "server", server.pid, process=server)
            stage("server_logger_readiness", "ready" if self.server_ready else "failed",
                  self.last_message if not self.server_ready else "server logger.started observed",
                  stage_started, server_pid=server.pid, exit_code=server.returncode,
                  timeout_seconds=20)
            self.observe_launch_windows("server_ready" if self.server_ready else "server_logger_missing")
            if not self.server_ready:
                if not self.last_message or not self.last_message.startswith(
                        f"server pid={server.pid} exited before logger.started"):
                    self.last_message = (
                        f"server pid={server.pid} stayed alive but did not write "
                        "logger.started before the readiness timeout"
                    )
                self.record_runtime_event(
                    "dev-loop.server.startup_failed",
                    {
                        "pid": server.pid,
                        "executable": str(launch_exe),
                        "artifact_executable": str(exe),
                        "exit_code": server.returncode,
                        "failure": self.last_message,
                        "journal_path": self.events_path,
                    },
                    "server failed the logger.started readiness check",
                )
                stage("complete", "failed", self.last_message, server_pid=server.pid)
                self.save_state("server_logger_missing")
                if not stop_server_for_launch():
                    print(f"[DEV SERVER] {self.last_message}; server could not be stopped")
                return False
            print(f"[DEV SERVER] launched pid={server.pid} args={' '.join(server_args[1:])}")
            self.write_server_marker()
            self.server_ready = True
            local_server_port = self.wait_for_server_local_gameplay(server.pid)
            if not local_server_port:
                self.last_message = "server did not become locally playable before the readiness timeout"
                stage("server_gameplay_readiness", "failed", self.last_message,
                      server_pid=server.pid, timeout_seconds=60)
                stage("complete", "failed", self.last_message, server_pid=server.pid)
                self.save_state("server_local_gameplay_timeout")
                print(f"[DEV] {self.last_message}")
                stop_server_for_launch()
                return False
            self.server_local_port = local_server_port
            stage("server_gameplay_readiness", "ready", "server bound a local gameplay port",
                  server_pid=server.pid, local_port=local_server_port)
            self.write_server_marker()
            room_code = ""

        join_via_room_code = bool(self.profile.get("join_via_room_code", False) or
                                  self.launch_mode.get("join_via_room_code", False))
        if join_via_room_code and not room_code:
            stage_started = time.monotonic()
            stage("server_room_registration", "waiting",
                  "waiting for coordinator room code before client launch",
                  stage_started, server_pid=self.server_pid,
                  room_file=str(self.room_file_path or ""))
            room_code = self.wait_for_room_code(self.server_pid,
                                                self.room_file_path,
                                                timeout=60.0)
            if room_code:
                self.record_runtime_event(
                    "dev-loop.room-code.published",
                    {"server_pid": self.server_pid, "room_code": room_code,
                     "room_file": str(self.room_file_path)},
                    "coordinator room code received before room-code client launch",
                )
                print(f"[DEV] ROOM CODE: {room_code}")
            stage("server_room_registration",
                  "ready" if room_code else "failed",
                  "coordinator room code ready" if room_code
                  else "coordinator room code did not arrive before the timeout",
                  stage_started, server_pid=self.server_pid,
                  timeout_seconds=60)
            if not room_code:
                self.last_message = "room-code join requested but no room code arrived"
                stage("complete", "failed", self.last_message,
                      server_pid=self.server_pid)
                self.save_state("room_code_timeout")
                stop_server_for_launch()
                return False

        # A fresh client run owns a fresh command queue even when its server
        # is retained. Never make a new manifest point back at an old client.
        self.command_queue_path = str(
            DEV_ROOT / f"agent-command-{self.run_id}.jsonl")
        Path(self.command_queue_path).write_text("", encoding="utf-8")
        client_args = [str(launch_exe)]
        if local_server_port:
            # This client and server share the checkout and machine. Prefer
            # the verified loopback socket to coordinator/ICE room setup.
            client_args.extend(["--connect", f"127.0.0.1:{local_server_port}"])
            if self.room_file_path is not None:
                client_args.extend(["--room-code-file", str(self.room_file_path)])
            client_connect_path = "loopback"
        elif room_code:
            client_args.extend(["--room", room_code])
            client_connect_path = "room_code"
        else:
            self.last_message = "server has neither a loopback port nor a room code"
            stage("client_configuration", "failed", self.last_message,
                  server_pid=self.server_pid)
            stage("complete", "failed", self.last_message,
                  server_pid=self.server_pid)
            return False
        configured_clients = list(self.launch_mode.get("clients") or [])
        primary_client_cfg = configured_clients[0] if configured_clients else {}
        primary_client_name = str(
            primary_client_cfg.get("name")
            or self.profile.get("client_name", "NPC Dev"))
        client_args.extend([
            "--map", map_name,
            "--name", primary_client_name,
            "--unlock-cursor",
        ])
        primary_badconn = str(primary_client_cfg.get("badconn_preset", "") or "")
        if primary_badconn:
            client_args.extend(["--badconn-preset", primary_badconn])
        client_args.extend(str(value) for value in self.launch_mode.get("client_args", []))
        if not self.events_path:
            self._ensure_run_layout()
        if not self.run_id:
            self.run_id = self.run_layout.run_id if self.run_layout else None
        if self.run_metadata.get("build_id") != build_id:
            self.run_started_utc = self.run_started_utc or utc_now()
            self.run_metadata = {
                "run_id": self.run_id,
                "lane_id": os.environ.get("MIMITA_LANE_ID", ""),
                "build_number": int(selected_build) if selected_build.isdigit() else None,
                "artifact_id": artifact_id,
                "artifact_folder": selected_build,
                "build_id": build_id,
                "server_build_id": build_id,
                "client_build_id": build_id,
                "build_identity": identity,
                "source_generation": self.latest_generation,
                "source_current": self.latest_generation == self.generation,
                "launch_mode": self.launch_mode_id,
                "launch_mode_name": self.launch_mode.get("name", "unnamed"),
                "map": map_name,
                "events_path": self.events_path,
                "executable": str(launch_exe),
                "artifact_executable": str(exe),
                "started_utc": self.run_started_utc,
            }
        else:
            self.run_metadata["server_build_id"] = build_id
            self.run_metadata["client_build_id"] = build_id
            self.run_metadata["artifact_id"] = artifact_id
            self.run_metadata["artifact_folder"] = selected_build
            self.run_metadata["build_identity"] = identity
            self.run_metadata["executable"] = str(launch_exe)
            self.run_metadata["artifact_executable"] = str(exe)
        if not self.client_journal_path:
            self.client_journal_path = str(
                Path(self.events_path).parent / "client-01" / "events.jsonl")
        client_args.extend(["--agent-command-file", self.command_queue_path])
        # The client may run generic leave/queue cleanup that is allowed to
        # stop a server it launched through the GUI. This server belongs to
        # the dev-loop instead, so the client must never claim ownership of it.
        client_base_env = dict(os.environ)
        if self._current_control_requested_by in (
                "dashboard-launch-check", "post-build-verifier",
                "dev-loop-post-build-verification"):
            client_base_env.pop("MIMITA_RL_PHYSICS_BACKEND", None)
        client_env = {
            **client_base_env,
            **({"MIMITA_DISCORD_SDK_PATH": str(ROOT / "discord_partner_sdk.dll")}
               if (ROOT / "discord_partner_sdk.dll").is_file() else {}),
            "MIMITA_EVENTS_FILE": self.client_journal_path or self.events_path,
            "MIMITA_INSTANCE_ID": "client-01",
            "MIMITA_LAUNCH_ID": self.launch_id or "",
            "MIMITA_DEV_LOOP_SERVER": "1",
            "MIMITA_RUN_ID": self.run_id or Path(self.events_path).parent.name,
            "MIMITA_CRASH_DIR": str(
                DEV_ROOT / "crashes" / (self.run_id or Path(self.events_path).parent.name)),
            "MIMITA_EXPECTED_RUN_ID": (
                self.server_run_metadata.get("run_id")
                or self.run_id or Path(self.events_path).parent.name),
            "MIMITA_EXPECTED_BUILD_ID": build_id,
            "MIMITA_BUILD_ID": build_id,
            "MIMITA_RUN_METADATA": json.dumps(self.run_metadata, separators=(",", ":")),
            "MIMITA_PROCESS_ROLE": "client",
            # Dev-launched clients must not take the user's foreground when
            # their window appears. Headless launches stay hidden entirely.
            "MIMITA_AGENT_HEADLESS_GUI": (
                "1" if self.launch_visibility == "headless" or
                (self._current_control_requested_by.strip() and
                 self._current_control_requested_by.strip() not in
                 ("dashboard", "cli", "dev-loop-daemon")) else "0"),
            "MIMITA_SUPPRESS_WINDOW_FOCUS": "1",
        }
        # A launch mode may carry bounded environment overrides for the client
        # as well (for example MIMITA_INPUT_CAPTURE=always for local freeplay).
        for key, value in (self.launch_mode.get("env") or {}).items():
            client_env[str(key)] = str(value)
        from devscripts.dev_loop.agent_windows import apply_agent_policy
        apply_agent_policy(client_env, agent=self._current_control_requested_by.strip() != "dashboard")
        if self.hot_client:
            client_env["MIMITA_GAME_HOT_CLIENT"] = "1"
        print(f"[DEV] launching build {selected_build} client")
        print(f"[DEV] client journal: {self.client_journal_path or self.events_path}")
        self.record_runtime_event(
            "dev-loop.launch.args",
            {
                "role": "client",
                "executable": str(launch_exe),
                "artifact_executable": str(exe),
                "args": list(client_args),
                    "connect_path": client_connect_path,
                "console_policy": "CREATE_NO_WINDOW",
                "window_policy": self.launch_visibility,
                "hot_client": self.hot_client,
                "crash_dir": client_env["MIMITA_CRASH_DIR"],
                "unlock_cursor_requested": "--unlock-cursor" in client_args,
            },
            "dev-loop launching client with hidden console and unlocked-cursor policy",
        )
        stage_started = time.monotonic()
        try:
            client = subprocess.Popen(
                client_args,
                cwd=ROOT,
                env=client_env,
                creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0),
            )
        except OSError as error:
            self.last_message = f"could not start client process: {error}"
            stage("client_process_start", "failed", self.last_message, stage_started)
            stage("complete", "failed", self.last_message, server_pid=self.server_pid)
            self.save_state("client_process_start_failed")
            return False
        self.processes.append(client)
        self.crash_dirs[client.pid] = client_env["MIMITA_CRASH_DIR"]
        from dev_loop import parallel_test_runs
        self.client_instances["client-01"] = {
            "instance_id": "client-01",
            "name": primary_client_name,
            "process": client,
            "pid": client.pid,
            "journal_path": self.client_journal_path,
            "command_queue": self.command_queue_path,
            "badconn_preset": primary_badconn,
            "server_instance_id": "server-01",
            "started_ms": time.time() * 1000.0,
            "crash_dir": client_env["MIMITA_CRASH_DIR"],
            "launch_owner": launch_owner(self._current_control_requested_by),
            "process_started_utc": parallel_test_runs._process_identity(
                client.pid).get("process_started_utc", ""),
        }
        self.client_args = list(client_args)
        self.client_launch_ms = time.time() * 1000.0
        self.running_build = selected_build
        self.run_metadata["client_build_id"] = build_id
        stage("client_process_start", "started", "client process created",
              stage_started, client_pid=client.pid)
        stage_started = time.monotonic()
        self.client_ready = self.wait_for_logger_started("client", client.pid,
                                                         process=client)
        if not self.client_ready and not self.last_message:
            self.last_message = (
                f"client pid={client.pid} stayed alive but did not write logger.started "
                "before the readiness timeout"
            )
        stage("client_logger_readiness", "ready" if self.client_ready else "failed",
              self.last_message if not self.client_ready else "client logger.started observed",
              stage_started, client_pid=client.pid, exit_code=client.returncode,
              timeout_seconds=20, journal_path=self.events_path)
        # Launch latest stable is the quick-entry path: it always starts one
        # fresh client. Additional clients are an explicit Start client action.
        self.builds_match = bool(self.server_ready and self.client_ready and
                                 self.server_exe == str(launch_exe) and
                                 identity.get("valid") and
                                 self.server_build_id == build_id and
                                 self.run_metadata.get("server_build_id") == build_id)
        if self.builds_match:
            self.build_mismatch_reason = ""
        if not self.builds_match and self.client_ready:
            self.build_mismatch_reason = self.build_mismatch_reason or (
                "server/client readiness or build identity did not match"
            )
            self.last_message = self.build_mismatch_reason

        # Connection, mode, and NPC-wave readiness depend on a client which has
        # already reached logger.started. Do not wait on downstream milestones
        # after client startup failed; that only adds misleading timeout time.
        connection_ready = self.client_ready
        if self.client_ready and bool(
                self.profile.get("require_client_connection", False) or
                self.launch_mode.get("require_client_connection", False)):
            stage_started = time.monotonic()
            connected_event = self.wait_for_journal_event(
                "network.connection-state.changed", {client.pid},
                timeout=45.0, field_key="to", field_value="Connected",
                process=client)
            connection_ready = connected_event is not None
            if not connection_ready and client.poll() is None:
                self.last_message = (
                    f"client pid={client.pid} did not reach Connected before the timeout")
            stage("client_connection", "ready" if connection_ready else "failed",
                  self.last_message if not connection_ready else "client reached Connected",
                  stage_started, client_pid=client.pid, timeout_seconds=45)
        if connection_ready:
            self.apply_configured_client_teams(configured_clients)

        mode_ready = self.client_ready and connection_ready
        if connection_ready and bool(
                self.profile.get("require_mode_start", False) or
                self.launch_mode.get("require_mode_start", False)):
            stage_started = time.monotonic()
            mode_event = self.wait_for_journal_event(
                "network.mode.start", {client.pid, self.server_pid},
                timeout=45.0, field_key="stage", field_value="active",
                process=client)
            mode_ready = mode_event is not None
            if not mode_ready and client.poll() is None:
                self.last_message = "managed mode did not become active before the timeout"
            stage("mode_start", "ready" if mode_ready else "failed",
                  self.last_message if not mode_ready else "managed mode reached ACTIVE",
                  stage_started, server_pid=self.server_pid, client_pid=client.pid,
                  timeout_seconds=45)

        npcwaves_ready = mode_ready
        if mode_ready and bool(
                self.profile.get("require_npcwaves_start", False) or
                self.launch_mode.get("require_npcwaves_start", False)):
            stage_started = time.monotonic()
            wave_event = self.wait_for_journal_event(
                "network.npcwaves.start", {client.pid, self.server_pid},
                timeout=45.0, field_key="stage", field_value="begin",
                process=client)
            npcwaves_ready = wave_event is not None
            if not npcwaves_ready and client.poll() is None:
                self.last_message = "NPC Waves did not begin before the timeout"
            stage("npcwaves_start", "ready" if npcwaves_ready else "failed",
                  self.last_message if not npcwaves_ready else "NPC Waves wave 1 began",
                  stage_started, server_pid=self.server_pid, client_pid=client.pid,
                  timeout_seconds=45)

        hot_gate_ready = True
        require_hot_client = bool(self.profile.get("require_hot_client", True)) and \
            bool(self.launch_mode.get("require_hot_client", True))
        if (hot_gate_ready and require_hot_client and self.client_ready and
                connection_ready and self.client_journal_path):
            stage_started = time.monotonic()
            hot_gate_ready, gate_message = self.wait_for_hot_client_gate(
                self.client_journal_path, process=client)
            if not hot_gate_ready:
                self.last_message = (
                    f"hot-client acceptance gate failed: {gate_message}")
            stage("hot_client_gate", "ready" if hot_gate_ready else "failed",
                  self.last_message if not hot_gate_ready
                  else "path=dll, Connected, frames, activation, and no post-bootstrap stalls proven",
                  stage_started, client_pid=client.pid, timeout_seconds=45)

        post_ready_timings = {}
        post_ready_started = time.monotonic()
        self.observe_launch_windows("client_ready" if self.client_ready else "client_logger_missing")
        post_ready_timings["initial_window_observation_ms"] = round(
            (time.monotonic() - post_ready_started) * 1000.0, 1)
        if self.client_ready:
            visibility_started = time.monotonic()
            self.apply_launch_visibility()
            self.restore_prelaunch_foreground(prelaunch_windows)
            post_ready_timings["visibility_ms"] = round(
                (time.monotonic() - visibility_started) * 1000.0, 1)
            monitor_started = time.monotonic()
            if self.firewall_result == "LOOPBACK_ONLY":
                # The preflight proved this launch can only reach loopback, so
                # a five-second external firewall-prompt watch cannot change
                # its outcome. Keep one post-start observation, without the
                # fixed monitor delay on every local launch.
                self.observe_launch_windows("post_client_monitor_loopback")
            else:
                self.monitor_launch_windows()
            post_ready_timings["firewall_monitor_ms"] = round(
                (time.monotonic() - monitor_started) * 1000.0, 1)
        launch_succeeded = bool(self.client_ready and self.builds_match and
                                connection_ready and mode_ready and
                                npcwaves_ready and hot_gate_ready)
        if launch_succeeded:
            self.last_message = (
                f"launched fallback build {artifact_id} (SHA-256 {identity.get('sha256', '')})"
                if fell_back else
                f"launched build {artifact_id} (SHA-256 {identity.get('sha256', '')})"
            )
        state_started = time.monotonic()
        self.save_state("running" if launch_succeeded else
                        ("client_ready" if self.client_ready else "client_logger_missing"))
        post_ready_timings["save_state_ms"] = round(
            (time.monotonic() - state_started) * 1000.0, 1)
        status_started = time.monotonic()
        self.print_status()
        post_ready_timings["print_status_ms"] = round(
            (time.monotonic() - status_started) * 1000.0, 1)
        self.record_runtime_event(
            "dev-loop.launch.post-ready-timing",
            {
                "request_id": request_id,
                "run_id": launch_run_id,
                "launch_id": self.launch_id,
                "firewall_result": self.firewall_result,
                "launch_succeeded": launch_succeeded,
                **post_ready_timings,
            },
            "timed launch visibility, firewall observation, and final status persistence",
            events_path=launch_journal_path,
            run_id=launch_run_id,
        )
        stage("build_identity_match", "matched" if self.builds_match else "mismatch",
              self.build_mismatch_reason or "server and client use the selected build",
              server_pid=self.server_pid, client_pid=client.pid,
              server_build_id=self.server_build_id, selected_build_id=build_id,
              client_ready=self.client_ready, server_ready=self.server_ready)
        stage("complete", "succeeded" if launch_succeeded else "failed",
              "launch completed with matching ready server/client" if launch_succeeded
              else self.last_message or "launch did not reach a matching ready server/client",
              client_pid=client.pid, server_pid=self.server_pid)
        if self.client_ready and not room_code and self.room_file_path is not None:
            threading.Thread(
                target=self.wait_for_registered_room_code,
                args=(self.server_pid, self.room_file_path),
                daemon=True,
                name="dev-loop-room-code",
            ).start()
        return launch_succeeded

    def wait_for_room_code(self, server_pid: int | None,
                           room_file_path: Path | None, timeout: float = 60.0) -> str:
        """Wait for the server-written coordinator room code, bounded."""
        if room_file_path is None:
            return ""
        deadline = time.time() + timeout
        while time.time() < deadline:
            if server_pid is not None and self.server_pid != server_pid:
                return ""
            if server_pid is not None and not self.server_health():
                return ""
            try:
                room_code = room_file_path.read_text(encoding="utf-8").strip()
            except OSError:
                room_code = ""
            if room_code:
                self.room_code = room_code
                self.write_server_marker()
                return room_code
            time.sleep(0.1)
        return ""

    def wait_for_journal_event(self, event_name: str, pids: set[int],
                               timeout: float = 45.0,
                               field_key: str = "",
                               field_value: str = "",
                               process: subprocess.Popen | None = None) -> dict | None:
        """Wait incrementally in journals that can contain this run's event."""
        if not self.events_path:
            return None
        journal_paths = [self.client_journal_path, self.events_path]
        server_run_id = str(self.server_run_metadata.get("run_id") or "")
        if (self.server_pid in pids and server_run_id and
                server_run_id == str(self.run_id or "")):
            journal_paths.insert(0, self.server_journal_path)
        cursors = []
        for journal_path in dict.fromkeys(path for path in journal_paths if path):
            cursor = self._launch_journal_cursors.get(journal_path)
            if cursor is None:
                cursor = _JournalCursor(journal_path)
                self._launch_journal_cursors[journal_path] = cursor
            cursors.append(cursor)
        deadline = time.time() + timeout
        while time.time() < deadline:
            if process is not None and process.poll() is not None:
                role = "server" if process.pid == self.server_pid else "client"
                self._record_child_exit(
                    process.pid, role, process.returncode,
                    f"{role} pid={process.pid} exited while waiting for {event_name}")
                return None
            for cursor in cursors:
                for event in cursor.read():
                    if event.get("event") != event_name:
                        continue
                    if pids and event.get("pid") not in pids:
                        continue
                    fields = event.get("fields", {})
                    if field_key and fields.get(field_key) != field_value:
                        continue
                    return event
            time.sleep(0.1)
        return None

    def wait_for_hot_client_gate(self, journal_path: str,
                                 timeout: float = 45.0,
                                 process: subprocess.Popen | None = None) -> tuple[bool, str]:
        """Poll the hot-client acceptance gate until the journal proves a hot frame."""
        deadline = time.time() + timeout
        result_path = Path(self.events_path).parent / "hot-client-gate.json"
        last_output = "hot-client gate did not run"
        while time.time() < deadline:
            if process is not None and process.poll() is not None:
                artifacts = self._record_child_exit(
                    process.pid, "client", process.returncode,
                    f"client pid={process.pid} exited during hot-client readiness")
                detail = ", ".join(artifacts) if artifacts else "no crash dump was written"
                return False, f"client exited (code={process.returncode}); {detail}"
            try:
                result = run_hidden(
                    [sys.executable, str(ROOT / "devscripts" / "hot_client_gate.py"),
                     journal_path, "--json", str(result_path)],
                    cwd=ROOT, text=True, capture_output=True, check=False)
            except OSError as error:
                return False, f"hot-client gate failed to start: {error}"
            lines = [line for line in result.stdout.splitlines() if line.strip()]
            last_output = lines[-1] if lines else (result.stderr.strip() or "no output")
            if result.returncode == 0:
                return True, last_output
            if result.returncode == 2:
                return False, last_output
            time.sleep(2.0)
        return False, last_output

    def wait_for_registered_room_code(self, server_pid: int | None,
                                      room_file_path: Path) -> None:
        """Publish the coordinator code after the client is already playing."""
        deadline = time.time() + 120.0
        while time.time() < deadline:
            if self.server_pid != server_pid or not self.server_health():
                return
            try:
                room_code = room_file_path.read_text(encoding="utf-8").strip()
            except OSError:
                room_code = ""
            if room_code:
                self.room_code = room_code
                self.server_ready = True
                self.write_server_marker()
                self.record_runtime_event(
                    "dev-loop.room-code.published",
                    {"server_pid": server_pid, "room_code": room_code,
                     "room_file": str(room_file_path)},
                    "coordinator room code arrived after immediate local client launch",
                )
                print(f"[DEV SERVER] room={room_code} alive=1")
                print(f"[DEV] ROOM CODE: {room_code}")
                self.save_state("running")
                return
            time.sleep(0.1)

        self.record_runtime_event(
            "dev-loop.room-code.timeout",
            {"server_pid": server_pid, "room_file": str(room_file_path),
             "timeout_ms": 120000},
            "local gameplay continued but the coordinator room code did not arrive",
        )

    def _checkout_mimita_processes(self, *, strict: bool = False) -> list[dict]:
        """List checkout-owned MiMITA processes, optionally failing on scan errors."""
        return checkout_mimita_processes(strict=strict)

    def stop_external_mimita_process(self, target: dict) -> bool:
        """Stop one external checkout MiMITA process after revalidating identity."""
        try:
            pid = int(target.get("pid", 0) or 0)
        except (TypeError, ValueError):
            pid = 0
        expected_started = str(target.get("process_started_utc") or "")
        expected_executable = str(target.get("executable") or "")
        expected_role = str(target.get("role") or "")
        current = None
        if pid > 0:
            current = next((item for item in self._checkout_mimita_processes(strict=True)
                            if int(item.get("pid", 0) or 0) == pid), None)
        if current is None:
            self.last_message = f"MiMITA process pid={pid or '?'} already exited"
            return True

        command_line = str(current.get("command_line") or "")
        current_role = "server" if "--server" in command_line.lower().split() else "client"
        same_identity = (
            expected_role in ("server", "client")
            and expected_started
            and expected_started == str(current.get("process_started_utc") or "")
            and os.path.normcase(expected_executable)
            == os.path.normcase(str(current.get("executable") or ""))
            and current_role == expected_role
        )
        if not same_identity:
            self.last_message = f"refused to stop pid={pid}: process identity changed or is unverified"
            self.record_runtime_event(
                "dev-loop.process.external_stop_result",
                {"pid": pid, "executable": expected_executable,
                 "process_started_utc": expected_started, "role": expected_role,
                 "stopped": False}, self.last_message)
            return False

        result = run_hidden(
            ["taskkill", "/PID", str(pid), "/F"],
            capture_output=True, text=True, timeout=8, check=False,
        )
        _PROCESS_IDENTITY_CACHE.pop(pid, None)
        remaining = next((item for item in self._checkout_mimita_processes(strict=True)
                          if int(item.get("pid", 0) or 0) == pid
                          and str(item.get("process_started_utc") or "") == expected_started), None)
        stopped = remaining is None
        self.last_message = (f"stopped external {expected_role} pid={pid}" if stopped else
                             f"could not stop external {expected_role} pid={pid}: "
                             f"{(result.stderr or result.stdout or 'process remains alive').strip()[:180]}")
        self.record_runtime_event(
            "dev-loop.process.external_stop_result",
            {"pid": pid, "executable": expected_executable,
             "process_started_utc": expected_started, "role": expected_role,
             "taskkill_exit_code": result.returncode, "stopped": stopped},
            self.last_message)
        return stopped

    def reap_stray_mimita_processes(self) -> tuple[bool, list[int]]:
        """Replace same-checkout clients while retaining server processes."""
        try:
            processes = self._checkout_mimita_processes(strict=True)
        except RuntimeError as error:
            self.last_message = f"cannot verify existing MiMITA processes: {error}"
            self.record_runtime_event(
                "dev-loop.process.reconcile",
                {"result": "failed", "reason": self.last_message, "killed": []},
                self.last_message)
            return False, []

        parallel_test_processes: set[tuple[int, str, str]] = set()
        manifest_process_roles: dict[tuple[int, str, str], str] = {}
        for manifest_path in (ROOT / "logs").glob("*/*/run.json"):
            try:
                run_manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
            except (OSError, json.JSONDecodeError):
                continue
            for instance in run_manifest.get("instances", []):
                try:
                    process_key = (
                        int(instance.get("pid") or 0),
                        str(instance.get("process_started_utc") or ""),
                        os.path.normcase(str(instance.get("executable") or "")),
                    )
                except (TypeError, ValueError):
                    continue
                if process_key[0] <= 0 or not process_key[1] or not process_key[2]:
                    continue
                role = str(instance.get("role") or "").strip().lower()
                if role in {"server", "client"}:
                    manifest_process_roles[process_key] = role
                if (run_manifest.get("test_run_kind") == "parallel_agent_test" and
                        run_manifest.get("status") in {"starting", "online"} and
                        role == "client" and
                        instance.get("state") in {"starting", "online"}):
                    parallel_test_processes.add(process_key)

        def manifest_role(item: dict) -> str:
            pid = int(item.get("pid", 0) or 0)
            started = str(item.get("process_started_utc") or "")
            executable = os.path.normcase(str(item.get("executable") or ""))
            exact = manifest_process_roles.get((pid, started, executable))
            if exact:
                return exact
            try:
                observed_time = datetime.datetime.fromisoformat(
                    started.replace("Z", "+00:00"))
            except ValueError:
                return ""
            for (known_pid, known_started, known_executable), role in manifest_process_roles.items():
                if known_pid != pid or known_executable != executable:
                    continue
                try:
                    known_time = datetime.datetime.fromisoformat(
                        known_started.replace("Z", "+00:00"))
                except ValueError:
                    continue
                if abs((observed_time - known_time).total_seconds()) <= 0.02:
                    return role
            return ""

        def process_role(item: dict) -> str:
            command_line = str(item.get("command_line") or "").strip()
            if int(item.get("pid", 0) or 0) == self.server_pid or \
                    "--server" in command_line.lower().split():
                return "server"
            if command_line:
                return "client"
            return manifest_role(item) or "unknown"

        def is_parallel_test_process(item: dict) -> bool:
            try:
                key = (int(item.get("pid") or 0),
                       str(item.get("process_started_utc") or ""),
                       os.path.normcase(str(item.get("executable") or "")))
            except (TypeError, ValueError):
                return False
            return key in parallel_test_processes and bool(key[1] and key[2])

        clients = [item for item in processes
                   if process_role(item) == "client" and not is_parallel_test_process(item)]
        unknown = [item for item in processes if process_role(item) == "unknown"]
        killed: list[dict] = []
        stopped_pids: list[int] = []

        def refuse(reason: str, target: dict | None = None) -> tuple[bool, list[int]]:
            self.last_message = reason
            self.record_runtime_event(
                "dev-loop.process.reconcile",
                {"result": "failed", "reason": reason, "target": target or {},
                 "killed": killed, "stopped_pids": stopped_pids}, reason)
            return False, stopped_pids

        if unknown:
            return refuse("cannot determine client/server role for same-checkout MiMITA process",
                          {"unclassified": unknown})

        for observed in clients:
            try:
                pid = int(observed.get("pid", 0) or 0)
            except (TypeError, ValueError):
                continue
            if pid <= 0 or pid == os.getpid():
                continue
            expected_executable = str(observed.get("executable") or "")
            expected_started = str(observed.get("process_started_utc") or "")
            if not expected_executable or not expected_started:
                return refuse(
                    f"cannot verify MiMITA pid={pid}; launch stopped safely", observed)
            try:
                current = next((item for item in self._checkout_mimita_processes(strict=True)
                                if int(item.get("pid", 0) or 0) == pid), None)
            except (RuntimeError, ValueError, TypeError) as error:
                return refuse(f"cannot recheck MiMITA pid={pid}: {error}", observed)
            if current is None:
                continue
            same_process = (
                str(current.get("process_started_utc") or "") == expected_started and
                os.path.normcase(str(current.get("executable") or "")) ==
                os.path.normcase(expected_executable) and
                process_role(current) == "client"
            )
            if not same_process:
                return refuse(
                    f"MiMITA pid={pid} changed identity during launch; retry required",
                    {"observed": observed, "current": current})
            crash_artifacts = self._crash_artifacts(pid)
            self.record_termination_intent(
                pid, "client",
                str(observed.get("instance_id") or ""),
                "launch_reap_stray_client", expected_executable)
            try:
                result = run_hidden(
                    ["taskkill", "/PID", str(pid), "/F"],
                    capture_output=True, text=True, timeout=8, check=False,
                )
            except (OSError, subprocess.SubprocessError) as error:
                return refuse(f"could not stop same-checkout MiMITA pid={pid}: {error}",
                              observed)
            _PROCESS_IDENTITY_CACHE.pop(pid, None)
            killed.append({"pid": pid, "executable": expected_executable,
                           "process_started_utc": expected_started,
                           "crash_artifacts": crash_artifacts,
                           "taskkill_rc": result.returncode})
            stopped_pids.append(pid)

        try:
            remaining = self._checkout_mimita_processes(strict=True)
        except RuntimeError as error:
            return refuse(f"cannot verify MiMITA process exit: {error}")
        remaining = [item for item in remaining
                     if int(item.get("pid", 0) or 0) != os.getpid()]
        remaining_clients = [item for item in remaining
                             if process_role(item) == "client" and
                             not is_parallel_test_process(item)]
        retained_parallel_test_pids = [int(item.get("pid", 0) or 0) for item in remaining
                                       if is_parallel_test_process(item)]
        retained_servers = [item for item in remaining if process_role(item) == "server"]
        remaining_unknown = [item for item in remaining if process_role(item) == "unknown"]
        if remaining_clients or remaining_unknown:
            pids = [int(item.get("pid", 0) or 0)
                    for item in remaining_clients + remaining_unknown]
            self.last_message = f"MiMITA process(es) still alive after cleanup: {pids}"
            self.record_runtime_event(
                "dev-loop.process.reconcile",
                {"result": "failed", "killed": killed,
                 "remaining_clients": remaining_clients,
                 "remaining_unclassified": remaining_unknown,
                 "retained_parallel_test_pids": retained_parallel_test_pids,
                 "retained_server_pids": [int(item.get("pid", 0) or 0)
                                          for item in retained_servers]},
                self.last_message)
            return False, stopped_pids
        self.record_runtime_event(
            "dev-loop.process.reconcile",
            {"result": "completed", "killed": killed, "remaining_clients": [],
             "retained_parallel_test_pids": retained_parallel_test_pids,
             "retained_server_pids": [int(item.get("pid", 0) or 0)
                                      for item in retained_servers]},
            "verified same-checkout clients exited while retaining servers",
        )
        return True, stopped_pids

    def stop_processes(self, reason: str | None = None) -> None:
        reason_text = str(reason or self.termination_reason or "daemon_shutdown")
        for process in self.processes:
            if process.poll() is not None:
                continue
            instance_id = next((
                str(item.get("instance_id") or "")
                for item in self.client_instances.values()
                if int(item.get("pid") or 0) == int(process.pid)), "client")
            executable = next((
                str(item.get("executable") or "")
                for item in self.client_instances.values()
                if int(item.get("pid") or 0) == int(process.pid)),
                str(self.launch_executable or ""))
            self.record_termination_intent(
                process.pid, "client", instance_id, reason_text, executable)
            process.terminate()
        deadline = time.time() + 3.0
        for process in self.processes:
            remaining = max(0.0, deadline - time.time())
            try:
                process.wait(timeout=remaining)
            except subprocess.TimeoutExpired:
                process.kill()
        self.processes = []
        self.running_build = None
        self.client_ready = False
        self.builds_match = False

    def maintain_process(self) -> None:
        had_clients = bool(self.processes)
        previous_client_pids = tuple(process.pid for process in self.processes)
        for process in self.processes:
            exit_code = process.poll()
            if exit_code is not None:
                self._record_child_exit(
                    process.pid, "client", exit_code,
                    f"managed client pid={process.pid} exited")
        live = [process for process in self.processes if process.poll() is None]
        self.processes = live
        if self.server_process is not None:
            server_exit_code = self.server_process.poll()
            if server_exit_code is not None and self.server_pid:
                self._record_child_exit(
                    self.server_pid, "server", server_exit_code,
                    f"managed server pid={self.server_pid} exited")
                self.server_process = None
        if previous_client_pids != tuple(process.pid for process in live):
            if not live:
                self.client_ready = False
                self.builds_match = False
            self.save_state("running" if live or self.server_health() else "stopped_waiting")
        # The external server has an independent lifetime: after the client
        # exits, keep it and verify it is still healthy.
        if had_clients and not live:
            self.check_server_after_client()
        # Auto-start OFF means a dead/absent child stays absent until [1] is
        # pressed. Auto-start ON preserves automatic recovery of a good build.
        if not self.auto_restart or live or self.latest_build is None:
            return
        if self.latest_stale:
            # Never recover a dead process by relaunching an artifact that is
            # known not to match the current source. Wait for [1] to queue a
            # retry, which will print the compiler diagnostics on failure.
            if not self.build_pending:
                message = "latest build is stale; press [1] to retry the build"
                if self.last_message != message:
                    self.last_message = message
                    self.save_state("stale_waiting")
                    self.print_status(force=True)
            return
        message = "no MiMITA process running; press [1] to launch one server/client pair"
        if self.last_message != message:
            self.last_message = message
            self.save_state("stopped_waiting")
            self.print_status(force=True)

    def cleanup_room_file(self, clear_code: bool = True) -> None:
        if self.room_file_path is not None:
            try:
                self.room_file_path.unlink()
            except FileNotFoundError:
                pass
            except OSError as error:
                print(f"[DEV] could not remove room file: {error}")
            self.room_file_path = None
        if clear_code:
            self.room_code = None

    def print_status(self, force: bool = False, *, snapshot: dict | None = None) -> None:
        if snapshot is None:
            snapshot = self.last_state_snapshot
        if snapshot is None:
            snapshot = self.state(self.last_status_value)
        status_line = (
            snapshot.get("build_status"),
            snapshot.get("active_build_phase"),
            snapshot.get("active_build_detail"),
            self.running_build,
            self.latest_build,
            self.latest_stale,
            snapshot.get("run_alive"),
            tuple(snapshot.get("client_pids", [])),
            snapshot.get("server_pid"),
            int(snapshot.get("run_uptime_seconds") or 0),
            self.events_path,
            self.launch_visibility,
        )
        if not force and status_line == self.last_status_line:
            return
        self.last_status_line = status_line
        self._render_status(snapshot)

    @staticmethod
    def _duration_text(seconds: float | None) -> str:
        if seconds is None:
            return "-"
        total = max(0, int(seconds))
        hours, remainder = divmod(total, 3600)
        minutes, secs = divmod(remainder, 60)
        return f"{hours:02d}:{minutes:02d}:{secs:02d}"

    def _status_lines(self, snapshot: dict) -> list[str]:
        running = bool(snapshot.get("run_alive"))
        client_pids = snapshot.get("client_pids", [])
        progress_path = ROOT / "build" / "game" / "progress.json"
        game_progress, read_error = read_json_safe(progress_path, {}, retries=4)
        if read_error is not None:
            if self._status_progress_error != str(read_error.get("error") or ""):
                self._status_progress_error = str(read_error.get("error") or "")
                self._status_progress_error_logged_monotonic = 0.0
            self.last_status_read_error = (
                f"{read_error.get('path')}: {read_error.get('error_type')}: "
                f"{read_error.get('error')}")
            now = time.monotonic()
            if now - self._status_progress_error_logged_monotonic >= 5.0:
                self._status_progress_error_logged_monotonic = now
                self.record_runtime_event(
                    "dev-loop.status.progress-read-failed",
                    {"path": str(progress_path),
                     "error": str(read_error.get("error") or ""),
                     "error_type": str(read_error.get("error_type") or ""),
                     "attempts": read_error.get("attempts"),
                     "action": "defaulted",
                     "using_cached": bool(self._status_progress_cache)},
                    "status-only build progress JSON unreadable; using last known/default telemetry")
            game_progress = dict(self._status_progress_cache) if self._status_progress_cache else {}
        else:
            if isinstance(game_progress, dict):
                self._status_progress_cache = dict(game_progress)
            else:
                game_progress = {}
            if self.last_status_read_error:
                self.last_status_read_error = ""
            if self._status_progress_error:
                self._status_progress_error = ""
        if not isinstance(game_progress, dict):
            game_progress = {}
        game_jobs = game_progress.get("jobs")
        game_resource = (game_progress.get("resource")
                        if isinstance(game_progress.get("resource"), dict) else {})
        game_cpu = game_resource.get("cpu_percent")
        game_ram = game_resource.get("available_ram_mb")
        game_policy = game_resource.get("mode") or "unknown"
        game_pressure = ("  host-saturated-aggressive-jobs"
                         if game_resource.get("over_limit") else "")
        try:
            game_cpu_text = f"{float(game_cpu):.0f}%" if game_cpu is not None else "-"
        except (TypeError, ValueError):
            game_cpu_text = "-"
        game_jobs_line = (
            f"[DEV STATUS] BUILD JOBS: {game_jobs or '-'} jobs  "
            f"cpu={game_cpu_text}  "
            f"ram_mb={game_ram if game_ram is not None else '-'}  "
            f"policy={game_policy}{game_pressure}")
        game_info = snapshot.get("game_build") if isinstance(
            snapshot.get("game_build"), dict) else {}
        request_details = game_info.get("request_details") if isinstance(
            game_info.get("request_details"), dict) else {}
        chosen_request = {}
        for record in reversed(list(request_details.values())):
            if isinstance(record, dict) and str(
                    record.get("status") or "") in ("building", "queued"):
                chosen_request = record
                break
        if not chosen_request and request_details:
            last_record = list(request_details.values())[-1]
            if isinstance(last_record, dict):
                chosen_request = last_record
        attempt_id = str(game_info.get("attempt_id") or
                         chosen_request.get("build_attempt_id") or "")
        game_request_status_line = (
            "[DEV STATUS] GAME BUILD REQUEST: request="
            f"{chosen_request.get('request_id') or '-'} attempt={attempt_id or '-'} "
            f"status={chosen_request.get('status') or '-'} "
            f"result={chosen_request.get('wait_reason') or chosen_request.get('status') or '-'}")
        if snapshot.get("durable_storage_unavailable"):
            lines_storage = (
                "[DEV STATUS] STORAGE: unavailable "
                f"failures={snapshot.get('state_write_failures')} "
                f"error={str(snapshot.get('state_write_last_error') or '')[:160]} "
                "x new build admission blocked")
        else:
            lines_storage = ""
        lines = [
            f"[DEV STATUS] MODE: {snapshot.get('launch_mode')} ({self.launch_mode.get('name', 'unnamed')})",
            f"[DEV STATUS] BUILD POLICY: {snapshot.get('build_trigger_mode', 'batch')}  "
            f"pending={snapshot.get('batch_pending')} targets={snapshot.get('batch_targets') or '-'} "
            f"files={len(snapshot.get('batch_changed_paths') or [])} "
            f"active={(snapshot.get('active_batch') or {}).get('request_id') or '-'}",
            f"[DEV STATUS] BUILD: phase={snapshot.get('build_status')} detail={snapshot.get('active_build_phase') or snapshot.get('active_build_detail') or '-'} active-source={snapshot.get('active_build_generation') or '-'} latest-id={snapshot.get('latest_successful_build_id') or '-'} stale={snapshot.get('latest_build_stale')} elapsed={self._duration_text(snapshot.get('active_build_elapsed_seconds'))}",
            f"[DEV STATUS] BUILD DETAIL: {snapshot.get('active_build_detail') or snapshot.get('last_build_result') or '-'}",
            f"[DEV STATUS] GAME BUILD: phase={(snapshot.get('game_build') or {}).get('status') or '-'} detail={(snapshot.get('game_build') or {}).get('detail') or '-'} generation={(snapshot.get('game_build') or {}).get('generation') or '-'}",
            game_request_status_line,
            game_jobs_line,
            f"[DEV STATUS] RUNTIME BUILD: {snapshot.get('running_build_id') or snapshot.get('running_build') or '-'} match={snapshot.get('builds_match')}",
            f"[DEV STATUS] RUN: {'RUNNING' if running else 'NOT RUNNING'} uptime={self._duration_text(snapshot.get('run_uptime_seconds'))} visibility={snapshot.get('launch_visibility')}",
            f"[DEV STATUS] PIDS: server={snapshot.get('server_pid') or '-'} client={client_pids or '-'}",
            f"[DEV STATUS] ROOM CODE: {snapshot.get('room_code') or 'waiting for coordinator'}",
            f"[DEV STATUS] MANIFEST: {snapshot.get('manifest_path') or '-'}",
        ]
        for inst in snapshot.get("instances", []):
            snapshot_age = inst.get("snapshot_age_ms")
            age_text = f"{snapshot_age / 1000.0:.1f}s" if snapshot_age is not None else "-"
            journal = str(inst.get("journal_path") or "-")
            lines.append(
                f"[DEV STATUS] {inst.get('instance_id')} {inst.get('role')} "
                f"{inst.get('state')} pid={inst.get('pid') or '-'} "
                f"snap={age_text} journal={journal}")
        if lines_storage:
            lines.insert(5, lines_storage)
        lines.append(
            "[DEV STATUS] CONTROLS: [1] launch latest  [2] mode  [V] visible/headless  [A] auto-start  [Q] quit")
        return lines

    def _render_status(self, snapshot: dict | None = None) -> None:
        global _status_rendering
        if self.status_visible and _rainbow_enabled():
            sys.stdout.write(f"\x1b[{self.status_line_count}A\x1b[0J")
        lines = self._status_lines(snapshot or self.state())
        _status_rendering = True
        try:
            for line in lines:
                dev_print(line)
        finally:
            _status_rendering = False
        self.status_line_count = len(lines)
        self.status_visible = True
        sys.stdout.flush()

    def _invalidate_status(self) -> None:
        if not self.status_visible:
            return
        if _rainbow_enabled():
            sys.stdout.write(f"\x1b[{self.status_line_count}A\x1b[0J")
            sys.stdout.flush()
        self.status_visible = False
        self.status_line_count = 0

    def refresh_status_animation(self) -> None:
        if self.status_visible and _rainbow_enabled():
            self._render_status()

    def _load_recent_build_request_details(self) -> None:
        try:
            rows = _coord_recent_build_requests(16)
        except Exception:
            return
        for brain in reversed(rows):
            if not isinstance(brain, dict):
                continue
            meta = {"request_id": str(brain.get("request_id") or ""),
                    "agent": str(brain.get("agent") or ""),
                    "kind": str(brain.get("kind") or "integration"),
                    "issue_id": str(brain.get("issue_id") or ""),
                    "requested_by": str(brain.get("agent") or "")}
            self._remember_request_detail(
                meta, str(brain.get("status") or ""),
                wait_reason=str(brain.get("wait_reason") or ""),
                build_attempt_id=str(brain.get("build_attempt_id") or ""),
                generation=int(brain.get("generation") or 0))

    def _find_attempt_for_request(self, request_id: str) -> dict:
        """Find the newest attempt context/timing started for one request."""
        request_id = str(request_id or "").strip()
        if not request_id:
            return {}
        progress_path = ROOT / "build" / "game" / "progress.json"
        progress, _ = read_json_safe(progress_path, {})
        if isinstance(progress, dict):
            request_ids = progress.get("request_ids")
            if (isinstance(request_ids, list)
                    and request_id in [str(item) for item in request_ids]
                    and progress.get("build_attempt_id")):
                attempt_id = str(progress.get("build_attempt_id"))
                return {"build_attempt_id": attempt_id,
                        "request_ids": [str(item) for item in request_ids],
                        "timing_path": str(ROOT / ".dev" / "build-timings" /
                                           f"{attempt_id}.jsonl"),
                        "summary_path": str(ROOT / ".dev" / "build-timings" /
                                            f"{attempt_id}.json"),
                        "source": "progress"}
        timings_dir = ROOT / ".dev" / "build-timings"
        try:
            timing_files = sorted(
                timings_dir.glob("game-dll-*.jsonl"),
                key=lambda path: path.stat().st_mtime, reverse=True)[:100]
        except OSError:
            timing_files = []
        for path in timing_files:
            try:
                with path.open("r", encoding="utf-8", errors="replace") as handle:
                    first = handle.readline(65536)
                event = json.loads(first) if first.strip() else {}
            except (OSError, ValueError, json.JSONDecodeError):
                continue
            if (str(event.get("event") or "") == "build.started"
                    and request_id in [str(item) for item in
                                       (event.get("request_ids") or [])]):
                attempt_id = str(event.get("build_attempt_id") or
                                 path.name[:-len(".jsonl")])
                return {"build_attempt_id": attempt_id,
                        "request_ids": [str(item) for item in
                                        (event.get("request_ids") or [])],
                        "timing_path": str(path),
                        "summary_path": str(timings_dir / f"{attempt_id}.json"),
                        "revision": str(event.get("revision") or ""),
                        "source_generation": event.get("source_generation"),
                        "source": "timing"}
        try:
            context_files = sorted(
                timings_dir.glob("game-dll-*.context.json"),
                key=lambda path: path.stat().st_mtime, reverse=True)[:80]
        except OSError:
            context_files = []
        for path in context_files:
            context, _ = read_json_safe(path, {})
            if not isinstance(context, dict):
                continue
            request_ids = [str(item) for item in
                           (context.get("request_ids") or [])]
            if request_id not in request_ids:
                continue
            attempt_id = str(context.get("build_attempt_id") or "")
            if not attempt_id:
                continue
            return {"build_attempt_id": attempt_id,
                    "request_ids": request_ids,
                    "timing_path": str(timings_dir / f"{attempt_id}.jsonl"),
                    "summary_path": str(timings_dir / f"{attempt_id}.json"),
                    "revision": str(context.get("revision") or ""),
                    "source_generation": context.get("source_generation"),
                    "source": "context"}
        return {}

    def _attempt_terminal_result(self, attempt_id: str,
                                 info: dict) -> dict | None:
        """Return a durable terminal outcome for one exact attempt, if any."""
        attempt_id = str(attempt_id or "")
        if not attempt_id:
            return None
        current, _ = read_json_safe(ROOT / "build" / "game" / "current.json", {})
        current = current if isinstance(current, dict) else {}
        summary_path = Path(str((info or {}).get("summary_path") or
                                ROOT / ".dev" / "build-timings" /
                                f"{attempt_id}.json"))
        summary, _ = read_json_safe(summary_path, {})
        if isinstance(summary, dict) and str(
                summary.get("build_attempt_id") or attempt_id) == attempt_id:
            if summary.get("success") is True:
                return {"status": "published",
                        "generation": int(summary.get("generation") or
                                          current.get("generation") or 0),
                        "dll": str(summary.get("dll") or current.get("dll") or ""),
                        "dll_sha256": str(summary.get("code_hash") or
                                         summary.get("dll_sha256") or ""),
                        "no_op": bool(summary.get("no_op"))}
            if summary.get("success") is False:
                return {"status": "failed",
                        "error": str(summary.get("error") or
                                     summary.get("worker_error") or
                                     summary.get("failed_phase") or
                                     "build failed")}
        progress, _ = read_json_safe(
            ROOT / "build" / "game" / "progress.json", {})
        if isinstance(progress, dict) and str(
                progress.get("build_attempt_id") or "") == attempt_id:
            status = str(progress.get("status") or "").lower()
            if status in ("published", "no_op", "ok", "success"):
                return {"status": "published",
                        "generation": int(progress.get("generation") or
                                          current.get("generation") or 0),
                        "dll": str(current.get("dll") or progress.get("dll") or ""),
                        "dll_sha256": str(current.get("code_hash") or ""),
                        "no_op": status == "no_op" or bool(progress.get("no_op"))}
            if status in ("failed", "error"):
                return {"status": "failed",
                        "error": str(progress.get("error") or
                                     progress.get("failed_phase") or
                                     "build failed")}
        last_attempt, _ = read_json_safe(
            ROOT / "build" / "game" / "last-attempt.json", {})
        if (isinstance(last_attempt, dict)
                and str(last_attempt.get("build_attempt_id") or "") == attempt_id):
            status = str(last_attempt.get("status") or "").lower()
            if status == "ok":
                generation = int(last_attempt.get("generation") or
                                 current.get("generation") or 0)
                dll = str(last_attempt.get("dll") or
                          (current.get("dll") if int(
                              current.get("generation") or 0) == generation
                           else "") or "")
                return {"status": "published", "generation": generation,
                        "dll": dll,
                        "dll_sha256": str(last_attempt.get("code_hash") or
                                         current.get("code_hash") or ""),
                        "no_op": bool(last_attempt.get("no_op"))}
            if status == "failed":
                return {"status": "failed",
                        "error": str(last_attempt.get("error") or
                                     last_attempt.get("phase") or
                                     "build failed")}
        return None

    def _verify_recovered_worker(self, attempt_id: str,
                                 progress: dict) -> dict:
        """Verify PID, creation time, executable, command and attempt identity."""
        attempt_id = str(attempt_id or "")
        if not isinstance(progress, dict) or str(
                progress.get("build_attempt_id") or "") != attempt_id:
            return {"verified": False, "alive": False,
                    "reason": "progress_attempt_mismatch"}
        try:
            pid = int(progress.get("worker_pid") or 0)
        except (TypeError, ValueError):
            pid = 0
        if pid <= 0:
            return {"verified": False, "alive": False,
                    "reason": "worker_pid_missing"}
        try:
            from devscripts.process_identity import windows_process_inventory
            rows = windows_process_inventory(pids={pid})
        except Exception as error:  # noqa: BLE001 - ambiguous, preserve process
            return {"verified": False, "alive": None, "pid": pid,
                    "reason": f"process_inventory_unavailable:{type(error).__name__}"}
        row = next((item for item in rows
                    if int(item.get("pid") or 0) == pid), None)
        if row is None:
            return {"verified": False, "alive": False, "pid": pid,
                    "reason": "worker_process_not_found"}
        command = str(row.get("command_line") or "")
        normalized = command.replace("/", "\\").casefold()
        script = str((ROOT / "devscripts" / "game_build_worker.py")
                     .resolve()).replace("/", "\\").casefold()
        if (not command or script not in normalized
                or attempt_id.casefold() not in normalized):
            return {"verified": False, "alive": True, "pid": pid,
                    "reason": "worker_command_identity_mismatch"}
        recorded_started = str(
            progress.get("worker_process_started_utc") or "")
        actual_started = str(row.get("process_started_utc") or "")
        if (not recorded_started or not actual_started
                or recorded_started != actual_started):
            return {"verified": False, "alive": True, "pid": pid,
                    "reason": "worker_creation_time_mismatch"}
        expected_exe = str(progress.get("worker_executable") or "")
        actual_exe = str(row.get("executable") or "")
        if expected_exe and actual_exe:
            try:
                expected_path = os.path.normcase(str(Path(expected_exe).resolve()))
                actual_path = os.path.normcase(str(Path(actual_exe).resolve()))
            except OSError:
                expected_path = os.path.normcase(expected_exe)
                actual_path = os.path.normcase(actual_exe)
            if expected_path != actual_path:
                return {"verified": False, "alive": True, "pid": pid,
                        "reason": "worker_executable_mismatch"}
        heartbeat_age = _utc_age_seconds(
            progress.get("heartbeat_utc") or progress.get("updated_utc"))
        if heartbeat_age is None:
            try:
                heartbeat_age = max(0.0, time.time() - (
                    ROOT / "build" / "game" / "progress.json").stat().st_mtime)
            except OSError:
                heartbeat_age = None
        fresh = (heartbeat_age is not None
                 and heartbeat_age <= ORPHAN_PROGRESS_FRESH_SECONDS)
        return {"verified": True, "alive": True, "pid": pid,
                "fresh": fresh, "progress_age_s": heartbeat_age,
                "reason": "ok"}

    def _stop_verified_recovered_worker(self, attempt_id: str) -> tuple[bool, str]:
        attempt_id = str(attempt_id or "")
        progress, _ = read_json_safe(
            ROOT / "build" / "game" / "progress.json", {})
        verification = self._verify_recovered_worker(attempt_id, progress)
        if not verification.get("verified") or not verification.get("alive"):
            return False, str(verification.get("reason") or "not verified")
        pid = int(verification.get("pid") or 0)
        if os.name != "nt" or pid <= 0:
            return False, "verified process termination unavailable"
        try:
            result = subprocess.run(
                ["taskkill", "/F", "/T", "/PID", str(pid)],
                capture_output=True, text=True, timeout=5.0,
                creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
        except (OSError, subprocess.SubprocessError) as error:
            return False, str(error)
        return result.returncode == 0, (result.stderr or result.stdout or "").strip()[:240]

    def _finalize_recovered_attempt(self, attempt_id: str, info: dict,
                                    outcome: dict,
                                    extra_request_ids: list[str] | tuple = ()) -> list[str]:
        attempt_id = str(attempt_id or "")
        info = dict(info or {})
        request_ids = list(dict.fromkeys(
            [str(item) for item in (info.get("request_ids") or []) if item] +
            [str(item) for item in extra_request_ids if item]))
        updated = []
        result = {"success": outcome.get("status") == "published",
                  "generation": int(outcome.get("generation") or 0),
                  "dll": str(outcome.get("dll") or ""),
                  "code_hash": str(outcome.get("dll_sha256") or ""),
                  "build_attempt_id": attempt_id,
                  "revision": str(info.get("revision") or ""),
                  "snapshot_revision": str(info.get("revision") or ""),
                  "no_op": bool(outcome.get("no_op"))}
        for request_id in request_ids:
            brain = _coord_build_request(request_id)
            if not brain:
                continue
            status = str(brain.get("status") or "")
            if status not in ("approved", "queued", "building"):
                continue
            meta = {"request_id": request_id,
                    "agent": str(brain.get("agent") or ""),
                    "cohort": str(brain.get("cohort") or ""),
                    "issue_id": str(brain.get("issue_id") or ""),
                    "kind": str(brain.get("kind") or "integration"),
                    "base_generation": int(brain.get("base_generation") or 0)}
            if outcome.get("status") == "published":
                _publish_agent_pointers(result, meta)
                self._coord_update_request(
                    meta, "published",
                    generation=int(outcome.get("generation") or 0),
                    dll_path=str(outcome.get("dll") or ""),
                    dll_sha256=str(outcome.get("dll_sha256") or ""),
                    build_attempt_id=attempt_id, wait_reason="")
            else:
                self._coord_update_request(
                    meta, "failed",
                    wait_reason=str(outcome.get("error") or
                                    "orphaned build failed"),
                    build_attempt_id=attempt_id)
            updated.append(request_id)
        self.record_runtime_event(
            "dev-loop.build.orphan-recovered",
            {"build_attempt_id": attempt_id,
             "status": str(outcome.get("status") or ""),
             "request_ids": request_ids,
             "generation": int(outcome.get("generation") or 0),
             "error": str(outcome.get("error") or ""),
             "source": str(info.get("source") or "recovery")},
            f"recovered orphaned build attempt {attempt_id}: {outcome.get('status')}")
        return updated

    def _update_recovered_request_wait(self, attempt_id: str,
                                       info: dict, wait_reason: str,
                                       extra_request_ids: list[str] | tuple = ()) -> None:
        request_ids = list(dict.fromkeys(
            [str(item) for item in (info.get("request_ids") or []) if item] +
            [str(item) for item in extra_request_ids if item]))
        for request_id in request_ids:
            brain = _coord_build_request(request_id)
            if not brain or str(brain.get("status") or "") != "building":
                continue
            if str(brain.get("wait_reason") or "") == wait_reason:
                continue
            meta = {"request_id": request_id,
                    "agent": str(brain.get("agent") or ""),
                    "cohort": str(brain.get("cohort") or ""),
                    "issue_id": str(brain.get("issue_id") or ""),
                    "kind": str(brain.get("kind") or "integration"),
                    "base_generation": int(brain.get("base_generation") or 0)}
            self._coord_update_request(
                meta, "building", wait_reason=wait_reason,
                build_attempt_id=attempt_id)

    def _reconcile_building_requests(self) -> None:
        """Adopt or finalize durable building requests after a daemon restart."""
        try:
            building_requests = _coord_build_requests_by_status(
                "building", strict=True)
        except Exception as error:
            now = time.monotonic()
            if now >= getattr(self, "_next_build_queue_error", 0.0):
                self._next_build_queue_error = now + 30.0
                self.record_runtime_event(
                    "dev-loop.build.queue-read-failed",
                    {"error": str(error), "status": "building"},
                    "durable build queue could not be read")
            return
        with self.lock:
            active_ids = set(self.active_game_build_request_ids)
            pending_ids = set(self.pending_game_build_request_ids)
            active_attempt = str(
                getattr(self, "game_build_active_attempt_id", "") or "")
            adopted_requests = {
                rid for record in getattr(
                    self, "adopted_game_build_attempts", {}).values()
                for rid in (record.get("request_ids") or [])}
        for brain in building_requests:
            request_id = str(brain.get("request_id") or "")
            if not request_id or request_id in active_ids or request_id in pending_ids:
                continue
            if request_id in adopted_requests:
                continue
            attempt_id = str(brain.get("build_attempt_id") or "")
            if attempt_id and attempt_id == active_attempt and self.game_build_worker is not None:
                continue
            info = self._find_attempt_for_request(request_id)
            if not attempt_id:
                attempt_id = str(info.get("build_attempt_id") or "")
            if info and attempt_id:
                info["build_attempt_id"] = attempt_id
            if not info:
                info = {"build_attempt_id": attempt_id,
                        "request_ids": [request_id], "source": "request"}
            if request_id not in (info.get("request_ids") or []):
                info["request_ids"] = [*(info.get("request_ids") or []), request_id]
            if not attempt_id:
                self._finalize_recovered_attempt(
                    "", info,
                    {"status": "failed",
                     "error": "orphaned building request has no attempt identity"},
                    [request_id])
                continue
            if attempt_id in getattr(self, "adopted_game_build_attempts", {}):
                continue
            terminal = self._attempt_terminal_result(attempt_id, info)
            if terminal:
                self._finalize_recovered_attempt(
                    attempt_id, info, terminal, [request_id])
                continue
            progress, _ = read_json_safe(
                ROOT / "build" / "game" / "progress.json", {})
            verification = self._verify_recovered_worker(attempt_id, progress)
            alive = verification.get("alive")
            if alive is False:
                terminal = self._attempt_terminal_result(attempt_id, info)
                if terminal:
                    self._finalize_recovered_attempt(
                        attempt_id, info, terminal, [request_id])
                else:
                    self._finalize_recovered_attempt(
                        attempt_id, info,
                        {"status": "failed",
                         "error": "orphaned build worker exited without "
                                  f"terminal result: {verification.get('reason')}"},
                        [request_id])
                continue
            if verification.get("verified") and alive:
                fresh = bool(verification.get("fresh"))
                wait_reason = ("recovering_adopted_worker" if fresh
                               else "adopted_worker_progress_stale")
                record = {
                    "attempt_id": attempt_id,
                    "attempt_info": info,
                    "request_ids": list(dict.fromkeys(
                        [*(info.get("request_ids") or []), request_id])),
                    "pid": int(verification.get("pid") or 0),
                    "status": "adopted" if fresh else "adopted_stale",
                    "wait_reason": wait_reason,
                    "progress_age_s": verification.get("progress_age_s"),
                    "adopted_utc": utc_now(),
                }
                if not isinstance(getattr(self, "adopted_game_build_attempts", None), dict):
                    self.adopted_game_build_attempts = {}
                self.adopted_game_build_attempts[attempt_id] = record
                self._update_recovered_request_wait(
                    attempt_id, info, wait_reason, [request_id])
                self.record_runtime_event(
                    "dev-loop.build.orphan-adopted",
                    {"build_attempt_id": attempt_id,
                     "request_ids": record["request_ids"],
                     "pid": record["pid"],
                     "fresh": fresh,
                     "progress_age_s": verification.get("progress_age_s")},
                    "verified orphaned build worker adopted for monitoring")
                continue
            reason = str(verification.get("reason") or "identity_unknown")
            status = ("identity_unverified" if alive is True
                      else "identity_unavailable")
            wait_reason = f"orphan_worker_{status}:{reason}"[:160]
            record = {
                "attempt_id": attempt_id,
                "attempt_info": info,
                "request_ids": list(dict.fromkeys(
                    [*(info.get("request_ids") or []), request_id])),
                "pid": int(verification.get("pid") or 0),
                "status": status,
                "wait_reason": wait_reason,
                "reason": reason,
                "adopted_utc": utc_now(),
            }
            if not isinstance(getattr(self, "adopted_game_build_attempts", None), dict):
                self.adopted_game_build_attempts = {}
            self.adopted_game_build_attempts[attempt_id] = record
            self._update_recovered_request_wait(
                attempt_id, info, wait_reason, [request_id])
            self.record_runtime_event(
                "dev-loop.build.orphan-identity-unverified",
                {"build_attempt_id": attempt_id,
                 "request_ids": record["request_ids"],
                 "pid": record.get("pid"),
                 "reason": reason,
                 "status": status},
                "orphaned build attempt preserved; identity not verified")

    def poll_adopted_game_attempts(self) -> None:
        attempts = getattr(self, "adopted_game_build_attempts", None)
        if not attempts:
            return
        for attempt_id, record in list(attempts.items()):
            info = dict(record.get("attempt_info") or {})
            request_ids = list(record.get("request_ids") or [])
            if not info:
                info = self._find_attempt_for_request(
                    request_ids[0] if request_ids else "")
                record["attempt_info"] = info
            terminal = self._attempt_terminal_result(attempt_id, info)
            progress, _ = read_json_safe(
                ROOT / "build" / "game" / "progress.json", {})
            verification = self._verify_recovered_worker(attempt_id, progress)
            if terminal:
                self._finalize_recovered_attempt(
                    attempt_id, info, terminal, request_ids)
                attempts.pop(attempt_id, None)
                continue
            if verification.get("alive") is False:
                terminal = self._attempt_terminal_result(attempt_id, info)
                if terminal:
                    self._finalize_recovered_attempt(
                        attempt_id, info, terminal, request_ids)
                else:
                    self._finalize_recovered_attempt(
                        attempt_id, info,
                        {"status": "failed",
                         "error": "orphaned build worker exited without "
                                  f"terminal result: {verification.get('reason')}"},
                        request_ids)
                attempts.pop(attempt_id, None)
                continue
            if verification.get("verified") and verification.get("alive"):
                fresh = bool(verification.get("fresh"))
                age = verification.get("progress_age_s")
                record["pid"] = int(verification.get("pid") or record.get("pid") or 0)
                record["progress_age_s"] = age
                if fresh:
                    desired = "recovering_adopted_worker"
                    record["status"] = "adopted"
                else:
                    desired = "adopted_worker_progress_stale"
                    record["status"] = "adopted_stale"
                    if (isinstance(age, (int, float))
                            and age >= ORPHAN_PROGRESS_STALE_SECONDS
                            and not record.get("stop_attempted")):
                        record["stop_attempted"] = True
                        stopped, detail = self._stop_verified_recovered_worker(
                            attempt_id)
                        record["stop_result"] = detail
                        desired = "stopping_stale_orphan_worker"
                        self.record_runtime_event(
                            "dev-loop.build.orphan-stop",
                            {"build_attempt_id": attempt_id,
                             "request_ids": request_ids,
                             "pid": record.get("pid"),
                             "stopped": stopped,
                             "detail": detail,
                             "progress_age_s": age},
                            "stale verified orphan build worker termination result")
                if record.get("wait_reason") != desired:
                    record["wait_reason"] = desired
                    self._update_recovered_request_wait(
                        attempt_id, info, desired, request_ids)
                continue
            if verification.get("alive") is True:
                desired = (f"orphan_worker_identity_unverified:"
                           f"{verification.get('reason') or 'unknown'}")[:160]
                record["status"] = "identity_unverified"
                record["reason"] = str(verification.get("reason") or "")
            else:
                desired = (f"orphan_worker_identity_unavailable:"
                           f"{verification.get('reason') or 'unknown'}")[:160]
                record["status"] = "identity_unavailable"
                record["reason"] = str(verification.get("reason") or "")
            if record.get("wait_reason") != desired:
                record["wait_reason"] = desired
                self._update_recovered_request_wait(
                    attempt_id, info, desired, request_ids)

    def reconcile_queued_builds(self) -> None:
        """Recover durable submissions without duplicating active workers."""
        self._reconcile_building_requests()
        # The coordination brain is the durable queue if the daemon restarts.
        published_current, _ = read_json_safe(
            ROOT / "build" / "game" / "current.json", {})
        if not isinstance(published_current, dict):
            published_current = {}
        published_revision = str(published_current.get("revision") or "")
        published_generation = int(published_current.get("generation") or 0)
        with self.lock:
            in_flight = set(self.pending_game_build_request_ids) | set(
                self.active_game_build_request_ids)
            pending_revision = str(self.game_build_pending_revision or "")
            active_revision = str(self.game_build_active_revision or "")
            adopted = dict(getattr(self, "adopted_game_build_attempts", {}) or {})
            active_request_ids = list(self.active_game_build_request_ids)
            pending_request_ids = list(self.pending_game_build_request_ids)
        try:
            queued_requests = _coord_build_requests_by_status("queued", strict=True)
        except Exception as error:
            now = time.monotonic()
            if now >= getattr(self, "_next_build_queue_error", 0.0):
                self._next_build_queue_error = now + 30.0
                self.record_runtime_event(
                    "dev-loop.build.queue-read-failed",
                    {"error": str(error)},
                    "durable build queue could not be read")
            return
        for brain in queued_requests:
            request_id = str(brain.get("request_id") or "")
            if not request_id or request_id in in_flight:
                continue
            try:
                paths = json.loads(brain.get("paths") or "[]")
            except (TypeError, json.JSONDecodeError):
                paths = []
            try:
                overlay_paths = json.loads(brain.get("overlay_paths") or "[]")
            except (TypeError, json.JSONDecodeError):
                overlay_paths = []
            kind = str(brain.get("kind") or "integration")
            snapshot_fingerprint = str(
                brain.get("snapshot_fingerprint") or "").strip()
            metadata = {"request_id": request_id,
                        "agent": str(brain.get("agent") or ""),
                        "cohort": str(brain.get("cohort") or ""),
                        "issue_id": str(brain.get("issue_id") or ""),
                        "kind": kind,
                        "base_generation": int(brain.get("base_generation") or 0),
                        "overlay_paths": overlay_paths,
                        "paths": paths,
                        "snapshot_fingerprint": snapshot_fingerprint}
            if (snapshot_fingerprint and kind != "preview"
                    and snapshot_fingerprint == published_revision
                    and published_generation > 0):
                attempt_id = str(published_current.get("build_attempt_id") or "")
                self._coord_update_request(
                    metadata, "published", generation=published_generation,
                    dll_path=str(published_current.get("dll") or ""),
                    dll_sha256=str(published_current.get("code_hash") or ""),
                    build_attempt_id=attempt_id, wait_reason="")
                self.record_runtime_event(
                    "dev-loop.build.duplicate-rejected",
                    {"request_id": request_id,
                     "existing_generation": published_generation,
                     "snapshot_fingerprint": snapshot_fingerprint,
                     "reason": "snapshot_already_published",
                     "rehydration": True},
                    "startup skipped already-published queued snapshot")
                continue
            revision = snapshot_fingerprint or str(self.generation)
            if adopted:
                first_attempt = next(iter(adopted))
                desired = f"waiting_for_recovered_attempt:{first_attempt}"[:160]
                if str(brain.get("wait_reason") or "") != desired:
                    self._coord_update_request(
                        metadata, "queued", wait_reason=desired)
                continue
            # Keep distinct revisions in the durable queue until the slot is
            # available. queue_game_dll_request otherwise supersedes pending work.
            if (pending_revision and pending_revision != revision or
                    active_revision and active_revision != revision):
                blocker = ((pending_request_ids or active_request_ids or
                            [str(pending_revision or active_revision)])[-1])
                desired = f"queued_behind:{blocker}"[:160]
                if str(brain.get("wait_reason") or "") != desired:
                    self._coord_update_request(
                        metadata, "queued", wait_reason=desired)
                continue
            if self.queue_game_dll_request(
                    request_id, metadata, force=True,
                    revision=snapshot_fingerprint or None):
                self._remember_request_detail(
                    metadata, "queued", wait_reason="awaiting_root_dispatch")
                pending_revision = str(self.game_build_pending_revision or "")
                active_revision = str(self.game_build_active_revision or "")
                in_flight.add(request_id)
                pending_request_ids.append(request_id)
                self.record_runtime_event(
                    "dev-loop.build.dispatched",
                    {"request_id": request_id,
                     "snapshot_fingerprint": snapshot_fingerprint},
                    "durable queued build dispatched to root worker")

    def run(self) -> None:
        global _status_clear_hook
        _status_clear_hook = self._invalidate_status
        watcher = threading.Thread(target=self.watch, daemon=True)
        watcher.start()
        self.start_control_server()
        self._load_recent_build_request_details()
        self.reconcile_queued_builds()
        self.save_state("starting" if self.build_pending else "idle")
        print(f"[DEV] profile={self.profile.get('name', 'unnamed')}")
        print(f"[DEV] launch mode={self.launch_mode_id} ({self.launch_mode.get('name', 'unnamed')})")
        print(f"[DEV] root={ROOT}")
        print(f"[DEV] control=127.0.0.1:{self.control_port}")
        print(f"[DEV] status={STATE_PATH}")
        print(
            f"[DEV] build trigger={self.build_trigger_mode}; "
            "Mode 3 saves wait for an explicit batch-build seal"
            if self.build_trigger_mode == "batch" else
            "[DEV] build trigger=auto; saved changes queue incremental builds"
        )

        try:
            while not self.stop_event.is_set():
                self.loop_heartbeat_monotonic = time.monotonic()
                self.loop_heartbeat_utc = utc_now()
                self.process_control_requests()
                if time.monotonic() >= getattr(self, "_next_build_reconcile", 0.0):
                    self._next_build_reconcile = time.monotonic() + 2.0
                    self.reconcile_queued_builds()
                self.drain_build_completions()
                self.drain_game_build_completions()
                self.poll_adopted_game_attempts()
                self.drain_post_build_verification()
                self.maintain_process()
                self.start_game_build_worker()
                self.check_wait_budget()
                if self.build_pending and self.active_build_generation is None:
                    self.change_event.clear()
                    time.sleep(DEBOUNCE_SECONDS)
                    self.start_build_worker()
                    continue
                if self.change_event.wait(0.20):
                    self.change_event.clear()
                if time.monotonic() - self.last_state_save_monotonic >= 1.0:
                    self.last_state_save_monotonic = time.monotonic()
                    self.save_state(self.last_status_value)
                self.print_status(snapshot=self.last_state_snapshot)
                self.refresh_status_animation()
        except BaseException as error:
            self.termination_reason = f"unhandled_exception:{type(error).__name__}"
            try:
                report = self.publish_daemon_exit_report(error, traceback.format_exc())
                print(f"[DEV] unhandled daemon exception; exit report={report.get('report_path')}",
                      file=sys.stderr)
            except Exception:
                traceback.print_exc()
            raise
        finally:
            if not self.termination_reason:
                self.termination_reason = "daemon_shutdown"
            self.stop_event.set()
            self.shutting_down = True
            if self.build_worker is not None and self.build_worker.is_alive():
                print("[DEV] waiting for the active build to finish before daemon shutdown")
                self.build_worker.join()
            self.drain_build_completions()
            if (self.game_build_worker is not None
                    and self.game_build_worker.is_alive()):
                print("[DEV] waiting for the active game DLL build to finish "
                      "before daemon shutdown")
                self.game_build_worker.join()
            self.drain_game_build_completions()
            # Only daemon-owned clients are terminated. The external server is
            # never killed here; it keeps its own console/lifetime.
            if not self.preserve_clients_on_shutdown:
                self.stop_processes(reason=self.termination_reason)
            try:
                self.job_manager.stop_all(reason=self.termination_reason)
            except Exception as error:
                print(f"[DEV JOB] shutdown cleanup failed: {error}", file=sys.stderr)
            _status_clear_hook = None
            if not self.preserve_clients_on_shutdown:
                self.cleanup_room_file(clear_code=False)
            self.stop_control_server()
            if self.server_health():
                print(f"[DEV SERVER] shutdown requested; server left running "
                      f"pid={self.server_pid} room={self.room_code}")
            self.save_state("stopped")
            print("[DEV] stopped; client closed; persistent server left running")


def read_current_run() -> dict | None:
    try:
        value = read_json(STATE_PATH)
    except (OSError, json.JSONDecodeError):
        return None
    return value if isinstance(value, dict) else None


def write_stop_intent(reason: str) -> None:
    """Record that the dev-loop daemon was stopped on purpose."""
    try:
        DEV_ROOT.mkdir(parents=True, exist_ok=True)
        STOP_INTENT_PATH.write_text(json.dumps({
            "reason": reason,
            "requested_at": utc_now(),
            "pid": os.getpid(),
        }), encoding="utf-8")
    except OSError:
        pass


def clear_stop_intent() -> None:
    try:
        STOP_INTENT_PATH.unlink()
    except OSError:
        pass


def read_stop_intent() -> dict | None:
    try:
        value = json.loads(STOP_INTENT_PATH.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError):
        return None
    return value if isinstance(value, dict) else None


_SCENARIO_ASSERTION_TYPES = {
    "event_present", "event_absent", "event_field_equals",
    "event_count_at_least", "event_count_at_most",
    "event_field_count_at_least", "event_field_count_at_most",
    "spawn_in_bounds", "map_ids_agree",
    # Explicit numeric modes. Do not use the legacy ambiguous
    # event_field_at_least/event_field_at_most in rocket_* scenarios.
    "event_field_any_at_least", "event_field_any_at_most",
    "event_field_any_between",
    "event_field_all_at_least", "event_field_all_at_most",
    "event_field_all_between",
    "event_field_last_at_least", "event_field_last_at_most",
    "event_field_last_between",
    "event_sequence", "event_fields_equal", "event_causal_link",
    "event_field_approx_equals", "event_field_distinct_at_least",
    # Kept for non-RL scenarios until they are migrated.
    "event_field_at_least", "event_field_at_most",
}

_SCENARIO_SOURCE_EVENTS: set[str] | None = None


def _scenario_source_events() -> set[str]:
    """Event names that appear as literals in game source.

    This catches a scenario that asserts an event nobody emits (for example
    vehicle.rest.tilted). It is deliberately limited to rocket_* scenarios so
    legacy/playback scenarios with generated names are not blocked. The cache
    keeps --scenario-explain and repeated scenario starts cheap.
    """
    global _SCENARIO_SOURCE_EVENTS
    if _SCENARIO_SOURCE_EVENTS is not None:
        return _SCENARIO_SOURCE_EVENTS
    names: set[str] = set()
    suffixes = {".cpp", ".cc", ".c", ".h", ".hpp", ".inl"}
    pattern = re.compile(r'"([A-Za-z][A-Za-z0-9_]*(?:\.[A-Za-z0-9_]+)+)"')
    for root in (ROOT / "src", ROOT / "include"):
        if not root.is_dir():
            continue
        for path in root.rglob("*"):
            if path.suffix.lower() not in suffixes:
                continue
            try:
                text = path.read_text(encoding="utf-8", errors="replace")
            except OSError:
                continue
            names.update(match.group(1) for match in pattern.finditer(text))
    _SCENARIO_SOURCE_EVENTS = names
    return names


def _effective_visibility(launch: dict, scenario_id: str = "") -> tuple[str, str]:
    """Headless is the default. Visible is an explicit inspection opt-in."""
    value = str((launch or {}).get("visibility", "headless") or "headless").strip().lower()
    if value not in {"visible", "headless"}:
        raise ValueError(
            f"{scenario_id}: visibility must be visible or headless, got {value!r}")
    reason = str((launch or {}).get("visible_reason", "") or "").strip()
    return value, reason


def _scenario_validate(value: dict, path: Path) -> None:
    if not isinstance(value, dict) or not value.get("id"):
        raise ValueError("scenario must be an object with a non-empty id")
    scenario_id = str(value["id"])
    assertions = value.get("assertions")
    if not isinstance(assertions, list) or not assertions:
        raise ValueError(f"{scenario_id}: assertions must be a non-empty list")
    seen_assertion_ids: set[str] = set()
    for index, assertion in enumerate(assertions):
        if not isinstance(assertion, dict):
            raise ValueError(f"{scenario_id}: assertion {index} must be an object")
        a_type = str(assertion.get("type", ""))
        if a_type not in _SCENARIO_ASSERTION_TYPES:
            raise ValueError(
                f"{scenario_id}: assertion {index} has unknown type {a_type!r}")
        if scenario_id.startswith("rocket_") and a_type in (
                "event_field_at_least", "event_field_at_most"):
            raise ValueError(
                f"{scenario_id}: assertion {index} uses legacy ambiguous "
                f"{a_type!r}; use explicit any/all/last/between")
        event = assertion.get("event")
        if event and not isinstance(event, str):
            raise ValueError(f"{scenario_id}: assertion {index} event must be a string")
        if event and scenario_id.startswith("rocket_"):
            if event not in _scenario_source_events():
                raise ValueError(
                    f"{scenario_id}: assertion {index} names event {event!r} "
                    "that is not emitted by source")
        assertion_id = assertion.get("id")
        if assertion_id is not None and (not isinstance(assertion_id, str) or not assertion_id.strip()):
            raise ValueError(f"{scenario_id}: assertion {index} id must be a non-empty string")
        if assertion_id is not None:
            if assertion_id in seen_assertion_ids:
                raise ValueError(
                    f"{scenario_id}: assertion {index} duplicates assertion id "
                    f"{assertion_id!r}")
            seen_assertion_ids.add(assertion_id)
        if value.get("proof_grade") is True and assertion_id is None:
            raise ValueError(
                f"{scenario_id}: proof-grade assertion {index} requires an explicit id")
        if assertion.get("scope", "run") not in ("run", "experiment"):
            raise ValueError(f"{scenario_id}: assertion {index} scope must be run or experiment")
        if a_type == "event_sequence":
            clauses = assertion.get("events")
            if not isinstance(clauses, list) or not clauses or any(
                    not isinstance(clause, dict) or not clause.get("event") for clause in clauses):
                raise ValueError(f"{scenario_id}: assertion {index} events need named event entries")
        if a_type in ("event_fields_equal", "event_causal_link"):
            sides = ("left", "right") if a_type == "event_fields_equal" else ("child", "parent")
            for side in sides:
                selector = assertion.get(side)
                if not isinstance(selector, dict) or not selector.get("event") or not selector.get("field"):
                    raise ValueError(f"{scenario_id}: assertion {index} {side} needs event and field")
            tolerance = assertion.get("tolerance")
            if tolerance is not None and (
                    not isinstance(tolerance, (int, float)) or isinstance(tolerance, bool)
                    or not math.isfinite(float(tolerance)) or tolerance < 0):
                raise ValueError(
                    f"{scenario_id}: assertion {index} tolerance must be a finite "
                    "non-negative number")
        if a_type == "event_field_approx_equals":
            tolerance = assertion.get("tolerance")
            if (not isinstance(tolerance, (int, float)) or isinstance(tolerance, bool)
                    or tolerance < 0):
                raise ValueError(f"{scenario_id}: assertion {index} needs non-negative tolerance")
    launch = value.get("launch") if isinstance(value.get("launch"), dict) else {}
    _effective_visibility(launch, scenario_id)
    launch_map = str(launch.get("map", "") or "")
    if scenario_id.startswith("rocket_") and launch_map and launch_map != "rl_arena":
        raise ValueError(
            f"{scenario_id}: Rocket League scenarios must use rl_arena, not {launch_map}")
    for section in ("setup", "steps"):
        steps = value.get(section, [])
        if not isinstance(steps, list):
            raise ValueError(f"{scenario_id}: {section} must be a list")
        for index, step in enumerate(steps):
            if not isinstance(step, dict):
                raise ValueError(f"{scenario_id}: {section}[{index}] must be an object")
            event = step.get("wait_for_event")
            if event and not isinstance(event, str):
                raise ValueError(
                    f"{scenario_id}: {section}[{index}] wait_for_event must be a string")
            if event and scenario_id.startswith("rocket_"):
                if event not in _scenario_source_events():
                    raise ValueError(
                        f"{scenario_id}: {section}[{index}] waits for event "
                        f"{event!r} that is not emitted by source")


def _scenario_load(path_text: str) -> dict:
    path = Path(path_text).expanduser()
    if not path.is_absolute():
        path = ROOT / path
    path = resolve_within(ROOT, path, label="scenario file", must_exist=True)
    text = path.read_text(encoding="utf-8")
    if "```json" in text:
        text = text.split("```json", 1)[1].split("```", 1)[0]
    value = json.loads(text.strip())
    _scenario_validate(value, path)
    return value


def _scenario_input_path(scenario: dict) -> str:
    value = scenario.get("playback")
    if isinstance(value, str) and value.strip():
        return value.strip()
    for step in scenario.get("setup", []) + scenario.get("steps", []):
        if not isinstance(step, dict):
            continue
        if step.get("type") == "input_playback" or step.get("playback"):
            path = step.get("path", step.get("playback", ""))
            if isinstance(path, str) and path.strip():
                return path.strip()
    return ""


def _read_input_header(path_text: str) -> dict:
    path = Path(path_text).expanduser()
    if not path.is_absolute():
        path = ROOT / path
    path = resolve_within(ROOT, path, label="scenario input", must_exist=True)
    try:
        with path.open("r", encoding="utf-8", errors="replace") as handle:
            for line in handle:
                line = line.strip()
                if not line:
                    continue
                value = json.loads(line)
                if isinstance(value, dict) and value.get("kind") == "header":
                    return value
                break
    except (OSError, json.JSONDecodeError):
        return {}
    return {}


def _map_basename(value: str) -> str:
    text = str(value or "").strip().replace("\\", "/")
    if not text:
        return ""
    name = text.rsplit("/", 1)[-1]
    if name.lower().endswith(".glb"):
        name = name[:-4]
    return name


def _server_weapon_set(current: dict):
    args = current.get("server_args")
    if not isinstance(args, list):
        return None
    value = None
    for index, arg in enumerate(args):
        text = str(arg)
        if text == "--weapon-set" and index + 1 < len(args):
            value = str(args[index + 1])
        elif text.startswith("--weapon-set="):
            value = text.split("=", 1)[1]
    return value


def _journal_segment_paths(events_path: str) -> list[Path]:
    if not events_path:
        return []
    active = Path(events_path)
    run_dir = active.parent
    segments: list[Path] = []
    try:
        segments = sorted(run_dir.glob("events-*.jsonl"),
                          key=lambda path: path.name)
    except OSError:
        segments = []
    if active.exists():
        segments.append(active)
    return segments


def _journal_record_key(record: dict) -> tuple:
    return (
        record.get("pid"),
        record.get("process"),
        record.get("event_id"),
        record.get("seq"),
        record.get("event"),
        record.get("request_id"),
    )


class _JournalCursor:
    """Incremental reader across sealed journal segments plus the active file."""

    def __init__(self, events_path: str, start_at_end: bool = False,
                 event_filter: set[str] | None = None,
                 first_only_events: set[str] | None = None):
        self.events_path = events_path
        self.offsets: dict[str, int] = {}
        self.seen: set[tuple] = set()
        self.event_filter = event_filter
        self.first_only_events = first_only_events or set()
        self.first_only_seen: set[str] = set()
        if start_at_end:
            for segment in _journal_segment_paths(events_path):
                try:
                    self.offsets[str(segment)] = segment.stat().st_size
                except OSError:
                    self.offsets[str(segment)] = 0
            # Mark existing records so a later seal/rename cannot replay them.
            for record in self._read_segments():
                self.seen.add(_journal_record_key(record))

    def _read_segments(self) -> list[dict]:
        records: list[dict] = []
        for segment in _journal_segment_paths(self.events_path):
            name = str(segment)
            try:
                size = segment.stat().st_size
            except OSError:
                continue
            offset = self.offsets.get(name, 0)
            if offset > size:
                offset = 0  # the active file was truncated after sealing
            try:
                with open(segment, "rb") as journal:
                    journal.seek(offset)
                    while True:
                        line = journal.readline()
                        if not line:
                            break
                        if not line.endswith(b"\n"):
                            break
                        offset = journal.tell()
                        text = line.decode("utf-8", errors="replace").strip()
                        if not text:
                            continue
                        try:
                            value = json.loads(text)
                        except json.JSONDecodeError:
                            continue
                        if isinstance(value, dict):
                            event_name = str(value.get("event", ""))
                            if (self.event_filter is not None and
                                    event_name not in self.event_filter and
                                    not event_name.startswith("scenario.")):
                                continue
                            if event_name in self.first_only_events:
                                if event_name in self.first_only_seen:
                                    continue
                                self.first_only_seen.add(event_name)
                            value["_journal_ref"] = {
                                "journal_path": str(segment.resolve()),
                                "byte_start": offset - len(line),
                                "byte_end": offset,
                                "event_id": value.get("event_id"),
                                "instance_id": value.get("instance_id"),
                                "role": value.get("process_role", value.get("role",
                                                                                value.get("process"))),
                                "event": value.get("event"),
                                "run_id": value.get("run_id"),
                                "tick": value.get("tick"),
                            }
                            records.append(value)
            except OSError:
                continue
            self.offsets[name] = offset
        return records

    def read(self) -> list[dict]:
        fresh: list[dict] = []
        for record in self._read_segments():
            key = _journal_record_key(record)
            if key in self.seen:
                continue
            self.seen.add(key)
            fresh.append(record)
        return fresh


def _journal_read_from(path: str, offset: int) -> tuple[list[dict], int]:
    """Compatibility shim: read all segments from a byte offset in the active file."""
    cursor = _JournalCursor(path)
    cursor.offsets[str(Path(path))] = offset
    return cursor.read(), offset


def _append_journal_event(events_path: str, event: str, fields: dict, reason: str,
                          request_id: str = "") -> None:
    """Append one runner-side record to the same journal the game writes.

    The dev-loop already owns journal appends for its own dev-loop.* records,
    so scenario.* lifecycle records belong here as well. Guard against an
    interleaved partial line by writing a single newline-terminated record.
    """
    if not events_path:
        return
    record = {
        "category": "GENERAL",
        "event": event,
        "event_id": f"SCENARIO_{uuid.uuid4().hex[:12]}",
        "fields": fields,
        "level": "IMPORTANT",
        "process": "dev-loop",
        "process_role": "scenario-runner",
        "request_id": request_id,
        "reason": reason,
        "wall_time": utc_now(),
    }
    try:
        with open(events_path, "a", encoding="utf-8", newline="\n") as journal:
            journal.write(json.dumps(record, separators=(",", ":")) + "\n")
    except OSError as error:
        print(f"[DEV SCENARIO] unable to append journal record: {error}", file=sys.stderr)


def _perf_gate_config(scenario: dict) -> dict | None:
    """Return the scene declaration for an opt-in perf-gate scenario."""
    config = scenario.get("perf_gate")
    if not isinstance(config, dict):
        return None
    scene = str(config.get("scene") or "").strip()
    if not scene:
        return None
    return dict(config, scene=scene)


def start_visible_sampler(run_dir: Path, client_pid: int,
                          interval: float = 1.0) -> subprocess.Popen | None:
    """Start the read-only visible-window sampler for one run (R-PERF-GATE-01)."""
    gate = ROOT / "devscripts" / "perf-goal-gate.py"
    if not gate.is_file() or not isinstance(client_pid, int) or client_pid <= 0:
        return None
    command = [sys.executable, str(gate), str(run_dir),
               "--watch-visible", "--interval", str(max(0.25, float(interval)))]
    creation_flags = getattr(subprocess, "CREATE_NO_WINDOW", 0) if os.name == "nt" else 0
    try:
        return subprocess.Popen(command, cwd=str(ROOT), stdout=subprocess.DEVNULL,
                                stderr=subprocess.DEVNULL,
                                creationflags=creation_flags)
    except OSError as error:
        print(f"[DEV PERF GATE] unable to start visible-window sampler: {error}",
              file=sys.stderr)
        return None


def stop_visible_sampler(process: subprocess.Popen | None) -> None:
    """Stop the sampler process; the observations already on disk stay."""
    if process is None or process.poll() is not None:
        return
    try:
        process.terminate()
        process.wait(timeout=10)
    except (OSError, subprocess.TimeoutExpired):
        try:
            process.kill()
        except OSError:
            pass


def run_perf_gate_hook(run_dir: Path, scene_id: str, events_path: str,
                       request_id: str, scenario_id: str) -> dict:
    """Evaluate, persist, attribute, and journal the opt-in acceptance gate."""
    gate = ROOT / "devscripts" / "perf-goal-gate.py"
    attribution_tool = ROOT / "devscripts" / "perf-attribution.py"
    report_path = run_dir / "perf-goal-gate.json"
    result: dict = {
        "scene": scene_id, "status": "INCONCLUSIVE", "exit_code": 2,
        "report_path": "", "attribution_path": "", "line": "",
        "reasons": [], "failures": [], "incomplete": [], "owner": None,
        "evidence_layers": {"server_rate": "exe", "client_frame": "exe+dll"},
    }
    try:
        completed = run_hidden(
            [sys.executable, str(gate), str(run_dir), "--scene", scene_id,
             "--write-report", "--json"],
            cwd=str(ROOT), capture_output=True, text=True, timeout=600)
        report = json.loads(completed.stdout)
        if not isinstance(report, dict) or report.get("status") not in {
                "PASS", "FAIL", "INCONCLUSIVE"}:
            raise ValueError("gate report has no verdict")
    except (OSError, ValueError, subprocess.TimeoutExpired) as error:
        result["incomplete"] = [f"gate did not evaluate the run: {error}"]
        result["reasons"] = ["read_error"]
    else:
        identity = report.get("identity") or {}
        result.update({
            "status": report["status"],
            "exit_code": completed.returncode,
            "reasons": report.get("reasons") or [],
            "failures": report.get("failures") or [],
            "incomplete": report.get("incomplete") or [],
            "identity": {key: identity.get(key) for key in (
                "run_id", "build_id", "exe_source_generation", "game_generation",
                "executable_sha256", "game_dll_sha256", "launch_mode", "map")},
            "measurements": {
                "window_seconds": (report.get("common_window") or {}).get("seconds"),
                "window_policy": (report.get("common_window") or {}).get("policy"),
                "min_hz": (report.get("server") or {}).get("min_hz"),
                "max_hz": (report.get("server") or {}).get("max_hz"),
                "max_tick_ms": (report.get("server") or {}).get("max_tick_ms"),
                "late_tick_count": (report.get("server") or {}).get("late_tick_count"),
                "dropped_steps": (report.get("server") or {}).get("dropped_steps"),
                "frames": (report.get("client") or {}).get("sample_count"),
                "max_frame_ms": (report.get("client") or {}).get("max_frame_ms"),
                "over_budget_frames": (report.get("client") or {}).get("over_budget_count"),
                "display_hz": report.get("display_hz"),
                "visible_240": report.get("visible_240"),
            },
        })
    if report_path.is_file():
        result["report_path"] = str(report_path)

    if attribution_tool.is_file():
        try:
            attributed = run_hidden(
                [sys.executable, str(attribution_tool), str(run_dir), "--json"],
                cwd=str(ROOT), capture_output=True, text=True, timeout=300)
            payload = json.loads(attributed.stdout)
            if isinstance(payload, dict):
                result["line"] = str(payload.get("line") or "")
                result["owner"] = payload.get("owner")
                attribution_path = run_dir / "perf-attribution.json"
                if attribution_path.is_file():
                    result["attribution_path"] = str(attribution_path)
        except (OSError, ValueError, subprocess.TimeoutExpired) as error:
            result["attribution_error"] = str(error)
    if not result["line"]:
        result["line"] = f"{result['status']} {scene_id}"

    status = result["status"].lower()
    shared_fields = {
        "scene": scene_id, "scenario_id": scenario_id,
        "report_path": result["report_path"],
        "attribution_path": result["attribution_path"],
        "reasons": result["reasons"], "owner": result["owner"],
    }
    _append_journal_event(events_path, f"perf.gate.{status}",
                          shared_fields | (result.get("measurements") or {}),
                          "post-run 60 Hz / 240 FPS acceptance gate", request_id)
    _append_journal_event(events_path, f"dev-loop.perf-gate.{status}",
                          shared_fields | {"exit_code": result["exit_code"],
                                           "line": result["line"]},
                          "post-run acceptance gate report", request_id)
    return result


def _control_send(port: int, token: str, payload: dict, timeout: float = 10.0) -> dict:
    with socket.create_connection(("127.0.0.1", int(port)), timeout=timeout) as connection:
        connection.sendall((json.dumps(payload) + "\n").encode("utf-8"))
        return receive_control_message(connection)


def _record_request_id(record: dict) -> str:
    # The game writes the agent request id as correlation_id and inside fields;
    # the runner writes it as a top-level request_id. Accept all three.
    for key in ("request_id", "correlation_id"):
        value = record.get(key)
        if value:
            return str(value)
    fields = record.get("fields")
    if isinstance(fields, dict) and fields.get("request_id"):
        return str(fields["request_id"])
    return ""


def _field_path(record: dict, dotted: str):
    parts = dotted.split(".")
    fields = record.get("fields") if isinstance(record.get("fields"), dict) else {}
    # Event payloads live under `fields`; journal metadata also has top-level
    # names such as reason/result/event. Prefer the payload when it owns the
    # requested first path segment so assertions read fields.reason rather than
    # the human journal-level reason string.
    if parts[0] in fields:
        value = fields
    elif parts[0] in record:
        value = record
    else:
        value = fields
    for part in parts:
        if isinstance(value, dict) and part in value:
            value = value[part]
        else:
            return None
    return value


def _record_matches_where(record: dict, where: dict) -> bool:
    for field, expected in (where or {}).items():
        if isinstance(expected, dict) and set(expected) == {"capture"}:
            continue
        if _field_path(record, field) != expected:
            return False
    return True


def _scenario_record_order(record: dict) -> tuple:
    ref = record.get("_journal_ref") or {}
    return str(ref.get("journal_path", "")), int(ref.get("byte_start", 0))


def _scenario_event_ref(record: dict) -> dict:
    ref = record.get("_journal_ref") or {}
    return {key: ref[key] for key in (
        "run_id", "instance_id", "role", "journal_path", "byte_start",
        "byte_end", "event_id", "event", "tick") if key in ref}


def _resolve_scenario_value(record: dict, field: str, expected, captures: dict) -> bool:
    if isinstance(expected, dict) and set(expected) == {"capture"}:
        name = expected["capture"]
        return name in captures and _field_path(record, field) == captures[name]
    return _field_path(record, field) == expected


def _after_scenario_boundary(record: dict, boundaries: dict) -> bool:
    ref = record.get("_journal_ref") or {}
    path = ref.get("journal_path")
    return path in boundaries and int(ref.get("byte_start", -1)) >= boundaries[path]


def _evaluate_assertions(assertions: list[dict], records: list[dict],
                         scenario_id: str, experiment_boundaries: dict | None = None
                         ) -> tuple[bool, list[dict]]:
    results = []
    passed_all = True
    for index, assertion in enumerate(assertions or []):
        a_type = str(assertion.get("type", ""))
        scope = str(assertion.get("scope", "run"))
        candidates = records
        if scope == "experiment":
            candidates = [record for record in records if _after_scenario_boundary(
                record, experiment_boundaries or {})]
        where = assertion.get("where") if isinstance(
            assertion.get("where"), dict) else {}
        ok = False
        expected = assertion
        actual = None
        if a_type == "event_present":
            name = str(assertion.get("event", ""))
            matches = [r for r in candidates if r.get("event") == name and
                       _record_matches_where(r, where)]
            ok = len(matches) > 0
            actual = {"count": len(matches)}
        elif a_type == "event_absent":
            name = str(assertion.get("event", ""))
            matches = [r for r in candidates if r.get("event") == name and
                       _record_matches_where(r, where)]
            ok = len(matches) == 0
            actual = {"count": len(matches)}
        elif a_type == "event_field_equals":
            name = str(assertion.get("event", ""))
            field = str(assertion.get("field", ""))
            want = assertion.get("equals")
            actual_found = False
            for record in candidates:
                if record.get("event") == name and _record_matches_where(
                        record, where):
                    value = _field_path(record, field)
                    if not actual_found:
                        actual = {"value": value}
                        actual_found = True
                    if value == want:
                        ok = True
                        actual = {"value": value}
                        break
        elif a_type == "spawn_in_bounds":
            bounds = None
            for record in candidates:
                if record.get("event") == "map.server-load-success":
                    bounds = record.get("fields", {})
            positions = [r for r in candidates if r.get("event") == "spawn.server-selected"]
            if bounds and positions:
                lo = bounds.get("bounds_min")
                hi = bounds.get("bounds_max")
                valid = 0
                for record in positions:
                    pos = _field_path(record, "position")
                    if (isinstance(pos, list) and isinstance(lo, list)
                            and isinstance(hi, list) and len(pos) == 3):
                        if all(lo[i] <= pos[i] <= hi[i] for i in range(3)):
                            valid += 1
                ok = valid == len(positions) and valid > 0
                actual = {"in_bounds": valid, "total": len(positions), "bounds": [lo, hi]}
        elif a_type == "map_ids_agree":
            server_map = client_required = client_loaded = None
            for record in candidates:
                event = record.get("event")
                if event == "map.server-load-success":
                    path = _field_path(record, "resolved_path") or _field_path(record, "requested_path")
                    if path:
                        server_map = str(path)
                elif event == "network.map-required":
                    value = _field_path(record, "required_map_id")
                    if value:
                        client_required = str(value)
                elif event == "map.load-success" and record.get("process") == "client":
                    path = _field_path(record, "resolved_path") or _field_path(record, "requested_path")
                    if path:
                        client_loaded = str(path)

            def _base(value: str) -> str:
                return value.replace("\\", "/").split("/")[-1].replace(".glb", "").lower()

            ok = bool(server_map and client_required and client_loaded) and (
                _base(server_map) == _base(client_required) == _base(client_loaded))
            actual = {"server_map": server_map, "client_required": client_required,
                      "client_loaded": client_loaded}
        elif a_type == "event_count_at_least":
            name = str(assertion.get("event", ""))
            minimum = int(assertion.get("minimum", 1))
            count = sum(1 for r in candidates if r.get("event") == name and
                        _record_matches_where(r, where))
            ok = count >= minimum
            actual = {"count": count, "minimum": minimum}
        elif a_type == "event_count_at_most":
            name = str(assertion.get("event", ""))
            maximum = int(assertion.get("maximum", 0))
            count = sum(1 for r in candidates if r.get("event") == name and
                        _record_matches_where(r, where))
            ok = count <= maximum
            actual = {"count": count, "maximum": maximum}
        elif a_type in ("event_field_count_at_least",
                        "event_field_count_at_most"):
            name = str(assertion.get("event", ""))
            field = str(assertion.get("field", ""))
            want = assertion.get("equals")
            minimum = int(assertion.get("minimum", 0))
            maximum = int(assertion.get("maximum", 0))
            count = sum(1 for r in candidates
                        if r.get("event") == name and
                        _record_matches_where(r, where) and
                        _field_path(r, field) == want)
            if a_type.endswith("at_least"):
                ok = count >= minimum
                actual = {"count": count, "minimum": minimum,
                          "field": field, "equals": want}
            else:
                ok = count <= maximum
                actual = {"count": count, "maximum": maximum,
                          "field": field, "equals": want}
        elif (a_type.startswith("event_field_")
              and a_type not in ("event_field_approx_equals",
                                 "event_field_distinct_at_least")):
            name = str(assertion.get("event", ""))
            field = str(assertion.get("field", ""))
            legacy = a_type in ("event_field_at_least", "event_field_at_most")
            if legacy:
                mode = "any"
                bound = "least" if a_type.endswith("at_least") else "most"
            else:
                tail = a_type[len("event_field_"):]
                if tail.endswith("_at_least"):
                    mode, bound = tail[:-len("_at_least")], "least"
                elif tail.endswith("_at_most"):
                    mode, bound = tail[:-len("_at_most")], "most"
                elif tail.endswith("_between"):
                    mode, bound = tail[:-len("_between")], "between"
                else:
                    mode, bound = "", ""
            if mode not in ("any", "all", "last") or bound not in (
                    "least", "most", "between"):
                ok = False
                actual = {"error": f"invalid numeric assertion {a_type!r}"}
            else:
                seen = []
                for record in candidates:
                    if record.get("event") != name or not _record_matches_where(
                            record, where):
                        continue
                    value = _field_path(record, field)
                    if isinstance(value, (int, float)):
                        seen.append((float(value), record))
                values = [value for value, _ in seen]
                if mode == "last":
                    candidate = values[-1:] if values else []
                else:
                    candidate = values
                if bound == "between":
                    minimum = assertion.get("minimum", assertion.get("min"))
                    maximum = assertion.get("maximum", assertion.get("max"))
                    if isinstance(minimum, (int, float)) and isinstance(
                            maximum, (int, float)):
                        low, high = float(minimum), float(maximum)
                        predicate = lambda value: low <= value <= high
                    else:
                        predicate = None
                else:
                    low = high = None
                    want = float(assertion.get("value", 0.0))
                    predicate = (lambda value: value >= want) if bound == "least" else (
                        lambda value: value <= want)
                if predicate is None:
                    ok = False
                    actual = {"error": f"{a_type} requires minimum and maximum"}
                else:
                    ok = bool(candidate) and (
                        all(predicate(value) for value in candidate)
                        if mode in ("all", "last") else any(predicate(value) for value in candidate))
                    failing = []
                    for value, record in seen:
                        if not predicate(value):
                            failing.append({
                                "value": value,
                                "tick": record.get("tick"),
                                "wall_time": record.get("wall_time"),
                                "journal_ref": record.get("_journal_ref"),
                            })
                            if len(failing) >= 3:
                                break
                    actual = {
                        "mode": mode,
                        "bound": bound,
                        "samples": len(seen),
                        "min": min(values) if values else None,
                        "max": max(values) if values else None,
                        "values": values[-5:],
                        "first_failure": (failing[0] if (not ok and failing)
                                          else None),
                    }
                    if bound == "between":
                        actual["minimum"] = low
                        actual["maximum"] = high
                    else:
                        actual["value"] = want
        elif a_type == "event_field_distinct_at_least":
            name = str(assertion.get("event", ""))
            field = str(assertion.get("field", ""))
            minimum = int(assertion.get("minimum", 1))
            values = set()
            for record in candidates:
                if record.get("event") == name and _record_matches_where(record, where):
                    value = _field_path(record, field)
                    if value is not None:
                        values.add(str(value))
            ok = len(values) >= minimum
            actual = {"distinct": len(values), "minimum": minimum,
                      "sample_values": sorted(values)[:10]}
        elif a_type in ("event_sequence", "event_fields_equal", "event_causal_link",
                        "event_field_approx_equals"):
            ordered = sorted(candidates, key=_scenario_record_order)
            if a_type == "event_sequence":
                clauses = assertion.get("events", [])
                captures = {}
                matched = []
                previous = None
                for clause in clauses:
                    found = None
                    for record in ordered:
                        if record.get("event") != clause.get("event"):
                            continue
                        position = _scenario_record_order(record)
                        if previous is not None and (
                                position[0] != previous[0] or position[1] <= previous[1]):
                            continue
                        clause_where = clause.get("where", {})
                        if not all(_resolve_scenario_value(record, key, val, captures)
                                   for key, val in clause_where.items()):
                            continue
                        binds = clause.get("bind", {})
                        values = {key: _field_path(record, path)
                                  for key, path in binds.items()}
                        if any(value is None for value in values.values()):
                            continue
                        found = record
                        captures.update(values)
                        break
                    if found is None:
                        break
                    matched.append(found)
                    previous = _scenario_record_order(found)
                ok = bool(clauses) and len(matched) == len(clauses)
                actual = {"matched_count": len(matched), "required_count": len(clauses),
                          "captures": captures,
                          "matched_event_refs": [_scenario_event_ref(r) for r in matched]}
            elif a_type in ("event_fields_equal", "event_causal_link"):
                left = assertion.get("left", assertion.get("child", {}))
                right = assertion.get("right", assertion.get("parent", {}))
                left_matches = [r for r in ordered if r.get("event") == left.get("event")
                                and _record_matches_where(r, left.get("where", {}))]
                right_matches = [r for r in ordered if r.get("event") == right.get("event")
                                 and _record_matches_where(r, right.get("where", {}))]
                lrecord = left_matches[0] if left_matches else None
                rrecord = right_matches[0] if right_matches else None
                lval = _field_path(lrecord, left.get("field", "")) if lrecord else None
                rval = _field_path(rrecord, right.get("field", "")) if rrecord else None
                tolerance = assertion.get("tolerance")
                if (tolerance is not None and lval is not None and rval is not None
                        and isinstance(lval, (int, float)) and not isinstance(lval, bool)
                        and isinstance(rval, (int, float)) and not isinstance(rval, bool)):
                    try:
                        difference = abs(Decimal(str(lval)) - Decimal(str(rval)))
                        tolerance_decimal = Decimal(str(tolerance))
                        ok = difference <= tolerance_decimal
                        actual = {"left_value": lval, "right_value": rval,
                                  "difference": float(difference),
                                  "tolerance": float(tolerance),
                                  "matched_event_refs": [_scenario_event_ref(r) for r in
                                                         (lrecord, rrecord) if r is not None]}
                    except (InvalidOperation, ValueError):
                        ok = False
                        actual = {"left_value": lval, "right_value": rval,
                                  "error": "invalid numeric comparison",
                                  "matched_event_refs": [_scenario_event_ref(r) for r in
                                                         (lrecord, rrecord) if r is not None]}
                else:
                    ok = lrecord is not None and rrecord is not None and lval is not None and lval == rval
                    actual = {"left_value": lval, "right_value": rval,
                              "matched_event_refs": [_scenario_event_ref(r) for r in
                                                     (lrecord, rrecord) if r is not None]}
            else:
                name, field = str(assertion.get("event", "")), str(assertion.get("field", ""))
                value = assertion.get("value")
                tolerance = assertion.get("tolerance")
                matches = [r for r in ordered if r.get("event") == name and
                           _record_matches_where(r, where)]
                sample = _field_path(matches[0], field) if matches else None
                try:
                    ok = (isinstance(sample, (int, float)) and not isinstance(sample, bool)
                          and isinstance(value, (int, float)) and not isinstance(value, bool)
                          and isinstance(tolerance, (int, float)) and not isinstance(tolerance, bool)
                          and Decimal(str(tolerance)) >= 0
                          and abs(Decimal(str(sample)) - Decimal(str(value)))
                          <= Decimal(str(tolerance)))
                except (InvalidOperation, ValueError):
                    ok = False
                actual = {"value": sample, "matched_event_refs":
                          [_scenario_event_ref(matches[0])] if matches else []}
        else:
            ok = False
            actual = {"error": f"unknown assertion type '{a_type}'"}
        if not ok:
            passed_all = False
        matched_refs = (actual.get("matched_event_refs", [])
                        if isinstance(actual, dict) else [])
        if not matched_refs and assertion.get("event"):
            selected = [record for record in candidates
                        if record.get("event") == assertion.get("event") and
                        _record_matches_where(record, where)]
            matched_refs = [_scenario_event_ref(record) for record in selected]
        results.append({
            "assertion_id": str(assertion.get("id") or
                                f"{scenario_id}:assertion:{index:04d}"),
            "assertion_id_generated": not bool(assertion.get("id")),
            "assertion_index": index,
            "type": a_type,
            "scope": scope,
            "passed": ok,
            "expected": expected,
            "actual": actual,
            "tolerance": assertion.get("tolerance"),
            "experiment_boundary": (experiment_boundaries
                                    if scope == "experiment" else None),
            "matched_event_refs": matched_refs,
        })
    return passed_all, results


def run_scenario_file(args: argparse.Namespace, scenario_override: dict | None = None) -> int:
    """Ensure a live run, execute steps in order (commands and event waits),
    evaluate assertions from the live journal, and return a verdict."""
    try:
        scenario = scenario_override if scenario_override is not None else _scenario_load(args.scenario_file)
    except (OSError, ValueError, json.JSONDecodeError) as error:
        print(f"[DEV SCENARIO] invalid scenario: {error}", file=sys.stderr)
        return 2

    scenario_id = str(scenario["id"])
    steps = list(scenario.get("setup", [])) + list(scenario.get("steps", []))
    if not steps:
        print("[DEV SCENARIO] scenario has no steps", file=sys.stderr)
        return 2
    timeout = float(scenario.get("timeout_seconds", 180) or 180)
    request_id = f"scenario-{scenario_id}-{uuid.uuid4().hex[:8]}"
    def emit_blocked_result(stage: str, reason: str) -> int:
        result = {
            "test_id": scenario_id, "request_id": request_id,
            "run_id": None, "build_identity": None,
            "game_dll_identity": None,
            "initial_state": scenario.get("initial_state"),
            "seed": scenario.get("seed"),
            "expected_behavior": scenario.get("expected_behavior") or
                scenario.get("description", ""),
            "observed_behavior": {"stage": stage, "reason": reason},
            "verdict": "BLOCKED", "supporting_journal_references": [],
            "first_detected_divergence": {"stage": stage, "reason": reason},
            "journal_paths": {},
        }
        result_dir = ROOT / ".dev" / "scenario-results"
        try:
            result_dir.mkdir(parents=True, exist_ok=True)
            safe_test_id = re.sub(r"[^A-Za-z0-9_.-]+", "_", scenario_id).strip("._") or "scenario"
            result_path = result_dir / f"{safe_test_id}-{request_id}.json"
            result["result_path"] = str(result_path)
            result_path.write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
        except OSError as error:
            result["result_write_error"] = str(error)
        print("[DEV SCENARIO RESULT] " + json.dumps(result, separators=(",", ":")))
        if getattr(args, "json", False):
            print(json.dumps(result, indent=2))
        return 2

    launch_cfg = scenario.get("launch") if isinstance(scenario.get("launch"), dict) else {}
    print(f"[DEV SCENARIO] id={scenario_id}")
    print(f"[DEV SCENARIO] purpose={scenario.get('description', '')}")
    visibility_mode, visibility_reason = _effective_visibility(launch_cfg, scenario_id)
    print(f"[DEV SCENARIO] launch map={launch_cfg.get('map', '-')} "
          f"mode={launch_cfg.get('launch_mode', '-')} "
          f"weapon_set={launch_cfg.get('weapon_set', 'profile-default')} "
          f"visibility={visibility_mode}"
          + (f" ({visibility_reason})" if visibility_reason else ""))
    for index, step in enumerate(steps):
        operation = "wait_for_event" if "wait_for_event" in step else (
            "wait_seconds" if "wait_seconds" in step else
            f"command:{step.get('command', '-')}")
        detail = step.get("wait_for_event") or step.get("wait_seconds") or step.get("args", "")
        print(f"[DEV SCENARIO] step[{index}] {step.get('id', '-')} {operation} {detail}")
    for index, assertion in enumerate(scenario.get("assertions", []) or []):
        print(f"[DEV SCENARIO] assert[{index}] {assertion}")
    if getattr(args, "scenario_explain", False):
        return 0

    daemon_state = read_current_run() or {}
    port = daemon_state.get("control_port")
    token = daemon_state.get("control_token")
    if not port or not token:
        return emit_blocked_result(
            "run_start", "no root dev-loop control endpoint is available")

    # 1. Ensure a live, logger-ready client on the scenario's map/set. Reuse a
    #    matching run when present; otherwise ask the daemon to launch one
    #    (never kill unrelated processes).
    launch_cfg = scenario.get("launch") if isinstance(scenario.get("launch"), dict) else {}
    desired_map = str(launch_cfg.get("map", "") or "").strip()
    desired_mode = launch_cfg.get("launch_mode")
    desired_set = launch_cfg.get("weapon_set")
    run_scope = str(launch_cfg.get("run_scope", "primary") or "primary")
    if run_scope not in ("primary", "isolated"):
        return emit_blocked_result(
            "scenario_config", f"invalid launch.run_scope={run_scope!r}")
    playback_path = _scenario_input_path(scenario)
    if playback_path:
        recorded_header = _read_input_header(playback_path)
        recorded_map = _map_basename(str(recorded_header.get("map", "")))
        if recorded_map:
            desired_map = recorded_map
        recorded_set = recorded_header.get("weapon_set")
        if recorded_set:
            desired_set = recorded_set
    # Rocket League physics proof is canonical on rl_arena. arena1/arena2 may
    # still be used by generic vehicle-arena probes, but a rocket_* scenario
    # must not silently pass on a non-RL map.
    if scenario_id.startswith("rocket_"):
        if desired_map and desired_map != "rl_arena":
            print(f"[DEV SCENARIO] {scenario_id} must run on rl_arena, not {desired_map}",
                  file=sys.stderr)
            return 2
        desired_map = "rl_arena"
    isolated_test_run = None
    isolated_cleanup = {"registered": False, "result": None}
    current = daemon_state
    if run_scope == "isolated":
        from dev_loop import parallel_test_runs
        try:
            if visibility_mode == "visible" and not getattr(args, "no_dashboard", False):
                ensure_dashboard(args.profile, args.launch_mode, "visible")
            requested_game_generation = int(launch_cfg.get("game_generation") or 0)
            if requested_game_generation <= 0:
                published_game = read_json(ROOT / "build" / "game" / "current.json")
                requested_game_generation = int(published_game.get("generation") or 0)
            isolated_test_run = parallel_test_runs.start_parallel_run(
                str(launch_cfg.get("profile") or getattr(args, "profile", "")
                    or "npc-navigation"),
                str(desired_mode if desired_mode is not None else
                    getattr(args, "launch_mode", "60")),
                desired_map,
                build_id=str(launch_cfg.get("build_id") or ""),
                game_generation=requested_game_generation,
                scenario_seed=(int(scenario.get("seed", launch_cfg.get("seed")))
                               if scenario.get("seed", launch_cfg.get("seed")) is not None
                               else None),
                scenario_initial_state=(scenario.get("initial_state")
                                        if isinstance(scenario.get("initial_state"), dict)
                                        else None),
                agent=(getattr(args, "coord_agent", "") or
                       os.environ.get("MIMITA_AGENT_ID", "") or "").strip(),
                scenario_id=str(scenario.get("id") or Path(str(args.scenario_file)).stem),
                visible=_effective_visibility(launch_cfg, scenario_id)[0] == "visible",
                perf_report_mode=0)
        except Exception as error:
            failed_run_id = str(getattr(error, "run_id", ""))
            failed_run_dir = Path(str(getattr(error, "run_dir", "")))
            failed_manifest = read_json(failed_run_dir / "run.json") if failed_run_id else {}
            failed_identity = (getattr(error, "build_identity", None) or
                               failed_manifest.get("build_identity") or {})
            failed_journals = {
                "dev_loop": str(failed_run_dir / "dev-loop" / "events.jsonl")
                    if failed_run_id else None,
                "client": str(failed_run_dir / "client-01" / "events.jsonl")
                    if failed_run_id else None,
                "server": str(failed_run_dir / "server-01" / "events.jsonl")
                    if failed_run_id else None,
            }
            failure_refs = []
            if failed_run_id:
                for journal in failed_journals.values():
                    for row in _JournalCursor(journal, start_at_end=False).read():
                        if row.get("event") in {
                                "dev-loop.parallel-run.failed", "run.started",
                                "logger.started", "game.generation.first_tick",
                                "game.generation.activated"}:
                            failure_refs.append(row["_journal_ref"])
            failed_generation = failed_identity.get("game_generation")
            blocked = {
                "test_id": scenario_id, "request_id": request_id,
                "build_identity": {
                    key: failed_identity.get(key) for key in (
                        "build_id", "artifact_id", "executable",
                        "executable_sha256", "source_generation")
                },
                "game_dll_identity": {
                    key: failed_identity.get(key) for key in (
                        "game_generation", "game_dll", "game_dll_sha256")
                },
                "run_id": failed_run_id,
                "initial_state": scenario.get("initial_state"),
                "seed": scenario.get("seed", launch_cfg.get("seed")),
                "expected_behavior": scenario.get("expected_behavior") or
                    scenario.get("description", ""),
                "observed_behavior": {"startup_error": str(error)},
                "verdict": "BLOCKED", "supporting_journal_references": failure_refs,
                "first_detected_divergence": {"stage": "run_start",
                                               "reason": str(error),
                                               "journal_references": failure_refs},
                "journal_paths": failed_journals,
            }
            if failed_run_id:
                result_dir = failed_run_dir / "scenario-results"
                result_dir.mkdir(parents=True, exist_ok=True)
                safe_test_id = re.sub(r"[^A-Za-z0-9_.-]+", "_", scenario_id).strip("._") or "scenario"
                result_path = result_dir / f"{safe_test_id}-{request_id}.json"
                blocked["result_path"] = str(result_path)
                result_path.write_text(json.dumps(blocked, indent=2) + "\n", encoding="utf-8")
            print("[DEV SCENARIO RESULT] " + json.dumps(
                blocked, separators=(",", ":")))
            if getattr(args, "json", False):
                print(json.dumps(blocked, indent=2))
            return 2

        import atexit
        def cleanup_owned_test_run() -> None:
            if isolated_cleanup.get("result") is not None:
                return
            try:
                isolated_cleanup["result"] = parallel_test_runs.stop_parallel_run(
                    isolated_test_run["run_id"],
                    lambda pid: windows_process_identity(
                        pid, fresh=True, timeout_seconds=10.0))
            except Exception as cleanup_error:
                isolated_cleanup["result"] = {
                    "run_id": isolated_test_run["run_id"],
                    "status": "cleanup_failed", "error": str(cleanup_error),
                }

        atexit.register(cleanup_owned_test_run)
        isolated_cleanup["registered"] = True

        run_dir = Path(str(isolated_test_run["run_dir"]))
        instances = isolated_test_run.get("instances", [])
        client = next((row for row in instances
                       if row.get("instance_id") == "client-01"), {})
        server = next((row for row in instances
                       if row.get("instance_id") == "server-01"), {})
        identity = isolated_test_run.get("build_identity", {})
        current = {
            "run_id": isolated_test_run["run_id"],
            "events_path": str(run_dir / "dev-loop" / "events.jsonl"),
            "client_journal_path": isolated_test_run.get("client_journal_path", ""),
            "server_journal_path": isolated_test_run.get("server_journal_path", ""),
            "run_dir": str(run_dir), "run_alive": True, "client_ready": True,
            "client_pids": [client.get("pid")] if client.get("pid") else [],
            "server_pid": server.get("pid"), "map": identity.get("map", desired_map),
            "launch_mode": str(desired_mode or ""),
            "running_build": identity.get("build_id", ""),
            "build_identity": identity,
        }
        need_launch = False
    else:
        need_launch = (
            not current.get("run_alive")
            or not current.get("events_path")
            or not current.get("client_ready")
            or not current.get("client_pids")
        )
        if desired_map and str(current.get("map", "")) != desired_map:
            need_launch = True
        if desired_mode is not None and str(current.get("launch_mode", "")) != str(desired_mode):
            need_launch = True
        # A scenario must not run against a stale binary or an older published build.
        if current.get("latest_build_stale"):
            need_launch = True
        if (current.get("latest_successful_build")
                and current.get("running_build") != current.get("latest_successful_build")):
            need_launch = True
        # A requested weapon set must match the live server. Reuse the current run
        # when it already has that set; otherwise relaunch.
        if desired_set is not None:
            current_set = _server_weapon_set(current)
            if current_set is None or str(current_set) != str(desired_set):
                need_launch = True
        if launch_cfg.get("reuse_matching_run") is False:
            need_launch = True
    if need_launch:
        previous_run_id = str(current.get("run_id", ""))
        payload = {"token": token, "action": "launch", "request_id": request_id + "-launch"}
        if desired_mode is not None:
            payload["launch_mode"] = desired_mode
        if desired_map:
            payload["map"] = desired_map
        if desired_set is not None:
            payload["weapon_set"] = str(desired_set)
        try:
            _control_send(port, token, payload)
        except (OSError, ValueError, json.JSONDecodeError) as error:
            print(f"[DEV SCENARIO] unable to request launch: {error}", file=sys.stderr)
            return 2
        # Wait for the freshly launched run, not the still-live previous run
        # (the daemon replaces the client asynchronously). Require a new run id
        # so commands are queued against the relaunched client, not the old one.
        deadline = time.time() + timeout
        while time.time() < deadline:
            current = read_current_run() or {}
            new_run = str(current.get("run_id", "")) != previous_run_id or not previous_run_id
            if (new_run and current.get("run_alive") and current.get("client_ready")
                    and current.get("client_pids") and current.get("events_path")
                    and (not desired_map or str(current.get("map", "")) == desired_map)):
                break
            time.sleep(0.5)
        else:
            print(f"[DEV SCENARIO] timed out waiting for a live run (map={desired_map or 'any'})",
                  file=sys.stderr)
            return 1

    events_path = str(current.get("events_path") or "")
    if not events_path:
        print("[DEV SCENARIO] run has no journal path", file=sys.stderr)
        return 1

    # If the runner launched a fresh run, read its whole journal (server start,
    # join, initial spawn). If it reused a live run, read only new records.
    launched_fresh = need_launch or isolated_test_run is not None
    journal_paths: list[str] = []
    for candidate in (events_path,
                      str(current.get("client_journal_path") or ""),
                      str(current.get("server_journal_path") or "")):
        if candidate and candidate not in journal_paths:
            journal_paths.append(candidate)

    _append_journal_event(events_path, "scenario.started", {
        "scenario_id": scenario_id,
        "request_id": request_id,
        "run_id": current.get("run_id"),
        "assertion_ids": [str(item.get("id") or
                               f"{scenario_id}:assertion:{index:04d}")
                           for index, item in enumerate(scenario.get("assertions", []))],
        "setup_step_count": len(scenario.get("setup", [])),
        "experiment_step_count": len(scenario.get("steps", [])),
        "step_count": len(steps),
        "build": current.get("running_build"),
        "journal_paths": journal_paths,
        "client_pids": current.get("client_pids"),
        "map": current.get("map"),
        "mode": current.get("mode"),
        "weapon_set": desired_set,
    }, "scenario started by control client", request_id)

    perf_cfg = _perf_gate_config(scenario)
    sampler_process = None
    focus_thread = None
    focus_stop = None
    focus_state = None
    if launch_cfg.get("focus_client") and os.name == "nt":
        client_ids = [pid for pid in (current.get("client_pids") or [])
                      if isinstance(pid, int) and pid > 0]
        if client_ids:
            focus_thread, focus_stop, focus_state = start_focus_guard(
                client_ids[0], show_hidden=True)
            print(f"[DEV FOCUS] keeping client pid {client_ids[0]} in the foreground")
        else:
            print("[DEV FOCUS] no client PID to focus; the gate will report unfocused evidence",
                  file=sys.stderr)
    if perf_cfg is not None:
        hint = str(current.get("run_dir") or
                   (str(Path(events_path).parent.parent) if events_path else ""))
        client_pids = [pid for pid in (current.get("client_pids") or [])
                       if isinstance(pid, int) and pid > 0]
        if hint and hint not in (".", "") and client_pids:
            sampler_process = start_visible_sampler(Path(hint), client_pids[0], 1.0)
        if sampler_process is None:
            print("[DEV PERF GATE] visible-window sampler did not start; "
                  "the gate will report INCONCLUSIVE", file=sys.stderr)
        else:
            atexit.register(stop_visible_sampler, sampler_process)

    # Server and client write separate canonical journals. Read all of them so
    # scenario assertions and command delivery can see client/server events.
    records: list[dict] = []
    interesting_events = {
        "scenario.started", "scenario.step", "scenario.assert", "scenario.finished",
        "dev-loop.command.request", "dev-loop.command.delivered",
        "dev-loop.command.host-read", "dev-loop.command.host-dispatched",
        "terminal.command.received", "terminal.command.resolved",
        "terminal.command.completed", "terminal.command.unknown",
        "scenario.playback.completed", "scenario.playback.failed",
        "game.generation.first_tick", "game.generation.activated",
        "game.host.probe.started",
        "vehicle.physics.tick", "vehicle.state", "vehicle.profile.applied",
        "vehicle.entered",
    }
    for assertion in scenario.get("assertions", []) or []:
        if assertion.get("event"):
            interesting_events.add(str(assertion["event"]))
        if assertion.get("type") == "event_sequence":
            interesting_events.update(
                str(clause.get("event")) for clause in assertion.get("events", [])
                if isinstance(clause, dict) and clause.get("event"))
        elif assertion.get("type") == "event_fields_equal":
            for key in ("left", "right"):
                selector = assertion.get(key)
                if isinstance(selector, dict) and selector.get("event"):
                    interesting_events.add(str(selector["event"]))
        elif assertion.get("type") == "event_causal_link":
            for key in ("child", "parent"):
                selector = assertion.get(key)
                if isinstance(selector, dict) and selector.get("event"):
                    interesting_events.add(str(selector["event"]))
        if assertion.get("type") == "spawn_in_bounds":
            interesting_events.update(("map.server-load-success", "spawn.server-selected"))
        elif assertion.get("type") == "map_ids_agree":
            interesting_events.update(("map.server-load-success", "network.map-required",
                                       "map.load-success"))
    for step in steps:
        if step.get("wait_for_event"):
            interesting_events.add(str(step["wait_for_event"]))
    first_physics_state = None
    cursors = [
        _JournalCursor(
            path, start_at_end=not launched_fresh,
            event_filter=interesting_events,
            first_only_events={"vehicle.physics.tick"})
        for path in journal_paths
    ]

    def pump() -> None:
        nonlocal first_physics_state
        for cursor in cursors:
            for record in cursor.read():
                if record.get("event") == "vehicle.physics.tick":
                    if first_physics_state is None:
                        first_physics_state = record
                        records.append(record)
                    continue
                event_name = str(record.get("event", ""))
                if event_name in interesting_events or event_name.startswith("scenario."):
                    records.append(record)

    def wait_for_event(spec: dict, deadline: float) -> tuple[bool, dict | None]:
        name = str(spec.get("wait_for_event", ""))
        where = spec.get("where") if isinstance(spec.get("where"), dict) else {}
        # A newly launched scenario has already streamed startup records while
        # waiting for prior setup events. Reuse that bounded in-memory slice
        # instead of rescanning multi-megabyte journals for an earlier event.
        start = 0 if launched_fresh else len(records)
        while time.time() < deadline:
            pump()
            for record in records[start:]:
                if record.get("event") != name:
                    continue
                if all(_field_path(record, key) == value for key, value in where.items()):
                    return True, record
            time.sleep(0.25)
        pump()
        return False, None

    def wait_for_playback_terminal(path: str, deadline: float) -> tuple[bool, str]:
        start = len(records)
        while time.time() < deadline:
            pump()
            for record in records[start:]:
                event_name = str(record.get("event", ""))
                if event_name not in ("scenario.playback.completed",
                                      "scenario.playback.failed"):
                    continue
                fields = record.get("fields") if isinstance(record.get("fields"), dict) else {}
                if fields.get("path") not in (None, path):
                    continue
                if event_name == "scenario.playback.failed":
                    return False, "playback failed: " + str(
                        fields.get("reason", "unknown_reason"))
                if fields.get("completed") is True and fields.get("valid", True) is True:
                    return True, "playback completed"
                return False, "playback completed invalid: " + str(
                    fields.get("failure_reason", fields.get("end_reason", "unknown")))
            time.sleep(0.25)
        pump()
        return False, "playback timeout"

    def queue_command(command_text: str, rid: str, deadline: float) -> tuple[bool, str]:
        if isolated_test_run is not None:
            try:
                queued = parallel_test_runs.queue_parallel_command(
                    isolated_test_run["run_id"], "client-01", command_text)
            except Exception as error:
                return False, f"isolated queue rejected: {error}"
            queued_id = str(queued.get("request_id") or "")
            start = len(records)
            delivered = False
            while time.time() < deadline:
                pump()
                for record in records[start:]:
                    if not _record_request_id(record).startswith(queued_id):
                        continue
                    event_name = str(record.get("event", ""))
                    fields = (record.get("fields")
                              if isinstance(record.get("fields"), dict) else {})
                    if event_name == "dev-loop.command.delivered":
                        delivered = True
                    elif event_name == "terminal.command.unknown":
                        return False, f"unknown command: {fields.get('command', command_text)}"
                    elif event_name == "terminal.command.completed":
                        if fields.get("success") is True:
                            return True, ""
                        return False, f"command handler failed: {fields.get('command', command_text)}"
                time.sleep(0.2)
            if not delivered:
                return False, "isolated command delivery timeout"
            return False, "isolated command completed without terminal.command.completed"
        try:
            response = _control_send(port, token, {
                "token": token, "action": "command",
                "command": command_text, "request_id": rid,
            })
        except (OSError, ValueError, json.JSONDecodeError) as error:
            return False, str(error)
        if not response.get("accepted"):
            return False, str(response.get("error", "rejected"))
        delivered = False
        while time.time() < deadline:
            pump()
            for record in records:
                # The daemon appends its own per-entry index to the request id
                # (for example "<rid>:0"), so match by prefix.
                if not _record_request_id(record).startswith(rid):
                    continue
                event_name = str(record.get("event", ""))
                fields = record.get("fields") if isinstance(record.get("fields"), dict) else {}
                if event_name == "dev-loop.command.delivered":
                    delivered = True
                elif event_name == "terminal.command.unknown":
                    return False, f"unknown command: {fields.get('command', command_text)}"
                elif event_name == "terminal.command.completed":
                    if fields.get("success") is True:
                        return True, ""
                    return False, f"command handler failed: {fields.get('command', command_text)}"
            time.sleep(0.2)
        if not delivered:
            return False, "delivery timeout"
        return False, "command delivered but no terminal.command.completed result was recorded"

    step_failures: list[dict] = []
    execution_ok = True
    experiment_boundaries: dict[str, int] | None = None
    setup_count = len(scenario.get("setup", []))
    for index, step in enumerate(steps):
        if experiment_boundaries is None and index >= setup_count:
            pump()
            experiment_boundaries = {
                str(Path(path).resolve()): cursor.offsets.get(
                    str(Path(path).resolve()), 0)
                for path, cursor in zip(journal_paths, cursors)
            }
        step_id = str(step.get("id", index))
        if "wait_for_event" in step:
            step_timeout = float(step.get("timeout_seconds", timeout) or timeout)
            ok, record = wait_for_event(step, time.time() + step_timeout)
            _append_journal_event(events_path, "scenario.step", {
                "scenario_id": scenario_id, "step_id": step_id, "step_index": index,
                "phase": "setup" if index < setup_count else "experiment",
                "operation": "wait_for_event",
                "event": str(step.get("wait_for_event", "")),
                "where": step.get("where", {}),
                "result": "waited" if ok else "timeout",
                "observed": (record.get("fields") if ok and record else None),
            }, "scenario wait recorded", f"{request_id}:{index}")
            if not ok:
                execution_ok = False
                step_failures.append({"step_id": step_id, "kind": "wait_timeout",
                                      "event": str(step.get("wait_for_event", ""))})
                break
        elif "wait_seconds" in step:
            seconds = float(step.get("wait_seconds", 0) or 0)
            time.sleep(seconds)
            _append_journal_event(events_path, "scenario.step", {
                "scenario_id": scenario_id, "step_id": step_id, "step_index": index,
                "phase": "setup" if index < setup_count else "experiment",
                "operation": "wait_seconds", "seconds": seconds, "result": "waited",
            }, "scenario pacing recorded", f"{request_id}:{index}")
        elif step.get("type") == "input_playback" or step.get("playback"):
            raw_path = str(step.get("path", step.get("playback", ""))).strip()
            candidate = Path(raw_path).expanduser()
            if not candidate.is_absolute():
                candidate = ROOT / candidate
            path = str(resolve_within(
                ROOT, candidate, label="scenario input", must_exist=True))
            rid = f"{request_id}:{index}"
            ok, detail = queue_command("scenario_play " + path, rid, time.time() + 15.0)
            if ok:
                step_timeout = float(step.get("timeout_seconds", timeout) or timeout)
                ok, detail = wait_for_playback_terminal(
                    path, time.time() + step_timeout)
                if not ok:
                    pump()
                    rejected = next(
                        (r for r in records if r.get("event") == "scenario.playback.rejected"),
                        None)
                    if rejected:
                        detail = ("playback rejected: " + json.dumps(
                            rejected.get("fields", {}), separators=(",", ":")))
            _append_journal_event(events_path, "scenario.step", {
                "scenario_id": scenario_id, "step_id": step_id, "step_index": index,
                "phase": "setup" if index < setup_count else "experiment",
                "operation": "input_playback", "path": path,
                "result": "executed" if ok else "failed", "detail": detail,
            }, "scenario playback recorded", rid)
            if not ok:
                execution_ok = False
                step_failures.append({"step_id": step_id, "kind": "playback_failed",
                                      "path": path, "detail": detail})
                break
        elif step.get("command"):
            command_text = " ".join(
                [str(step["command"]), *(str(value) for value in step.get("args", []))]).strip()
            rid = f"{request_id}:{index}"
            ok, detail = queue_command(command_text, rid, time.time() + 15.0)
            delay = float(step.get("delay_ms_after", 0) or 0) / 1000.0
            if delay > 0:
                time.sleep(delay)
            _append_journal_event(events_path, "scenario.step", {
                "scenario_id": scenario_id, "step_id": step_id, "step_index": index,
                "phase": "setup" if index < setup_count else "experiment",
                "operation": "command", "command": command_text,
                "result": "executed" if ok else "failed", "detail": detail,
            }, "scenario command recorded", rid)
            if not ok:
                execution_ok = False
                step_failures.append({"step_id": step_id, "kind": "command_failed",
                                      "command": command_text, "detail": detail})
                break
        else:
            _append_journal_event(events_path, "scenario.step", {
                "scenario_id": scenario_id, "step_id": step_id, "step_index": index,
                "phase": "setup" if index < setup_count else "experiment",
                "operation": "noop", "result": "skipped",
            }, "scenario step recorded", f"{request_id}:{index}")

    if experiment_boundaries is None:
        pump()
        experiment_boundaries = {
            str(Path(path).resolve()): cursor.offsets.get(
                str(Path(path).resolve()), 0)
            for path, cursor in zip(journal_paths, cursors)
        }
    pump()
    passed, results = _evaluate_assertions(
        scenario.get("assertions", []), records, scenario_id, experiment_boundaries)
    for assertion_index, assertion_result in enumerate(results):
        _append_journal_event(events_path, "scenario.assert", {
            "scenario_id": scenario_id,
            "assertion_index": assertion_index,
            **assertion_result,
        }, "scenario assertion evaluated", request_id)

    actual_map = str(current.get("map", desired_map) or "")
    map_requirement = "rl_arena" if scenario_id.startswith("rocket_") else ""
    if map_requirement and actual_map != map_requirement:
        step_failures.append({
            "step_id": "launch-map", "kind": "map_mismatch",
            "expected": map_requirement, "actual": actual_map,
        })

    final_passed = bool(passed and results and execution_ok and not step_failures)
    terminal_verdict = ("PASS" if final_passed else
                        "INCONCLUSIVE" if step_failures or not results or not execution_ok
                        else "FAIL")
    first_assert_failure = next((r for r in results if not r["passed"]), None)
    _append_journal_event(events_path, "scenario.finished", {
        "scenario_id": scenario_id,
        "request_id": request_id,
        "passed": final_passed,
        "verdict": terminal_verdict,
        "execution_complete": execution_ok,
        "assertions_evaluated": True,
        "failure_kind": "" if final_passed else ("step" if step_failures else "assertion"),
        "first_failed_step": step_failures[0] if step_failures else None,
        "first_failed_step_id": (step_failures[0].get("step_id")
                                  if step_failures else None),
        "first_failed_assertion": first_assert_failure,
        "first_failed_assertion_id": (first_assert_failure.get("assertion_id")
                                       if first_assert_failure else None),
        "assertion_count": len(results),
        "events_path": events_path,
        "journal_paths": journal_paths,
    }, "scenario terminal verdict", request_id)

    pump()
    verdict = terminal_verdict

    run_dir = Path(str(current.get("run_dir") or
                       (Path(events_path).parent.parent if events_path else "")))
    run_manifest = read_json(run_dir / "run.json") if run_dir else {}
    build_identity = (current.get("build_identity") or
                      (current.get("run_metadata") or {}).get("build_identity") or
                      run_manifest.get("build_identity") or {})
    if not build_identity and current.get("build_id"):
        build_identity = {"build_id": current.get("build_id")}
    game_identity = {
        "generation": build_identity.get("game_generation"),
        "revision": build_identity.get("game_revision"),
        "code_hash": build_identity.get("game_code_hash"),
        "path": build_identity.get("game_dll"),
        "sha256": build_identity.get("game_dll_sha256"),
    }
    explicit_load_records = [record for record in records
                             if record.get("event") in
                             ("game.host.probe.started",
                              "game.generation.activated")]
    latest_load_by_instance = {}
    for record in explicit_load_records:
        instance_id = str(record.get("instance_id") or "")
        if instance_id in {"client-01", "server-01"}:
            latest_load_by_instance[instance_id] = record
    expected_dll_path = str(game_identity.get("path") or "")
    expected_dll_path_key = os.path.normcase(os.path.normpath(expected_dll_path))
    participating_instances = set()
    for manifest_instance in run_manifest.get("instances", []):
        if isinstance(manifest_instance, dict):
            instance_id = str(manifest_instance.get("instance_id") or "")
            if instance_id in {"client-01", "server-01"}:
                participating_instances.add(instance_id)
    participating_instances.update(
        str(record.get("instance_id") or "") for record in records
        if record.get("instance_id") in {"client-01", "server-01"})
    if current.get("client_journal_path"):
        participating_instances.add("client-01")
    if current.get("server_journal_path"):
        participating_instances.add("server-01")
    if not participating_instances:
        participating_instances.update(("server-01", "client-01"))
    loaded_by_process = []
    for instance_id in sorted(participating_instances):
        load_record = latest_load_by_instance.get(instance_id)
        if not load_record:
            loaded_by_process.append({
                "instance_id": instance_id,
                "status": "unknown",
                "reason": "no explicit game host load or activation event",
                "path": None,
                "generation": None,
                "sha256": None,
                "journal_reference": None,
            })
            continue
        load_fields = load_record.get("fields")
        if not isinstance(load_fields, dict):
            load_fields = {}
        loaded_path = str(load_fields.get("dll") or "")
        loaded_path_matches = bool(
            expected_dll_path and loaded_path and
            os.path.normcase(os.path.normpath(loaded_path)) ==
            expected_dll_path_key)
        is_activation = load_record.get("event") == "game.generation.activated"
        loaded_generation = (
            load_fields.get("generation") if is_activation else
            game_identity.get("generation") if loaded_path_matches else None)
        loaded_by_process.append({
            "instance_id": instance_id,
            "status": ("verified" if is_activation or loaded_path_matches
                       else "path_mismatch" if loaded_path else "unknown"),
            "reason": ("live generation activation event" if is_activation else
                       "host load path matches pinned DLL" if loaded_path_matches else
                       "host load path does not match pinned DLL" if loaded_path else
                       "explicit load event has no DLL path"),
            "path": loaded_path or None,
            "generation": loaded_generation,
            "reported_generation": load_fields.get("generation"),
            "sha256": game_identity.get("sha256") if loaded_path_matches else None,
            "journal_reference": load_record.get("_journal_ref"),
        })
    game_identity["loaded_by_process"] = loaded_by_process
    verified_generations = {process.get("generation")
                            for process in loaded_by_process
                            if process.get("status") == "verified"}
    game_identity["loaded_generation"] = (
        next(iter(verified_generations))
        if len(verified_generations) == 1 and
        loaded_by_process and all(process.get("status") == "verified"
                                  for process in loaded_by_process)
        else None)
    game_identity["participating_instances"] = sorted(participating_instances)
    game_identity["loaded_event"] = next(
        (process.get("journal_reference") for process in loaded_by_process
         if process.get("journal_reference")), None)
    initial_state = scenario.get("initial_state", launch_cfg.get("initial_state"))
    observed_initial_state = None
    first_drop_state = next((record for record in records
                             if record.get("event") == "vehicle.drop.fuzz"), None)
    if first_drop_state:
        state_fields = first_drop_state.get("fields")
        if isinstance(state_fields, dict):
            observed_initial_state = {
                key: state_fields.get(key) for key in (
                    "position", "orientation_xyzw", "velocity",
                    "angular_velocity", "controlled_initial_state", "seed",
                    "kick_index") if key in state_fields
            }
    if isinstance(initial_state, dict) and isinstance(initial_state.get("bodies"), list):
        rigid_start = next((record for record in records
                            if record.get("event") == "physics.rigidbody.settle"
                            and _field_path(record, "stage") == "started"), None)
        if rigid_start:
            observed_initial_state = _field_path(rigid_start, "initial_state")
    elif not isinstance(initial_state, dict) and first_physics_state and \
            observed_initial_state is None:
        state_fields = first_physics_state.get("fields")
        if not isinstance(state_fields, dict):
            state_fields = {}
        observed_initial_state = {
            key: state_fields.get(key) for key in (
                "physics_tick", "pose_position_m", "orientation_xyzw",
                "velocity_mps", "angular_velocity_radps", "support", "wheels",
            ) if key in state_fields
        }
    supporting_refs = []
    supporting_event_records = []

    def remember_supporting_record(record: dict) -> None:
        reference = record.get("_journal_ref")
        if not reference or reference in supporting_refs:
            return
        supporting_refs.append(reference)
        supporting_event_records.append({
            "journal_reference": reference,
            "record": {key: value for key, value in record.items()
                       if key != "_journal_ref"},
        })

    for record in latest_load_by_instance.values():
        remember_supporting_record(record)

    for assertion_index, assertion_result in enumerate(results):
        expected_assertion = assertion_result.get("expected") or {}
        event_name = str(expected_assertion.get("event") or "")
        matching = [record for record in records
                    if event_name and record.get("event") == event_name]
        selected = matching[:1]
        if len(matching) > 1:
            selected.append(matching[-1])
        assert_record = next((record for record in records
                              if record.get("event") == "scenario.assert"
                              and _field_path(record, "assertion_index") == assertion_index), None)
        if assert_record:
            selected.append(assert_record)
        for record in selected:
            remember_supporting_record(record)
    if first_drop_state:
        remember_supporting_record(first_drop_state)
    finished_record = next((record for record in reversed(records)
                            if record.get("event") == "scenario.finished"
                            and _field_path(record, "request_id") == request_id), None)
    if finished_record:
        remember_supporting_record(finished_record)

    first_divergence = None
    if step_failures:
        failed_step = step_failures[0]
        failed_step_event = next((record for record in reversed(records)
                                  if record.get("event") == "scenario.step"
                                  and _field_path(record, "step_id") ==
                                      failed_step.get("step_id")
                                  and _field_path(record, "result") == "timeout"), None)
        if failed_step_event:
            remember_supporting_record(failed_step_event)
        first_divergence = {
            "stage": "step", **failed_step,
            "journal_references": ([failed_step_event.get("_journal_ref")]
                                   if failed_step_event and failed_step_event.get("_journal_ref")
                                   else []),
        }
    elif first_assert_failure:
        failed_index = results.index(first_assert_failure)
        expected_failure = first_assert_failure.get("expected") or {}
        failure_event = str(expected_failure.get("event") or "")
        failure_ref = None
        if failure_event:
            for record in records:
                if (record.get("event") != failure_event or
                        not _record_matches_where(record, expected_failure.get("where") or {})):
                    continue
                field = str(expected_failure.get("field") or "")
                measured = _field_path(record, field) if field else None
                bound = expected_failure.get("value")
                failure_kind = str(expected_failure.get("type") or "")
                if failure_kind == "event_count_at_most":
                    count = sum(1 for candidate in records
                                if candidate.get("event") == failure_event and
                                _record_matches_where(
                                    candidate, expected_failure.get("where") or {}))
                    violates = count > int(expected_failure.get("maximum", 0))
                elif failure_kind == "event_field_count_at_most":
                    count = sum(1 for candidate in records
                                if candidate.get("event") == failure_event and
                                _record_matches_where(
                                    candidate, expected_failure.get("where") or {}) and
                                _field_path(candidate, field) ==
                                    expected_failure.get("equals"))
                    violates = (
                        count > int(expected_failure.get("maximum", 0)) and
                        measured == expected_failure.get("equals")
                    )
                elif failure_kind == "event_absent":
                    violates = True
                else:
                    violates = (
                        failure_kind == "event_field_all_at_most" and
                        isinstance(measured, (int, float)) and measured > bound
                    ) or (
                        failure_kind == "event_field_all_at_least" and
                        isinstance(measured, (int, float)) and measured < bound
                    ) or (
                        failure_kind == "event_field_at_least" and
                        isinstance(measured, (int, float)) and measured < bound
                    ) or (
                        failure_kind == "event_field_at_most" and
                        isinstance(measured, (int, float)) and measured > bound
                    ) or (
                        failure_kind == "event_field_equals" and
                        measured != expected_failure.get("equals")
                    )
                if violates and record.get("_journal_ref"):
                    failure_ref = record["_journal_ref"]
                    remember_supporting_record(record)
                    break
        first_divergence = {
            "stage": "assertion", "assertion_index": failed_index,
            "expected": first_assert_failure.get("expected"),
            "observed": first_assert_failure.get("actual"),
            "journal_references": ([failure_ref] if failure_ref else []) +
                [reference for reference in supporting_refs
                 if reference.get("event") == "scenario.assert"],
        }
    result = {
        "test_id": scenario_id,
        "scenario_revision": scenario.get("revision") or scenario.get("schema_version"),
        "request_id": request_id,
        "run_id": current.get("run_id", ""),
        "mode": current.get("launch_mode", desired_mode),
        "map": current.get("map", desired_map),
        "client_instance_id": "client-01",
        "server_instance_id": "server-01",
        "build_identity": {
            "build_id": build_identity.get("build_id") or current.get("running_build"),
            "artifact_id": build_identity.get("artifact_id"),
            "executable": build_identity.get("executable") or build_identity.get("path"),
            "sha256": build_identity.get("executable_sha256") or build_identity.get("sha256"),
            "source_generation": build_identity.get("source_generation"),
            "source_validation": build_identity.get("source_validation"),
        },
        "game_dll_identity": game_identity,
        "initial_state": {
            "configured": initial_state,
            "observed": observed_initial_state,
        },
        "seed": scenario.get("seed", launch_cfg.get("seed")),
        "expected_behavior": scenario.get("expected_behavior") or
            scenario.get("description", ""),
        "observed_behavior": {
            "assertions": results,
            "step_failures": step_failures,
            "execution_complete": execution_ok,
        },
        "verdict": verdict,
        "supporting_journal_references": supporting_refs,
        "supporting_event_records": supporting_event_records,
        "first_detected_divergence": first_divergence,
        "journal_paths": {
            "dev_loop": events_path,
            "client": current.get("client_journal_path"),
            "server": current.get("server_journal_path"),
        },
    }
    # Contract aliases requested by the RL handoff. Keep the richer keys above
    # so existing readers do not break; these are additive and map directly to
    # the compact result contract.
    scenario_file = str(getattr(args, "scenario_file", "") or "")
    result["build_id"] = result["build_identity"].get("build_id")
    # This compatibility alias describes the generation pinned by the run
    # manifest. Runtime-loaded identity is authoritative in loaded_by_process.
    result["game_generation"] = result["game_dll_identity"].get("generation")
    result["source_revision"] = result["build_identity"].get("source_generation")
    result["result"] = verdict
    result["expected"] = {
        "behavior": result["expected_behavior"],
        "assertions": [r.get("expected") for r in results],
    }
    result["observed"] = result["observed_behavior"]
    result["first_divergence"] = first_divergence
    result["evidence"] = supporting_refs
    result["reproduction"] = {
        "scenario_file": scenario_file,
        "run_id": result["run_id"],
        "map": result["map"],
        "command": (f"python devscripts/dev-loop.py --scenario-file {scenario_file}"
                    if scenario_file else ""),
    }
    result["map_requirement"] = map_requirement
    if isolated_test_run is not None:
        result["cleanup"] = isolated_cleanup.get("result")
        if isolated_cleanup.get("registered"):
            cleanup_owned_test_run()
            import atexit as _atexit_cleanup
            _atexit_cleanup.unregister(cleanup_owned_test_run)
            result["cleanup"] = isolated_cleanup.get("result")
    perf_gate = None
    if focus_stop is not None:
        focus_stop.set()
        if focus_thread is not None:
            focus_thread.join(timeout=3)
        _append_journal_event(events_path, "dev-loop.perf-gate.focus", dict(focus_state),
                              "launch-side client focus guard for a focused acceptance run",
                              request_id)
        print(f"[DEV FOCUS] focused_once={bool((focus_state or {}).get('focused_once_utc'))} "
              f"refocuses={(focus_state or {}).get('refocuses')} "
              f"title={(focus_state or {}).get('title')}")
    if perf_cfg is not None:
        stop_visible_sampler(sampler_process)
        perf_gate = run_perf_gate_hook(run_dir, str(perf_cfg["scene"]),
                                       events_path, request_id, scenario_id)
        if focus_state is not None:
            perf_gate["focus"] = dict(focus_state)
        result["perf_gate"] = perf_gate
        print(f"[DEV PERF GATE] status={perf_gate['status']} "
              f"report={perf_gate.get('report_path') or '-'}")
        print(f"[DEV PERF GATE] {perf_gate.get('line', '')}")
    result_dir = run_dir / "scenario-results"
    safe_test_id = re.sub(r"[^A-Za-z0-9_.-]+", "_", scenario_id).strip("._") or "scenario"
    result_path = result_dir / f"{safe_test_id}-{request_id}.json"
    try:
        result_dir.mkdir(parents=True, exist_ok=True)
        temporary_result = result_path.with_suffix(result_path.suffix + ".tmp")
        temporary_result.write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
        os.replace(temporary_result, result_path)
    except OSError as error:
        result["result_write_error"] = str(error)
        print("[DEV SCENARIO RESULT] " + json.dumps(result, separators=(",", ":")))
        print(f"[DEV SCENARIO] unable to write compact result: {error}", file=sys.stderr)
        return 1

    print(f"[DEV SCENARIO] id={scenario_id} passed={final_passed} "
          f"execution_complete={execution_ok} assertions={len(results)}"
          + (f" perf_gate={perf_gate['status']}" if perf_gate else ""))
    print(f"[DEV SCENARIO] events={_terminal_file_link(events_path)}")
    print(f"[DEV SCENARIO RESULT] verdict={verdict} result={result_path}")
    if args.json:
        print(json.dumps(result, indent=2))
    exit_code = 0 if final_passed else 1
    if perf_gate is not None:
        if perf_gate["status"] == "FAIL":
            exit_code = 1
        elif perf_gate["status"] == "INCONCLUSIVE" and exit_code == 0:
            exit_code = 2
    return exit_code


# ── Process identity, watchdog/daemon ensure, and the visible dashboard ───────


def pid_alive(pid: int) -> bool:
    """Cross-platform liveness that never signals the target process."""
    return _process_pid_alive(pid)


def _lock_pid(path: Path) -> int:
    try:
        return int(path.read_text(encoding="ascii").strip() or "0")
    except (OSError, ValueError):
        return 0


def watcher_pid() -> int:
    return _lock_pid(WATCH_LOCK_PATH)


def daemon_lock_pid() -> int:
    return _lock_pid(LOCK_PATH)


def dashboard_pid() -> int:
    pid = _lock_pid(DASHBOARD_LOCK_PATH)
    if os.name == "nt":
        # The PID file is a fast path, but a reused PID must not masquerade as
        # this checkout's dashboard in Task Manager or suppress a real start.
        existing = existing_dashboard_pid()
        if existing:
            return existing
        if pid and pid_alive(pid):
            identity = windows_process_identity(pid, fresh=True) or {}
            command_line = str(identity.get("command_line") or "").replace("/", "\\").lower()
            script = str(DEV_LOOP_SCRIPT).replace("/", "\\").lower()
            if script in command_line and (
                    "--dashboard" in command_line
                    or "--dev-loop-role=dashboard" in command_line
                    or "--dev-loop-role dashboard" in command_line):
                return pid
        return 0
    return pid if pid and pid_alive(pid) else 0


def process_image_name() -> str:
    return os.path.basename(sys.executable) or "python.exe"


def read_watch_state() -> dict:
    try:
        value = read_json(WATCH_STATE_PATH)
    except (OSError, json.JSONDecodeError):
        value = None
    return value if isinstance(value, dict) else {}


def send_control_request(port, token: str, payload: dict, timeout: float = 5.0,
                         diagnostics: dict | None = None):
    if not port or not token:
        if diagnostics is not None:
            diagnostics.update(phase="precheck", error="missing control endpoint")
        return None
    phase = "connect"
    try:
        with socket.create_connection(("127.0.0.1", int(port)), timeout=timeout) as connection:
            phase = "send"
            connection.sendall((json.dumps(payload) + "\n").encode("utf-8"))
            phase = "receive"
            response = receive_control_message(connection)
        if diagnostics is not None:
            diagnostics.update(phase="complete" if response.get("accepted") else "auth",
                               error=response.get("error", ""))
        return response
    except (OSError, ValueError, UnicodeError) as error:
        if diagnostics is not None:
            diagnostics.update(phase=phase, error=f"{type(error).__name__}: {error}")
        return None


def daemon_control_ready(current: dict | None, timeout: float = 2.0) -> bool:
    """Use the small authenticated health response for readiness."""
    current = current or {}
    diagnostics = {}
    response = send_control_request(current.get("control_port"), current.get("control_token"),
                                    {"token": current.get("control_token"), "action": "health"},
                                    timeout=timeout, diagnostics=diagnostics)
    health = (response or {}).get("health") or {}
    if (response and response.get("accepted")
            and str(health.get("daemon_pid")) == str(current.get("daemon_pid"))
            and current.get("daemon_pid")):
        return True
    print(f"[DEV CONTROL] health unavailable phase={diagnostics.get('phase', 'unknown')} "
          f"error={diagnostics.get('error') or 'daemon PID mismatch or missing health'}",
          file=sys.stderr)
    return False


def request_daemon_status(current: dict, timeout: float = 2.0):
    port = current.get("control_port")
    token = current.get("control_token")
    if not port or not token:
        return None
    response = send_control_request(port, token, {
        "token": token,
        "action": "status",
        "request_id": f"status-{uuid.uuid4().hex[:8]}",
    }, timeout=timeout)
    if response and response.get("accepted") and isinstance(response.get("state"), dict):
        return response["state"]
    return None


def _detached_flags() -> int:
    if os.name != "nt":
        return 0
    return (hidden_creationflags()
            | getattr(subprocess, "CREATE_NEW_PROCESS_GROUP", 0))


def _spawn_detached(args: list[str], log_path: Path, *, minimized: bool = False) -> int:
    DEV_ROOT.mkdir(parents=True, exist_ok=True)
    try:
        startupinfo = hidden_startupinfo()
        if minimized and os.name == "nt" and startupinfo is not None:
            startupinfo.dwFlags |= subprocess.STARTF_USESHOWWINDOW
            startupinfo.wShowWindow = 7  # SW_SHOWMINNOACTIVE
        with open(log_path, "a", encoding="utf-8") as sink:
            process = subprocess.Popen(
                args, cwd=str(ROOT), stdout=sink, stderr=subprocess.STDOUT,
                creationflags=_detached_flags(), startupinfo=startupinfo, close_fds=True)
    except OSError:
        return 0
    return process.pid


def start_watchdog_detached(profile: str, launch_mode, visibility: str) -> int:
    args = [sys.executable, str(WATCH_SCRIPT), "--dev-loop-role=watchdog",
            "--profile", str(profile)]
    if launch_mode is not None:
        args += ["--launch-mode", str(launch_mode)]
    args.append("--headless" if visibility == "headless" else "--visible")
    return _spawn_detached(args, WATCH_LOG_PATH)


def restart_verified_watcher(profile: str, launch_mode, visibility: str) -> tuple[bool, str]:
    """Restart the watcher alone, retaining the daemon and all game processes."""
    from dev_loop.watcher_behavior import allow_restart_while_game_running
    current = read_current_run() or {}
    if current.get("run_alive") and not allow_restart_while_game_running():
        return False, "watcher restart while game is running is disabled"
    try:
        import psutil
    except ImportError as error:
        return False, f"watcher identity unavailable: {error}"
    try:
        pid = watcher_pid()
        if not pid:
            return False, "no watcher lock; use --ensure-running"
        process = psutil.Process(pid)
        args = process.cmdline()
        cwd = Path(process.cwd())
        script = WATCH_SCRIPT.resolve()
        matching_script = any(
            (Path(arg) if Path(arg).is_absolute() else cwd / arg).resolve() == script
            for arg in args[1:] if arg.lower().endswith("dev-loop-watch.py"))
        if not matching_script or "--dev-loop-role=watchdog" not in args:
            return False, f"PID {pid} is not the verified checkout watcher"
        process.terminate()
        process.wait(timeout=10)
        if watcher_pid() == pid:
            WATCH_LOCK_PATH.unlink(missing_ok=True)
        elif watcher_pid():
            return False, "another watcher acquired the lock"
        started = start_watchdog_detached(profile, launch_mode, visibility)
        if not started:
            return False, "could not start replacement watcher"
        deadline = time.monotonic() + 10
        while time.monotonic() < deadline:
            if watcher_pid() == started:
                return True, f"watcher {pid} replaced by {started}; daemon and game preserved"
            time.sleep(0.2)
        return False, f"replacement watcher {started} did not acquire its lock"
    except (OSError, ValueError, psutil.Error) as error:
        return False, f"watcher identity or restart unavailable: {error}"


def start_daemon_detached(profile: str, launch_mode, visibility: str) -> int:
    args = [sys.executable, str(DEV_LOOP_SCRIPT), "--daemon",
            "--dev-loop-role=daemon", "--profile", str(profile)]
    if launch_mode is not None:
        args += ["--launch-mode", str(launch_mode)]
    args.append("--headless" if visibility == "headless" else "--visible")
    return _spawn_detached(args, DAEMON_LOG_PATH)


def start_dashboard_detached(profile: str, launch_mode, visibility: str, *, minimized: bool = True) -> int:
    # Serialize dashboard startup across command processes. The child also
    # takes a lifetime lock, so a launcher race cannot leave two dashboard
    # windows running for this checkout.
    start_lock = _acquire_file_lock(DASHBOARD_START_LOCK_PATH)
    if start_lock is None:
        deadline = time.monotonic() + 5.0
        while time.monotonic() < deadline:
            existing = dashboard_pid()
            if existing:
                return existing
            time.sleep(0.05)
        return 0
    try:
        existing = dashboard_pid()
        if existing:
            return existing
        args = [sys.executable, str(DEV_LOOP_SCRIPT),
                "--dev-loop-role=dashboard", "--profile", str(profile),
                "--no-terminal-relaunch"]
        if minimized:
            args.append("--start-minimized")
        if launch_mode is not None:
            args += ["--launch-mode", str(launch_mode)]
        args.append("--headless" if visibility == "headless" else "--visible")
        started = _spawn_detached(args, DASHBOARD_LOG_PATH, minimized=minimized)
        if not started:
            return 0
        # Give the dashboard time to acquire its lifetime lock and publish its
        # PID before another command process checks whether it exists.
        deadline = time.monotonic() + 5.0
        while time.monotonic() < deadline:
            owner = dashboard_pid()
            if owner:
                return owner
            if not pid_alive(started):
                return started
            time.sleep(0.05)
        return started
    finally:
        _release_file_lock(start_lock)


def dashboard_policy() -> dict:
    try:
        value = json.loads(DASHBOARD_POLICY_PATH.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError):
        value = {}
    if not isinstance(value, dict):
        value = {}
    return {
        "required": bool(value.get("required", True)),
        "path": str(DASHBOARD_POLICY_PATH),
    }


def set_dashboard_required(required: bool) -> dict:
    payload = {
        "required": bool(required),
        "updated_utc": datetime.datetime.now(
            datetime.timezone.utc).isoformat(
                timespec="milliseconds").replace("+00:00", "Z"),
    }
    DASHBOARD_POLICY_PATH.parent.mkdir(parents=True, exist_ok=True)
    temporary = DASHBOARD_POLICY_PATH.with_suffix(".tmp")
    temporary.write_text(json.dumps(payload, indent=2) + "\n",
                         encoding="utf-8", newline="\n")
    os.replace(temporary, DASHBOARD_POLICY_PATH)
    return {"required": payload["required"],
            "path": str(DASHBOARD_POLICY_PATH)}


def ensure_dashboard(profile: str, launch_mode, visibility: str) -> int:
    try:
        if ROOT.resolve() != COORDINATOR_ROOT.resolve():
            return 0
    except OSError:
        return 0
    if not dashboard_policy()["required"]:
        return 0
    existing = dashboard_pid()
    if existing:
        return existing
    return start_dashboard_detached(profile, launch_mode, visibility)


def _acquire_file_lock(path: Path):
    """Acquire a non-blocking OS lock on a repository-local file."""
    path.parent.mkdir(parents=True, exist_ok=True)
    handle = open(path, "a+b")
    try:
        handle.seek(0, os.SEEK_END)
        if handle.tell() == 0:
            handle.write(b"\0")
            handle.flush()
        handle.seek(0)
        if os.name == "nt":
            import msvcrt
            msvcrt.locking(handle.fileno(), msvcrt.LK_NBLCK, 1)
        else:
            import fcntl
            fcntl.flock(handle.fileno(), fcntl.LOCK_EX | fcntl.LOCK_NB)
        return handle
    except (OSError, ImportError):
        handle.close()
        return None


def _release_file_lock(handle) -> None:
    if handle is None:
        return
    try:
        handle.seek(0)
        if os.name == "nt":
            import msvcrt
            msvcrt.locking(handle.fileno(), msvcrt.LK_UNLCK, 1)
        else:
            import fcntl
            fcntl.flock(handle.fileno(), fcntl.LOCK_UN)
    except (OSError, ImportError):
        pass
    finally:
        handle.close()


def wait_for_daemon_ready(timeout: float):
    deadline = time.time() + timeout
    while time.time() < deadline:
        current = read_current_run() or {}
        if daemon_control_ready(current, timeout=DAEMON_READY_STATUS_TIMEOUT_SECONDS):
            return current
        time.sleep(0.5)
    return None


def has_fresh_daemon_heartbeat(current: dict | None, max_age: float = 15.0) -> bool:
    if not current or not current.get("daemon_pid"):
        return False
    if current.get("status") in ("stopped", "stop_requested"):
        return False
    try:
        stamp = datetime.datetime.fromisoformat(
            str(current.get("loop_heartbeat_utc") or "").replace("Z", "+00:00"))
        age = (datetime.datetime.now(datetime.timezone.utc) - stamp).total_seconds()
        return 0 <= age <= max_age
    except (ValueError, TypeError):
        return False


def ensure_running(profile: str, launch_mode, visibility: str,
                   open_dashboard: bool = True):
    """Ensure exactly one watchdog and one daemon, then return the ready state.

    Duplicates are impossible: the watchdog and daemon each hold a lock, and
    this only starts a process when the corresponding owner PID is absent.

    An explicit start also clears any prior explicit-shutdown intent so the
    watchdog resumes keeping a daemon alive (spec section 19.4).
    """
    # A mode-2 lane is an independent daemon/build/runtime owner, not a second
    # dashboard owner. Only the coordinator checkout may open the shared view.
    try:
        open_dashboard = bool(open_dashboard and
                              ROOT.resolve() == COORDINATOR_ROOT.resolve())
    except OSError:
        open_dashboard = False
    events: list[dict] = []
    current = read_current_run()
    if has_fresh_daemon_heartbeat(current):
        if daemon_control_ready(current, timeout=2.0):
            if open_dashboard:
                started = ensure_dashboard(profile, launch_mode, visibility)
                if started:
                    events.append({"action": "dashboard_ensure", "pid": started,
                                   "ok": True})
            return current, events
        print("[DEV CONTROL] fresh daemon heartbeat but control endpoint is unreachable; "
              "refusing to start a duplicate", file=sys.stderr)
        return None, events
    clear_stop_intent()
    existing_daemons = existing_dev_loop_pids()
    if existing_daemons:
        # A lock file can be missing or stale while an older/mixed-interpreter
        # daemon is still alive. Never create a second stack just because the
        # lock is absent; adopt the live daemon when its control socket works.
        current = wait_for_daemon_ready(DAEMON_READY_TIMEOUT_SECONDS)
        if current is not None:
            return current, events
        print(
            "[DEV CONTROL] live dev-loop daemon(s) found without a responsive "
            f"control endpoint: {existing_daemons}; refusing to start a duplicate",
            file=sys.stderr,
        )
        return None, events
    wpid = watcher_pid()
    if not (wpid and pid_alive(wpid)):
        started = start_watchdog_detached(profile, launch_mode, visibility)
        events.append({"action": "watchdog_start", "pid": started, "ok": bool(started)})
    # Give the watchdog a short chance to start the daemon, then use the
    # daemon lock as the idempotency gate for a direct fallback start. If the
    # watchdog races us, only one process can own that lock.
    current = wait_for_daemon_ready(min(3.0, DAEMON_READY_TIMEOUT_SECONDS))
    if current is None:
        dpid = daemon_lock_pid()
        if not (dpid and pid_alive(dpid)):
            started = start_daemon_detached(profile, launch_mode, visibility)
            events.append({"action": "daemon_start", "pid": started, "ok": bool(started)})
        current = wait_for_daemon_ready(DAEMON_READY_TIMEOUT_SECONDS)
    if open_dashboard:
        started = ensure_dashboard(profile, launch_mode, visibility)
        if started:
            events.append({"action": "dashboard_ensure", "pid": started,
                           "ok": True})
    return current, events


_COMMAND_DONE_EVENTS = (
    "terminal.command.completed",
    "terminal.command.unknown",
    "dev-loop.command.invalid",
    "scenario.step",
)


def wait_for_command_result(events_path, request_id: str, timeout: float,
                            start_offset: int | None = None) -> dict:
    """Wait for the client to execute a queued command; return a summary.

    `events_path` may be one journal or a list. Delivery is recorded in the
    dev-loop journal while execution is recorded in the client journal, so the
    caller normally passes both.
    """
    result = {"delivered": False, "completed": False, "event": "", "tick": None,
              "reason": ""}
    paths = events_path if isinstance(events_path, (list, tuple)) else [events_path]
    paths = [str(path) for path in paths if path]
    if not paths or not request_id:
        return result
    cursors = [_JournalCursor(path) for path in paths]
    deadline = time.time() + timeout
    while time.time() < deadline:
        for cursor in cursors:
            for record in cursor.read():
                if not _record_request_id(record).startswith(request_id):
                    continue
                name = str(record.get("event", ""))
                if name == "dev-loop.command.delivered":
                    result["delivered"] = True
                if name in _COMMAND_DONE_EVENTS:
                    result["completed"] = True
                    result["event"] = name
                    result["tick"] = record.get("tick")
                elif name == "dev-loop.control":
                    fields = record.get("fields") if isinstance(record.get("fields"), dict) else {}
                    status = str(fields.get("status", ""))
                    if status in ("rejected", "queue_rejected", "scenario_rejected"):
                        result["completed"] = True
                        result["event"] = name
                        result["reason"] = str(fields.get("message", ""))
        if result["completed"]:
            return result
        time.sleep(0.2)
    return result


def _duration_text(seconds) -> str:
    return format_duration(seconds)


def _build_label(executable, artifact_id=None) -> str:
    """Show an artifact ID even when launched through a stable path."""
    if artifact_id is not None:
        return str(artifact_id)
    if not executable:
        return "-"
    parts = Path(str(executable)).parts
    if "builds" in parts:
        index = parts.index("builds")
        if index + 1 < len(parts):
            return parts[index + 1]
    return os.path.basename(str(executable)) or "-"


def _last_arg_value(args: list[str], name: str) -> str:
    value = ""
    for index, arg in enumerate(args[:-1]):
        if arg == name:
            value = args[index + 1]
    return value


def _effective_launch_identity(args: list[str]) -> dict:
    """Resolve the values the server will actually use, last flag wins."""
    npcs = 0
    for index, arg in enumerate(args):
        if arg == "--no-npcs":
            npcs = 0
        elif arg == "--npcs" and index + 1 < len(args):
            try:
                npcs = int(args[index + 1])
            except ValueError:
                npcs = 0
    return {
        "map": _last_arg_value(args, "--map"),
        "mode": _last_arg_value(args, "--mode"),
        "gamemode": _last_arg_value(args, "--gamemode"),
        "weapon_set": _last_arg_value(args, "--weapon-set"),
        "npcs": npcs,
    }


def _recent_activity(events_path: str, limit: int = 10) -> list[str]:
    if not events_path:
        return []
    try:
        with open(events_path, "rb") as handle:
            handle.seek(0, os.SEEK_END)
            size = handle.tell()
            tail_bytes = min(size, 64 * 1024)
            handle.seek(size - tail_bytes)
            tail = handle.read(tail_bytes).decode("utf-8", errors="replace")
        lines = tail.splitlines()
        if size > tail_bytes and lines:
            lines = lines[1:]
        lines = lines[-300:]
    except OSError:
        return []
    found: list[str] = []
    for line in reversed(lines):
        line = line.strip()
        if not line:
            continue
        try:
            record = json.loads(line)
        except json.JSONDecodeError:
            continue
        name = str(record.get("event", ""))
        lowered_name = name.lower()
        if not (name.startswith("dev-loop.") or name.startswith("scenario.")
                or "hot" in lowered_name or "reload" in lowered_name):
            continue
        fields = record.get("fields") if isinstance(record.get("fields"), dict) else {}
        reason = str(fields.get("reason") or fields.get("message") or "")
        command = str(fields.get("command") or "")
        client_id = str(fields.get("client_id") or "")
        source = str(record.get("source") or "runtime")
        detail = reason
        if command:
            detail = f"AI command client={client_id or 'primary'} cmd=\"{command}\" result={reason}"
        found.append(f"{record.get('wall_time', '')} [{source}] {name} {detail}".strip()[:240])
        if len(found) >= limit:
            break
    return list(reversed(found))


DASHBOARD_CONTROLS_LINE = (
    "Controls : [1] launch latest  [2] launch mode  [B] build ready batch  [V] client visible/headless  "
    "[A] auto-restart  [Q] stop daemon  [X] close view  [P] freeze  [R] resume"
)


def _storage_limit_text() -> str:
    try:
        raw = json.loads((ROOT / "config" / "debuglogger.json").read_text(encoding="utf-8"))
        limits = raw.get("storage_limits") or {}
        per_segment = int(limits.get("per_segment_bytes", 100000000))
        total = int(limits.get("total_log_tree_bytes", 1000000000))
        return f"segment<={per_segment} tree<={total}"
    except (OSError, ValueError, TypeError):
        return "segment<=100000000 tree<=1000000000"


def _journal_usage_text(events_path: str) -> str:
    try:
        size = Path(events_path).stat().st_size
        return f"active journal {size:,} bytes; {_storage_limit_text()}"
    except OSError:
        return f"active journal unavailable; {_storage_limit_text()}"


def _scenario_state(events_path: str) -> dict:
    if not events_path:
        return {"id": "-", "state": "No scenario recorded", "verdict": "—",
                "frame": "—", "tick": "—", "checkpoint": "—", "build_id": "—",
                "complete": "unknown", "journal": "(none)"}
    try:
        active = Path(events_path)
        size = active.stat().st_size
        with open(active, "rb") as journal:
            journal.seek(max(0, size - 262144))
            lines = journal.read().decode("utf-8", errors="replace").splitlines()
    except OSError:
        return {"id": "-", "state": "Journal unavailable", "verdict": "UNKNOWN",
                "frame": "—", "tick": "—", "checkpoint": "—", "build_id": "—",
                "complete": "unknown", "journal": events_path}
    result = {"id": "-", "state": "No scenario recorded", "verdict": "—",
              "frame": "—", "tick": "—", "checkpoint": "—", "build_id": "—",
              "checkpoint_progress": "—", "map": "—", "complete": "unknown",
              "journal": events_path}
    for line in reversed(lines):
        try:
            record = json.loads(line)
        except (ValueError, TypeError):
            continue
        event = str(record.get("event") or "")
        fields = record.get("fields") if isinstance(record.get("fields"), dict) else {}
        if not (event.startswith("scenario.") or event == "bookmark.created"):
            continue
        scenario_id = str(fields.get("scenario_id") or record.get("correlation_id") or "-")
        if result["id"] != "-" and scenario_id != "-" and scenario_id != result["id"]:
            continue
        if result["id"] == "-" or fields.get("scenario_id") or record.get("correlation_id"):
            result["id"] = scenario_id
        if result["state"] == "No scenario recorded":
            result["state"] = event
        for key, candidates in {
            "frame": ("frame", "frame_index", "frame_count", "completed_frames"),
            "tick": ("server_tick", "client_tick", "tick"),
            "checkpoint": ("checkpoint_id", "bookmark_number", "checkpoint"),
            "build_id": ("build_id",),
            "checkpoint_progress": ("checkpoint_index", "checkpoint_count"),
            "map": ("map", "map_name"),
        }.items():
            value = next((fields[name] for name in candidates if fields.get(name) is not None), None)
            if value is not None and result[key] == "—":
                result[key] = str(value)
        if event in ("scenario.record.started", "scenario.playback.started"):
            result["verdict"] = "RUNNING"
            result["complete"] = "in progress"
        elif event.endswith((".completed", ".failed", ".invalid")) or event == "scenario.playback.stopped":
            failed = any(word in event for word in ("failed", "invalid")) or event == "scenario.playback.stopped"
            complete = fields.get("valid", fields.get("complete", not failed))
            result["verdict"] = "FAIL" if failed or complete is False else "PASS"
            result["complete"] = "incomplete" if failed or complete is False else "complete"
            break
        elif result["verdict"] == "—" and event not in (
                "scenario.record.stopped", "bookmark.created"):
            result["verdict"] = "RUNNING"
            result["complete"] = "in progress"
        elif fields.get("valid") is False or fields.get("complete") is False:
            result["verdict"] = "INCOMPLETE"
            result["complete"] = "incomplete"
            break
    return result


def _scenario_state_text(events_path: str) -> str:
    scenario = _scenario_state(events_path)
    return (f"scenario={scenario['id']} state={scenario['state']} "
            f"verdict={scenario['verdict']} frame={scenario['frame']} "
            f"tick={scenario['tick']} build={scenario['build_id']} "
            f"journal={scenario['journal']}")


def _dashboard_lines(state: dict, watch: dict, role_pids: dict, view_status: str,
                     recent: list[str], picker: dict | None = None) -> list[str]:
    client_pids = state.get("client_pids") or []
    server_alive = state.get("server_alive")
    run_id = state.get("run_id") or "-"
    build_phase = str(state.get("build_status") or "-")
    build_failed = any(
        token in build_phase
        for token in ("fail", "reject", "blocked", "missing", "invalid", "error")
    )
    auto_restart = "ON" if state.get("auto_restart") else "OFF"
    lines = [
        f"MiMITA Dev Loop Dashboard — {ROOT}",
        f"Watchdog : {ROLE_NAMES['watchdog']}  pid={role_pids.get('watchdog') or '-'}  "
        f"img={process_image_name()}  role=watchdog  restarts={watch.get('restarts', 0)}  {WATCH_SCRIPT}",
        f"Daemon   : {ROLE_NAMES['daemon']}  pid={role_pids.get('daemon') or '-'}  "
        f"img={process_image_name()}  role=daemon  {DEV_LOOP_SCRIPT}",
        f"Dashboard: {ROLE_NAMES['dashboard']}  pid={os.getpid()}  img={process_image_name()}  role=dashboard",
        f"Settings : auto-restart={auto_restart}  next-launch={state.get('launch_visibility') or '-'}  "
        f"mode={state.get('launch_mode') or '-'}({state.get('launch_mode_name') or '-'})",
        f"Heartbeat: updated={state.get('updated_at') or '-'}",
        f"Build    : phase={build_phase} {'FAIL' if build_failed else ''}  "
        f"active-source={state.get('active_build_generation') if state.get('active_build_generation') is not None else '-'}  "
        f"queued={'yes' if state.get('build_pending') else 'no'}  "
        f"latest={state.get('latest_successful_build_id') or state.get('latest_successful_build') or '-'}@{state.get('latest_successful_source_generation', '-')}  "
        f"stale={state.get('latest_build_stale')}  "
        f"elapsed={DevLoop._duration_text(state.get('active_build_elapsed_seconds'))}",
        f"Build policy: Mode {3 if state.get('build_trigger_mode', 'batch') == 'batch' else 1} "
        f"{state.get('build_trigger_mode', 'batch')}  pending={state.get('batch_pending')} "
        f"targets={state.get('batch_targets') or '-'} "
        f"files={len(state.get('batch_changed_paths') or [])} "
        f"active={(state.get('active_batch') or {}).get('request_id') or '-'}",
        f"Build detail: {state.get('active_build_detail') or state.get('last_build_result') or '-'}",
        *[f"Build output: {line}" for line in (state.get('build_output_tail') or [])[-2:]],
        f"Runtime  : build={state.get('running_build_id') or state.get('running_build') or '-'}  match={state.get('builds_match')}",
        f"Server   : {'alive' if server_alive else 'dead'}  pid={state.get('server_pid') or '-'}  "
        f"uptime={_duration_text(state.get('server_uptime_seconds'))}  "
        f"build={_build_label(state.get('server_executable'), (state.get('run_metadata') or {}).get('build_id') or (state.get('run_metadata') or {}).get('artifact_id') or (state.get('run_metadata') or {}).get('build_number'))}  "
        f"room={state.get('room_code') or 'waiting'}",
        f"Client   : {'alive' if client_pids else 'dead'}  pids={client_pids or '-'}  "
        f"uptime={_duration_text(state.get('client_uptime_seconds'))}",
        f"Run      : id={run_id}  mode={state.get('launch_mode')}({state.get('launch_mode_name') or '-'})  "
        f"visibility={state.get('launch_visibility') or '-'}  map={state.get('map') or '-'}",
        f"Last     : {state.get('message') or '-'}",
        f"Journal  : {state.get('events_path') or '(none)'}",
        f"Limits   : {_storage_limit_text()}",
        f"Scenario : {_scenario_state_text(str(state.get('events_path') or ''))}",
        f"Log use  : {_journal_usage_text(str(state.get('events_path') or ''))}",
        f"View     : {view_status}",
        DASHBOARD_CONTROLS_LINE,
        "Recent   :",
    ]
    lines += [f"           {item}" for item in (recent or ["(no recent dev-loop activity)"])]
    if picker and picker.get("open"):
        lines.append("Picker   : type a mode number, Enter selects, Esc cancels")
        for mode_id, name in picker.get("modes", []):
            selected = " (selected)" if mode_id == str(state.get("launch_mode")) else ""
            lines.append(f"           {mode_id} = {name}{selected}")
        lines.append(f"           input: {picker.get('input', '')}_")
    return lines


def _plain_signature(lines: list[str]) -> tuple[str, ...]:
    """Signature that ignores volatile uptime/heartbeat churn for the fallback."""
    signature = []
    for line in lines:
        if line.startswith("Heartbeat"):
            continue
        parts = line.split("uptime=")
        if len(parts) > 1:
            tail = parts[1]
            tail = tail.split(" ", 1)[1] if " " in tail else ""
            line = parts[0] + "uptime=-" + ((" " + tail) if tail else "")
        signature.append(line)
    return tuple(signature)


def _dashboard_control(current: dict, action: str, **fields):
    """Send one authenticated dashboard control request to the daemon."""
    port = current.get("control_port")
    token = current.get("control_token")
    if (not port or not token) and action not in _MANUAL_BUILD_ACTIONS:
        return None
    payload = {
        "token": token,
        "action": action,
        "requested_by": "dashboard",
        "request_id": f"dashboard-{uuid.uuid4().hex[:8]}",
    }
    payload.update(fields)
    if action in _MANUAL_BUILD_ACTIONS:
        retry = BuildControlRetry(action, payload["request_id"])
        ready = retry.prepare(read_current_run)
        return retry.send(ready, payload, read_current_run) if ready else None
    return send_control_request(port, token, payload, timeout=5.0)


def _read_dashboard_key():
    if os.name == "nt":
        try:
            import msvcrt

            if msvcrt.kbhit():
                return msvcrt.getwch().lower()
        except (ImportError, OSError):
            return None
        return None
    try:
        import select

        ready, _, _ = select.select([sys.stdin], [], [], 0)
        if ready:
            return sys.stdin.read(1).lower()
    except (OSError, ValueError):
        return None
    return None


def run_dashboard(args: argparse.Namespace) -> int:
    if ROOT.resolve() != COORDINATOR_ROOT.resolve():
        # Even an explicit dashboard request from a mode-2 lane attaches to
        # its daemon without creating a second visible window.
        args.ensure_running = True
        args.no_dashboard = True
        return run_control_client(args)
    try:
        from dev_loop import terminal as term
    except ImportError:
        term = None

    title = f"MiMITA totally sick and epic Dashboard;;;; {ROOT.name}"
    # One dashboard per checkout. A normal/scripted invocation attaches or
    # renders in place; only an explicit opt-in may create a Windows Terminal
    # window. This prevents repeated Python windows from taking over the desk.
    if (term is not None and args.relaunch_terminal and
            not args.no_terminal_relaunch and not existing_dashboard_pid()):
        if term.relaunch_in_windows_terminal(title):
            return 0
    # Acquire after any terminal handoff, so the original process does not
    # hold the singleton lock while the replacement dashboard starts.
    dashboard_instance_lock = _acquire_file_lock(
        DEV_ROOT / "dev-loop-dashboard-instance.lock")
    if dashboard_instance_lock is None:
        return 0
    if term is not None:
        term.enable_virtual_terminal()
        term.set_title(title)
    ansi = bool(term is not None and term.supports_ansi())

    current, ensure_events = ensure_running(
        args.profile, args.launch_mode, args.launch_visibility or "visible",
        open_dashboard=False)
    try:
        DASHBOARD_LOCK_PATH.parent.mkdir(parents=True, exist_ok=True)
        DASHBOARD_LOCK_PATH.write_text(str(os.getpid()), encoding="ascii")
    except OSError:
        pass
    role_pids = {"watchdog": watcher_pid(), "daemon": daemon_lock_pid(),
                 "dashboard": os.getpid()}
    events_path = str((current or {}).get("events_path") or "")
    _append_journal_event(events_path, "dev-loop.dashboard.attach", {
        "dashboard_pid": os.getpid(),
        "watchdog_pid": role_pids["watchdog"],
        "daemon_pid": role_pids["daemon"],
        "ansi": ansi,
        "ensure": ensure_events,
    }, "dashboard attached to dev-loop daemon status", "dashboard")

    frozen = False
    frozen_since = "-"
    view_status = "live"
    prev_count = 0
    frames = 0
    last_plain_signature = None
    picker = {"open": False, "input": "", "modes": []}
    dashboard_restart_requested = False
    # Optional scripted key source for automated validation
    # (MIMITA_DASHBOARD_KEYS="1,v,a,2,3,ENTER,q"). Each frame consumes one key
    # through the same handler as a real keypress.
    key_script = os.environ.get("MIMITA_DASHBOARD_KEYS", "")
    scripted_keys: list[str] | None = None
    if key_script:
        scripted_keys = [
            {"ENTER": "\r", "ESC": "\x1b", "BS": "\b"}.get(token.strip().upper(), token.strip())
            for token in key_script.split(",") if token.strip()
        ]

    def render(state: dict) -> None:
        nonlocal prev_count, last_plain_signature
        recent = _recent_activity(events_path)
        lines = _dashboard_lines(state, read_watch_state(), role_pids, view_status,
                                 recent, picker)
        if ansi:
            if prev_count:
                sys.stdout.write(f"\x1b[{prev_count}A")
            for line in lines:
                sys.stdout.write("\x1b[2K" + _rainbowize(line) + "\n")
            sys.stdout.flush()
            prev_count = len(lines)
        else:
            signature = _plain_signature(lines)
            if last_plain_signature is None or signature != last_plain_signature:
                for line in lines:
                    sys.stdout.write(line + "\n")
                sys.stdout.flush()
            last_plain_signature = signature

    def next_key():
        if scripted_keys is None:
            return _read_dashboard_key(), False
        if scripted_keys:
            return scripted_keys.pop(0), False
        return None, True

    def control(state: dict, action: str, **fields) -> dict | None:
        nonlocal current, view_status
        current = read_current_run() or current or {}
        view_status = f"{action} sending"
        render(current)
        response = _dashboard_control(current, action, **fields)
        ok = bool(response and response.get("accepted"))
        if not ok:
            problem = (response or {}).get("error") or "daemon unavailable"
            view_status = f"{action} not accepted: {problem}"
        else:
            if isinstance(response.get("state"), dict):
                current = response["state"]
            view_status = f"{action} accepted"
        return response

    def snapshot() -> dict:
        return request_daemon_status(current, timeout=0.25) if isinstance(current, dict) and current else None

    checkout_states: dict[str, dict] = {"main": current or {}}
    daemon_inventory_cache = {"expires_at": 0.0, "pids": None, "error": ""}

    def collect_checkout_states(main_state: dict | None = None) -> list[dict]:
        """Read the coordinator and lane snapshots without waking lane daemons."""
        nonlocal current
        prior = current if isinstance(current, dict) else {}
        current = (main_state if isinstance(main_state, dict)
                   else read_current_run() or prior)
        checkout_states.clear()
        checkout_states["main"] = current
        rows = [{"checkout_id": "main", "name": "Main checkout",
                 "available": bool(current), "state": current}]
        registry = COORDINATOR_ROOT / ".dev" / "agent-lanes"
        if not registry.is_dir():
            return rows
        for metadata_path in sorted(registry.glob("*.json")):
            try:
                metadata = read_json(resolve_within(
                    COORDINATOR_ROOT, metadata_path, label="lane metadata", must_exist=True))
                if not isinstance(metadata, dict):
                    continue
                lane_id = str(metadata.get("lane_id") or metadata_path.stem)
                if not lane_id or not re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9_-]{0,47}", lane_id):
                    continue
                worktree = resolve_within(
                    COORDINATOR_ROOT, Path(str(metadata.get("worktree") or "")),
                    label="lane worktree", must_exist=True)
                lane_state_path = resolve_within(
                    COORDINATOR_ROOT, worktree / ".dev" / "state.json",
                    label="lane status")
                lane_state = read_json(lane_state_path)
                if not isinstance(lane_state, dict):
                    lane_state = {}
                try:
                    daemon_pid = int((worktree / ".dev" / "dev-loop.lock").read_text(
                        encoding="ascii").strip())
                except (OSError, ValueError):
                    daemon_pid = 0
                alive = bool(daemon_pid and pid_alive(daemon_pid))
                checkout_states[lane_id] = lane_state
                rows.append({"checkout_id": lane_id,
                             "name": f"Lane {lane_id}",
                             "available": alive and bool(lane_state),
                             "availability": ("unavailable" if alive else "not started"),
                             "state": lane_state,
                             "worktree": str(worktree),
                             "daemon_pid": daemon_pid,
                             "lane_status": str(metadata.get("status") or "unknown")})
            except (OSError, ValueError, RuntimeError, TypeError):
                continue
        return rows

    if not args.no_tk:
        try:
            from dev_loop import gui as dev_loop_gui
            if dev_loop_gui.available():
                def gui_status():
                    latest = snapshot()
                    checkouts = collect_checkout_states(latest)
                    latest = latest or current or {}
                    now = time.monotonic()
                    if now >= daemon_inventory_cache["expires_at"]:
                        try:
                            daemon_inventory_cache["pids"] = sorted({
                                int(item.get("pid") or 0)
                                for item in dev_loop_process_inventory(ROOT)
                                if int(item.get("pid") or 0) > 0
                            })
                            daemon_inventory_cache["error"] = ""
                        except (OSError, RuntimeError) as error:
                            daemon_inventory_cache["pids"] = None
                            daemon_inventory_cache["error"] = str(error)
                        daemon_inventory_cache["expires_at"] = now + 2.0
                    daemon_pids = daemon_inventory_cache["pids"]
                    daemon_inventory_error = daemon_inventory_cache["error"]
                    identity = latest.get("build_identity") or {}
                    scenario = _scenario_state(str(latest.get("events_path") or ""))
                    scenario["build_id"] = scenario.get("build_id") or identity.get("build_id") or "—"
                    scenario["map"] = scenario.get("map") if scenario.get("map") != "—" else latest.get("map") or "—"
                    scenario["log_usage"] = _journal_usage_text(str(latest.get("events_path") or ""))
                    runtime_alive = bool(latest.get("run_alive"))
                    run_metadata = latest.get("run_metadata") or {}
                    runtime_identity = run_metadata.get("build_identity") or {}
                    runtime_build_id = (latest.get("running_build_id")
                                        or run_metadata.get("build_id")
                                        or latest.get("server_build_id")
                                        or latest.get("running_build") or "—")
                    runtime_artifact = (run_metadata.get("artifact_id")
                                        or runtime_identity.get("artifact_id")
                                        or latest.get("running_build") or "—")
                    runtime_sha256 = str(runtime_identity.get("sha256") or "—")
                    if runtime_sha256 == "—" and ":" in str(runtime_build_id):
                        runtime_sha256 = str(runtime_build_id).rsplit(":", 1)[-1]
                    sha256 = str(identity.get("sha256") or "—")
                    build_display = identity.get("build_id")
                    if not build_display and identity.get("build_number") is not None:
                        build_display = f"LEGACY #{identity['build_number']}:{sha256}"
                    build_display = build_display or latest.get("latest_successful_build") or "—"
                    artifact_display = identity.get("artifact_id")
                    if not artifact_display and identity.get("build_number") is not None:
                        artifact_display = f"LEGACY #{identity['build_number']}"
                    return {
                        "checkouts": checkouts,
                        "checkout": str(ROOT),
                        "daemon_pid": latest.get("daemon_pid") or role_pids.get("daemon"),
                        "daemon_pids": daemon_pids,
                        "daemon_count": (len(daemon_pids)
                                         if daemon_pids is not None else None),
                        "daemon_inventory_error": daemon_inventory_error,
                        "updated_at": latest.get("updated_at") or "—",
                        "build_id": build_display,
                        "artifact_id": artifact_display or latest.get("latest_successful_build") or "—",
                        "sha256": sha256,
                        "identity_valid": bool(identity.get("valid")),
                        "running_build_id": runtime_build_id,
                        "running_artifact_id": runtime_artifact,
                        "running_sha256": runtime_sha256,
                        "stale": bool(latest.get("latest_build_stale")),
                        "source_generation": latest.get("latest_successful_source_generation", "—"),
                        "phase": latest.get("build_status", "unknown"),
                        "message": latest.get("message") or "",
                        "last_control": latest.get("last_control") or {},
                        "elapsed": _duration_text(latest.get("active_build_elapsed_seconds")),
                        "phase_detail": (
                            f"active source generation {latest.get('active_build_generation') or '—'}  ·  "
                            f"current source generation {latest.get('source_generation', '—')}\n"
                            f"{latest.get('active_build_detail') or latest.get('message') or ''}"
                        ),
                        "build_output": latest.get("build_output_tail") or [],
                        "runtime": "RUNNING" if runtime_alive else "NOT RUNNING",
                        "server_status": ("server ready" if latest.get("server_ready")
                                          else "server stopped" if not latest.get("server_alive")
                                          else "server starting"),
                        "client_status": ("client ready" if latest.get("client_ready")
                                          else "client stopped" if not (latest.get("client_pids") or [])
                                          else "client starting"),
                        "launch_mode": latest.get("launch_mode") or "",
                        "mode": latest.get("launch_mode_name") or latest.get("launch_mode") or "—",
                        "map": latest.get("map") or "—",
                        "runtime_detail": (
                            f"build {runtime_build_id}  ·  "
                            f"server {'ready' if latest.get('server_ready') else 'not ready'} "
                            f"(PID {latest.get('server_pid') or '—'})  ·  "
                            f"client {'ready' if latest.get('client_ready') else 'not ready'} "
                            f"(PID {', '.join(map(str, latest.get('client_pids') or [])) or '—'})\n"
                            f"map {latest.get('effective_map') or latest.get('map') or '—'}  ·  "
                            f"mode {latest.get('effective_mode') or '—'}  ·  "
                            f"gamemode {latest.get('effective_gamemode') or '—'}  ·  "
                            f"weapon_set {latest.get('effective_weapon_set') or '—'}  ·  "
                            f"npcs {latest.get('effective_npcs', '—')}  ·  "
                            f"build match {'yes' if latest.get('builds_match') else 'no'}"
                        ),
                        "scenario": scenario,
                        "instances": latest.get("instances") or [],
                        "manifest_path": latest.get("manifest_path") or "",
                        "journal": latest.get("events_path") or "(none)",
                        "recent": _recent_activity(str(latest.get("events_path") or "")),
                        "source_activity": (
                            str(latest.get("message") or "")
                            if "source changed" in str(latest.get("message") or "").lower()
                            else (f"source generation {latest.get('source_generation')} is newer than "
                                  f"published generation {latest.get('latest_successful_source_generation')}"
                                  if latest.get("latest_build_stale") else "")
                        ),
                        "game_build": latest.get("game_build") or {},
                        "jobs": latest.get("jobs") or [],
                    }

                def gui_processes():
                    from dev_loop import parallel_test_runs
                    processes = checkout_mimita_processes(strict=True)
                    if not processes:
                        return processes
                    return parallel_test_runs.annotate_parallel_processes(
                        processes, parallel_test_runs.list_parallel_runs())

                def gui_control(action: str, **fields):
                    if action == "watch-agent-window":
                        from dev_loop import agent_windows, parallel_test_runs
                        pid = int(fields.get("pid") or 0)
                        started = str(fields.get("process_started_utc") or "")
                        runs = parallel_test_runs.list_parallel_runs()
                        for checkout in checkout_states.values():
                            for instance in checkout.get("instances", []):
                                owner = str(instance.get("launch_owner") or "")
                                if owner.startswith("AI · "):
                                    runs.append({"agent": owner[5:], "instances": [instance]})
                        rows = parallel_test_runs.annotate_parallel_processes(
                            checkout_mimita_processes(strict=True), runs)
                        target = next((row for row in rows if row.get("pid") == pid
                                       and row.get("process_started_utc") == started
                                       and row.get("role") == "client"
                                       and str(row.get("launch_owner", "")).startswith("AI · ")), None)
                        if not target:
                            return {"accepted": False, "message": "Agent client identity changed"}
                        result = agent_windows.present(pid, watch=True)
                        return {"accepted": result.get("result") == "shown_noactivate",
                                "message": str(result)}
                    checkout_id = str(fields.pop("checkout_id", "main") or "main")
                    target = checkout_states.get(checkout_id)
                    if not target:
                        return {"accepted": False, "message": f"{checkout_id}: status unavailable"}
                    if action == "stop":
                        fields["explicit_stop"] = True
                    response = _dashboard_control(target, action, **fields)
                    return response or {"accepted": False, "message": view_status}

                dashboard_result = dev_loop_gui.run(
                    gui_status,
                    gui_control,
                    title,
                    gui_processes, start_minimized=bool(args.start_minimized))
                dashboard_restart_requested = (
                    dashboard_result == dev_loop_gui.GUI_RESTART_REQUESTED)
                return dashboard_result
        except Exception:
            # Fall through to the terminal dashboard; a presentation failure
            # must not stop the daemon or hide status.
            pass

    try:
        last_status_refresh = 0.0
        while True:
            now = time.monotonic()
            if not frozen and now - last_status_refresh >= DASHBOARD_STATUS_REFRESH_SECONDS:
                role_pids["watchdog"] = watcher_pid()
                role_pids["daemon"] = daemon_lock_pid()
                current = read_current_run() or current or {}
                render(snapshot() or current)
                last_status_refresh = now
            key, exhausted = next_key()
            if exhausted:
                break
            if key is not None:
                if picker["open"]:
                    if key in ("\r", "\n"):
                        mode_id = picker["input"].strip()
                        picker["open"] = False
                        picker["input"] = ""
                        if mode_id:
                            control(current, "set-launch-mode", launch_mode=mode_id)
                            view_status = f"launch mode {mode_id} requested"
                    elif key == "\x1b":
                        picker["open"] = False
                        picker["input"] = ""
                        view_status = "launch-mode picker cancelled"
                    elif key in ("\b", "\x7f"):
                        picker["input"] = picker["input"][:-1]
                    elif key.isdigit():
                        picker["input"] += key
                elif key == "1":
                    control(current, "build-or-launch")
                elif key == "2":
                    picker.update({"open": True, "input": "", "modes": launch_mode_table()})
                    view_status = "launch-mode picker open"
                elif key == "b":
                    control(current, "batch-build")
                elif key == "v":
                    control(current, "toggle-visibility")
                elif key == "a":
                    control(current, "toggle-auto-restart")
                elif key == "q":
                    control(current, "stop", explicit_stop=True)
                    view_status = "explicit daemon stop requested; watchdog will not restart it"
                    render(snapshot() or current)
                    break
                elif key == "x":
                    break
                elif key == "p" and not frozen:
                    frozen = True
                    frozen_since = utc_now()
                    view_status = f"FROZEN since {frozen_since} — press R to resume"
                    render(snapshot() or current)
                elif key == "r" and frozen:
                    frozen = False
                    view_status = f"refreshed at {utc_now()} (resumed from freeze)"
                if key not in ("x", "q"):
                    render(current or {})
            frames += 1
            if args.dashboard_frames and frames >= args.dashboard_frames:
                break
            time.sleep(DASHBOARD_FRAME_SECONDS)
    finally:
        try:
            if _lock_pid(DASHBOARD_LOCK_PATH) == os.getpid():
                DASHBOARD_LOCK_PATH.unlink(missing_ok=True)
        except OSError:
            pass
        _release_file_lock(dashboard_instance_lock)
        _append_journal_event(events_path, "dev-loop.dashboard.detach", {
            "dashboard_pid": os.getpid(),
            "frames": frames,
            "restart_requested": dashboard_restart_requested,
        }, "dashboard detached (watchdog/daemon left running)", "dashboard")
    return 0


def _run_launch_report(args: argparse.Namespace) -> int | None:
    if not (getattr(args, "launch_report", "") or
            getattr(args, "last_launch_report", False) or
            getattr(args, "launch_doctor", "")):
        return None
    from dev_loop import launch_report
    launch_id = str(getattr(args, "launch_report", "") or
                    getattr(args, "launch_doctor", "") or "")
    report = launch_report.load_report(ROOT, launch_id)
    if not report:
        print("[LAUNCH REPORT] no matching launch report", file=sys.stderr)
        return 2
    if getattr(args, "launch_doctor", ""):
        report = launch_report.probe_report(ROOT, launch_id)
    if args.json:
        print(json.dumps(report, indent=2, sort_keys=True))
    else:
        summary = report.get("launch", report)
        print(f"[LAUNCH] id={summary.get('launch_id')} "
              f"result={summary.get('result')} "
              f"code={summary.get('failure_code') or '-'} "
              f"stage={summary.get('failure_stage') or '-'}")
        if summary.get("failure_detail"):
            print(f"[LAUNCH] detail={summary['failure_detail']}")
        if "stages" in report:
            for row in report.get("stages", []):
                print(f"  {row.get('stage')}: {row.get('result')} "
                      f"{row.get('stage_elapsed_ms', 0)}ms")
    return 0


def _run_coord_request(args: argparse.Namespace) -> int | None:
    if not (getattr(args, "coord_status", False) or
            getattr(args, "coord_inbox", False) or
            getattr(args, "coord_message", "")):
        return None
    from devscripts.agent_coord import (
        CoordError,
        CoordStore,
        coordination_brief,
        format_brief,
    )
    agent = (getattr(args, "coord_agent", "") or
             os.environ.get("MIMITA_AGENT_ID", "")).strip()
    try:
        if args.coord_status:
            brief = coordination_brief(agent)
            if args.json:
                print(json.dumps(brief, indent=2, sort_keys=True))
            else:
                print(format_brief(brief))
                for conflict in brief.get("conflicts", []):
                    print(f"[COORD] conflict {conflict.get('conflict_id')} "
                          f"task={conflict.get('task_id') or '-'} "
                          f"{conflict.get('summary')}")
                latest = brief.get("latest_message")
                if latest:
                    print(f"[COORD] latest {latest.get('msg_id')} "
                          f"from={latest.get('sender')} {latest.get('subject')}")
            return 0
        store = CoordStore(publish_docs=False)
        try:
            if args.coord_message:
                message = store.message_view(args.coord_message)
                if args.json:
                    print(json.dumps(message, indent=2, sort_keys=True))
                else:
                    print(f"[COORD] {message['msg_id']} from={message['sender']} "
                          f"to={message['recipient']} {message['subject']}")
                    print(message["body"])
                return 0
            if not agent:
                print("[COORD] --coord-agent or MIMITA_AGENT_ID is required",
                      file=sys.stderr)
                return 2
            messages = store.inbox(agent)
            if args.json:
                print(json.dumps(messages, indent=2, sort_keys=True))
            else:
                for message in messages:
                    print(f"[COORD] {message['msg_id']} from={message['sender']} "
                          f"to={message['recipient']} {message['subject']}")
                    print(message["body"])
                if not messages:
                    print("[COORD] no unread messages")
            return 0
        finally:
            store.close()
    except CoordError as error:
        print(f"[COORD] {error}", file=sys.stderr)
        return error.code


def _coord_store():
    from devscripts.agent_coord import CoordStore
    return CoordStore(publish_docs=False)


def _coord_recent_build_requests(limit: int = 16) -> list[dict]:
    store = _coord_store()
    try:
        rows = store.conn.execute(
            "SELECT * FROM build_requests ORDER BY id DESC LIMIT ?",
            (max(1, int(limit)),)).fetchall()
        return [dict(row) for row in rows]
    finally:
        store.close()


def _coord_build_request(request_id: str) -> dict:
    try:
        store = _coord_store()
        try:
            row = store.conn.execute(
                "SELECT * FROM build_requests WHERE request_id=?",
                (request_id,)).fetchone()
            return dict(row) if row else {}
        finally:
            store.close()
    except Exception:
        return {}


def _coord_build_request_lifecycle(request_ids: list[str]) -> list[dict]:
    ids = list(dict.fromkeys(str(item) for item in request_ids if item))
    if not ids:
        return []
    try:
        store = _coord_store()
        try:
            return store.build_request_lifecycle(ids)
        finally:
            store.close()
    except Exception:
        return [{"request_id": request_id, "requested_utc": None,
                 "approved_utc": None, "approval_status": "unknown",
                 "source": "unavailable"} for request_id in ids]


def _coord_build_requests_by_status(status: str, *, strict: bool = False) -> list[dict]:
    try:
        store = _coord_store()
        try:
            return store.build_list(status=status)
        finally:
            store.close()
    except Exception:
        if strict:
            raise
        return []


def _coord_build_update(request: dict, status: str, **fields) -> bool:
    try:
        store = _coord_store()
        try:
            store.build_update(
                str(request.get("agent") or "dev-loop"),
                str(request.get("request_id") or ""), status, **fields)
            return True
        finally:
            store.close()
    except Exception:
        return False


def _publish_agent_pointers(result: dict, metadata: dict) -> None:
    if str(metadata.get("kind") or "") == "preview":
        return
    generation = int(result.get("generation") or 0)
    dll = str(result.get("dll") or "")
    if generation <= 0 or not dll:
        return
    pointer = {
        "generation": generation,
        "dll_path": dll,
        "dll_sha256": str(result.get("code_hash") or ""),
        "snapshot_revision": str(result.get("snapshot_revision")
                                or result.get("revision") or ""),
        "base_generation": int(metadata.get("base_generation") or 0),
        "build_request_id": str(metadata.get("request_id") or ""),
        "issue_id": str(metadata.get("issue_id") or ""),
        "kind": str(metadata.get("kind") or "integration"),
        "created_utc": utc_now(),
    }
    names = []
    if metadata.get("agent"):
        names.append(("agents", str(metadata["agent"])))
    if metadata.get("cohort"):
        names.append(("cohorts", str(metadata["cohort"])))
    for group, name in names:
        safe = re.sub(r"[^A-Za-z0-9_.-]+", "_", name).strip("._-") or "agent"
        write_json(ROOT / "build" / "game" / group / safe / "current.json",
                   pointer)


def _print_read_only_status(current: dict, as_json: bool,
                            coord: bool = True) -> None:
    brief = {}
    if coord:
        try:
            from devscripts.agent_coord import coordination_brief
            brief = coordination_brief(os.environ.get("MIMITA_AGENT_ID", "").strip())
            if brief:
                current = dict(current)
                current["agent_coord"] = brief
        except Exception:  # coordination must never break status
            brief = {}
    if as_json:
        print(json.dumps(current, indent=2))
        return
    print(f"[DEV STATUS] lifecycle={current.get('status')} build={current.get('build_status')} run={current.get('run_id') or '(none)'}")
    print(
        f"[DEV STATUS] mode={current.get('launch_mode')} "
        f"active_source={current.get('active_build_generation')} "
        f"elapsed={DevLoop._duration_text(current.get('active_build_elapsed_seconds'))} "
        f"runtime_build_id={current.get('running_build_id')} "
        f"latest_build_id={current.get('latest_successful_build_id')} "
        f"latest_artifact_id={current.get('latest_artifact_id')} "
        f"latest_source={current.get('latest_successful_source_generation')} "
        f"stale={current.get('latest_build_stale')} detail={current.get('active_build_detail') or current.get('last_build_result')}"
    )
    print(
        f"[DEV STATUS] run={'RUNNING' if current.get('run_alive') else 'NOT RUNNING'} "
        f"uptime={DevLoop._duration_text(current.get('run_uptime_seconds'))} "
        f"visibility={current.get('launch_visibility', 'unknown')}"
    )
    game_build = current.get("game_build") or {}
    print(
        f"[DEV STATUS] game-build status={game_build.get('status') or '-'} "
        f"generation={game_build.get('generation') or '-'} "
        f"desired={game_build.get('desired_revision') or '-'} "
        f"active={game_build.get('active_revision') or '-'} "
        f"last_success={game_build.get('last_success_revision') or '-'} "
        f"failed={game_build.get('failed_revision') or '-'} "
        f"superseded={game_build.get('superseded', 0)} "
        f"detail={game_build.get('detail') or '-'}"
    )
    game_progress, _progress_error = read_json_safe(
        ROOT / "build" / "game" / "progress.json", {}, retries=4)
    if not isinstance(game_progress, dict):
        game_progress = {}
    game_jobs = game_progress.get("jobs")
    game_resource = (game_progress.get("resource")
                     if isinstance(game_progress.get("resource"), dict) else {})
    game_cpu = game_resource.get("cpu_percent")
    game_ram = game_resource.get("available_ram_mb")
    print(
        f"[DEV STATUS] BUILD JOBS: {game_jobs or '-'} jobs  "
        f"cpu={f'{float(game_cpu):.0f}%' if game_cpu is not None else '-'}  "
        f"ram_mb={game_ram if game_ram is not None else '-'}  "
        f"policy={game_resource.get('mode') or 'unknown'}"
        f"{'  host-saturated-aggressive-jobs' if game_resource.get('over_limit') else ''}"
    )
    print(f"[DEV STATUS] events={_terminal_file_link(current.get('events_path'))}")
    effective = _effective_launch_identity(list(current.get("server_args") or []))
    print(
        f"[DEV STATUS] LAUNCH IDENTITY map={current.get('effective_map') or effective['map'] or '-'} "
        f"mode={current.get('effective_mode') or effective['mode'] or '-'} "
        f"gamemode={current.get('effective_gamemode') or effective['gamemode'] or '-'} "
        f"weapon_set={current.get('effective_weapon_set') or effective['weapon_set'] or '-'} "
        f"npcs={current.get('effective_npcs', effective['npcs'])}"
    )
    print(
        f"[DEV STATUS] server pid={current.get('server_pid')} "
        f"alive={current.get('server_alive')} "
        f"uptime={DevLoop._duration_text(current.get('server_uptime_seconds'))}"
    )
    print(
        f"[DEV STATUS] client pids={current.get('client_pids', [])} "
        f"uptime={DevLoop._duration_text(current.get('client_uptime_seconds'))}"
    )
    if brief:
        from devscripts.agent_coord import format_brief
        print(format_brief(brief))
        for conflict in brief.get("conflicts", []):
            print(f"[DEV STATUS] coord-conflict {conflict.get('conflict_id')} "
                  f"task={conflict.get('task_id') or '-'} "
                  f"{conflict.get('summary')}")


def _control_action(args: argparse.Namespace) -> str:
    if getattr(args, "job_run", None) is not None:
        return "job-run"
    if getattr(args, "job_list", False):
        return "list-jobs"
    if getattr(args, "job_status", ""):
        return "job-status"
    if getattr(args, "job_stop", ""):
        return "stop-job"
    if getattr(args, "job_log", ""):
        return "job-log"
    if getattr(args, "ai_match", False):
        return "scenario-file"
    if getattr(args, "inspect", ""):
        return "inspect"
    if getattr(args, "list_instances", False):
        return "list-instances"
    if getattr(args, "start_server", False):
        return "start-server"
    if getattr(args, "start_client", False):
        return "start-client"
    if getattr(args, "stop_instance", None):
        return "stop-instance"
    if getattr(args, "restart_instance", None):
        return "restart-instance"
    if args.command:
        return "command"
    if args.scenario_file:
        return "scenario-file"
    return args.request or "status"


def _work_wait(agent: str, phase: str, *, reason: str, build_id: str = "") -> None:
    """Record a wait through the shared brain without depending on the model."""
    if not agent:
        return
    try:
        from devscripts.agent_coord import CoordStore
        store = CoordStore(publish_docs=False)
        try:
            store.work_wait(
                agent, phase, wait_reason=reason, build_id=build_id,
                notes="automatic dev-loop wait")
        finally:
            store.close()
    except Exception:
        # Coordination must never break a build request.
        pass


def _work_resume(agent: str) -> None:
    if not agent:
        return
    try:
        from devscripts.agent_coord import CoordStore
        store = CoordStore(publish_docs=False)
        try:
            store.work_resume(agent, notes="automatic dev-loop wait complete")
        finally:
            store.close()
    except Exception:
        pass


def wait_for_build_request(request_id: str, timeout: float) -> int:
    wait_started = time.monotonic()
    deadline = wait_started + max(1.0, timeout)
    poll_count = 0
    state_read_seconds = 0.0
    sleep_seconds = 0.0

    def report_timing(terminal_status: str) -> None:
        elapsed = time.monotonic() - wait_started
        print(f"[DEV CONTROL TIMING] wait_seconds={elapsed:.3f} "
              f"state_read_seconds={state_read_seconds:.3f} "
              f"sleep_seconds={sleep_seconds:.3f} polls={poll_count} "
              f"terminal_status={terminal_status}")

    while time.monotonic() < deadline:
        read_started = time.monotonic()
        current = read_current_run() or {}
        durable = _coord_build_request(request_id)
        state_read_seconds += time.monotonic() - read_started
        poll_count += 1
        game_build = current.get("game_build") or {}
        request_details = (game_build.get("request_details") or {})
        detail_row = (request_details.get(request_id)
                      if isinstance(request_details, dict) else {})
        attempt_id = str(
            (durable or {}).get("build_attempt_id") or
            (detail_row or {}).get("build_attempt_id") or
            game_build.get("attempt_id") or "")
        durable_status = str((durable or {}).get("status") or "")
        wait_reason = str(
            (durable or {}).get("wait_reason") or
            (detail_row or {}).get("wait_reason") or "")
        if durable_status == "published":
            print(f"[DEV CONTROL] build request={request_id} result=published "
                  f"attempt={attempt_id or 'not recorded'} "
                  f"game_generation={(durable or {}).get('generation') or game_build.get('generation')} "
                  f"build={current.get('latest_successful_build')}")
            report_timing("published")
            return 0
        if durable_status in ("failed", "superseded", "rejected", "excluded"):
            print(f"[DEV CONTROL] build request={request_id} "
                  f"result={durable_status} attempt={attempt_id or 'not recorded'} "
                  f"detail={wait_reason or game_build.get('detail') or current.get('message')}",
                  file=sys.stderr)
            report_timing(durable_status)
            return 1
        active_batch = current.get("active_batch") or {}
        batch_result = current.get("last_batch_result") or {}
        if (str(active_batch.get("request_id") or "") == request_id
                and active_batch):
            status = "building"
        elif str(batch_result.get("request_id") or "") == request_id:
            status = str(batch_result.get("status") or "")
        else:
            status = (current.get("build_requests") or {}).get(request_id)
            if status is None:
                status = (game_build.get("requests") or {}).get(request_id)
        if status == "success":
            print(f"[DEV CONTROL] build request={request_id} result=success "
                  f"attempt={attempt_id or 'not recorded'} "
                  f"build={current.get('latest_successful_build')} "
                  f"game_generation={game_build.get('generation')}")
            report_timing("success")
            return 0
        if status == "failed":
            print(f"[DEV CONTROL] build request={request_id} result=failed "
                  f"attempt={attempt_id or 'not recorded'} "
                  f"detail={wait_reason or game_build.get('detail') or current.get('message')}",
                  file=sys.stderr)
            report_timing("failed")
            return 1
        poll_sleep = min(0.1, max(0.0, deadline - time.monotonic()))
        sleep_started = time.monotonic()
        time.sleep(poll_sleep)
        sleep_seconds += time.monotonic() - sleep_started
    report_timing("timeout")
    print(f"[DEV CONTROL] build request={request_id} timed out waiting for completion",
          file=sys.stderr)
    return 2


def run_ai_match(args: argparse.Namespace) -> int:
    """Bounded unattended TDM match on the real dev-loop client.

    The player stays the same authoritative actor; only its local input source
    changes through `player_control ai`. The scenario is in-memory because this
    is live gameplay, not a recorded-input replay. With `--ai-weapon` the AI is
    forced onto one melee weapon and the run also proves a claimed/accepted
    Mode 1 contact on the live server path.
    """
    seconds = max(5.0, float(args.ai_seconds))
    weapon = str(getattr(args, "ai_weapon", "") or "")
    health = int(getattr(args, "ai_health", 0) or 0)
    profile_name = (args.profile if args.profile and args.profile != "npc-navigation"
                    else (args.ai_profile or "tdm-validation"))
    scenario_id = f"ai_match_tdm_{datetime.datetime.now(datetime.timezone.utc).strftime('%Y%m%d_%H%M%S')}"
    setup = [
        {
            "id": "wait_active",
            "wait_for_event": "network.mode.start",
            "where": {"stage": "active"},
            "timeout_seconds": 120,
        },
    ]
    if health > 0:
        setup.append({"id": "health_override", "command": "healthme",
                      "args": [str(health)]})
    setup.append({
        "id": "enable_ai",
        "command": "player_control",
        "args": ["ai", "melee", weapon] if weapon else ["ai"],
    })
    assertions = [
        {"type": "event_count_at_least", "event": "player.control.mode", "minimum": 2},
        {"type": "event_count_at_least", "event": "actor.collision.contact", "minimum": 1},
        {"type": "event_field_count_at_least", "event": "npc.shot",
         "field": "accepted", "equals": True, "minimum": 1},
        {"type": "event_count_at_least", "event": "npc.damage", "minimum": 1},
        {"type": "event_count_at_least", "event": "server.damage.applied", "minimum": 1},
        {"type": "event_count_at_least", "event": "player.ai.state", "minimum": 1},
        {"type": "event_count_at_least", "event": "npc.focus-changed", "minimum": 1},
        {"type": "event_count_at_least", "event": "npc.squad-sector-assigned", "minimum": 1},
    ]
    if weapon:
        assertions.extend([
            {"type": "event_field_count_at_least", "event": "melee.client.contact_claim",
             "field": "weapon", "equals": weapon, "minimum": 1},
            {"type": "event_field_count_at_least", "event": "melee.contact.claim.accepted",
             "field": "weapon", "equals": weapon, "minimum": 1},
            {"type": "event_field_count_at_least", "event": "server.damage.applied",
             "field": "source", "equals": "physical_contact", "minimum": 1},
            {"type": "event_count_at_most", "event": "player.ai.fall_detected", "maximum": 0},
        ])
    scenario = {
        "id": scenario_id,
        "launch": {
            "profile": profile_name,
            "launch_mode": args.launch_mode or args.ai_launch_mode,
            "map": args.ai_map,
            "weapon_set": 29,
        },
        "setup": setup,
        "steps": [
            {"id": "ai_live_match", "wait_seconds": seconds},
            {"id": "restore_human", "command": "player_control", "args": ["human"]},
        ],
        "assertions": assertions,
        "timeout_seconds": seconds + 150.0,
    }
    print(f"[DEV AI MATCH] id={scenario_id} map={args.ai_map} seconds={seconds:.0f} "
          f"launch_mode={scenario['launch']['launch_mode']} "
          f"weapon={weapon or 'auto'} health={health}")
    return run_scenario_file(args, scenario)


_MANUAL_BUILD_ACTIONS = frozenset({"build", "game-dll", "batch-build", "train-build", "release-build", "launcher-build", "cold-link-trial"})


def _manual_build_override_enabled() -> bool:
    return os.environ.get("MIMITA_BUILD_OVERRIDE", "").strip() == "1"


def _build_request_authorized(requested_by: str) -> bool:
    return bool(str(requested_by or "").strip())


def _should_relaunch_after_build(pending_launch: bool) -> bool:
    return bool(pending_launch)


def persist_agent_build_submission(request_id: str, requester: str) -> tuple[bool, str]:
    """Persist an explicit approved submission before notifying the daemon."""
    request_id = str(request_id or "").strip()
    requester = str(requester or "").strip()
    store = _coord_store()
    try:
        initial = store.conn.execute(
            "SELECT * FROM build_requests WHERE request_id=?", (request_id,)
        ).fetchone()
        if initial is None:
            return False, "unknown build request"
        initial_brain = dict(initial)
        owner = str(initial_brain.get("agent") or requester or "dev-loop").strip()
        if not owner:
            return False, "missing request owner"
        store.require_agent(owner)
        with store.conn:
            store.conn.execute("BEGIN IMMEDIATE")
            row = store.conn.execute(
                "SELECT * FROM build_requests WHERE request_id=?", (request_id,)
            ).fetchone()
            if row is None:
                return False, "unknown build request"
            brain = dict(row)
            status = str(brain.get("status") or "")
            if status in ("queued", "building"):
                return True, f"already {status}"
            if status != "approved":
                return False, f"request status is {status or 'missing'}"
            actor = requester or owner
            if not _build_request_authorized(actor):
                return False, "missing requester identity"
            if brain.get("kind") == "preview":
                try:
                    overlays = json.loads(brain.get("overlay_paths") or "[]")
                except (TypeError, json.JSONDecodeError):
                    overlays = []
                if int(brain.get("base_generation") or 0) <= 0 or not overlays:
                    return False, "preview requires a base generation and overlay paths"
            store.conn.execute(
                "UPDATE build_requests SET status='queued', wait_reason=?, updated_utc=? "
                "WHERE request_id=?",
                ("awaiting_root_dispatch", utc_now(), request_id))
        store.event("coord.build.updated", requester or owner, request=request_id,
                    status="queued", wait_reason="awaiting_root_dispatch",
                    dispatched_by=requester or owner, session=requester or owner)
        return True, "durably queued"
    finally:
        store.close()


def _job_status_state(current: dict) -> dict | None:
    port = current.get("control_port")
    token = current.get("control_token")
    if not port or not token:
        return None
    response = send_control_request(
        port, token, {"token": token, "action": "status"}, timeout=3.0)
    if not isinstance(response, dict) or not response.get("accepted"):
        return None
    state = response.get("state")
    return state if isinstance(state, dict) else None


def _find_job(state: dict | None, *, job_id: str = "",
              request_id: str = "") -> dict | None:
    for row in (state or {}).get("jobs") or []:
        if not isinstance(row, dict):
            continue
        if job_id and str(row.get("job_id") or "") == job_id:
            return row
        if request_id and str(row.get("request_id") or "") == request_id:
            return row
    return None


def _print_job_line(job: dict, *, stream=None) -> None:
    stream = stream or sys.stdout
    print(
        "[DEV JOB] "
        f"id={job.get('job_id')} owner={job.get('owner')} status={job.get('status')} "
        f"pid={job.get('pid') or '-'} started={job.get('started_utc') or '-'} "
        f"exit={job.get('exit_code') if job.get('exit_code') is not None else '-'} "
        f"log={job.get('log_path') or '-'} cmd={job.get('command_line') or ''}",
        file=stream)


def _run_job_control(args: argparse.Namespace, action: str, current: dict) -> int:
    port = current.get("control_port")
    token = current.get("control_token")
    if not port or not token:
        print("[DEV CONTROL] no running daemon control endpoint; start the dev loop once",
              file=sys.stderr)
        return 2
    if action == "job-run":
        command = list(getattr(args, "job_run", None) or [])
        if command and command[0] == "--":
            command = command[1:]
        if not command:
            print("[DEV CONTROL] --job-run requires a command after it", file=sys.stderr)
            return 2
        owner = (str(getattr(args, "job_owner", "") or "").strip()
                 or os.environ.get("MIMITA_AGENT_ID", "").strip()
                 or str(getattr(args, "coord_agent", "") or "").strip()
                 or "cli")
        request_id = f"job-{utc_now()}-{uuid.uuid4().hex[:8]}"
        request = {
            "token": token,
            "action": "start-job",
            "request_id": request_id,
            "command": command,
            "owner": owner,
            "label": str(getattr(args, "job_label", "") or ""),
            "cwd": str(getattr(args, "job_cwd", "") or ""),
            "requested_by": owner,
        }
        response = send_control_request(port, token, request, timeout=5.0)
        if not isinstance(response, dict) or not response.get("accepted"):
            print(f"[DEV CONTROL] job start rejected: "
                  f"{(response or {}).get('error') or 'daemon unavailable'}",
                  file=sys.stderr)
            return 2
        job = None
        deadline = time.monotonic() + 15.0
        failure = ""
        while time.monotonic() < deadline:
            state = _job_status_state(current)
            job = _find_job(state, request_id=request_id)
            if job is not None:
                break
            last_control = (state or {}).get("last_control") or {}
            if (last_control.get("request_id") == request_id
                    and str(last_control.get("status") or "") in ("failed", "rejected")):
                failure = str(last_control.get("message") or "job start failed")
                break
            time.sleep(0.05)
        if job is None:
            print(f"[DEV CONTROL] job did not start: {failure or 'timeout'}",
                  file=sys.stderr)
            return 2
        if getattr(args, "job_bg", False):
            _print_job_line(job)
            return 0
        job_id = str(job.get("job_id") or "")
        log_path = Path(str(job.get("log_path") or ""))
        offset = 0
        import codecs
        decoder = codecs.getincrementaldecoder("utf-8")(errors="replace")
        while True:
            try:
                with log_path.open("rb") as stream:
                    stream.seek(offset)
                    chunk = stream.read()
                if chunk:
                    offset += len(chunk)
                    text = decoder.decode(chunk, final=False)
                    if text:
                        sys.stdout.write(text)
                        sys.stdout.flush()
            except OSError:
                pass
            state = _job_status_state(current)
            job = _find_job(state, job_id=job_id) or job
            status = str(job.get("status") or "")
            if status in ("exited", "failed", "stopped", "orphaned"):
                try:
                    with log_path.open("rb") as stream:
                        stream.seek(offset)
                        chunk = stream.read()
                    if chunk:
                        offset += len(chunk)
                        text = decoder.decode(chunk, final=False)
                        if text:
                            sys.stdout.write(text)
                    tail = decoder.decode(b"", final=True)
                    if tail:
                        sys.stdout.write(tail)
                    sys.stdout.flush()
                except OSError:
                    pass
                _print_job_line(job, stream=sys.stderr)
                if status == "exited":
                    return 0
                exit_code = job.get("exit_code")
                return int(exit_code) if isinstance(exit_code, int) and exit_code else 1
            time.sleep(0.12)

    if action == "list-jobs":
        state = _job_status_state(current)
        if state is None:
            print("[DEV CONTROL] unable to read job list from daemon", file=sys.stderr)
            return 2
        jobs = list(state.get("jobs") or [])
        if args.json:
            print(json.dumps({"jobs": jobs}, indent=2))
            return 0
        if not jobs:
            print("[DEV JOB] no jobs")
            return 0
        for job in jobs:
            _print_job_line(job)
        return 0

    if action == "job-status":
        job_id = str(getattr(args, "job_status", "") or "")
        state = _job_status_state(current)
        job = _find_job(state, job_id=job_id)
        if job is None:
            print(f"[DEV CONTROL] unknown job {job_id!r}", file=sys.stderr)
            return 1
        if args.json:
            print(json.dumps(job, indent=2))
            return 0
        _print_job_line(job)
        for line in job.get("output_tail") or []:
            print(f"[DEV JOB OUTPUT] {line}")
        return 0

    if action == "stop-job":
        job_id = str(getattr(args, "job_stop", "") or "")
        request_id = f"job-stop-{utc_now()}-{uuid.uuid4().hex[:8]}"
        response = send_control_request(
            port, token,
            {"token": token, "action": "stop-job", "request_id": request_id,
             "job_id": job_id, "requested_by": "cli"}, timeout=5.0)
        if not isinstance(response, dict) or not response.get("accepted"):
            print(f"[DEV CONTROL] job stop rejected: "
                  f"{(response or {}).get('error') or 'daemon unavailable'}",
                  file=sys.stderr)
            return 2
        deadline = time.monotonic() + 10.0
        job = None
        while time.monotonic() < deadline:
            state = _job_status_state(current)
            job = _find_job(state, job_id=job_id)
            if job is not None and str(job.get("status") or "") in (
                    "exited", "failed", "stopped", "orphaned"):
                break
            last_control = (state or {}).get("last_control") or {}
            if (last_control.get("request_id") == request_id
                    and str(last_control.get("status") or "") in ("failed", "rejected")):
                print(f"[DEV CONTROL] job stop failed: "
                      f"{last_control.get('message') or 'unknown error'}",
                      file=sys.stderr)
                return 1
            time.sleep(0.05)
        if job is None:
            print(f"[DEV CONTROL] unknown job {job_id!r}", file=sys.stderr)
            return 1
        _print_job_line(job)
        return 0 if str(job.get("status") or "") in (
            "stopped", "exited", "failed", "orphaned") else 1

    if action == "job-log":
        job_id = str(getattr(args, "job_log", "") or "")
        state = _job_status_state(current)
        job = _find_job(state, job_id=job_id)
        if job is None:
            print(f"[DEV CONTROL] unknown job {job_id!r}", file=sys.stderr)
            return 1
        log_path = Path(str(job.get("log_path") or ""))
        try:
            sys.stdout.write(log_path.read_text(encoding="utf-8", errors="replace"))
            sys.stdout.flush()
        except OSError as error:
            print(f"[DEV CONTROL] unable to read job log: {error}", file=sys.stderr)
            return 1
        return 0
    return 2


def run_control_client(args: argparse.Namespace) -> int:
    action = _control_action(args)

    if action == "list-instances":
        current = read_current_run()
        if current is None:
            print(f"[DEV CONTROL] no current run state: {STATE_PATH}", file=sys.stderr)
            return 2
        instances = current.get("instances") or []
        runtimes = current.get("runtimes") or []
        if args.json:
            print(json.dumps({"run_id": current.get("run_id"),
                              "manifest_path": current.get("manifest_path"),
                              "instances": instances,
                              "runtimes": runtimes}, indent=2))
            return 0
        print(f"[DEV INSTANCES] run={current.get('run_id') or '(none)'} "
              f"manifest={current.get('manifest_path') or '-'}")
        for inst in instances:
            age = inst.get("snapshot_age_ms")
            age_text = f"{age / 1000.0:.1f}s" if age is not None else "-"
            print(f"[DEV INSTANCES] {inst.get('instance_id')} "
                  f"{inst.get('role')} {inst.get('state')} "
                  f"pid={inst.get('pid') or '-'} "
                  f"snap={age_text} journal={inst.get('journal_path') or '-'}")
        for runtime in runtimes:
            print(f"[DEV RUNTIME] {runtime.get('runtime_id')} "
                  f"mode={runtime.get('launch_mode')} map={runtime.get('map')} "
                  f"server={'alive' if runtime.get('server_alive') else 'dead'} "
                  f"client={'alive' if runtime.get('client_alive') else 'dead'} "
                  f"journal={runtime.get('journal') or '-'}")
        return 0

    # Preserve read-only status behavior: never start or wake the daemon for a
    # pure status read. `--ensure-running` is explicitly not a read-only read.
    if (action == "status" and not args.command and not args.scenario_file
            and not getattr(args, "ai_match", False)
            and not args.request and not args.ensure_running):
        current = read_current_run()
        if current is None:
            print(f"[DEV CONTROL] no current run state: {STATE_PATH}", file=sys.stderr)
            return 2
        _print_read_only_status(current, args.json, not args.no_coord)
        return 0

    visibility = args.launch_visibility or "visible"
    current = read_current_run()
    build_retry = BuildControlRetry(action) if action in _MANUAL_BUILD_ACTIONS else None
    if action == "agent-build":
        request_id = str(getattr(args, "build_request", "") or "").strip()
        requester = (getattr(args, "coord_agent", "") or
                     os.environ.get("MIMITA_AGENT_ID", "") or "ai").strip()
        try:
            accepted, reason = persist_agent_build_submission(request_id, requester)
        except Exception as error:
            print(f"[DEV CONTROL] durable queue failed: {error}", file=sys.stderr)
            return 2
        if not accepted:
            print(f"[DEV CONTROL] agent-build rejected: {reason}", file=sys.stderr)
            return 2
        # A notification is an optimization. A running root daemon also
        # reconciles the durable queue, including after a restart.
        if current and current.get("control_port") and current.get("control_token"):
            response = send_control_request(
                current["control_port"], current["control_token"],
                {"token": current["control_token"], "action": "agent-build",
                 "request_id": f"dispatch-{request_id}", "build_request": request_id,
                 "requested_by": requester, "agent": requester}, timeout=2.0)
        else:
            response = None
        print(f"[DEV CONTROL] {request_id} {reason}; "
              f"notification={'sent' if response and response.get('accepted') else 'pending'}")
        return 0
    # Mutating/command entry points ensure one watchdog and one daemon before
    # sending work. Stop requests target whatever daemon already exists.
    if args.scenario_file and getattr(args, "scenario_explain", False):
        return run_scenario_file(args)

    if action in ("command", "scenario-file", "launch", "build", "game-dll",
                  "batch-build", "agent-build", "release-build", "launcher-build", "start-server",
                  "start-client", "stop-instance", "restart-instance",
                  "start-runtime", "stop-runtime", "reload-runtime",
                  "list-runtimes", "job-run", "list-jobs", "job-status",
                  "stop-job", "job-log") or args.ensure_running:
        # Control/build/test invocations are headless. Only the explicit
        # dashboard entry point may open a visible GUI window; recovery here
        # must not raise the Tk dashboard over the user's foreground app.
        ensure_events = []
        def prepare_control():
            ready, events = ensure_running(args.profile, args.launch_mode, visibility,
                                           open_dashboard=False)
            ensure_events.extend(events)
            return ready
        current = (build_retry.prepare(prepare_control) if build_retry
                   else prepare_control())
        for event in ensure_events:
            print(f"[DEV CONTROL] recovery action={event.get('action')} "
                  f"pid={event.get('pid')} ok={event.get('ok')}")
        if current is None:
            print("[DEV CONTROL] daemon/watchdog recovery failed; no control endpoint",
                  file=sys.stderr)
            return 2
    if current is None:
        print(f"[DEV CONTROL] no current run state: {STATE_PATH}", file=sys.stderr)
        return 2

    if action in ("job-run", "list-jobs", "job-status", "stop-job", "job-log"):
        return _run_job_control(args, action, current)

    if args.command:
        from dev_loop.cli import command_target_run_error
        routing_error = command_target_run_error(args, current)
        if routing_error:
            print(f"[DEV CONTROL] {routing_error}", file=sys.stderr)
            return 2

    if action == "status" and args.ensure_running and not args.command \
            and not args.scenario_file and not getattr(args, "ai_match", False) \
            and not args.request:
        print("[DEV CONTROL] watchdog and daemon are running")
        _print_read_only_status(current, args.json, not args.no_coord)
        return 0

    if action == "scenario-file":
        if getattr(args, "ai_match", False):
            return run_ai_match(args)
        return run_scenario_file(args)

    if action in ("launch", "build-or-launch") and not getattr(args, "no_dashboard", False):
        ensure_dashboard(args.profile, args.launch_mode, "visible")

    port = current.get("control_port")
    token = current.get("control_token")
    if not port or not token:
        print("[DEV CONTROL] no running daemon control endpoint; start the dev loop once", file=sys.stderr)
        return 2

    request = {
        "token": token,
        "action": action,
        "launch_mode": args.launch_mode,
        "request_id": f"{utc_now()}-{uuid.uuid4().hex[:8]}",
    }
    if action in ("launch", "build-or-launch", "start-server", "start-client"):
        request["requested_by"] = (getattr(args, "coord_agent", "") or
                                   os.environ.get("MIMITA_AGENT_ID", "") or "cli").strip()
    if action in _MANUAL_BUILD_ACTIONS:
        requested_by = (getattr(args, "coord_agent", "") or
                        os.environ.get("MIMITA_AGENT_ID", "") or "ai").strip()
        request["requested_by"] = requested_by or "ai"
        request["agent"] = requested_by or "ai"
    if getattr(args, "hot_client", False):
        request["hot_client"] = True
    if action in ("build", "batch-build", "train-build"):
        request["build_mode"] = args.build_mode
    if action in ("game-dll", "batch-build"):
        request["game_dll_linker"] = getattr(args, "game_dll_linker", "auto")
    if action == "train-build":
        request["train"] = getattr(args, "train", "") or ""
    if action == "agent-build":
        request["build_request"] = getattr(args, "build_request", "") or ""
        request["requested_by"] = (
            getattr(args, "coord_agent", "") or
            os.environ.get("MIMITA_AGENT_ID", "") or "ai").strip() or "ai"
    if action == "launcher-build":
        request["build_request"] = getattr(args, "build_request", "") or ""
        request["requested_by"] = (
            getattr(args, "coord_agent", "") or
            os.environ.get("MIMITA_AGENT_ID", "") or "ai").strip() or "ai"
    if action == "release-build":
        request["build_request"] = getattr(args, "build_request", "") or ""
        request["release_commit"] = getattr(args, "release_commit", "") or ""
        request["requested_by"] = (
            getattr(args, "coord_agent", "") or
            os.environ.get("MIMITA_AGENT_ID", "") or "ai").strip() or "ai"
    if action == "release-build":
        request["build_request"] = getattr(args, "build_request", "") or ""
        request["release_commit"] = getattr(args, "release_commit", "") or ""
        request["release_job"] = getattr(args, "release_job", "") or ""
        request["requested_by"] = (
            getattr(args, "coord_agent", "") or
            os.environ.get("MIMITA_AGENT_ID", "") or "ai").strip() or "ai"
        request["agent"] = request["requested_by"]
    if action == "stop":
        # A CLI stop is an explicit shutdown; the watchdog must honor it.
        request["explicit_stop"] = True
        request["requested_by"] = "cli"
    if args.command:
        request["command"] = args.command
        if getattr(args, "expected_run_id", "") and not getattr(args, "runtime", ""):
            request["expected_run_id"] = args.expected_run_id
        if getattr(args, "runtime", ""):
            request["runtime_id"] = args.runtime
        if getattr(args, "client", ""):
            request["client_id"] = args.client
    if action == "start-client":
        request["name"] = getattr(args, "name", "") or ""
        request["server_instance_id"] = getattr(args, "server", "") or "server-01"
        request["badconn_preset"] = getattr(args, "badconn_preset", "") or ""
    if action in ("start-runtime", "stop-runtime", "reload-runtime"):
        request["runtime_id"] = getattr(args, "runtime", "") or ""
    if action == "start-runtime":
        request["runtime_launch_mode"] = getattr(args, "runtime_launch_mode", "") or ""
        request["runtime_profile"] = (getattr(args, "runtime_profile", "")
                                      or "npc-navigation")
        request["runtime_map"] = getattr(args, "runtime_map", "") or ""
        request["no_runtime_client"] = bool(
            getattr(args, "no_runtime_client", False))
    if action in ("stop-instance", "restart-instance"):
        request["instance_id"] = (getattr(args, "stop_instance", None)
                                  or getattr(args, "restart_instance", None) or "")
    # Capture the journal offset before sending so a fast command execution is
    # not missed while the daemon builds its synchronous control reply.
    pre_offset = None
    if action == "command":
        try:
            pre_offset = Path(str(current.get("events_path") or "")).stat().st_size
        except OSError:
            pre_offset = 0
    diagnostics = {}
    response = (build_retry.send(current, request, read_current_run) if build_retry
                else send_control_request(port, token, request, timeout=5.0,
                                          diagnostics=diagnostics))
    # Only retry before any bytes were sent. A receive failure can mean the
    # daemon already queued the request, so resubmission could duplicate it.
    if (response is None and not build_retry and action != "stop"
            and diagnostics.get("phase") == "connect"):
        recovered = prepare_control()
        if recovered is not None:
            if args.command:
                routing_error = command_target_run_error(args, recovered)
                if routing_error:
                    print(f"[DEV CONTROL] {routing_error}", file=sys.stderr)
                    return 2
            current = recovered
            port, token = current.get("control_port"), current.get("control_token")
            request["token"] = token
            response = send_control_request(port, token, request, timeout=5.0,
                                            diagnostics=diagnostics)
    if response is None:
        print(f"[DEV CONTROL] daemon reply unavailable phase={diagnostics.get('phase', 'unknown')} "
              f"error={diagnostics.get('error', 'unknown')}; "
              "check whether the command was queued before retrying", file=sys.stderr)
        return 2

    if args.json:
        print(json.dumps(response, indent=2))
    else:
        print(f"[DEV CONTROL] action={action} accepted={response.get('accepted')} "
              f"queued={response.get('queued', False)}")
        if response.get("error"):
            print(f"[DEV CONTROL] error={response['error']}", file=sys.stderr)

    if action == "command" and response.get("accepted"):
        runtime_id = str(request.get("runtime_id") or "")
        if runtime_id:
            deadline = time.time() + float(args.command_timeout)
            result_row = None
            while time.time() < deadline:
                latest = send_control_request(
                    port, token, {"token": token, "action": "status"}, timeout=3.0)
                control = ((latest or {}).get("state") or {}).get("last_control") or {}
                if control.get("request_id") == request.get("request_id"):
                    results = control.get("results") or []
                    if results:
                        result_row = results[0]
                    if control.get("status") == "rejected":
                        print(f"[DEV CONTROL] runtime command rejected: {control.get('message', '')}", file=sys.stderr)
                        return 1
                    if result_row:
                        break
                time.sleep(0.2)
            if not result_row:
                print("[DEV CONTROL] runtime command was not queued before timeout", file=sys.stderr)
                return 1
            events_path = str(result_row.get("client_journal_path") or "")
            result = wait_for_command_result(
                [events_path], str(result_row.get("request_id") or ""),
                timeout=max(0.1, deadline-time.time()))
            print(f"[DEV CONTROL] runtime={runtime_id} command=\"{args.command}\" delivered={result['delivered']} completed={result['completed']} event={result['event'] or '-'}")
            print(f"[DEV CONTROL] events={_terminal_file_link(events_path)}")
            return 0 if result["completed"] else 1
        requested_client = str(request.get("client_id", "") or "")
        chosen = None
        for inst in (current.get("instances") or []):
            if inst.get("role") == "client" and (
                    not requested_client or inst.get("instance_id") == requested_client):
                chosen = inst
                break
        events_path = str((chosen or {}).get("journal_path") or
                          current.get("client_journal_path") or
                          current.get("events_path") or "")
        control_journal = str(current.get("events_path") or "")
        result = wait_for_command_result(
            [events_path, control_journal], request["request_id"],
            timeout=float(args.command_timeout), start_offset=pre_offset)
        print(f"[DEV CONTROL] command=\"{args.command}\" delivered={result['delivered']} "
              f"completed={result['completed']} event={result['event'] or '-'} "
              f"tick={result['tick'] if result['tick'] is not None else '-'}"
              + (f" reason=\"{result['reason']}\"" if result["reason"] else ""))
        print(f"[DEV CONTROL] events={_terminal_file_link(events_path)}")
        return 0 if result["completed"] else 1

    if action in ("build", "game-dll", "batch-build") and response.get("accepted") and args.wait_for_build:
        agent = str(request.get("agent") or request.get("requested_by") or "ai")
        _work_wait(agent, "build_wait",
                   reason=f"{action} {request['request_id']}",
                   build_id=request["request_id"])
        try:
            return wait_for_build_request(
                request["request_id"], timeout=float(args.build_timeout)
            )
        finally:
            _work_resume(agent)

    return 0 if response.get("accepted") else 1


def main() -> int:
    from dev_loop.cli import create_parser
    raw_argv = list(sys.argv[1:])
    if "--job-run" in raw_argv:
        index = raw_argv.index("--job-run")
        if index + 1 < len(raw_argv) and raw_argv[index + 1] == "--":
            raw_argv = raw_argv[:index + 1] + raw_argv[index + 2:]
    args = create_parser().parse_args(raw_argv)

    if args.restart_watcher:
        current = read_current_run() or {}
        ok, detail = restart_verified_watcher(
            str(current.get("profile") or args.profile),
            current.get("launch_mode") or args.launch_mode,
            str(current.get("launch_visibility") or args.launch_visibility or "visible"))
        print(f"[DEV WATCHER] {detail}")
        return 0 if ok else 2

    launch_result = _run_launch_report(args)
    if launch_result is not None:
        return launch_result
    coord_result = _run_coord_request(args)
    if coord_result is not None:
        return coord_result

    if getattr(args, "dashboard_policy", ""):
        if args.dashboard_policy == "status":
            policy = dashboard_policy()
            print(f"[DEV DASHBOARD] required={str(policy['required']).lower()} path={policy['path']}")
        else:
            required = args.dashboard_policy == "on"
            policy = set_dashboard_required(required)
            print(f"[DEV DASHBOARD] required={str(policy['required']).lower()} path={policy['path']}")
            if required:
                pid = ensure_dashboard(args.profile, args.launch_mode, "visible")
                print(f"[DEV DASHBOARD] pid={pid or 0}")
        return 0

    if getattr(args, "ensure_dashboard", False):
        pid = ensure_dashboard(args.profile, args.launch_mode, "visible")
        print(f"[DEV DASHBOARD] required={str(dashboard_policy()['required']).lower()} pid={pid or 0}")
        return 0

    if args.start_test_run or args.start_test_client:
        ensure_dashboard(args.profile, args.launch_mode, "visible")

    # Isolated test runs are per-agent gameplay sessions, not build daemons.
    # They use the canonical root CLI and a pinned published artifact, while
    # keeping their process pair, run manifest, commands, and journals separate
    # from the primary editor/gameplay run.
    if (args.start_test_run or args.start_test_client or args.list_test_runs or
            args.stop_test_run or (args.run_id and args.command)):
        from dev_loop import parallel_test_runs
        try:
            if args.start_test_run:
                result = parallel_test_runs.start_parallel_run(
                    args.test_profile, args.test_launch_mode, args.test_map,
                    build_id=getattr(args, "test_build_id", "") or "",
                    game_generation=int(getattr(args, "test_game_generation", 0) or 0),
                    agent=(getattr(args, "coord_agent", "") or
                           os.environ.get("MIMITA_AGENT_ID", "") or "").strip(),
                    retain_until_stopped=bool(args.test_retain_until_stopped),
                    visible=not bool(getattr(args, "test_headless", False)),
                    perf_report_mode=2)
                print(json.dumps(result, indent=2) if args.json else
                      f"[DEV TEST RUN] run={result['run_id']} status={result['status']} "
                      f"build={result['build_identity']['build_id']} "
                      f"game_generation={result['build_identity']['game_generation']} "
                      f"server_events={result['server_journal_path']} "
                      f"client_events={result['client_journal_path']}")
                return 0
            if args.start_test_client:
                if not args.run_id:
                    raise RuntimeError("--start-test-client requires --run-id")
                result = parallel_test_runs.start_second_client(
                    args.run_id, args.test_client_name)
                print(json.dumps(result, indent=2) if args.json else
                      f"[DEV TEST RUN] run={result['run_id']} client={result['client_id']} "
                      f"status={result['state']} events={result['client_journal_path']}")
                return 0
            if args.list_test_runs:
                runs = parallel_test_runs.list_parallel_runs()
                print(json.dumps(runs, indent=2) if args.json else
                      "\n".join(
                          f"[DEV TEST RUN] {row.get('run_id')} {row.get('status')} "
                          f"mode={row.get('mode')} build={row.get('build_id')} "
                          f"dir={row.get('run_dir')}" for row in runs) or
                      "[DEV TEST RUN] no isolated test runs")
                return 0
            if args.stop_test_run:
                # R-AGENT-RUN-RELEASE-01 checks the releasing session.
                result = parallel_test_runs.stop_parallel_run(
                    args.stop_test_run,
                    lambda pid: windows_process_identity(
                        pid, fresh=True, timeout_seconds=10.0),
                    owner_session=args.stop_test_run_session)
                print(json.dumps(result, indent=2) if args.json else
                      f"[DEV TEST RUN] run={result['run_id']} status={result['status']} "
                      f"stopped={result['stopped_pids']} failures={result['failures']}")
                return 0 if not result["failures"] else 1
            queued = parallel_test_runs.queue_parallel_command(
                args.run_id, args.client or "client-01", args.command)
            result = wait_for_command_result(
                [queued["client_journal_path"],
                 str(Path(queued["client_journal_path"]).parents[1] / "dev-loop" / "events.jsonl")],
                queued["request_id"], timeout=float(args.command_timeout))
            print(f"[DEV TEST RUN] command=\"{args.command}\" run={args.run_id} "
                  f"delivered={result['delivered']} completed={result['completed']} "
                  f"event={result['event'] or '-'} tick={result['tick'] if result['tick'] is not None else '-'}")
            print(f"[DEV TEST RUN] client_events={queued['client_journal_path']}")
            return 0 if result["completed"] else 1
        except (OSError, RuntimeError, ValueError, subprocess.SubprocessError) as error:
            print(f"[DEV TEST RUN] failed: {error}", file=sys.stderr)
            return 2

    control = bool(args.status or args.request or args.command or args.scenario_file
                   or args.list_instances or args.start_server or args.start_client
                   or args.stop_instance or args.restart_instance or args.ai_match
                   or args.job_run is not None or args.job_list or args.job_status
                   or args.job_stop or args.job_log)

    if args.ai_match:
        args.profile = args.ai_profile
        if not args.launch_mode:
            args.launch_mode = args.ai_launch_mode

    if (args.daemon or args.dev_loop_role == "daemon") and not control:
        owner_pid = acquire_dev_loop_lock()
        profile = load_profile(args.profile)
        try:
            DevLoop(
                profile,
                args.auto_restart,
                args.launch_mode,
                args.launch_visibility,
                hot_client=args.hot_client,
            ).run()
        finally:
            release_dev_loop_lock(owner_pid)
        return 0

    if control or args.ensure_running:
        return run_control_client(args)

    # Default entry (including the desktop shortcut): the visible dashboard.
    result = run_dashboard(args)
    if result == 75:  # dev_loop.gui.GUI_RESTART_REQUESTED
        try:
            # run_dashboard has already detached and released the singleton
            # lock; replace this view process with a fresh interpreter session.
            os.execv(sys.executable, [sys.executable, *sys.argv])
        except OSError as error:
            print(f"[DEV DASHBOARD] GUI restart failed: {error}", file=sys.stderr)
            return 1
    return result


if __name__ == "__main__":
    raise SystemExit(main())
