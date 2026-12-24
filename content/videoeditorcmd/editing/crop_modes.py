from __future__ import annotations


def base_video_filter(width: int, height: int, crop_mode: str) -> str:
    if crop_mode == "stretch":
        return f"scale={width}:{height},setsar=1"
    return (
        f"scale={width}:{height}:force_original_aspect_ratio=increase,"
        f"crop={width}:{height},setsar=1"
    )
