"""Regression tests for windowless dev-loop helper subprocesses on Windows."""

from __future__ import annotations

import ctypes
import importlib.util
import json
import os
import subprocess
import sys
import tempfile
import time
import unittest
from pathlib import Path
from types import SimpleNamespace

ROOT = Path(__file__).resolve().parents[2]
if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))
if str(ROOT / "devscripts") not in sys.path:
    sys.path.insert(0, str(ROOT / "devscripts"))

from devscripts.dev_loop import post_build_verify, process  # noqa: E402


def write_json(path: Path, value) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(value), encoding="utf-8")


class HiddenHelperProcessTests(unittest.TestCase):
    def test_hidden_kwargs_hide_windows_helpers(self) -> None:
        kwargs = process.hidden_subprocess_kwargs()
        if os.name != "nt":
            self.assertEqual(kwargs, {})
            return
        self.assertTrue(kwargs["creationflags"] & subprocess.CREATE_NO_WINDOW)
        startupinfo = kwargs["startupinfo"]
        self.assertTrue(startupinfo.dwFlags & subprocess.STARTF_USESHOWWINDOW)
        self.assertEqual(startupinfo.wShowWindow, subprocess.SW_HIDE)

    def test_run_hidden_preserves_stdout_stderr_and_exit_code(self) -> None:
        completed = process.run_hidden(
            [sys.executable, "-c",
             "import sys; print('out'); print('err', file=sys.stderr); "
             "sys.exit(7)"],
            capture_output=True, text=True)
        self.assertEqual(completed.returncode, 7)
        self.assertEqual(completed.stdout.strip(), "out")
        self.assertEqual(completed.stderr.strip(), "err")

    def test_verify_normal_launch_passes_hidden_kwargs_to_runner(self) -> None:
        tmp_root = ROOT / ".dev" / "tmp"
        tmp_root.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(
                prefix="dev-loop-hidden-runner-", dir=tmp_root) as temp:
            root = Path(temp)
            dll = root / "build" / "game" / "generation-3" / "game-g3.dll"
            dll.parent.mkdir(parents=True, exist_ok=True)
            dll.write_bytes(b"dll")
            write_json(root / "build" / "game" / "current.json", {
                "generation": 3, "revision": "rev-3",
                "code_hash": "hash-3", "dll": str(dll)})
            write_json(root / ".dev" / "state.json", {
                "instances": [], "launch_mode": "60"})
            summary = {
                "passed": True, "result": "succeeded",
                "client_alive": True, "server_alive": True,
                "window_visible": True, "snapshots": 4,
                "launch_id": "launch-3", "report_path": "reports/launch-3",
                "client_pid": 70, "client_journal": "client/events.jsonl",
                "physics": {
                    "required": True, "published_generation": 3,
                    "client_loaded_generation": 3, "server_generation": 3,
                    "client_selection_source": "default",
                    "server_selection_source": "default",
                    "gameplay_probe_ok": True,
                },
            }
            seen = {}

            def runner(command, **kwargs):
                seen.update(kwargs)
                return SimpleNamespace(
                    returncode=0, stdout=json.dumps(summary), stderr="")

            result = post_build_verify.verify_normal_launch(
                root, generation=3, attempt_id="attempt-hidden",
                timeout=5.0, runner=runner)
            self.assertTrue(result["passed"], result["failures"])
            if os.name == "nt":
                self.assertTrue(
                    seen.get("creationflags", 0) & subprocess.CREATE_NO_WINDOW)
                self.assertIsInstance(seen.get("startupinfo"),
                                      subprocess.STARTUPINFO)
            else:
                self.assertNotIn("creationflags", seen)
                self.assertNotIn("startupinfo", seen)

    @unittest.skipUnless(os.name == "nt", "Windows window activation semantics")
    def test_show_client_window_does_not_take_foreground(self) -> None:
        spec = importlib.util.spec_from_file_location(
            "devloop_hidden_focus_test", ROOT / "devscripts" / "dev-loop.py")
        assert spec and spec.loader
        dev_loop = importlib.util.module_from_spec(spec)
        sys.modules[spec.name] = dev_loop
        spec.loader.exec_module(dev_loop)
        child_code = r"""
import ctypes, time
from ctypes import wintypes
u = ctypes.windll.user32
u.CreateWindowExW.argtypes = [
    wintypes.DWORD, wintypes.LPCWSTR, wintypes.LPCWSTR, wintypes.DWORD,
    ctypes.c_int, ctypes.c_int, ctypes.c_int, ctypes.c_int,
    wintypes.HWND, wintypes.HMENU, wintypes.HINSTANCE, wintypes.LPVOID]
u.CreateWindowExW.restype = wintypes.HWND
hwnd = u.CreateWindowExW(0, "STATIC", "mimita-focus-test-window",
                         0x00CF0000, 80, 80, 220, 140, 0, 0, 0, 0)
print(int(hwnd), flush=True)
msg = wintypes.MSG()
end = time.time() + 15
while time.time() < end:
    while u.PeekMessageW(ctypes.byref(msg), 0, 0, 0, 1):
        u.TranslateMessage(ctypes.byref(msg))
        u.DispatchMessageW(ctypes.byref(msg))
    time.sleep(0.02)
"""
        child = subprocess.Popen(
            [sys.executable, "-c", child_code], stdout=subprocess.PIPE,
            text=True, creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
        try:
            hwnd = int(child.stdout.readline().strip())
            child.stdout.close()
            user32 = ctypes.windll.user32
            foreground_before = int(user32.GetForegroundWindow() or 0)
            windows = dev_loop._set_process_windows_visible(child.pid, True)
            time.sleep(0.1)
            foreground_after = int(user32.GetForegroundWindow() or 0)
            shown = [item for item in windows if item["hwnd"] == hwnd]
            self.assertTrue(shown and shown[0]["visible_after"], windows)
            self.assertEqual(foreground_before, foreground_after)
        finally:
            child.terminate()
            child.wait(timeout=5)


if __name__ == "__main__":
    unittest.main()
