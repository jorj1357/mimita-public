from __future__ import annotations

from dataclasses import dataclass

from core.timecode import format_timecode


@dataclass(frozen=True, slots=True)
class TimeRange:
    start: float
    end: float
    label: str = ""
    score: float | None = None

    @property
    def duration(self) -> float:
        return max(0.0, self.end - self.start)

    def pretty(self) -> str:
        label = f" {self.label}" if self.label else ""
        score = f" score={self.score:.2f}" if self.score is not None else ""
        return f"{format_timecode(self.start, include_ms=True)} to {format_timecode(self.end, include_ms=True)} ({self.duration:.2f}s){label}{score}"


def clamp_ranges(ranges: list[TimeRange], duration: float, minimum_duration: float = 0.1) -> list[TimeRange]:
    clamped: list[TimeRange] = []
    for item in ranges:
        start = max(0.0, min(item.start, duration))
        end = max(0.0, min(item.end, duration))
        if end - start >= minimum_duration:
            clamped.append(TimeRange(start=start, end=end, label=item.label, score=item.score))
    return clamped
