from __future__ import annotations

import shlex
import subprocess
import math
from functools import lru_cache
from dataclasses import dataclass
from pathlib import Path

from config.app_config import DEFAULT_IMAGE_OVERLAY_SECONDS, DEFAULT_INTRO_OUTRO_PATH, PROJECT_ROOT
from config.presets import OverlayPreset, get_preset, load_presets
from core.debug import debug, warn
from core.ffmpeg import detect_encoder
from core.ffprobe import get_duration, has_audio_stream
from core.music_library import MusicEntry, load_music, save_music
from core.file_types import (
    AUDIO_EXTENSIONS,
    BRANDING_EXTENSIONS,
    VIDEO_EXTENSIONS,
    VISUAL_OVERLAY_EXTENSIONS,
    is_audio,
    is_visual_overlay,
)
from core.paths import build_output_path, ensure_work_dirs, normalize_dropped_path
from editing.quick_crop import pick_crop
from editing.manual_crop import get_video_dimensions
from core.render_plan import (
    BrandingSettings,
    MediaOverlaySettings,
    RenderPlan,
    TextOverlaySettings,
)
from core.timecode import format_timecode, parse_range, parse_timecode


RATIOS = {
    "1": ("9:16", 1080, 1920),
    "2": ("4:3", 1440, 1080),
    "3": ("1:1", 1080, 1080),
    "4": ("16:9", 1920, 1080),
    "5": ("4:5", 1080, 1350),
    "6": ("21:9", 2520, 1080),
}

PLACEMENTS = {
    "1": "top left",
    "2": "top middle",
    "3": "top right",
    "4": "middle left",
    "5": "middle middle",
    "6": "middle right",
    "7": "bottom left",
    "8": "bottom middle",
    "9": "bottom right",
}

TEXT_COLORS = {
    "1": "white",
    "2": "0x00A2FF",
    "3": "0x39FF14",
    "4": "0xB026FF",
    "5": "0xFF2DAA",
    "6": "red",
}


@dataclass(slots=True)
class BatchDefaults:
    preset: OverlayPreset | None
    ratio_name: str
    output_width: int
    output_height: int
    crop_mode: str
    text_overlay: TextOverlaySettings
    branding: BrandingSettings


def _input(prompt: str) -> str:
    return input(prompt).strip()


@lru_cache(maxsize=1)
def _encoder_settings() -> dict[str, str | int]:
    return detect_encoder()


def _parse_dropped_paths(raw: str) -> list[Path]:
    whole_path = normalize_dropped_path(raw)
    if whole_path.exists():
        return [whole_path]
    try:
        parts = shlex.split(raw, posix=False)
    except ValueError:
        parts = raw.split()
    return [normalize_dropped_path(part) for part in parts]


def collect_dropped_paths() -> list[Path]:
    while True:
        raw = _input("Drop video or videos here, then press Enter: ")
        if not raw:
            warn("No files entered.")
            continue
        paths = _parse_dropped_paths(raw)
        valid: list[Path] = []
        for path in paths:
            if not path.exists():
                warn(f"File does not exist: {path}")
                continue
            if path.suffix.lower() not in VIDEO_EXTENSIONS:
                warn(f"Unknown video extension, ffprobe will validate it later: {path}")
            valid.append(path)
        if valid:
            return valid


def choose_pipeline_mode() -> str:
    return _choose(
        "1 = manual clip editor\n"
        "2 = detect silence\n"
        "3 = get transcript\n"
        "4 = suggest boring parts\n"
        "5 = auto cut/stitch draft\n"
        "Press Enter = 1\n> ",
        {"1", "2", "3", "4", "5"},
        "1",
    )


def _choose(prompt: str, valid: set[str], default: str) -> str:
    while True:
        choice = _input(prompt)
        if not choice:
            return default
        if choice in valid:
            return choice
        warn(f"Invalid choice. Expected one of: {', '.join(sorted(valid))}")


def _ask_path(prompt: str, allowed_exts: set[str], required: bool = False) -> Path | None:
    while True:
        raw = _input(prompt)
        if not raw:
            if required:
                warn("A file is required.")
                continue
            return None
        path = normalize_dropped_path(raw)
        if not path.exists():
            warn(f"File does not exist: {path}")
            continue
        if path.suffix.lower() not in allowed_exts:
            warn(f"Unsupported file type: {path.suffix}")
            continue
        return path


def _ask_float(prompt: str, default: float, minimum: float = 0.0, maximum: float | None = None) -> float:
    while True:
        raw = _input(prompt)
        if not raw:
            return default
        try:
            value = float(raw)
        except ValueError:
            warn("Enter a number.")
            continue
        if not math.isfinite(value):
            warn("Enter a finite number.")
            continue
        if value < minimum:
            warn(f"Value must be at least {minimum}.")
            continue
        if maximum is not None and value > maximum:
            warn(f"Value must be no more than {maximum}.")
            continue
        return value


def _ask_time(prompt: str, default: float, maximum: float) -> float:
    while True:
        raw = _input(prompt)
        if not raw:
            return default
        try:
            value = parse_timecode(raw)
        except ValueError as exc:
            warn(str(exc))
            continue
        if value > maximum:
            warn("Time must not exceed the maximum.")
            continue
        return value


def _ask_output_size() -> tuple[str, int, int]:
    choice = _choose(
        "Output ratio?\n1 = 9:16\n2 = 4:3\n3 = 1:1\n4 = 16:9\n5 = 4:5\n6 = 21:9\n"
        "7 = source dimensions\n8 = custom dimensions\nPress Enter = 1\n> ",
        set("12345678"),
        "1",
    )
    if choice == "7":
        return "source", 0, 0
    if choice == "8":
        while True:
            try:
                width, height = map(int, _input("Width height in pixels\n> ").split())
                if min(width, height) < 2 or width % 2 or height % 2:
                    raise ValueError
                return "custom", width, height
            except ValueError:
                warn("Enter two positive even dimensions, e.g. 1920 1080.")
    return RATIOS[choice]


def _ask_crop_mode() -> str:
    choice = _choose(
        "Crop mode?\n1 = center crop\n2 = stretch\n3 = fit with black bars\n"
        "4 = left crop\n5 = right crop\n6 = top crop\n7 = bottom crop\n"
        "8 = drag crop rectangle\nPress Enter = 1\n> ",
        set("12345678"),
        "1",
    )
    return dict(zip("12345678", ("center_crop", "stretch", "fit", "left", "right", "top", "bottom", "manual")))[choice]


def _ask_clip_range(source_duration: float) -> tuple[float, float, float]:
    debug(f"Source duration: {format_timecode(source_duration)}", "ffprobe")
    while True:
        raw = _input("Clip start (e.g. 1h 1m 12s), or start to end. Enter = 0\n> ")
        try:
            if " to " in raw.lower():
                start, end = parse_range(raw)
            else:
                start = parse_timecode(raw) if raw else 0.0
                end_raw = _input("Clip end (e.g. 1h 3m 32s), Enter = video end\n> ")
                end = parse_timecode(end_raw) if end_raw else source_duration
            if end <= start:
                raise ValueError("End must be after start.")
        except ValueError as exc:
            warn(str(exc))
            continue
        if end > source_duration:
            warn("End time is past the source video duration.")
            continue
        return start, end, end - start


def _ask_text_overlay(clip_duration: float, preset: OverlayPreset | None) -> TextOverlaySettings:
    default_text = preset.text if preset and preset.text_editable else ""
    text = _input("Enter text to put on screen. Press Enter for no text: ")
    if not text and default_text:
        text = default_text
    if not text:
        return TextOverlaySettings()

    color_choice = _choose(
        "Text color?\n1 = white\n2 = bright blue\n3 = bright green\n4 = bright purple\n5 = bright pink\n6 = red\n7 = custom RGB\nPress Enter = 1\n> ",
        {"1", "2", "3", "4", "5", "6", "7"},
        "1",
    )
    if color_choice == "7":
        color = _ask_rgb()
    else:
        color = TEXT_COLORS[color_choice]

    timing_choice = _choose(
        "How long should text stay on screen?\n1 = whole clip\n2 = fade after calculated read time\n3 = animated slide right-to-left\nPress Enter = 1\n> ",
        {"1", "2", "3"},
        "1",
    )
    timing = {"1": "whole", "2": "read_fade", "3": "slide"}[timing_choice]
    visible_duration = max(1.0, min(clip_duration, len(text) * 0.03)) if timing == "read_fade" else None
    return TextOverlaySettings(text=text, color=color, timing_mode=timing, visible_duration=visible_duration)


def _ask_rgb() -> str:
    while True:
        raw = _input("Enter RGB like 123,0,255: ")
        parts = [part.strip() for part in raw.split(",")]
        if len(parts) != 3:
            warn("RGB needs three comma-separated numbers.")
            continue
        try:
            values = [int(part) for part in parts]
        except ValueError:
            warn("RGB values must be numbers.")
            continue
        if any(value < 0 or value > 255 for value in values):
            warn("RGB values must be between 0 and 255.")
            continue
        return f"0x{values[0]:02X}{values[1]:02X}{values[2]:02X}"


def _ask_placement() -> str:
    choice = _choose(
        "Placement?\n1 = top left\n2 = top middle\n3 = top right\n4 = middle left\n5 = middle middle\n6 = middle right\n7 = bottom left\n8 = bottom middle\n9 = bottom right\nPress Enter = 5\n> ",
        set(PLACEMENTS),
        "5",
    )
    return PLACEMENTS[choice]


def _ask_preset() -> OverlayPreset | None:
    presets = load_presets()
    prompt = "Use preset?\n1 = no preset / manual\n"
    for index, preset in enumerate(presets, start=2):
        prompt += f"{index} = {preset.name} example\n"
    prompt += "Press Enter = 1\n> "
    valid = {str(i) for i in range(1, len(presets) + 2)}
    choice = _choose(prompt, valid, "1")
    if choice == "1":
        return None
    return presets[int(choice) - 2]


def resolve_preset(preset_name: str | None, ask_if_missing: bool = True) -> OverlayPreset | None:
    if preset_name:
        preset = get_preset(preset_name)
        debug(f"Using preset: {preset.name}", "preset")
        return preset
    if ask_if_missing:
        return _ask_preset()
    return None


def _apply_preset(
    preset: OverlayPreset | None,
    clip_duration: float,
) -> tuple[list[MediaOverlaySettings], list[MediaOverlaySettings]]:
    media: list[MediaOverlaySettings] = []
    audio: list[MediaOverlaySettings] = []
    if not preset:
        return media, audio

    start = min(parse_timecode(preset.start_time), clip_duration)
    duration = min(preset.duration, max(0.1, clip_duration - start))
    image_path = PROJECT_ROOT / preset.image_path if preset.image_path and not preset.image_path.is_absolute() else preset.image_path
    audio_path = PROJECT_ROOT / preset.audio_path if preset.audio_path and not preset.audio_path.is_absolute() else preset.audio_path
    if image_path and image_path.exists():
        media.append(
            MediaOverlaySettings(
                path=image_path,
                start_time=start,
                duration=duration,
                placement=preset.placement,
                fade_out=preset.fade_out,
                has_visual=True,
            )
        )
    else:
        warn(f"Preset visual asset missing, skipping: {image_path}")

    if audio_path and audio_path.exists():
        audio.append(
            MediaOverlaySettings(
                path=audio_path,
                start_time=start,
                duration=duration,
                placement=preset.placement,
                has_visual=False,
                has_audio=True,
            )
        )
    else:
        warn(f"Preset audio asset missing, skipping: {audio_path}")
    return media, audio


def _ask_media_overlay(clip_duration: float) -> tuple[list[MediaOverlaySettings], list[MediaOverlaySettings]]:
    media: list[MediaOverlaySettings] = []
    audio: list[MediaOverlaySettings] = []
    path = _ask_path(
        "Drop image/video/gif/audio overlay file, or press Enter to skip: ",
        VISUAL_OVERLAY_EXTENSIONS | AUDIO_EXTENSIONS,
    )
    if not path:
        return media, audio

    if is_audio(path):
        start = _ask_time("When in the NEW clip should it play? Default: 00:00:00\n> ", 0.0, clip_duration)
        duration = min(_ask_float("How long should it play? Default: 3\n> ", DEFAULT_IMAGE_OVERLAY_SECONDS, 0.1), clip_duration - start)
        audio.append(MediaOverlaySettings(path=path, start_time=start, duration=duration, has_visual=False, has_audio=True))
        return media, audio

    if is_visual_overlay(path):
        start = _ask_time("When in the NEW clip should it appear? Default: 00:00:00\n> ", 0.0, clip_duration)
        placement = _ask_placement()
        duration = min(_ask_float("How long should it stay on screen? Default: 3\n> ", DEFAULT_IMAGE_OVERLAY_SECONDS, 0.1), clip_duration - start)
        media.append(MediaOverlaySettings(path=path, start_time=start, duration=duration, placement=placement, has_visual=True))

        if has_audio_stream(path):
            audio.append(MediaOverlaySettings(path=path, start_time=start, duration=duration, placement=placement, has_visual=False, has_audio=True))

        sound_path = _ask_path("Drop optional sound to play with this overlay, or press Enter to skip: ", AUDIO_EXTENSIONS)
        if sound_path:
            audio.append(MediaOverlaySettings(path=sound_path, start_time=start, duration=duration, has_visual=False, has_audio=True))
    return media, audio


def _ask_branding() -> BrandingSettings:
    watermark = _ask_path(
        "Drop bottom logo/watermark file to show for whole video, or press Enter to skip: ",
        BRANDING_EXTENSIONS,
    )
    default = DEFAULT_INTRO_OUTRO_PATH
    while True:
        prompt = (f"Drop custom intro/outro center logo, Enter = MiMITA intro/outro "
                  f"({default}), or type 'skip'\n> ")
        raw = _input(prompt).strip()
        if not raw:
            intro_outro = default if default.is_file() else None
            if intro_outro is None:
                warn(f"MiMITA intro/outro file not found: {default}")
            break
        if raw.casefold() == "skip":
            intro_outro = None
            break
        candidate = normalize_dropped_path(raw)
        if not candidate.is_file():
            warn(f"File does not exist: {candidate}")
            continue
        if candidate.suffix.lower() not in BRANDING_EXTENSIONS:
            warn(f"Unsupported intro/outro file type: {candidate.suffix}")
            continue
        intro_outro = candidate
        break
    return BrandingSettings(watermark_path=watermark, intro_outro_path=intro_outro)


def _preview_audio(path: Path, offset: float, duration: float = 5.0, volume: float = 1.0) -> None:
    ss = str(offset)
    try:
        subprocess.run(
            ["ffplay", "-nodisp", "-autoexit", "-ss", ss, "-t", str(duration),
             "-af", f"volume={volume:.9f}", "-i", str(path)],
            stdout=subprocess.DEVNULL,
            stderr=subprocess.DEVNULL,
            timeout=30,
        )
    except FileNotFoundError:
        warn("ffplay not found. Install ffmpeg with ffplay for audio preview.")
    except subprocess.TimeoutExpired:
        pass


def _ask_custom_music(clip_duration: float) -> MediaOverlaySettings | None:
    while True:
        try:
            entries = load_music()
        except (ValueError, OSError) as exc:
            warn(f"Could not read saved music: {exc}")
            return None
        print("Saved background music")
        for entry in entries:
            end = format_timecode(entry.end, True) if entry.end is not None else "song end"
            print(f"  {entry.id} = {entry.name} @ {format_timecode(entry.start, True)} → {end}")
        raw = _input("Number to use, p + number to preview, n to add, Enter to skip\n> ").strip()
        if not raw:
            return None
        if raw.lower() == "n":
            path = _ask_path("Drop audio/music file: ", AUDIO_EXTENSIONS, required=True)
            length = get_duration(path)
            start = _ask_time("Song start (HH:MM:SS)\n> ", 0.0, length)
            end_raw = _input("Song end (HH:MM:SS), Enter = song end\n> ").strip()
            try:
                end = parse_timecode(end_raw) if end_raw else None
                volume = _ask_float("Saved song volume multiplier (1 = original)\n> ", 1.0)
                entry = MusicEntry(max((e.id for e in entries), default=0) + 1,
                                   _input("Song name\n> ").strip() or path.stem, str(path), start, end, volume)
                entry.validate()
                if start >= length or (end is not None and end > length):
                    raise ValueError("Range is outside the song.")
                save_music([*entries, entry])
            except (ValueError, OSError) as exc:
                warn(str(exc))
            continue
        preview = raw.lower().startswith("p ")
        try:
            number = int(raw[2:].strip() if preview else raw)
            entry = next(e for e in entries if e.id == number)
            path = Path(entry.path)
            if not path.is_file():
                raise ValueError(f"Audio file not found: {path}")
            length = get_duration(path)
            end = min(length, entry.end) if entry.end is not None else length
            if end <= entry.start:
                raise ValueError("Song start is outside the audio file.")
            if preview:
                _preview_audio(path, entry.start, min(5.0, end - entry.start), entry.volume)
                continue
            volume = _ask_float("Music volume multiplier (1 = original)\n> ", entry.volume)
            return MediaOverlaySettings(path=path, start_time=entry.start,
                                        duration=min(clip_duration, end - entry.start),
                                        has_visual=False, has_audio=True, seek_audio=True, volume=volume)
        except (ValueError, StopIteration, OSError, subprocess.SubprocessError) as exc:
            warn(str(exc) or "No saved song with that number.")


def build_batch_defaults(preset_name: str | None = None) -> BatchDefaults:
    debug("Collecting shared batch defaults.", "plan")
    preset = resolve_preset(preset_name)
    ratio_name, width, height = _ask_output_size()
    crop_mode = _ask_crop_mode()
    text_overlay = _ask_text_overlay(9999.0, preset)
    branding = _ask_branding()
    return BatchDefaults(
        preset=preset,
        ratio_name=ratio_name,
        output_width=width,
        output_height=height,
        crop_mode=crop_mode,
        text_overlay=text_overlay,
        branding=branding,
    )


def _text_for_clip(template: TextOverlaySettings, clip_duration: float) -> TextOverlaySettings:
    visible_duration = (
        max(1.0, min(clip_duration, len(template.text) * 0.03))
        if template.timing_mode == "read_fade" and template.text
        else None
    )
    return TextOverlaySettings(
        text=template.text,
        color=template.color,
        timing_mode=template.timing_mode,
        visible_duration=visible_duration,
    )


def _ask_clip_range_first(source_duration: float) -> tuple[float, float, float]:
    start, end, clip_duration = _ask_clip_range(source_duration)
    debug(f"Selected clip: {format_timecode(start)} to {format_timecode(end)} ({format_timecode(clip_duration)})", "plan")
    return start, end, clip_duration


def build_render_plan(
    input_path: Path,
    index: int,
    total: int,
    preset_name: str | None = None,
    batch_defaults: BatchDefaults | None = None,
    quick: bool = False,
) -> RenderPlan:
    ensure_work_dirs()
    debug(f"Processing video {index} of {total}: {input_path}", "plan")

    source_duration = get_duration(input_path)
    start, end, clip_duration = _ask_clip_range_first(source_duration)
    source_has_audio = has_audio_stream(input_path)

    if batch_defaults:
        preset = batch_defaults.preset
        ratio_name = batch_defaults.ratio_name
        width = batch_defaults.output_width
        height = batch_defaults.output_height
        crop_mode = batch_defaults.crop_mode
    else:
        preset = resolve_preset(preset_name, ask_if_missing=preset_name is None and not quick)
        ratio_name, width, height = _ask_output_size()
        crop_mode = _ask_crop_mode()

    crop_rect = None
    if ratio_name == "source":
        width, height = get_video_dimensions(input_path)
        width, height = width // 2 * 2, height // 2 * 2
    if crop_mode == "manual":
        crop_rect = pick_crop(input_path, start)
        crop_mode = "fit" if crop_rect else "center_crop"

    if quick:
        text_overlay = TextOverlaySettings()
    elif batch_defaults:
        text_overlay = _text_for_clip(batch_defaults.text_overlay, clip_duration)
    else:
        text_overlay = _ask_text_overlay(clip_duration, preset)

    preset_media, preset_audio = _apply_preset(preset, clip_duration)
    if quick or batch_defaults or preset_name:
        manual_media, manual_audio = [], []
    else:
        manual_media, manual_audio = _ask_media_overlay(clip_duration)

    music = None if quick else _ask_custom_music(clip_duration)

    branding = batch_defaults.branding if batch_defaults else (_ask_branding() if not preset_name and not quick else BrandingSettings())
    output_path = build_output_path(input_path)
    encoder_settings = dict(_encoder_settings())

    debug(f"Output ratio: {ratio_name} / {width}x{height}", "plan")
    debug(f"Crop mode: {crop_mode}", "plan")
    debug(f"Output path: {output_path}", "plan")

    return RenderPlan(
        input_path=input_path,
        output_path=output_path,
        source_start=start,
        source_end=end,
        clip_duration=clip_duration,
        output_width=width,
        output_height=height,
        crop_mode=crop_mode,
        text_overlay=text_overlay,
        media_overlays=preset_media + manual_media,
        audio_overlays=preset_audio + manual_audio,
        branding=branding,
        encoder_settings=encoder_settings,
        source_has_audio=source_has_audio,
        background_music=music,
        crop_rect=crop_rect,
    )
