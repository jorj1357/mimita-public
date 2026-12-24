from __future__ import annotations

from pathlib import Path

from automation.ranges import TimeRange
from automation.silence_detection import detect_silence
from core.debug import debug, warn


def suggest_boring_parts(input_path: Path) -> list[TimeRange]:
    debug(f"Suggesting boring parts for: {input_path}", "automation")
    try:
        silent_ranges = detect_silence(input_path)
    except Exception as exc:
        warn(f"Silence-based boring-part scoring failed: {exc}")
        silent_ranges = []

    suggestions = [
        TimeRange(start=item.start, end=item.end, label="low-audio-placeholder", score=min(1.0, item.duration / 5.0))
        for item in silent_ranges
    ]
    debug("TODO: add motion, transcript, repetition, and engagement scoring.", "automation")
    debug(f"Suggested {len(suggestions)} boring range(s).", "automation")
    return suggestions


def print_boring_parts(ranges: list[TimeRange]) -> None:
    if not ranges:
        debug("No boring parts suggested.", "automation")
        return
    for index, item in enumerate(ranges, start=1):
        debug(f"{index}. {item.pretty()}", "automation")
