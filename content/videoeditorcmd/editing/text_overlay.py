from __future__ import annotations

import math
import textwrap
from pathlib import Path

from config.app_config import FONT_PATH, WINDOWS_FONT_FALLBACKS, TEXT_FONT_SCALE

def resolve_font_path() -> str | None:
    candidates = []
    if FONT_PATH:
        candidates.append(FONT_PATH)
    candidates.extend(WINDOWS_FONT_FALLBACKS)
    for candidate in candidates:
        if Path(candidate).exists():
            return candidate
    return None


def safe_ffmpeg_text(value: str) -> str:
    normalized = value.replace("\r\n", "\n").replace("\r", "\n")
    return (
        normalized.replace("\\", "\\\\")
        .replace("\n", "\\n")
        .replace(":", "\\:")
        .replace("'", "\\'")
        .replace("%", "\\%")
        .replace(",", "\\,")
        .replace("[", "\\[")
        .replace("]", "\\]")
    )


def escape_drawtext(value: str) -> str:
    return safe_ffmpeg_text(value)


def wrap_text(text: str, width: int) -> str:
    max_chars = max(8, int(width / 38))
    return "\n".join(textwrap.wrap(text, width=max_chars, break_long_words=False)) or text

def font_size_for(text: str, width: int, height: int) -> int:
    length = max(1, len(text))
    lines = max(1, len(wrap_text(text, width).splitlines()))

    safe_width = width * 0.84
    safe_height = height * 0.34

    size_by_width = (
        safe_width
        / min(max(length / lines, 1), 28)
        * 1.65
        * TEXT_FONT_SCALE
    )

    size_by_height = (
        safe_height
        / (lines * 1.25)
        * TEXT_FONT_SCALE
    )

    return max(26, min(104, int(min(size_by_width, size_by_height))))

def drawtext_filter(
    text: str,
    width: int,
    height: int,
    color: str,
    timing_mode: str,
    clip_duration: float,
    borderw: int = 0,
    bordercolor: str = "black",
) -> str:
    wrapped = safe_ffmpeg_text(wrap_text(text, width))
    font_size = font_size_for(text, width, height)
    font_path = resolve_font_path()
    font_part = f"fontfile='{safe_ffmpeg_text(font_path)}':" if font_path else ""
    margin_x = max(36, int(width * 0.06))
    margin_y = max(48, int(height * 0.06))
    center_x = f"max({margin_x}\\,min((w-text_w)/2\\,w-text_w-{margin_x}))"
    center_y = f"max({margin_y}\\,min((h-text_h)/2\\,h-text_h-{margin_y}))"

    common = (
    f"drawtext={font_part}text='{wrapped}':fontcolor={color}:"
    f"fontsize={font_size}:line_spacing={max(6, int(font_size * 0.18))}"
    )

    if borderw > 0:
        common += f":borderw={borderw}:bordercolor={bordercolor}"

    if timing_mode == "read_fade":
        read_time = max(1.0, min(clip_duration, len(text) * 0.03))
        fade_start = max(0.0, read_time - 0.4)
        alpha = f"if(lt(t\\,{fade_start:.3f})\\,1\\,if(lt(t\\,{read_time:.3f})\\,({read_time:.3f}-t)/0.4\\,0))"
        return f"{common}:x={center_x}:y={center_y}:alpha='{alpha}'"

    if timing_mode == "slide":
        slide_duration = max(3.0, min(clip_duration, len(text) * 0.08))
        return (
            f"{common}:x=w-(t/{slide_duration:.3f})*(w+text_w):"
            f"y={center_y}"
        )

    return f"{common}:x={center_x}:y={center_y}"
