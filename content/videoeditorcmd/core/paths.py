from __future__ import annotations

from datetime import datetime
from pathlib import Path

from config.app_config import OUTPUT_DIR, TEMP_DIR
from core.debug import debug


def ensure_work_dirs() -> None:
    OUTPUT_DIR.mkdir(parents=True, exist_ok=True)
    TEMP_DIR.mkdir(parents=True, exist_ok=True)
    debug(f"Output folder ready: {OUTPUT_DIR}", "paths")
    debug(f"Temp folder ready: {TEMP_DIR}", "paths")


def build_output_path(input_path: Path) -> Path:
    timestamp = datetime.now().strftime("%Y%m%d_%H%M%S")
    safe_stem = "".join(ch for ch in input_path.stem if ch not in '<>:"/\\|?*').strip()
    if not safe_stem:
        safe_stem = "clip"
    return OUTPUT_DIR / f"{safe_stem}_short_{timestamp}.mp4"


def build_automation_output_path(input_path: Path, suffix: str) -> Path:
    timestamp = datetime.now().strftime("%Y%m%d_%H%M%S")
    safe_stem = "".join(ch for ch in input_path.stem if ch not in '<>:"/\\|?*').strip()
    if not safe_stem:
        safe_stem = "clip"
    return OUTPUT_DIR / f"{safe_stem}_{suffix}_{timestamp}.mp4"


def normalize_dropped_path(raw: str) -> Path:
    return Path(raw.strip().strip('"').strip("'")).expanduser()


def _safe_stem(input_path: Path) -> str:
    stem = "".join(ch for ch in input_path.stem if ch not in '<>:"/\\|?*').strip()
    return stem if stem else "clip"


def _ts(seconds: float) -> str:
    h = int(seconds // 3600)
    m = int((seconds % 3600) // 60)
    s = int(seconds % 60)
    return f"{h:02d}_{m:02d}_{s:02d}"


def build_trim_path(input_path: Path, start: float, end: float) -> Path:
    return TEMP_DIR / f"{_safe_stem(input_path)}_trim_{_ts(start)}_{_ts(end)}.mp4"


def build_precrop_path(input_path: Path) -> Path:
    return TEMP_DIR / f"{_safe_stem(input_path)}_precrop.mp4"
