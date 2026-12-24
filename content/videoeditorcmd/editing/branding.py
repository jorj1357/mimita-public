from config.app_config import DEFAULT_WATERMARK_WIDTH_RATIO


def watermark_scale_filter(output_width: int) -> str:
    width = max(120, int(output_width * DEFAULT_WATERMARK_WIDTH_RATIO))
    return f"scale={width}:-1"


def bottom_center_expr() -> tuple[str, str]:
    return "(main_w-overlay_w)/2", "main_h-overlay_h-86"