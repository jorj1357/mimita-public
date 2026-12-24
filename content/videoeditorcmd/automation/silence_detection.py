from __future__ import annotations

import re
import subprocess
from pathlib import Path

from automation.ranges import TimeRange
from core.debug import debug
from core.ffmpeg import FfmpegError, command_to_string


SILENCE_START_RE = re.compile(r"silence_start:\s*(?P<start>[0-9.]+)")
SILENCE_END_RE = re.compile(r"silence_end:\s*(?P<end>[0-9.]+)\s*\|\s*silence_duration:\s*(?P<duration>[0-9.]+)")


def detect_silence(
    input_path: Path,
    noise_threshold: str = "-35dB",
    minimum_duration: float = 0.5,
) -> list[TimeRange]:
    command = [
        "ffmpeg",
        "-hide_banner",
        "-i",
        str(input_path),
        "-af",
        f"silencedetect=noise={noise_threshold}:d={minimum_duration}",
        "-f",
        "null",
        "-",
    ]
    debug(f"Detecting silence in: {input_path}", "automation")
    debug(command_to_string(command), "ffmpeg")
    result = subprocess.run(command, capture_output=True, text=True)
    if result.returncode != 0:
        raise FfmpegError(command, result.returncode, result.stderr)
    ranges = parse_silencedetect_output(result.stderr)
    debug(f"Detected {len(ranges)} silent range(s).", "automation")
    return ranges


def parse_silencedetect_output(stderr: str) -> list[TimeRange]:
    ranges: list[TimeRange] = []
    current_start: float | None = None
    for line in stderr.splitlines():
        start_match = SILENCE_START_RE.search(line)
        if start_match:
            current_start = float(start_match.group("start"))
            continue

        end_match = SILENCE_END_RE.search(line)
        if end_match and current_start is not None:
            end = float(end_match.group("end"))
            duration = float(end_match.group("duration"))
            ranges.append(TimeRange(current_start, end, label="silence", score=duration))
            current_start = None
    return ranges


def print_silence_ranges(ranges: list[TimeRange]) -> None:
    if not ranges:
        debug("No silent ranges detected.", "automation")
        return
    for index, item in enumerate(ranges, start=1):
        debug(f"{index}. {item.pretty()}", "automation")
