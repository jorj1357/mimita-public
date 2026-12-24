from __future__ import annotations

import argparse
import ctypes
import re
import threading
import time
from datetime import datetime
from pathlib import Path

from automation.heartbeat import (
    CONTENT_RESERVE_DIR,
    PROJECTS,
    channel_header,
    channel_output_dir,
    dataclass_to_dict,
    elapsed,
    is_today_complete,
    load_state,
    load_today_session,
    loud_header,
    mark_missed_days,
    now_perf,
    open_content_reserve,
    open_obs,
    open_rendered_folder,
    open_upload_pages,
    random_fallback_text,
    reminder_loop_until_complete,
    save_state,
    save_today_session,
    show_status,
    today_key,
    today_session_path,
    update_streak_if_complete,
    write_channel_metadata,
)
from config.app_config import OUTPUT_DIR, TEMP_DIR
from core.debug import debug, error, warn
from core.ffmpeg import detect_encoder, ensure_ffmpeg_available
from core.ffprobe import ensure_ffprobe_available, get_duration, has_audio_stream
from core.paths import ensure_work_dirs, normalize_dropped_path
from core.timecode import format_timecode, parse_timecode
from editing.quick_renderer import (
    QuickRenderSettings,
    build_quick_output_path,
    render_quick,
    resolve_brand_loop,
    resolve_logo_overlay,
)


RATIOS = {
    "1": ("9:16", 1080, 1920),
    "2": ("4:3", 1440, 1080),
    "3": ("1:1", 1080, 1080),
    "4": ("16:9", 1920, 1080),
}

RESIZE_MODES = {
    "1": ("center_crop", "center crop"),
    "2": ("stretch", "stretch"),
}

TIME_RE = re.compile(r"^\d{2}:\d{2}:\d{2}$")


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description="ClipForge daily content heartbeat")
    parser.add_argument("--dry-run", action="store_true", help="Print actions without rendering or opening browser windows")
    parser.add_argument("--status", action="store_true", help="Show today's heartbeat status and exit")
    parser.add_argument("--skip-browser", action="store_true", help="Prepare local files only; do not open upload pages")
    return parser.parse_args()


def main() -> int:
    args = parse_args()
    timer = LiveTimer()
    timer.start()
    state = load_state()
    mark_missed_days(state)
    session = load_today_session()
    if not args.dry_run:
        save_state(state)

    try:
        loud_header("content heartbeat")
        print_timer_line(timer)
        show_status(state, session)

        if args.status:
            debug(f"Session file: {today_session_path()}", "heartbeat")
            return 0

        if is_today_complete(session):
            debug("Today's uploads are already complete.", "heartbeat")
            return 0

        if not startup_validation():
            return 1

        show_best_times(state, timer)
        total_start = now_perf()
        prepare_all_channels(session, dry_run=args.dry_run)
        if not args.dry_run:
            save_today_session(session)

        if not args.skip_browser:
            upload_all_channels(session, dry_run=args.dry_run)
            if not args.dry_run:
                session.setdefault("timings", {})["total_session_seconds"] = elapsed(total_start)
                update_streak_if_complete(state, session)
                update_best_times(state, session)
                save_today_session(session)
                save_state(state)

        if is_today_complete(session):
            loud_header("heartbeat fed")
            show_status(state, session)
            return 0

        session.setdefault("timings", {})["total_session_seconds"] = elapsed(total_start)
        if not args.dry_run:
            save_today_session(session)
            save_state(state)
        if args.dry_run:
            debug("Dry run complete; persistent reminders were not started.", "heartbeat")
            return 0
        reminder_loop_until_complete(state, session)
        return 0
    except KeyboardInterrupt:
        error("Heartbeat interrupted. It is not complete yet.")
        save_today_session(session)
        save_state(state)
        return 130
    except Exception as exc:
        error(f"Heartbeat failed: {exc}")
        save_today_session(session)
        save_state(state)
        return 1
    finally:
        timer.stop()


def prepare_all_channels(session: dict, dry_run: bool = False) -> None:
    for index, project in enumerate(PROJECTS, start=1):
        existing = session.setdefault("channels", {}).get(project.key, {})
        if existing.get("output_video"):
            continue
        channel_header(index, len(PROJECTS), project)
        print("Drop video, use archive, or make emergency content.")
        print(f"Reserve folder: {CONTENT_RESERVE_DIR}")
        print(random_fallback_text())
        print("[O] Open OBS   [R] Open reserve folder")

        channel_start = now_perf()
        source = ask_video_path(dry_run=dry_run)
        render_start = now_perf()
        settings = heartbeat_render_interactive(
            source,
            output_dir=channel_output_dir(project),
            dry_run=dry_run,
        )
        render_seconds = elapsed(render_start)
        title = ask_title(project.name)

        prep_seconds = elapsed(channel_start)
        item = {
            "channel": project.name,
            "title": title,
            "source_video": str(settings.input_video),
            "output_video": str(settings.output_video),
            "aspect_ratio": settings.aspect_ratio,
            "resize_mode": settings.resize_mode,
            "overlay_text": settings.overlay_text,
            "upload_date": today_key(),
            "queued_at": datetime.now().isoformat(timespec="seconds"),
            "uploaded_at": "",
            "platforms_uploaded_to": [],
            "chrome_profile": project.chrome_profile,
            "upload_urls": project.upload_urls,
            "timings": {
                "render_seconds": render_seconds,
                "upload_prep_seconds": prep_seconds,
                "channel_total_seconds": prep_seconds,
            },
            "quick_settings": dataclass_to_dict(settings),
        }
        if dry_run:
            item["heartbeat_metadata"] = ""
        else:
            metadata_path = write_channel_metadata(project, item)
            item["heartbeat_metadata"] = str(metadata_path)
        session["channels"][project.key] = item
        if not dry_run:
            save_today_session(session)
        print(f"Queued: {settings.output_video}")
        open_rendered_folder(settings.output_video, dry_run=dry_run)


def upload_all_channels(session: dict, dry_run: bool = False) -> None:
    for index, project in enumerate(PROJECTS, start=1):
        item = session.setdefault("channels", {}).get(project.key, {})
        if item.get("uploaded_at"):
            continue
        channel_header(index, len(PROJECTS), project)
        print(f"Title: {item.get('title', '')}")
        print(f"Video: {item.get('output_video', '')}")
        step_header(7, 7, "UPLOAD")
        print("Opening upload pages for this project only.")
        browser_start = now_perf()
        open_upload_pages(project, dry_run=dry_run)
        input("Publish on YouTube/TikTok/Instagram, then press ENTER here: ")
        item["uploaded_at"] = datetime.now().isoformat(timespec="seconds")
        item["platforms_uploaded_to"] = ask_platforms()
        item.setdefault("timings", {})["browser_seconds"] = elapsed(browser_start)
        session["channels"][project.key] = item
        if not dry_run:
            save_today_session(session)


def ask_video_path(dry_run: bool = False):
    while True:
        step_header(1, 7, "DROP VIDEO")
        print("Format: full file path or drag/drop a file.")
        print("VALID: C:\\Users\\guita\\Videos\\clip.mp4")
        print("VALID: \"C:\\path with spaces\\clip.mov\"")
        print("SPECIAL: O = Open OBS, R = Open reserve folder")
        raw = input("Drop video path: ").strip()
        lowered = raw.lower()
        if lowered == "o":
            open_obs(dry_run=dry_run)
            continue
        if lowered == "r":
            open_content_reserve(dry_run=dry_run)
            continue
        path = normalize_dropped_path(raw)
        if path.exists():
            return path
        warn("No usable video path. Reposts, archive clips, old gameplay, and unfinished clips are allowed.")


def ask_platforms() -> list[str]:
    raw = input("Platforms uploaded? Press Enter = youtube,tiktok,instagram\n> ").strip()
    if not raw:
        return ["youtube", "tiktok", "instagram"]
    return [part.strip().lower() for part in raw.split(",") if part.strip()]


def heartbeat_render_interactive(input_video: Path, output_dir: Path, dry_run: bool = False) -> QuickRenderSettings:
    input_video = normalize_dropped_path(str(input_video))
    if not input_video.exists():
        raise FileNotFoundError(f"File does not exist: {input_video}")

    ensure_work_dirs()
    source_duration = get_duration(input_video)
    source_has_audio = has_audio_stream(input_video)
    debug(f"Source duration: {format_timecode(source_duration)}", "heartbeat")

    aspect_ratio, width, height = ask_aspect_ratio()
    resize_mode, resize_label = ask_resize_mode()
    start_time, end_time = ask_clip_timing(source_duration)
    overlay_text = ask_overlay_text()

    step_header(6, 7, "RENDER")
    settings = QuickRenderSettings(
        input_video=input_video,
        output_video=build_quick_output_path(output_dir),
        aspect_ratio=aspect_ratio,
        resize_mode=resize_mode,
        start_time=start_time,
        end_time=end_time,
        overlay_text=overlay_text,
        brand_loop=resolve_brand_loop(),
        logo_overlay=resolve_logo_overlay(),
        output_width=width,
        output_height=height,
        source_has_audio=source_has_audio,
    )
    debug(f"Output aspect ratio: {aspect_ratio} / {width}x{height}", "heartbeat")
    debug(f"Resize mode: {resize_label}", "heartbeat")
    render_quick(settings, dry_run=dry_run)
    return settings


def ask_aspect_ratio() -> tuple[str, int, int]:
    step_header(2, 7, "PICK ASPECT RATIO")
    print("VALID: 1, 2, 3, 4")
    print("INVALID: vertical, square, 9/16")
    choice = choose("1 = 9:16\n2 = 4:3\n3 = 1:1\n4 = 16:9\nPress Enter = 1\n> ", set(RATIOS), "1")
    return RATIOS[choice]


def ask_resize_mode() -> tuple[str, str]:
    step_header(3, 7, "PICK RESIZE MODE")
    print("VALID: 1 or 2")
    print("INVALID: crop it, fit, yes")
    choice = choose("1 = center crop\n2 = stretch\nPress Enter = 1\n> ", set(RESIZE_MODES), "1")
    return RESIZE_MODES[choice]


def ask_clip_timing(source_duration: float) -> tuple[float, float]:
    step_header(4, 7, "PICK CLIP TIMING")
    print("Format: HH:MM:SS only")
    print("VALID: 00:01:25")
    print("VALID: 00:10:42")
    print("INVALID: 1:25")
    print("INVALID: 125")
    print("INVALID: 10m42s")
    print(f"Source duration: {format_timecode(source_duration)}")
    while True:
        start = ask_hhmmss("Enter start timestamp: ", 0.0)
        end = ask_hhmmss("Enter end timestamp: ", source_duration)
        if end <= start:
            warn("End timestamp must be greater than start timestamp.")
            continue
        if end > source_duration:
            warn("End timestamp is past the source video duration.")
            continue
        return start, end


def ask_hhmmss(prompt: str, default: float) -> float:
    while True:
        raw = input(prompt).strip()
        if not raw:
            return default
        if not TIME_RE.match(raw):
            warn("Use HH:MM:SS exactly, for example 00:03:14.")
            continue
        return parse_timecode(raw)


def ask_overlay_text() -> str:
    step_header(5, 7, "OVERLAY TEXT")
    print("VALID: any short caption, unicode is allowed.")
    print("VALID: how did bro code this")
    print("Press Enter for no overlay text.")
    return input("Overlay text: ").strip()


def ask_title(project_name: str) -> str:
    print()
    print("TITLE")
    print("VALID: short platform-ready title")
    print("Press Enter for a default daily title.")
    title = input("Title: ").strip()
    return title or f"{project_name} daily short {today_key()}"


def choose(prompt: str, valid: set[str], default: str) -> str:
    while True:
        choice = input(prompt).strip()
        if not choice:
            return default
        if choice in valid:
            return choice
        warn(f"Invalid choice. Expected one of: {', '.join(sorted(valid))}")


def step_header(current: int, total: int, title: str) -> None:
    print()
    print(f"STEP {current} / {total} -- {title}")


def startup_validation() -> bool:
    print()
    print("STARTUP VALIDATION")
    ok = True
    checks = [
        ("ffmpeg", ensure_ffmpeg_available()),
        ("ffprobe", ensure_ffprobe_available()),
    ]
    ensure_work_dirs()
    brand_loop = resolve_brand_loop()
    logo_overlay = resolve_logo_overlay()
    encoder_settings = detect_encoder()
    using_nvenc = encoder_settings.get("video_encoder") == "h264_nvenc"
    checks.extend(
        [
            ("gpu encoder h264_nvenc", using_nvenc),
            ("brand loop", brand_loop is not None),
            ("logo overlay", logo_overlay is not None),
            ("output folder", OUTPUT_DIR.exists()),
            ("temp folder", TEMP_DIR.exists()),
        ]
    )
    for name, passed in checks:
        print(f"[{'OK' if passed else 'MISSING'}] {name}")
        if name in {"ffmpeg", "ffprobe"} and not passed:
            ok = False
    return ok


def show_best_times(state: dict, timer: "LiveTimer") -> None:
    bests = state.get("best_times", {})
    print()
    print("SPEEDRUN")
    print(f"BEST TOTAL: {format_seconds(bests.get('total_session_seconds'))}")
    print(f"CURRENT:    {timer.formatted()}")


def update_best_times(state: dict, session: dict) -> None:
    bests = state.setdefault("best_times", {})
    timings = session.get("timings", {})
    _best_min(bests, "total_session_seconds", timings.get("total_session_seconds"))
    for key, item in session.get("channels", {}).items():
        channel_timings = item.get("timings", {})
        _best_min(bests, f"{key}_render_seconds", channel_timings.get("render_seconds"))
        _best_min(bests, f"{key}_browser_seconds", channel_timings.get("browser_seconds"))
        _best_min(bests, f"{key}_total_seconds", channel_timings.get("channel_total_seconds"))


def _best_min(bests: dict, key: str, value) -> None:
    if value is None:
        return
    try:
        seconds = float(value)
    except (TypeError, ValueError):
        return
    current = bests.get(key)
    if current is None or seconds < float(current):
        bests[key] = seconds


def print_timer_line(timer: "LiveTimer") -> None:
    print(f"CURRENT: {timer.formatted()}")


def format_seconds(value) -> str:
    if value is None:
        return "--:--.---"
    try:
        seconds = float(value)
    except (TypeError, ValueError):
        return "--:--.---"
    hours = int(seconds // 3600)
    minutes = int((seconds % 3600) // 60)
    secs = int(seconds % 60)
    millis = int((seconds - int(seconds)) * 1000)
    return f"{hours:02d}:{minutes:02d}:{secs:02d}.{millis:03d}"


class LiveTimer:
    def __init__(self) -> None:
        self.started = time.perf_counter()
        self._stop = threading.Event()
        self._thread = threading.Thread(target=self._run, daemon=True)

    def start(self) -> None:
        self._thread.start()

    def stop(self) -> None:
        self._stop.set()
        self._thread.join(timeout=0.5)

    def seconds(self) -> float:
        return time.perf_counter() - self.started

    def formatted(self) -> str:
        return format_seconds(self.seconds())

    def _run(self) -> None:
        while not self._stop.is_set():
            set_console_title(f"ClipForge Heartbeat  CURRENT {self.formatted()}")
            time.sleep(0.1)


def set_console_title(title: str) -> None:
    try:
        ctypes.windll.kernel32.SetConsoleTitleW(title)
    except Exception:
        pass


if __name__ == "__main__":
    raise SystemExit(main())
