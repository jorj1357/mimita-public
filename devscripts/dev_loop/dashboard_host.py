"""Host one verified agent client in a Windows dashboard frame.

The game retains its process and OpenGL context. All native calls run on the
dashboard UI thread. A failed or detached client remains hidden.
"""

import ctypes
from ctypes import wintypes
from datetime import datetime, timezone
import json
import os
from pathlib import Path

from devscripts.dev_loop.agent_windows import is_game_window


def same_process_identity(first, second):
    """Require matching executable and creation time before hosting a managed PID."""
    def started(row):
        try:
            value = datetime.fromisoformat(str(row.get("process_started_utc") or "").replace("Z", "+00:00"))
            return value.astimezone(timezone.utc).isoformat(timespec="milliseconds") if value.tzinfo else ""
        except (TypeError, ValueError):
            return ""

    a, b = started(first), started(second)
    exe_a, exe_b = first.get("executable"), second.get("executable")
    return bool(first.get("pid") and first.get("pid") == second.get("pid") and a and a == b and exe_a and exe_b
                and os.path.normcase(os.path.normpath(exe_a)) == os.path.normcase(os.path.normpath(exe_b)))


def is_hostable_client(row):
    """Only the launcher can mark a verified AI client eligible for hosting."""
    managed = (str(row.get("launch_owner") or "").startswith("AI · ") or
               row.get("presentation_policy") == "dashboard")
    return (row.get("host_identity_verified") is True
            and row.get("role") == "client" and bool(row.get("process_started_utc"))
            and bool(row.get("pid"))
            and managed
            and (row.get("window_placement") or {}).get("result") in
            ("dashboard_pending", "shown_noactivate", "minimized_noactivate"))


def is_agent_server(row):
    return (row.get("host_identity_verified") is True and row.get("role") == "server"
            and bool(row.get("process_started_utc"))
            and (str(row.get("launch_owner") or "").startswith("AI · ") or
                 row.get("presentation_policy") == "dashboard"))


def server_output(path):
    """Read a bounded tail of a checkout journal for the dashboard console."""
    try:
        root = (Path(__file__).resolve().parents[2] / "logs").resolve()
        file = Path(path).resolve()
        if not file.is_relative_to(root):
            return "Journal is outside the checkout logs directory."
        with file.open("rb") as stream:
            stream.seek(0, 2)
            offset = max(0, stream.tell() - 65536)
            stream.seek(offset)
            if offset:
                stream.readline(65536)
            lines = stream.read(65536).decode("utf-8", errors="replace").splitlines()
        output = []
        for line in lines[-100:]:
            try:
                row = json.loads(line)
                output.append(f"{row.get('wall_time', '')}  {row.get('event', '')}  "
                              f"{row.get('reason', '')}".rstrip())
            except (ValueError, AttributeError):
                continue
        return "\n".join(output) or "Waiting for server events."
    except (OSError, TypeError, ValueError):
        return "Server journal unavailable."


def flash_dashboard(hwnd):
    """Request taskbar attention without activating the dashboard."""
    if os.name != "nt" or not hwnd:
        return False
    try:
        api = ctypes.WinDLL("user32", use_last_error=True)
        api.GetAncestor.argtypes = [wintypes.HWND, wintypes.UINT]
        api.GetAncestor.restype = wintypes.HWND
        root = api.GetAncestor(hwnd, 2)  # GA_ROOT
        class FlashInfo(ctypes.Structure):
            _fields_ = [("size", wintypes.UINT), ("hwnd", wintypes.HWND),
                        ("flags", wintypes.DWORD), ("count", wintypes.UINT),
                        ("timeout", wintypes.DWORD)]
        api.FlashWindowEx.argtypes = [ctypes.POINTER(FlashInfo)]
        info = FlashInfo(ctypes.sizeof(FlashInfo), root, 2, 3, 0)  # FLASHW_TRAY
        api.FlashWindowEx(ctypes.byref(info))
        return bool(root)
    except (OSError, AttributeError, ValueError):
        return False


def foreground_window():
    if os.name != "nt":
        return 0
    try:
        api = ctypes.WinDLL("user32", use_last_error=True)
        api.GetForegroundWindow.restype = wintypes.HWND
        return api.GetForegroundWindow() or 0
    except (OSError, AttributeError):
        return 0


class ClientHost:
    def __init__(self):
        self.window = 0
        self.pid = 0
        self.started = ""
        self.style = 0
        self.ex_style = 0
        self.parent = 0
        self.size = None
        self.api = None

    def _api(self):
        if self.api is not None:
            return self.api
        if os.name != "nt":
            raise OSError("Interactive hosting requires Windows")
        api = ctypes.WinDLL("user32", use_last_error=True)
        ptr = ctypes.c_ssize_t
        api.GetWindowThreadProcessId.argtypes = [wintypes.HWND, ctypes.POINTER(wintypes.DWORD)]
        api.GetClassNameW.argtypes = [wintypes.HWND, wintypes.LPWSTR, ctypes.c_int]
        api.GetWindowTextW.argtypes = [wintypes.HWND, wintypes.LPWSTR, ctypes.c_int]
        api.IsWindow.argtypes = [wintypes.HWND]
        api.GetParent.argtypes = [wintypes.HWND]
        api.GetParent.restype = wintypes.HWND
        api.SetParent.argtypes = [wintypes.HWND, wintypes.HWND]
        api.SetParent.restype = wintypes.HWND
        api.GetWindowDpiAwarenessContext.argtypes = [wintypes.HWND]
        api.GetWindowDpiAwarenessContext.restype = wintypes.HANDLE
        api.AreDpiAwarenessContextsEqual.argtypes = [wintypes.HANDLE, wintypes.HANDLE]
        api.AreDpiAwarenessContextsEqual.restype = wintypes.BOOL
        api.ShowWindow.argtypes = [wintypes.HWND, ctypes.c_int]
        api.SetWindowPos.argtypes = [wintypes.HWND, wintypes.HWND, ctypes.c_int,
                                     ctypes.c_int, ctypes.c_int, ctypes.c_int, wintypes.UINT]
        api.SetWindowPos.restype = wintypes.BOOL
        self.get_long = getattr(api, "GetWindowLongPtrW", None) or api.GetWindowLongW
        self.set_long = getattr(api, "SetWindowLongPtrW", None) or api.SetWindowLongW
        self.get_long.argtypes = [wintypes.HWND, ctypes.c_int]
        self.get_long.restype = ptr
        self.set_long.argtypes = [wintypes.HWND, ctypes.c_int, ptr]
        self.set_long.restype = ptr
        self.api = api
        return api

    def _find(self, api, pid):
        found = []
        callback = ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
        api.EnumWindows.argtypes = [callback, wintypes.LPARAM]

        @callback
        def visit(hwnd, _data):
            owner = wintypes.DWORD()
            api.GetWindowThreadProcessId(hwnd, ctypes.byref(owner))
            if owner.value == pid:
                cls, title = ctypes.create_unicode_buffer(256), ctypes.create_unicode_buffer(512)
                api.GetClassNameW(hwnd, cls, len(cls))
                api.GetWindowTextW(hwnd, title, len(title))
                if is_game_window(cls.value, title.value):
                    found.append(hwnd)
            return True

        api.EnumWindows(visit, 0)
        if len(found) != 1:
            raise OSError("Client window is not ready or is ambiguous")
        return found[0]

    def _set_style(self, hwnd, index, value):
        ctypes.set_last_error(0)
        result = self.set_long(hwnd, index, value)
        if not result and ctypes.get_last_error():
            raise ctypes.WinError(ctypes.get_last_error())

    def attach(self, pid, started, parent, width, height):
        from devscripts.dev_loop.parallel_test_runs import _process_identity

        if self.window:
            raise OSError("Detach the current client first")
        identity = _process_identity(pid)
        expected = {"pid": pid, "executable": identity.get("executable"),
                    "process_started_utc": started}
        if not same_process_identity(expected, {"pid": pid, **identity}):
            raise OSError("Client process identity changed")
        api = self._api()
        hwnd = self._find(api, pid)
        a = api.GetWindowDpiAwarenessContext(hwnd)
        b = api.GetWindowDpiAwarenessContext(parent)
        if not a or not b or not api.AreDpiAwarenessContextsEqual(a, b):
            raise OSError("Client and dashboard have different Windows DPI modes")
        style, ex_style = self.get_long(hwnd, -16), self.get_long(hwnd, -20)
        old_parent = api.GetParent(hwnd) or 0
        if old_parent:
            raise OSError("Client already has a parent window")
        api.ShowWindow(hwnd, 0)
        try:
            # WS_CHILD, without popup, caption, resize frame or taskbar style.
            self._set_style(hwnd, -16, (style & ~(0x80000000 | 0x00C00000 | 0x00040000)) | 0x40000000)
            self._set_style(hwnd, -20, (ex_style & ~0x40000) | 0x80)
            ctypes.set_last_error(0)
            previous = api.SetParent(hwnd, parent)
            if not previous and ctypes.get_last_error():
                raise ctypes.WinError(ctypes.get_last_error())
        except OSError:
            self._set_style(hwnd, -16, style)
            self._set_style(hwnd, -20, ex_style)
            raise
        self.window, self.pid, self.started = hwnd, pid, started
        self.style, self.ex_style, self.parent = style, ex_style, old_parent
        try:
            self.resize(width, height, show=True)
        except OSError:
            self.detach()
            raise

    def resize(self, width, height, *, show=False):
        if not self.window or width < 2 or height < 2:
            return
        size = (int(width), int(height))
        if size == self.size and not show:
            return
        # NOACTIVATE | NOZORDER | FRAMECHANGED | ASYNCWINDOWPOS
        flags = 0x10 | 0x4 | 0x20 | 0x4000 | (0x40 if show else 0)
        if not self.api.SetWindowPos(self.window, None, 0, 0, *size, flags):
            raise ctypes.WinError(ctypes.get_last_error())
        self.size = size

    def detach(self):
        if not self.window:
            return
        api, hwnd = self.api, self.window
        if api.IsWindow(hwnd):
            owner = wintypes.DWORD()
            api.GetWindowThreadProcessId(hwnd, ctypes.byref(owner))
            if owner.value == self.pid:
                api.ShowWindow(hwnd, 0)
                ctypes.set_last_error(0)
                previous = api.SetParent(hwnd, self.parent or None)
                if not previous and ctypes.get_last_error():
                    raise ctypes.WinError(ctypes.get_last_error())
                self._set_style(hwnd, -16, self.style)
                self._set_style(hwnd, -20, self.ex_style)
                api.SetWindowPos(hwnd, None, 0, 0, 0, 0, 0x1 | 0x2 | 0x4 | 0x10 | 0x20)
        self.window = self.pid = 0
        self.started = ""
        self.size = None
