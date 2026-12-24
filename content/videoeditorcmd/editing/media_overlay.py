from __future__ import annotations


PLACEMENTS = {
    "top left": ("20", "20"),
    "top middle": ("(W-w)/2", "20"),
    "top right": ("W-w-20", "20"),
    "middle left": ("20", "(H-h)/2"),
    "middle middle": ("(W-w)/2", "(H-h)/2"),
    "middle right": ("W-w-20", "(H-h)/2"),
    "bottom left": ("20", "H-h-20"),
    "bottom middle": ("(W-w)/2", "H-h-20"),
    "bottom right": ("W-w-20", "H-h-20"),
}


def placement_expr(placement: str) -> tuple[str, str]:
    return PLACEMENTS.get(placement, PLACEMENTS["middle middle"])
