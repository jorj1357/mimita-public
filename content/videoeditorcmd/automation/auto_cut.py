from __future__ import annotations

from automation.ranges import TimeRange, clamp_ranges
from core.debug import debug


def build_keep_ranges_from_silence(
    duration: float,
    silent_ranges: list[TimeRange],
    padding: float = 0.08,
    minimum_keep_duration: float = 0.35,
) -> list[TimeRange]:
    keep_ranges: list[TimeRange] = []
    cursor = 0.0
    for silent in sorted(silent_ranges, key=lambda item: item.start):
        keep_end = max(cursor, silent.start - padding)
        if keep_end - cursor >= minimum_keep_duration:
            keep_ranges.append(TimeRange(cursor, keep_end, label="keep"))
        cursor = max(cursor, silent.end + padding)
    if duration - cursor >= minimum_keep_duration:
        keep_ranges.append(TimeRange(cursor, duration, label="keep"))
    debug(f"Built {len(keep_ranges)} keep range(s) from silence.", "automation")
    return keep_ranges


def example_keep_ranges(duration: float) -> list[TimeRange]:
    first_end = min(duration, 4.0)
    second_start = min(duration, 6.0)
    second_end = min(duration, 10.0)
    ranges = [TimeRange(0.0, first_end, label="example-keep")]
    if second_end - second_start >= 0.5:
        ranges.append(TimeRange(second_start, second_end, label="example-keep"))
    ranges = clamp_ranges(ranges, duration)
    debug(f"Using {len(ranges)} example keep range(s).", "automation")
    return ranges


def print_keep_ranges(ranges: list[TimeRange]) -> None:
    for index, item in enumerate(ranges, start=1):
        debug(f"Keep {index}: {item.pretty()}", "automation")
