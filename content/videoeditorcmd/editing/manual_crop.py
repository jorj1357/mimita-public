from __future__ import annotations

import json
import time
from dataclasses import dataclass
from pathlib import Path

from config.app_config import CPU_ENCODER, NVENC_ENCODER
from core.debug import debug, warn, error
from core.ffmpeg import (
    FfmpegError,
    command_to_string,
    detect_encoder,
    encoder_args,
    run_ffmpeg_monitored,
)
from core.ffprobe import get_duration, has_audio_stream, probe_json
from core.paths import build_precrop_path, build_trim_path, ensure_work_dirs

from editing.manual_crop_preview import start_preview, stop_preview, update_preview

TEMP_DEBUG_DIR = None


def _debug_dir() -> Path:
    global TEMP_DEBUG_DIR
    if TEMP_DEBUG_DIR is None:
        from config.app_config import TEMP_DIR
        TEMP_DEBUG_DIR = TEMP_DIR / "debug"
        TEMP_DEBUG_DIR.mkdir(parents=True, exist_ok=True)
    return TEMP_DEBUG_DIR


@dataclass(slots=True)
class CropSettings:
    top: int = 0
    bottom: int = 0
    left: int = 0
    right: int = 0


def get_video_dimensions(path: Path) -> tuple[int, int]:
    data = probe_json(path)
    stream = next(
        (s for s in data.get("streams", []) if s.get("codec_type") == "video"),
        None,
    )
    if not stream:
        raise ValueError("No video stream found")
    return stream["width"], stream["height"]


def _dump_probe(input_path: Path, label: str) -> None:
    try:
        data = probe_json(input_path)
        ts = time.strftime("%Y%m%d_%H%M%S")
        out = _debug_dir() / f"{label}_{ts}.json"
        out.write_text(json.dumps(data, indent=2), encoding="utf-8")
        stream = next((s for s in data.get("streams", []) if s.get("codec_type") == "video"), None)
        if stream:
            debug(f"Input video: {stream.get('width')}x{stream.get('height')} "
                  f"pix_fmt={stream.get('pix_fmt')} codec={stream.get('codec_name')} "
                  f"fps={stream.get('r_frame_rate')}", "probe")
            rotate = stream.get("tags", {}).get("rotate")
            if rotate:
                debug(f"Rotation metadata: {rotate} degrees", "probe")
            sar = stream.get("sample_aspect_ratio", "N/A")
            dar = stream.get("display_aspect_ratio", "N/A")
            debug(f"SAR={sar} DAR={dar}", "probe")
        debug(f"Full probe saved: {out}", "probe")
    except Exception as exc:
        warn(f"Failed to dump probe for {input_path}: {exc}")


def validate_crop(settings: CropSettings, width: int, height: int) -> str | None:
    if settings.left < 0 or settings.right < 0 or settings.top < 0 or settings.bottom < 0:
        return "Crop values cannot be negative."
    if settings.left + settings.right >= width:
        return f"Left ({settings.left}) + Right ({settings.right}) must be less than video width ({width})."
    if settings.top + settings.bottom >= height:
        return f"Top ({settings.top}) + Bottom ({settings.bottom}) must be less than video height ({height})."
    return None


def build_crop_ffmpeg_args(
    input_path: Path, settings: CropSettings, output_path: Path, enc_settings: dict[str, str | int]
) -> list[str]:
    width, height = get_video_dimensions(input_path)
    out_w = width - settings.left - settings.right
    out_h = height - settings.top - settings.bottom
    crop_filter = f"crop={out_w}:{out_h}:{settings.left}:{settings.top}"
    args: list[str] = [
        "-i", str(input_path),
        "-vf", crop_filter,
    ]
    args.extend(encoder_args(enc_settings))
    args.extend(["-pix_fmt", "yuv420p", "-c:a", "copy", str(output_path)])
    return args


def _print_crop_status(settings: CropSettings, width: int, height: int) -> None:
    if settings.top or settings.bottom or settings.left or settings.right:
        out_w = width - settings.left - settings.right
        out_h = height - settings.top - settings.bottom
        print(
            f"\n  Crop: top={settings.top} bottom={settings.bottom} "
            f"left={settings.left} right={settings.right} "
            f"-> {out_w}x{out_h}"
        )


def _ask_manual_crop_choice() -> bool:
    choice = input(
        "Use manual crop tool?\n"
        "1 = No (default)\n"
        "2 = Yes\n"
        "Press Enter = 1\n> "
    ).strip()
    return choice == "2"


def _parse_crop_input(raw: str, width: int, height: int) -> CropSettings | None:
    parts = raw.split()
    if len(parts) != 4:
        warn("Enter exactly four numbers: top bottom left right")
        return None
    try:
        values = [int(p) for p in parts]
    except ValueError:
        warn("Invalid numbers. Enter four integers.")
        return None
    new_settings = CropSettings(top=values[0], bottom=values[1], left=values[2], right=values[3])
    err = validate_crop(new_settings, width, height)
    if err:
        warn(err)
        return None
    return new_settings


def _crop_interactive_loop(
    input_path: Path, width: int, height: int, settings: CropSettings
) -> CropSettings | None:
    while True:
        _print_crop_status(settings, width, height)
        raw = input(
            "\nEnter 4 crop values: top bottom left right\n"
            "(Enter to keep values, 'e'=export, 'c'=cancel)\n> "
        ).strip().lower()

        if raw == "c":
            debug("Manual crop cancelled by user.", "crop")
            return None

        if raw == "e":
            err = validate_crop(settings, width, height)
            if err:
                warn(err)
                continue
            return settings

        if not raw:
            continue

        new_settings = _parse_crop_input(raw, width, height)
        if new_settings is None:
            continue

        if (new_settings.top, new_settings.bottom, new_settings.left, new_settings.right) != \
           (settings.top, settings.bottom, settings.left, settings.right):
            settings = new_settings
            debug(
                f"Crop values updated: "
                f"T={settings.top} B={settings.bottom} L={settings.left} R={settings.right}",
                "crop",
            )
            update_preview(input_path, width, height,
                           settings.top, settings.bottom,
                           settings.left, settings.right)


CPU_SETTINGS: dict[str, str | int] = {
    "video_encoder": CPU_ENCODER,
    "preset_arg": "veryfast",
    "crf_arg": "21",
    "bitrate": "8M",
}


def _run_ffmpeg_with_fallback(args: list[str], enc_settings: dict[str, str | int], stage: str) -> dict[str, str | int]:
    try:
        run_ffmpeg_monitored(args)
        return enc_settings
    except FfmpegError:
        encoder = str(enc_settings.get("video_encoder", "libx264"))
        if encoder == NVENC_ENCODER:
            warn(f"NVENC failed during {stage}. Attempting CPU fallback...")
            debug(f"NVENC exit code indicates encoder crash (driver/hardware issue).", "ffmpeg")
            new_args = list(args)
            for i in range(len(new_args)):
                if i > 0 and new_args[i - 1] == "-c:v":
                    new_args[i] = CPU_ENCODER
                elif new_args[i] == "-b:v":
                    new_args[i] = "-crf"
                    if i + 1 < len(new_args) and new_args[i + 1] == "8M":
                        new_args[i + 1] = "21"
                elif new_args[i] == "p4":
                    new_args[i] = "veryfast"
            debug(f"Retrying {stage} with CPU encoder...", "ffmpeg")
            debug(f"ffmpeg command: {command_to_string(['ffmpeg', '-hide_banner', '-y', *new_args])}", "ffmpeg")
            run_ffmpeg_monitored(new_args)
            return CPU_SETTINGS
        raise


def _export_cropped_video(
    input_path: Path, settings: CropSettings, width: int, height: int, enc_settings: dict[str, str | int]
) -> Path | None:
    output_path = build_precrop_path(input_path)
    out_w = width - settings.left - settings.right
    out_h = height - settings.top - settings.bottom
    encoder = str(enc_settings.get("video_encoder", "libx264"))

    debug(f"Exporting precrop to: {output_path}", "crop")
    debug(f"Crop output size: {out_w}x{out_h} offset +{settings.left}+{settings.top}", "crop")
    debug(f"Crop encoder: {encoder}", "crop")

    args = build_crop_ffmpeg_args(input_path, settings, output_path, enc_settings)
    debug(f"ffmpeg command: {command_to_string(['ffmpeg', '-hide_banner', '-y', *args])}", "crop")

    start = time.monotonic()
    try:
        _run_ffmpeg_with_fallback(args, enc_settings, "crop export")
    except FfmpegError as exc:
        error(f"Crop export failed: {exc}")
        return None

    elapsed = time.monotonic() - start
    debug(f"Crop export completed in {elapsed:.1f}s", "crop")
    debug("Manual crop completed successfully.", "crop")
    return output_path


def run_manual_crop(input_path: Path) -> Path | None:
    ensure_work_dirs()

    if not _ask_manual_crop_choice():
        return None

    debug("Manual crop tool opened.", "crop")
    debug(f"Crop source path: {input_path}", "crop")
    width, height = get_video_dimensions(input_path)
    debug(f"Video dimensions: {width}x{height}", "crop")

    settings = CropSettings()
    start_preview(input_path, width, height)

    try:
        result = _crop_interactive_loop(input_path, width, height, settings)
        if result is None:
            return None
        settings = result

        enc_settings = detect_encoder()
        return _export_cropped_video(input_path, settings, width, height, enc_settings)
    finally:
        stop_preview()


def build_trim_ffmpeg_args(
    input_path: Path, start: float, duration: float, output_path: Path, enc_settings: dict[str, str | int]
) -> list[str]:
    has_audio = has_audio_stream(input_path)
    args: list[str] = [
        "-ss", f"{start:.3f}",
        "-t", f"{duration:.3f}",
        "-i", str(input_path),
    ]
    args.extend(encoder_args(enc_settings))
    args.extend(["-pix_fmt", "yuv420p"])
    if has_audio:
        args.extend(["-c:a", "copy"])
    args.append(str(output_path))
    return args


def export_trimmed_clip(input_path: Path, start: float, end: float) -> Path:
    ensure_work_dirs()
    duration = end - start
    output_path = build_trim_path(input_path, start, end)
    enc_settings = detect_encoder()
    encoder = str(enc_settings.get("video_encoder", "libx264"))

    _dump_probe(input_path, "trim")

    debug(f"Creating trimmed working clip: {output_path}", "trim")
    debug(f"Clip timing: {_ts_verbose(start)} to {_ts_verbose(end)} ({duration:.1f}s)", "trim")
    debug(f"Trim encoder: {encoder}", "trim")

    args = build_trim_ffmpeg_args(input_path, start, duration, output_path, enc_settings)
    debug(f"ffmpeg command: {command_to_string(['ffmpeg', '-hide_banner', '-y', *args])}", "trim")

    start_time = time.monotonic()
    try:
        used_settings = _run_ffmpeg_with_fallback(args, enc_settings, "trim")
    except FfmpegError as exc:
        error(f"Trim export failed: {exc}")
        raise

    used_encoder = str(used_settings.get("video_encoder", "libx264"))
    elapsed = time.monotonic() - start_time
    debug(f"Trim export completed in {elapsed:.1f}s using {used_encoder}", "trim")
    return output_path


def _ts_verbose(seconds: float) -> str:
    h = int(seconds // 3600)
    m = int((seconds % 3600) // 60)
    s = int(seconds % 60)
    return f"{h:02d}:{m:02d}:{s:02d}"
