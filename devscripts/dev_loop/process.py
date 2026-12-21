"""Console hygiene for short-lived dev-loop helper processes on Windows.

The daemon and watchdog run without a visible console. A console-subsystem
helper (Python, git, taskkill, ...) launched without ``CREATE_NO_WINDOW`` then
gets a fresh visible console, which Windows Terminal displays and may focus.
Helpers must be created hidden; intentionally visible clients/dashboards use
their own launch paths instead.

A hidden root console also protects nested descendants: children inherit the
invisible console, so a script that starts another script without explicit
flags still stays windowless. A GUI-subsystem parent has no console to
inherit, so it must pass ``CREATE_NO_WINDOW`` for each console child itself.
"""

from __future__ import annotations

import os
import subprocess


def hidden_startupinfo():
    """Return STARTUPINFO requesting a hidden window on Windows, else None."""
    if os.name != "nt":
        return None
    startupinfo = subprocess.STARTUPINFO()
    startupinfo.dwFlags |= subprocess.STARTF_USESHOWWINDOW
    startupinfo.wShowWindow = subprocess.SW_HIDE
    return startupinfo


def hidden_creationflags() -> int:
    """Return Windows creation flags that allocate no visible console."""
    if os.name != "nt":
        return 0
    return getattr(subprocess, "CREATE_NO_WINDOW", 0)


def hidden_subprocess_kwargs() -> dict:
    """Return subprocess keyword arguments that keep a helper windowless."""
    if os.name != "nt":
        return {}
    return {
        "creationflags": hidden_creationflags(),
        "startupinfo": hidden_startupinfo(),
    }


def run_hidden(command, **kwargs):
    """Run a short-lived helper without allocating a visible console window."""
    for key, value in hidden_subprocess_kwargs().items():
        kwargs.setdefault(key, value)
    return subprocess.run(command, **kwargs)
