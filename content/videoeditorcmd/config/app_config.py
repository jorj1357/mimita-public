from __future__ import annotations

import os
from pathlib import Path


PROJECT_ROOT = Path(__file__).resolve().parents[1]
OUTPUT_DIR = PROJECT_ROOT / "output"
TEMP_DIR = PROJECT_ROOT / "temp"
DEFAULT_INTRO_OUTRO_PATH = PROJECT_ROOT.parents[1] / "assets" / "video" / "mimitaoutrov1.webm"

# Primary font for text overlays (supports Chinese/Japanese glyphs).
# Can be overridden with CONTENT_SCRIPT_FONT environment variable.
FONT_PATH: str | None = (
    os.environ.get("CONTENT_SCRIPT_FONT")
    or r"C:\important\mingliu-font\mingliu.ttf"
)

WINDOWS_FONT_FALLBACKS = [
    r"C:\Windows\Fonts\arialbd.ttf",
    r"C:\Windows\Fonts\impact.ttf",
    r"C:\Windows\Fonts\arial.ttf",
]

TEXT_BORDER_WIDTH: int = 0
TEXT_BORDER_COLOR: str = "black"

# Font size multiplier (1.0 = default auto size).
# 1.2 = 20% bigger
# 0.8 = 20% smaller
# TEXT_FONT_SCALE: float = 1.0
TEXT_FONT_SCALE: float = 1.3

DEFAULT_IMAGE_OVERLAY_SECONDS = 3.0
# DEFAULT_WATERMARK_WIDTH_RATIO = 0.22
DEFAULT_WATERMARK_WIDTH_RATIO = 0.9
DEFAULT_MEDIA_OVERLAY_WIDTH_RATIO = 0.35

NVENC_ENCODER = "h264_nvenc"
CPU_ENCODER = "libx264"
