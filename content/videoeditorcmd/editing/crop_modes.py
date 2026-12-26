from __future__ import annotations


def base_video_filter(width: int, height: int, crop_mode: str, crop_rect: list[int] | None = None) -> str:
    prefix = ""
    if crop_rect:
        x, y, w, h = map(int, crop_rect)
        if min(x, y) < 0 or min(w, h) < 2:
            raise ValueError("Invalid crop rectangle")
        prefix = f"crop={w}:{h}:{x}:{y},"
    if crop_mode == "stretch":
        return prefix + f"scale={width}:{height},setsar=1"
    if crop_mode in ("fit", "original"):
        return prefix + (f"scale={width}:{height}:force_original_aspect_ratio=decrease:"
                         f"force_divisible_by=2,pad={width}:{height}:(ow-iw)/2:(oh-ih)/2,setsar=1")
    x = {"left": "0", "right": "iw-ow"}.get(crop_mode, "(iw-ow)/2")
    y = {"top": "0", "bottom": "ih-oh"}.get(crop_mode, "(ih-oh)/2")
    return prefix + (
        f"scale={width}:{height}:force_original_aspect_ratio=increase,"
        f"crop={width}:{height}:{x}:{y},setsar=1"
    )
