from __future__ import annotations

import math
import re


def parse_timecode(value: str) -> float:
    text = value.strip()
    if not text:
        raise ValueError("empty timecode")
    if re.search(r"[hms]", text, re.IGNORECASE):
        match = re.fullmatch(r"\s*(?:(\d+(?:\.\d+)?)\s*h\s*)?(?:(\d+(?:\.\d+)?)\s*m\s*)?(?:(\d+(?:\.\d+)?)\s*s\s*)?", text, re.IGNORECASE)
        if not match or not any(match.groups()):
            raise ValueError(f"invalid timecode: {value}")
        seconds = sum(float(n or 0) * unit for n, unit in zip(match.groups(), (3600, 60, 1)))
        if not math.isfinite(seconds):
            raise ValueError("timecode must be finite")
        return seconds
    parts = text.split(":")
    if len(parts) > 3:
        raise ValueError(f"invalid timecode: {value}")
    try:
        if len(parts) == 1:
            seconds = float(parts[0])
        elif len(parts) == 2:
            seconds = int(parts[0]) * 60 + float(parts[1])
        else:
            seconds = int(parts[0]) * 3600 + int(parts[1]) * 60 + float(parts[2])
    except ValueError as exc:
        raise ValueError(f"invalid timecode: {value}") from exc
    if not math.isfinite(seconds) or seconds < 0:
        raise ValueError("timecode cannot be negative")
    return seconds


def format_timecode(seconds: float, include_ms: bool = False) -> str:
    seconds = max(0.0, seconds)
    hours = int(seconds // 3600)
    minutes = int((seconds % 3600) // 60)
    whole_seconds = int(seconds % 60)
    if include_ms:
        millis = int(round((seconds - int(seconds)) * 1000))
        return f"{hours:02d}:{minutes:02d}:{whole_seconds:02d}.{millis:03d}"
    return f"{hours:02d}:{minutes:02d}:{whole_seconds:02d}"


def parse_range(value: str) -> tuple[float, float]:
    lowered = value.lower()
    if " to " not in lowered:
        raise ValueError("use format: 00:03:30 to 00:03:45")
    start_raw, end_raw = lowered.split(" to ", 1)
    start = parse_timecode(start_raw)
    end = parse_timecode(end_raw)
    if end <= start:
        raise ValueError("end must be after start")
    return start, end
