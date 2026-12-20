"""Windows presentation of dev-loop agent clients. The dashboard owns settings."""

from __future__ import annotations

import ctypes
from ctypes import wintypes
import json
import os
from pathlib import Path
import tempfile

SETTINGS = Path(__file__).resolve().parents[2] / ".dev" / "agent-window-display.json"
AUTO = "auto"


def apply_agent_policy(env: dict[str, str], *, agent: bool) -> None:
    """Apply after mode overrides so agent settings cannot be bypassed."""
    env["MIMITA_AGENT_WINDOWED"] = "1" if agent else "0"
    if agent:
        env["MIMITA_SUPPRESS_WINDOW_FOCUS"] = "1"
        env["MIMITA_AGENT_HEADLESS_GUI"] = "1"


def is_game_window(class_name: str, title: str) -> bool:
    """GLFW also creates a titled message helper using the same window class."""
    return (class_name.startswith("GLFW") and bool(title.strip())
            and title.strip().casefold() != "glfw message window")


def selected_display() -> str:
    try:
        return str(json.loads(SETTINGS.read_text(encoding="utf-8")).get("display") or AUTO)
    except (OSError, ValueError, AttributeError):
        return AUTO


def save_display(display: str) -> None:
    SETTINGS.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(mode="w", encoding="utf-8", dir=SETTINGS.parent,
                                     delete=False) as stream:
        json.dump({"display": display}, stream)
        temporary = stream.name
    os.replace(temporary, SETTINGS)


def displays() -> list[dict]:
    if os.name != "nt":
        return []
    user32 = ctypes.WinDLL("user32", use_last_error=True)

    class MonitorInfo(ctypes.Structure):
        _fields_ = [("size", wintypes.DWORD), ("monitor", wintypes.RECT),
                    ("work", wintypes.RECT), ("flags", wintypes.DWORD),
                    ("device", wintypes.WCHAR * 32)]

    callback_type = ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HANDLE,
                                       wintypes.HDC, ctypes.POINTER(wintypes.RECT),
                                       wintypes.LPARAM)
    user32.GetMonitorInfoW.argtypes = [wintypes.HANDLE, ctypes.POINTER(MonitorInfo)]
    user32.GetMonitorInfoW.restype = wintypes.BOOL
    user32.EnumDisplayMonitors.argtypes = [wintypes.HDC, ctypes.POINTER(wintypes.RECT),
                                          callback_type, wintypes.LPARAM]
    user32.EnumDisplayMonitors.restype = wintypes.BOOL
    found = []

    @callback_type
    def visit(handle, _dc, _rect, _data):
        info = MonitorInfo()
        info.size = ctypes.sizeof(info)
        if user32.GetMonitorInfoW(handle, ctypes.byref(info)):
            found.append({"device": info.device, "primary": bool(info.flags & 1),
                          "work": (info.work.left, info.work.top,
                                   info.work.right, info.work.bottom)})
        return True

    user32.EnumDisplayMonitors(None, None, visit, 0)
    return sorted(found, key=lambda item: (not item["primary"], item["device"]))


def choose_display(available: list[dict], selection: str, watch: bool = False) -> dict | None:
    if selection == AUTO:
        chosen = next((item for item in available if not item["primary"]), None)
    else:
        chosen = next((item for item in available if item["device"] == selection), None)
    if chosen is None and watch:
        chosen = next((item for item in available if item["primary"]), None)
    return chosen


def present(pid: int, *, watch: bool = False) -> dict:
    """Show an already-created hidden GLFW window without activating it."""
    try:
        return _present(pid, watch=watch)
    except (OSError, AttributeError, ValueError) as error:
        return {"result": "hidden", "reason": f"window presentation failed: {error}"}


def _present(pid: int, *, watch: bool) -> dict:
    if os.name != "nt":
        return {"result": "hidden", "reason": "Windows presentation unavailable"}
    available = displays()
    display = choose_display(available, selected_display(), watch)
    if not display:
        return {"result": "hidden", "reason": "selected display unavailable"}
    user32 = ctypes.WinDLL("user32", use_last_error=True)
    user32.GetForegroundWindow.restype = wintypes.HWND
    foreground_before = user32.GetForegroundWindow() or 0
    callback_type = ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
    user32.GetWindowThreadProcessId.argtypes = [wintypes.HWND, ctypes.POINTER(wintypes.DWORD)]
    user32.GetClassNameW.argtypes = [wintypes.HWND, wintypes.LPWSTR, ctypes.c_int]
    user32.GetWindowTextLengthW.argtypes = [wintypes.HWND]
    user32.GetWindowTextW.argtypes = [wintypes.HWND, wintypes.LPWSTR, ctypes.c_int]
    user32.EnumWindows.argtypes = [callback_type, wintypes.LPARAM]
    user32.GetWindowRect.argtypes = [wintypes.HWND, ctypes.POINTER(wintypes.RECT)]
    get_style = user32.GetWindowLongPtrW if ctypes.sizeof(ctypes.c_void_p) == 8 else user32.GetWindowLongW
    set_style = user32.SetWindowLongPtrW if ctypes.sizeof(ctypes.c_void_p) == 8 else user32.SetWindowLongW
    get_style.argtypes = [wintypes.HWND, ctypes.c_int]
    get_style.restype = ctypes.c_ssize_t
    set_style.argtypes = [wintypes.HWND, ctypes.c_int, ctypes.c_ssize_t]
    set_style.restype = ctypes.c_ssize_t
    user32.SetWindowPos.argtypes = [wintypes.HWND, wintypes.HWND, ctypes.c_int,
                                    ctypes.c_int, ctypes.c_int, ctypes.c_int, wintypes.UINT]
    user32.SetWindowPos.restype = wintypes.BOOL
    windows = []

    @callback_type
    def visit(hwnd, _data):
        owner = wintypes.DWORD()
        user32.GetWindowThreadProcessId(hwnd, ctypes.byref(owner))
        if owner.value == pid:
            name = ctypes.create_unicode_buffer(256)
            title = ctypes.create_unicode_buffer(512)
            if (user32.GetClassNameW(hwnd, name, len(name)) and
                    user32.GetWindowTextW(hwnd, title, len(title)) and
                    is_game_window(name.value, title.value)):
                windows.append(hwnd)
        return True

    user32.EnumWindows(visit, 0)
    if len(windows) != 1:
        return {"result": "hidden", "reason": "unique GLFW window not found"}
    hwnd = windows[0]
    rect = wintypes.RECT()
    if not user32.GetWindowRect(hwnd, ctypes.byref(rect)):
        return {"result": "hidden", "reason": "window bounds unavailable"}
    left, top, right, bottom = display["work"]
    width, height = rect.right - rect.left, rect.bottom - rect.top
    x = left + max(0, (right - left - width) // 2)
    y = top + max(0, (bottom - top - height) // 2)
    style = get_style(hwnd, -20)
    ctypes.set_last_error(0)
    previous = set_style(hwnd, -20, (style | 0x40000) & ~0x80)  # APPWINDOW, no TOOLWINDOW
    if not previous and ctypes.get_last_error():
        return {"result": "hidden", "reason": "window style update failed"}
    # FRAMECHANGED | NOZORDER | NOACTIVATE | NOSIZE | SHOWWINDOW
    if not user32.SetWindowPos(hwnd, None, x, y, 0, 0, 0x20 | 0x4 | 0x10 | 0x1 | 0x40):
        return {"result": "hidden", "reason": "window placement failed"}
    if watch:
        class FlashInfo(ctypes.Structure):
            _fields_ = [("size", wintypes.UINT), ("hwnd", wintypes.HWND),
                        ("flags", wintypes.DWORD), ("count", wintypes.UINT),
                        ("timeout", wintypes.DWORD)]

        user32.FlashWindowEx.argtypes = [ctypes.POINTER(FlashInfo)]
        flash = FlashInfo(ctypes.sizeof(FlashInfo), hwnd, 0x2, 3, 0)  # FLASHW_TRAY
        user32.FlashWindowEx(ctypes.byref(flash))
    return {"result": "shown_noactivate", "display": display["device"],
            "foreground_before": foreground_before,
            "foreground_after": user32.GetForegroundWindow() or 0,
            "client_hwnd": hwnd, "activation_requested": False}
