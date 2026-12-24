"""Marker instances use clip-relative seconds, shared by preview and export."""
from __future__ import annotations

from dataclasses import dataclass, field, replace
import math
from uuid import uuid4


@dataclass(slots=True)
class MarkerPreset:
    name: str
    audio_path: str = ""
    image_path: str = ""
    text: str = ""
    placement: str = "middle middle"
    duration: float = 3.0
    initial_opacity: float = 1.0
    final_opacity: float = 0.0
    fade_duration: float = 0.25
    retrigger: bool = True
    audio_gain: float = 1.0

    def validate(self) -> None:
        values = (self.duration, self.initial_opacity, self.final_opacity, self.fade_duration, self.audio_gain)
        if not all(math.isfinite(v) for v in values):
            raise ValueError("Marker values must be finite")
        if self.duration <= 0 or not 0 <= self.fade_duration <= self.duration:
            raise ValueError("Fade must be between zero and the positive duration")
        if not 0 <= self.initial_opacity <= 1 or not 0 <= self.final_opacity <= 1:
            raise ValueError("Opacity must be between zero and one")
        if not 0 <= self.audio_gain <= 1:
            raise ValueError("Audio gain must be between zero and one")


@dataclass(slots=True)
class Marker:
    time: float
    preset: str
    overrides: dict = field(default_factory=dict)
    id: str = field(default_factory=lambda: uuid4().hex)


def marker_instances(presets: dict[str, MarkerPreset], markers: list[Marker],
                     duration: float) -> list[tuple[Marker, MarkerPreset]]:
    """Stable ordering, with optional suppression of an already active preset."""
    result = []
    active_until: dict[str, float] = {}
    for marker in sorted(markers, key=lambda item: item.time):
        if not math.isfinite(marker.time) or not 0 <= marker.time < duration:
            raise ValueError(f"Marker time outside clip: {marker.time}")
        if marker.preset not in presets:
            raise ValueError(f"Unknown marker preset: {marker.preset}")
        preset = replace(presets[marker.preset], **marker.overrides)
        preset.validate()
        if not preset.retrigger and marker.time < active_until.get(marker.preset, -1):
            continue
        active_until[marker.preset] = max(active_until.get(marker.preset, -1), marker.time + preset.duration)
        result.append((marker, preset))
    return result


def opacity_at(preset: MarkerPreset, elapsed: float) -> float:
    if elapsed < 0 or elapsed >= preset.duration:
        return 0.0
    if not preset.fade_duration:
        return preset.initial_opacity
    progress = max(0.0, (elapsed - (preset.duration - preset.fade_duration)) / preset.fade_duration)
    return preset.initial_opacity + (preset.final_opacity - preset.initial_opacity) * progress


def preset_from_overlay(preset) -> MarkerPreset:
    return MarkerPreset(name=preset.name, audio_path=str(preset.audio_path or ""),
                        image_path=str(preset.image_path or ""), text=preset.text,
                        placement=preset.placement, duration=preset.duration,
                        fade_duration=min(0.25, preset.duration) if preset.fade_out else 0.0)
