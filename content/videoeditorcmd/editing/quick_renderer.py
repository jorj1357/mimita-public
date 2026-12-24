from __future__ import annotations

import json
from dataclasses import dataclass
from datetime import datetime
from pathlib import Path
from typing import Any

from config.app_config import OUTPUT_DIR
from core.debug import debug, warn
from core.ffmpeg import command_to_string, detect_encoder, run_ffmpeg_monitored
from core.ffprobe import get_duration
from core.file_types import BRANDING_EXTENSIONS, is_image, is_video
from core.paths import ensure_work_dirs
from editing.branding import bottom_center_expr, watermark_scale_filter
from editing.crop_modes import base_video_filter
from editing.text_overlay import drawtext_filter, resolve_font_path, safe_ffmpeg_text
from core.timecode import format_timecode

BRAND_LOOP = Path("assets/brand_loop.mp4")
BRAND_LOOP_SUFFIXES = (".mp4", ".gif", ".mov", ".webm")
LOGO_OVERLAY_CANDIDATES = (
    Path("assets/logo_overlay.png"),
    Path("assets/logo_overlay.gif"),
    Path("assets/logo_overlay.mp4"),
    Path("assets/logo_overlay.mov"),
    Path("assets/logo_overlay.webm"),
    Path("assets/watermark.png"),
    Path("assets/watermark.gif"),
    Path("assets/watermark.mp4"),
    Path("assets/watermark.mov"),
    Path("assets/watermark.webm"),
)
FALLBACK_WATERMARK_TEXT = "mimita.fun"


@dataclass(slots=True)
class QuickRenderSettings:
    input_video: Path
    output_video: Path
    aspect_ratio: str
    resize_mode: str
    start_time: float
    end_time: float
    overlay_text: str
    brand_loop: Path | None
    logo_overlay: Path | None
    fallback_logo_text: str = FALLBACK_WATERMARK_TEXT
    output_width: int = 1080
    output_height: int = 1920
    source_has_audio: bool = True
    encoder_settings: dict[str, str | int] | None = None

    @property
    def clip_duration(self) -> float:
        return self.end_time - self.start_time


def build_quick_output_path(output_dir: Path | None = None) -> Path:
    timestamp = datetime.now().strftime("%Y-%m-%d_%H-%M-%S")
    return (output_dir or OUTPUT_DIR) / f"{timestamp}_render.mp4"


def resolve_brand_loop() -> Path | None:
    for suffix in BRAND_LOOP_SUFFIXES:
        found = _existing_asset(BRAND_LOOP.with_suffix(suffix))
        if found:
            return found
    return None


def resolve_logo_overlay() -> Path | None:
    for candidate in LOGO_OVERLAY_CANDIDATES:
        found = _existing_asset(candidate)
        if found:
            return found
    return None


def _existing_asset(path: Path) -> Path | None:
    resolved = path if path.is_absolute() else Path.cwd() / path
    if not resolved.exists():
        return None
    if resolved.suffix.lower() not in BRANDING_EXTENSIONS:
        warn(f"Skipping unsupported branding asset: {resolved}")
        return None
    return resolved


def trim_clip(input_index: int, start: float, duration: float) -> tuple[str, str]:
    return f"[{input_index}:v]trim={start:.3f}:{start + duration:.3f},setpts=PTS-STARTPTS", "v_trim"


def resize_clip(input_label: str, width: int, height: int, resize_mode: str) -> tuple[str, str]:
    output_label = f"{input_label}_size"
    return f"[{input_label}]{base_video_filter(width, height, resize_mode)}[{output_label}]", output_label


def apply_text_overlay(
    input_label: str,
    text: str,
    width: int,
    height: int,
    duration: float,
) -> tuple[list[str], str]:
    if not text:
        return [], input_label
    output_label = "v_text"
    text_filter = drawtext_filter(text, width, height, "white", "whole", duration)
    return [f"[{input_label}]{text_filter}[{output_label}]"], output_label


def apply_logo_overlay(
    input_label: str,
    logo_input_index: int | None,
    width: int,
    fallback_text: str,
) -> tuple[list[str], str]:
    if logo_input_index is None:
        output_label = "v_wm_text"
        return [f"[{input_label}]{_fallback_watermark_filter(width, fallback_text)}[{output_label}]"], output_label

    wm_label = "wm"
    output_label = "v_wm"
    x, y = bottom_center_expr()
    return [
        f"[{logo_input_index}:v]{watermark_scale_filter(width)},format=rgba[{wm_label}]",
        f"[{input_label}][{wm_label}]overlay=x={x}:y={y}[{output_label}]",
    ], output_label


def prepend_intro(brand_input_index: int, width: int, height: int, resize_mode: str) -> tuple[str, str]:
    return (
        f"[{brand_input_index}:v]{base_video_filter(width, height, resize_mode)},setpts=PTS-STARTPTS[v_intro]",
        "v_intro",
    )


def append_outro(brand_input_index: int, width: int, height: int, resize_mode: str) -> tuple[str, str]:
    reversed_label = reverse_clip(brand_input_index, width, height, resize_mode)
    return reversed_label


def reverse_clip(brand_input_index: int, width: int, height: int, resize_mode: str) -> tuple[str, str]:
    return (
        f"[{brand_input_index}:v]{base_video_filter(width, height, resize_mode)},reverse,setpts=PTS-STARTPTS[v_outro]",
        "v_outro",
    )


def concat_clips(video_labels: list[str], audio_labels: list[str]) -> str:
    inputs = "".join(f"[{video}][{audio}]" for video, audio in zip(video_labels, audio_labels))
    return f"{inputs}concat=n={len(video_labels)}:v=1:a=1[vout][aout]"


def render_quick(settings: QuickRenderSettings, dry_run: bool = False) -> Path:
    ensure_work_dirs()
    settings.output_video.parent.mkdir(parents=True, exist_ok=True)
    if settings.encoder_settings is None:
        settings.encoder_settings = detect_encoder()

    if settings.brand_loop:
        debug(f"Using brand loop: {settings.brand_loop}", "quick")
    else:
        warn("Brand loop missing; skipping intro/outro.")

    if settings.logo_overlay:
        debug(f"Using logo overlay: {settings.logo_overlay}", "quick")
    else:
        warn(f"Logo overlay missing; using text watermark: {settings.fallback_logo_text}")

    args = build_quick_ffmpeg_args(settings)
    if dry_run:
        debug("Dry run enabled; ffmpeg will not be executed.", "quick")
        debug(command_to_string(["ffmpeg", "-hide_banner", "-y", *args]), "ffmpeg")
    else:
        run_ffmpeg_monitored(args)
        debug(f"Saved output: {settings.output_video}", "done")
        metadata_path = save_quick_metadata(settings)
        debug(f"Saved metadata: {metadata_path}", "quick")
    return settings.output_video


def build_quick_ffmpeg_args(settings: QuickRenderSettings) -> list[str]:
    args: list[str] = [
        "-ss", format_timecode(settings.start_time),
        "-to", format_timecode(settings.end_time),

        "-i", str(settings.input_video)
    ]
    input_index = 1

    brand_intro_index: int | None = None
    brand_outro_index: int | None = None
    brand_duration = 0.0
    if settings.brand_loop:
        brand_duration = _safe_duration(settings.brand_loop, default=2.0)
        brand_intro_index = input_index
        _add_looped_visual_input(args, settings.brand_loop, brand_duration)
        input_index += 1
        brand_outro_index = input_index
        _add_looped_visual_input(args, settings.brand_loop, brand_duration)
        input_index += 1

    logo_input_index: int | None = None
    if settings.logo_overlay:
        logo_input_index = input_index
        _add_looped_visual_input(args, settings.logo_overlay, settings.clip_duration)

    filtergraph = _build_quick_filtergraph(
        settings,
        brand_duration=brand_duration,
        brand_intro_index=brand_intro_index,
        brand_outro_index=brand_outro_index,
        logo_input_index=logo_input_index,
    )

    args.extend(["-filter_complex", filtergraph, "-map", "[vout]", "-map", "[aout]"])
    _add_fast_h264_settings(args, settings.encoder_settings or {})
    args.extend(["-pix_fmt", "yuv420p", "-c:a", "aac", "-b:a", "160k", "-movflags", "+faststart", str(settings.output_video)])
    return args


def _build_quick_filtergraph(
    settings: QuickRenderSettings,
    brand_duration: float,
    brand_intro_index: int | None,
    brand_outro_index: int | None,
    logo_input_index: int | None,
) -> str:
    steps: list[str] = []


    resize_step, main_label = resize_clip(
        "0:v",
        settings.output_width,
        settings.output_height,
        settings.resize_mode
    )

    steps.append(resize_step)

    text_steps, main_label = apply_text_overlay(
        main_label,
        settings.overlay_text,
        settings.output_width,
        settings.output_height,
        settings.clip_duration,
    )
    steps.extend(text_steps)

    logo_steps, main_label = apply_logo_overlay(
        main_label,
        logo_input_index,
        settings.output_width,
        settings.fallback_logo_text,
    )
    steps.extend(logo_steps)

    if settings.source_has_audio:
        steps.append("[0:a]asetpts=PTS-STARTPTS[a_main]")
    else:
        steps.append(f"anullsrc=channel_layout=stereo:sample_rate=48000,atrim=0:{settings.clip_duration:.3f},asetpts=PTS-STARTPTS[a_main]")

    video_labels = [main_label]
    audio_labels = ["a_main"]

    if brand_intro_index is not None and brand_outro_index is not None:
        intro_step, intro_label = prepend_intro(
            brand_intro_index,
            settings.output_width,
            settings.output_height,
            settings.resize_mode,
        )
        outro_step, outro_label = append_outro(
            brand_outro_index,
            settings.output_width,
            settings.output_height,
            settings.resize_mode,
        )
        steps.append(intro_step)
        steps.append(outro_step)
        steps.append(f"anullsrc=channel_layout=stereo:sample_rate=48000,atrim=0:{brand_duration:.3f},asetpts=PTS-STARTPTS[a_intro]")
        steps.append(f"anullsrc=channel_layout=stereo:sample_rate=48000,atrim=0:{brand_duration:.3f},asetpts=PTS-STARTPTS[a_outro]")
        video_labels = [intro_label, main_label, outro_label]
        audio_labels = ["a_intro", "a_main", "a_outro"]

    if len(video_labels) == 1:
        steps.append(f"[{video_labels[0]}]null[vout]")
        steps.append(f"[{audio_labels[0]}]anull[aout]")
    else:
        steps.append(concat_clips(video_labels, audio_labels))
    for step in steps:
        debug(step, "filter")
    return ";".join(steps)


def _add_looped_visual_input(args: list[str], path: Path, duration: float) -> None:
    if is_image(path):
        args.extend(["-loop", "1"])
    if path.suffix.lower() == ".gif":
        args.extend(["-ignore_loop", "0"])
    if is_video(path):
        args.extend(["-stream_loop", "-1"])
    args.extend(["-t", f"{duration:.3f}", "-i", str(path)])


def _add_fast_h264_settings(args: list[str], encoder_settings: dict[str, str | int]) -> None:
    video_encoder = str(encoder_settings.get("video_encoder", "libx264"))
    args.extend(["-c:v", video_encoder])
    if video_encoder == "h264_nvenc":
        args.extend(["-preset", str(encoder_settings.get("preset_arg", "p4")), "-b:v", str(encoder_settings.get("bitrate", "8M"))])
    else:
        args.extend(["-preset", str(encoder_settings.get("preset_arg", "veryfast")), "-crf", str(encoder_settings.get("crf_arg", "23"))])


def _fallback_watermark_filter(width: int, text: str) -> str:
    font_path = resolve_font_path()
    font_part = f"fontfile='{safe_ffmpeg_text(font_path)}':" if font_path else ""
    fontsize = max(28, int(width * 0.045))
    y_padding = max(56, int(width * 0.08))
    return (
        f"drawtext={font_part}text='{safe_ffmpeg_text(text)}':fontcolor=white:"
        f"fontsize={fontsize}:borderw=2:bordercolor=black@0.65:"
        f"x=(w-text_w)/2:y=h-text_h-{y_padding}"
    )


def _safe_duration(path: Path, default: float) -> float:
    try:
        duration = get_duration(path)
    except Exception as exc:
        warn(f"Could not read branding duration, using {default:.1f}s: {exc}")
        return default
    if duration <= 0:
        return default
    return min(duration, 6.0)


def save_quick_metadata(settings: QuickRenderSettings) -> Path:
    rendered_at = datetime.now().isoformat(timespec="seconds")
    metadata: dict[str, Any] = {
        "input_video": str(settings.input_video),
        "output_video": str(settings.output_video),
        "aspect_ratio": settings.aspect_ratio,
        "resize_mode": settings.resize_mode,
        "start_time": settings.start_time,
        "end_time": settings.end_time,
        "overlay_text": settings.overlay_text,
        "brand_loop": str(settings.brand_loop) if settings.brand_loop else "",
        "logo_overlay": str(settings.logo_overlay) if settings.logo_overlay else settings.fallback_logo_text,
        "rendered_at": rendered_at,
    }
    metadata_path = settings.output_video.with_name("metadata.json")
    metadata_path.write_text(json.dumps(metadata, indent=2), encoding="utf-8")
    return metadata_path
