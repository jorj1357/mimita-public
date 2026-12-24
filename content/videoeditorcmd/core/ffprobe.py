from __future__ import annotations

import json
import shutil
import subprocess
from pathlib import Path

from core.debug import debug
from core.timecode import format_timecode


def ensure_ffprobe_available() -> bool:
    found = shutil.which("ffprobe") is not None
    debug("ffprobe found on PATH." if found else "ffprobe not found on PATH.", "ffprobe")
    return found


def probe_json(path: Path) -> dict:
    result = subprocess.run(
        [
            "ffprobe",
            "-v",
            "error",
            "-show_format",
            "-show_streams",
            "-of",
            "json",
            str(path),
        ],
        check=True,
        capture_output=True,
        text=True,
    )
    return json.loads(result.stdout)


def get_duration(path: Path) -> float:
    data = probe_json(path)
    duration = float(data.get("format", {}).get("duration", 0.0))
    debug(f"Duration: {format_timecode(duration)}", "ffprobe")
    return duration


def has_audio_stream(path: Path) -> bool:
    try:
        data = probe_json(path)
    except subprocess.CalledProcessError:
        return False
    return any(stream.get("codec_type") == "audio" for stream in data.get("streams", []))
