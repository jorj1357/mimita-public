from __future__ import annotations

import json
import subprocess
from pathlib import Path

from core.debug import debug, error, warn
from core.ffmpeg import detect_encoder, ensure_ffmpeg_available
from core.ffprobe import ensure_ffprobe_available, get_duration, has_audio_stream
from core.file_types import AUDIO_EXTENSIONS
from core.interactive import _ask_path, _ask_time, collect_dropped_paths
from core.paths import build_output_path
from core.render_plan import BrandingSettings, MediaOverlaySettings, RenderPlan, TextOverlaySettings
from core.timecode import format_timecode, parse_timecode
from editing.renderer import render_video

MUSIC_PATHS_FILE = Path(r"C:\important\content-scripts-v2\script-to-short-v2\clipforge_cmd\music-paths.json")

# --- Editable settings (change these to tweak defaults) ---
INTRO_OUTRO_PATH = Path(r"C:\important\content-scripts-v2\resources-for-real-v4\mimita dot fun transparent spinning v1.mov")
OUTPUT_WIDTH = 1080
OUTPUT_HEIGHT = 1080
# "stretch" forces the video to the exact 1:1 output size (distorts to fill).
# Switch to "center_crop" to crop to the center instead of stretching.
CROP_MODE = "stretch"

TEXT_COLORS = {
    "1": "white",
    "2": "0x00A2FF",
    "3": "0x39FF14",
    "4": "0xB026FF",
    "5": "0xFF2DAA",
    "6": "red",
    "white": "white",
    "blue": "0x00A2FF",
    "green": "0x39FF14",
    "purple": "0xB026FF",
    "pink": "0xFF2DAA",
    "red": "red",
}

MOTIONS = {
    "1": ("fixed", "whole"),
    "2": ("scroll", "slide"),
    "3": ("fade", "read_fade"),
    "fixed": ("fixed", "whole"),
    "scroll": ("scroll", "slide"),
    "fade": ("fade", "read_fade"),
}

DEFAULT_STYLE = ("1", "1")


def _input(prompt: str) -> str:
    return input(prompt).strip()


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


def _parse_style(raw: str) -> tuple[str, str] | None:
    tokens = [part for part in raw.replace(",", " ").split() if part]
    if not tokens:
        return None
    color = TEXT_COLORS.get(tokens[0].lower())
    if tokens[0] == "7":
        color = _ask_rgb()
    if not color:
        warn(f"Unknown color: {tokens[0]}. Expected 1-7 or white/blue/green/purple/pink/red.")
        return None
    motion = MOTIONS.get(tokens[1].lower()) if len(tokens) > 1 else None
    if not motion:
        warn(f"Unknown motion: {tokens[1] if len(tokens) > 1 else 'missing'}. Expected 1/2/3 or fixed/scroll/fade.")
        return None
    return color, motion[1]


STYLE_PROMPT = (
    "Text style? (blank = reuse last, Enter on first video = white fixed)\n"
    "  color:  1=white  2=blue  3=green  4=purple  5=pink  6=red  7=RGB\n"
    "  motion: 1=fixed  2=scroll left  3=fade-out\n"
    "  Enter as 'color motion', e.g. '1 2' or 'white scroll'\n> "
)


def _ask_text(last_text: str) -> str:
    label = f" (blank = reuse: {last_text!r})" if last_text else ""
    return _input(f"Enter text to put on screen{label}: ")


def _ask_style(last_color: str, last_motion: str) -> tuple[str, str]:
    while True:
        raw = _input(STYLE_PROMPT)
        if not raw:
            return last_color, last_motion
        parsed = _parse_style(raw)
        if parsed:
            return parsed


def _open_folder_with_file(path: Path) -> None:
    try:
        subprocess.run(["explorer", f"/select,{path}"], check=False)
    except FileNotFoundError:
        warn("explorer not found; skipping folder reveal.")


def _load_music_entries() -> tuple[list[dict], int]:
    if not MUSIC_PATHS_FILE.exists():
        return [], 1
    try:
        data = json.loads(MUSIC_PATHS_FILE.read_text(encoding="utf-8"))
        return data.get("entries", []), data.get("next_id", 1)
    except (json.JSONDecodeError, OSError):
        warn(f"Could not read {MUSIC_PATHS_FILE}; starting empty.")
        return [], 1


def _save_music_entries(entries: list[dict], next_id: int) -> None:
    MUSIC_PATHS_FILE.parent.mkdir(parents=True, exist_ok=True)
    MUSIC_PATHS_FILE.write_text(
        json.dumps({"entries": entries, "next_id": next_id}, indent=2), encoding="utf-8"
    )


def _entry_desc(entry: dict) -> str:
    start = entry.get("start", entry.get("offset", 0.0))
    end = entry.get("end")
    desc = f"@ {format_timecode(start)}"
    if end and end > start:
        desc += f" -> {format_timecode(end)}"
    return desc


def _add_music_entry() -> tuple[Path, float, float | None]:
    path = _ask_path("Drop audio/music file: ", AUDIO_EXTENSIONS, required=True)
    audio_duration = get_duration(path)
    while True:
        start = _ask_time(
            f"Music start offset? (HH:MM:SS, default 00:00:00, max {format_timecode(audio_duration)})\n> ",
            0.0,
            audio_duration,
        )
        raw_end = _input(
            f"Music end offset? (HH:MM:SS) [Enter = play to end of song, max {format_timecode(audio_duration)}]\n> "
        )
        if raw_end:
            try:
                end = parse_timecode(raw_end)
            except ValueError as exc:
                warn(str(exc))
                continue
            if end <= start:
                warn("End offset must be after the start offset.")
                continue
        else:
            end = None
        name = _input("Name for this saved music (e.g. 'juice wrld') [Enter = file name]: ")
        if not name:
            name = path.stem
        entries, next_id = _load_music_entries()
        entries.append({"id": next_id, "name": name, "path": str(path), "start": start, "end": end})
        _save_music_entries(entries, next_id + 1)
        debug(f"Saved music #{next_id}: {name} {_entry_desc(entries[-1])}", "music")
        return path, start, end


def _delete_music_entry() -> None:
    entries, next_id = _load_music_entries()
    if not entries:
        warn("No saved music to delete.")
        return
    raw = _input("Enter the number of the music to delete: ").strip()
    try:
        choice = int(raw)
    except ValueError:
        warn("Enter a valid number.")
        return
    match = next((e for e in entries if e["id"] == choice), None)
    if not match:
        warn(f"No saved music with number {choice}.")
        return
    entries = [e for e in entries if e["id"] != choice]
    _save_music_entries(entries, next_id)
    debug(f"Deleted music #{choice}: {match['name']}", "music")


def _ask_music(clip_duration: float) -> tuple[Path | None, float, float | None]:
    while True:
        entries, _ = _load_music_entries()
        lines = ["Pick saved music, add new, delete, or skip:"]
        for entry in entries:
            lines.append(f"  {entry['id']} = {entry['name']} {_entry_desc(entry)}")
        lines.append("  n = add new music")
        lines.append("  d = delete a saved music")
        lines.append("  s = no music")
        print("\n".join(lines))
        raw = _input("> ").strip().lower()
        if raw == "s":
            return None, 0.0, None
        if raw == "n":
            return _add_music_entry()
        if raw == "d":
            _delete_music_entry()
            continue
        if raw:
            try:
                choice = int(raw)
            except ValueError:
                warn("Enter a number, 'n', 'd', or 's'.")
                continue
            match = next((e for e in entries if e["id"] == choice), None)
            if match:
                start = float(match.get("start", match.get("offset", 0.0)))
                end = match.get("end")
                return Path(match["path"]), start, float(end) if end else None
            warn(f"No saved music with number {choice}.")
            continue
        warn("Enter a number, 'n', 'd', or 's'.")


def process_video(
    path: Path,
    text: str,
    color: str,
    motion: str,
    encoder_settings: dict[str, str | int],
) -> None:
    debug(f"Processing video: {path}", "fast")
    clip_duration = get_duration(path)
    source_has_audio = has_audio_stream(path)
    output_path = build_output_path(path)

    music_path, music_start, music_end = _ask_music(clip_duration)
    audio_overlays = []
    if music_path:
        if music_end and music_end > music_start:
            duration = music_end - music_start
        else:
            duration = clip_duration
        audio_overlays.append(
            MediaOverlaySettings(
                path=music_path,
                start_time=music_start,
                duration=duration,
                has_visual=False,
                has_audio=True,
                seek_audio=True,
            )
        )

    plan = RenderPlan(
        input_path=path,
        output_path=output_path,
        source_start=0.0,
        source_end=clip_duration,
        clip_duration=clip_duration,
        output_width=OUTPUT_WIDTH,
        output_height=OUTPUT_HEIGHT,
        crop_mode=CROP_MODE,
        text_overlay=TextOverlaySettings(text=text, color=color, timing_mode=motion),
        audio_overlays=audio_overlays,
        branding=BrandingSettings(intro_outro_path=INTRO_OUTRO_PATH),
        encoder_settings=encoder_settings,
        source_has_audio=source_has_audio,
    )

    render_video(plan)
    debug(f"Opening folder: {output_path.parent}", "fast")
    _open_folder_with_file(output_path)


def main() -> int:
    debug("Starting ClipForge Fast")
    if not ensure_ffmpeg_available() or not ensure_ffprobe_available():
        error("ffmpeg and ffprobe must be installed and available on PATH.")
        return 1

    if not INTRO_OUTRO_PATH.exists():
        warn(f"Intro/outro file not found, skipping: {INTRO_OUTRO_PATH}")

    encoder_settings = detect_encoder()

    last_text = ""
    last_color, last_motion = TEXT_COLORS[DEFAULT_STYLE[0]], MOTIONS[DEFAULT_STYLE[1]][1]

    while True:
        try:
            paths = collect_dropped_paths()
            text = _ask_text(last_text)
            if text:
                last_text = text
                color, motion = _ask_style(last_color, last_motion)
                last_color, last_motion = color, motion
            else:
                color, motion = last_color, last_motion

            process_video(paths[0], last_text, color, motion, encoder_settings)
        except KeyboardInterrupt:
            error("Cancelled by user.")
            return 130
        except Exception as exc:
            error(f"Failed to process: {exc}")


if __name__ == "__main__":
    raise SystemExit(main())
