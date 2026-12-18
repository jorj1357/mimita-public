"""Console hygiene for short-lived dev-loop helper processes on Windows.

The daemon and watchdog run detached with no console. A console-subsystem
helper (Python, git, taskkill, ...) launched without ``CREATE_NO_WINDOW`` then
gets a fresh visible console, which Windows Terminal displays and may focus.
Helpers must be created hidden; intentionally visible clients/dashboards use
their own launch paths instead.
"""

from __future__ import annotations

import os
import subprocess


def hidden_subprocess_kwargs() -> dict:
    """Return subprocess keyword arguments that keep a helper windowless."""
    if os.name != "nt":
        return {}
    startupinfo = subprocess.STARTUPINFO()
    startupinfo.dwFlags |= subprocess.STARTF_USESHOWWINDOW
    startupinfo.wShowWindow = subprocess.SW_HIDE
    return {
        "creationflags": getattr(subprocess, "CREATE_NO_WINDOW", 0),
        "startupinfo": startupinfo,
    }


def run_hidden(command, **kwargs):
    """Run a short-lived helper without allocating a visible console window."""
    for key, value in hidden_subprocess_kwargs().items():
        kwargs.setdefault(key, value)
    return subprocess.run(command, **kwargs)
