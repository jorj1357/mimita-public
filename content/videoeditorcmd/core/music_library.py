"""Saved source ranges for background music, in seconds."""
from __future__ import annotations

import json
import math
from dataclasses import dataclass
from pathlib import Path

from config.app_config import PROJECT_ROOT

MUSIC_LIBRARY_PATH = PROJECT_ROOT / "music-paths.json"


@dataclass(slots=True)
class MusicEntry:
    id: int
    name: str
    path: str
    start: float = 0.0
    end: float | None = None
    volume: float = 1.0

    def validate(self) -> None:
        if not self.name.strip() or not self.path.strip():
            raise ValueError("Name and audio path are required.")
        if not math.isfinite(self.start) or self.start < 0:
            raise ValueError("Start must be a nonnegative finite number.")
        if not math.isfinite(self.volume) or self.volume < 0:
            raise ValueError("Volume must be a finite number greater than or equal to zero.")
        if self.end is not None and (not math.isfinite(self.end) or self.end <= self.start):
            raise ValueError("End must be after start.")

    def duration_for(self, clip_duration: float) -> float:
        self.validate()
        return min(clip_duration, self.end - self.start) if self.end is not None else clip_duration


def load_music(path: Path = MUSIC_LIBRARY_PATH) -> list[MusicEntry]:
    if not path.exists():
        return []
    data = json.loads(path.read_text(encoding="utf-8"))
    entries = []
    for item in data.get("entries", []):
        entry = MusicEntry(id=int(item["id"]), name=str(item["name"]), path=str(item["path"]),
                           start=float(item.get("start", item.get("offset", 0))),
                           end=float(item["end"]) if item.get("end") is not None else None,
                           volume=float(item.get("volume", 1.0)))
        entry.validate()
        entries.append(entry)
    return entries


def save_music(entries: list[MusicEntry], path: Path = MUSIC_LIBRARY_PATH) -> None:
    from dataclasses import asdict
    for entry in entries:
        entry.validate()
    path.parent.mkdir(parents=True, exist_ok=True)
    data = {"entries": [asdict(entry) for entry in entries],
            "next_id": max((entry.id for entry in entries), default=0) + 1}
    temporary = path.with_suffix(path.suffix + ".tmp")
    temporary.write_text(json.dumps(data, indent=2, ensure_ascii=False), encoding="utf-8")
    temporary.replace(path)
