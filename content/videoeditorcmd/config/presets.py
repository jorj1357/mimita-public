from __future__ import annotations

from dataclasses import dataclass
from pathlib import Path


@dataclass(slots=True)
class OverlayPreset:
    name: str
    image_path: Path | None = None
    audio_path: Path | None = None
    placement: str = "middle middle"
    start_time: str = "00:00:02"
    duration: float = 3.0
    fade_out: bool = True
    scale: str = "auto"
    text: str = ""
    text_editable: bool = True


def preset_from_dict(name: str, values: dict) -> OverlayPreset:
    return OverlayPreset(
        name=name,
        image_path=Path(values["image_path"]) if values.get("image_path") else None,
        audio_path=Path(values["audio_path"]) if values.get("audio_path") else None,
        placement=values.get("placement", "middle middle"),
        start_time=values.get("start_time", "00:00:02"),
        duration=float(values.get("duration", 3.0)),
        fade_out=bool(values.get("fade_out", True)),
        scale=values.get("scale", "auto"),
        text=values.get("text", ""),
        text_editable=bool(values.get("text_editable", True)),
    )


def load_presets() -> list[OverlayPreset]:
    from presets.example_presets import EXAMPLE_PRESETS

    if isinstance(EXAMPLE_PRESETS, dict):
        return [preset_from_dict(name, values) for name, values in EXAMPLE_PRESETS.items()]
    return EXAMPLE_PRESETS


def preset_names() -> list[str]:
    return [preset.name for preset in load_presets()]


def get_preset(name: str | None) -> OverlayPreset | None:
    if not name:
        return None
    for preset in load_presets():
        if preset.name.lower() == name.lower():
            return preset
    available = ", ".join(preset_names()) or "none"
    raise ValueError(f"Unknown preset '{name}'. Available presets: {available}")
