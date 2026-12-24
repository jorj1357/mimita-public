from __future__ import annotations

from pathlib import Path


VIDEO_EXTENSIONS = {".mp4", ".mkv", ".mov", ".avi", ".webm"}
IMAGE_EXTENSIONS = {".png", ".jpg", ".jpeg", ".webp", ".bmp"}
VISUAL_OVERLAY_EXTENSIONS = IMAGE_EXTENSIONS | {".mp4", ".mov", ".mkv", ".webm", ".gif"}
AUDIO_EXTENSIONS = {".mp3", ".wav", ".m4a", ".aac", ".ogg", ".flac"}
BRANDING_EXTENSIONS = {".mp4", ".mov", ".mkv", ".webm", ".gif", ".png", ".jpg", ".jpeg", ".webp"}


def extension(path: Path) -> str:
    return path.suffix.lower()


def is_video(path: Path) -> bool:
    return extension(path) in VIDEO_EXTENSIONS


def is_image(path: Path) -> bool:
    return extension(path) in IMAGE_EXTENSIONS


def is_visual_overlay(path: Path) -> bool:
    return extension(path) in VISUAL_OVERLAY_EXTENSIONS


def is_audio(path: Path) -> bool:
    return extension(path) in AUDIO_EXTENSIONS


def is_branding(path: Path) -> bool:
    return extension(path) in BRANDING_EXTENSIONS
