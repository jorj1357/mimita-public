from __future__ import annotations

import json
from dataclasses import asdict, dataclass, field, replace
from pathlib import Path
from typing import Any
from config.app_config import TEXT_BORDER_WIDTH, TEXT_BORDER_COLOR
from core.marker_project import Marker, MarkerPreset, marker_instances

@dataclass(slots=True)
class TextOverlaySettings:
    text: str = ""
    color: str = "white"
    timing_mode: str = "whole"
    visible_duration: float | None = None
    borderw: int = TEXT_BORDER_WIDTH
    bordercolor: str = TEXT_BORDER_COLOR

@dataclass(slots=True)
class MediaOverlaySettings:
    path: Path
    start_time: float = 0.0
    duration: float = 3.0
    placement: str = "middle middle"
    fade_out: bool = True
    has_visual: bool = True
    has_audio: bool = False
    seek_audio: bool = False
    volume: float = 1.0


@dataclass(slots=True)
class BrandingSettings:
    watermark_path: Path | None = None
    intro_outro_path: Path | None = None
    ignore_watermark_audio: bool = True


@dataclass(slots=True)
class RenderPlan:
    input_path: Path
    output_path: Path
    source_start: float
    source_end: float
    clip_duration: float
    output_width: int
    output_height: int
    crop_mode: str
    text_overlay: TextOverlaySettings = field(default_factory=TextOverlaySettings)
    media_overlays: list[MediaOverlaySettings] = field(default_factory=list)
    audio_overlays: list[MediaOverlaySettings] = field(default_factory=list)
    branding: BrandingSettings = field(default_factory=BrandingSettings)
    encoder_settings: dict[str, str | int] = field(default_factory=dict)
    source_has_audio: bool = True
    plan_version: int = 1
    marker_presets: dict[str, MarkerPreset] = field(default_factory=dict)
    markers: list[Marker] = field(default_factory=list)
    background_music: MediaOverlaySettings | None = None
    crop_rect: list[int] | None = None  # x, y, width, height in source pixels

    @property
    def audio_tracks(self) -> list[MediaOverlaySettings]:
        music = ([replace(self.background_music, duration=min(self.clip_duration, self.background_music.duration))]
                 if self.background_music else [])
        return self.audio_overlays + music


def _path_to_str(value: Path | None) -> str | None:
    return str(value) if value is not None else None


def _path_from_str(value: str | None) -> Path | None:
    return Path(value) if value else None


def render_plan_to_dict(plan: RenderPlan) -> dict[str, Any]:
    data = asdict(plan)
    data["input_path"] = _path_to_str(plan.input_path)
    data["output_path"] = _path_to_str(plan.output_path)
    for overlay in data["media_overlays"]:
        overlay["path"] = str(overlay["path"])
    for overlay in data["audio_overlays"]:
        overlay["path"] = str(overlay["path"])
    if data["background_music"]:
        data["background_music"]["path"] = str(data["background_music"]["path"])
    data["branding"]["watermark_path"] = _path_to_str(plan.branding.watermark_path)
    data["branding"]["intro_outro_path"] = _path_to_str(plan.branding.intro_outro_path)
    return data


def render_plan_from_dict(data: dict[str, Any]) -> RenderPlan:
    text = TextOverlaySettings(**data.get("text_overlay", {}))
    media = [
        MediaOverlaySettings(path=Path(item["path"]), **{k: v for k, v in item.items() if k != "path"})
        for item in data.get("media_overlays", [])
    ]
    audio = [
        MediaOverlaySettings(path=Path(item["path"]), **{k: v for k, v in item.items() if k != "path"})
        for item in data.get("audio_overlays", [])
    ]
    music_data = data.get("background_music")
    music = (MediaOverlaySettings(path=Path(music_data["path"]),
                                  **{k: v for k, v in music_data.items() if k != "path"})
             if music_data else None)
    branding_data = data.get("branding", {})
    branding = BrandingSettings(
        watermark_path=_path_from_str(branding_data.get("watermark_path")),
        intro_outro_path=_path_from_str(branding_data.get("intro_outro_path")),
        ignore_watermark_audio=branding_data.get("ignore_watermark_audio", True),
    )
    return RenderPlan(
        input_path=Path(data["input_path"]),
        output_path=Path(data["output_path"]),
        source_start=float(data["source_start"]),
        source_end=float(data["source_end"]),
        clip_duration=float(data["clip_duration"]),
        output_width=int(data["output_width"]),
        output_height=int(data["output_height"]),
        crop_mode=str(data["crop_mode"]),
        text_overlay=text,
        media_overlays=media,
        audio_overlays=audio,
        branding=branding,
        encoder_settings=data.get("encoder_settings", {}),
        source_has_audio=bool(data.get("source_has_audio", True)),
        plan_version=int(data.get("plan_version", 1)),
        marker_presets={name: MarkerPreset(**value) for name, value in data.get("marker_presets", {}).items()},
        markers=[Marker(**value) for value in data.get("markers", [])],
        background_music=music,
        crop_rect=data.get("crop_rect"),
    )


def plan_json_path(output_path: Path) -> Path:
    return output_path.with_name(f"{output_path.stem}_plan.json")


def save_render_plan(plan: RenderPlan, path: Path | None = None) -> Path:
    target = path or plan_json_path(plan.output_path)
    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_text(json.dumps(render_plan_to_dict(plan), indent=2), encoding="utf-8")
    return target


def load_render_plan(path: Path) -> RenderPlan:
    data = json.loads(path.read_text(encoding="utf-8"))
    return render_plan_from_dict(data)
