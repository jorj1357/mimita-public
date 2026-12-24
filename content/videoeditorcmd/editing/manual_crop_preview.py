from __future__ import annotations

import subprocess
from pathlib import Path

from core.debug import debug, warn


_ffplay_process: subprocess.Popen | None = None


def _crop_filter(width: int, height: int, top: int, bottom: int, left: int, right: int) -> str:
    out_w = width - left - right
    out_h = height - top - bottom
    return f"crop={out_w}:{out_h}:{left}:{top}"


def start_preview(input_path: Path, width: int, height: int, top: int = 0, bottom: int = 0, left: int = 0, right: int = 0) -> None:
    global _ffplay_process
    stop_preview()
    out_w = width - left - right
    out_h = height - top - bottom
    if out_w <= 0 or out_h <= 0:
        warn(f"Invalid crop dimensions: {out_w}x{out_h}, skipping preview update.")
        return
    cf = _crop_filter(width, height, top, bottom, left, right)
    try:
        _ffplay_process = subprocess.Popen(
            ["ffplay", "-hide_banner", "-i", str(input_path), "-vf", cf],
            stdout=subprocess.DEVNULL,
            stderr=subprocess.DEVNULL,
        )
        debug("Preview window launched.", "crop")
    except FileNotFoundError:
        warn("ffplay not found on PATH. Video preview unavailable.")
    except Exception as exc:
        warn(f"Failed to launch preview: {exc}")


def stop_preview() -> None:
    global _ffplay_process
    if _ffplay_process is not None:
        try:
            _ffplay_process.kill()
            _ffplay_process.wait(timeout=3)
        except Exception:
            pass
        _ffplay_process = None


def update_preview(input_path: Path, width: int, height: int, top: int = 0, bottom: int = 0, left: int = 0, right: int = 0) -> None:
    start_preview(input_path, width, height, top, bottom, left, right)
