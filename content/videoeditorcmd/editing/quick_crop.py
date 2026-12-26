"""One-frame, drag-to-select crop picker. Tk is imported only when requested."""
from pathlib import Path
import subprocess

from editing.manual_crop import get_video_dimensions


def pick_crop(path: Path, start: float) -> list[int] | None:
    import tkinter as tk

    width, height = get_video_dimensions(path)
    scale = min(1.0, 900 / width, 600 / height)
    dw, dh = max(2, int(width * scale)), max(2, int(height * scale))
    frame = subprocess.check_output([
        "ffmpeg", "-v", "error", "-ss", str(start), "-i", str(path),
        "-frames:v", "1", "-vf", f"scale={dw}:{dh}", "-f", "image2pipe",
        "-vcodec", "ppm", "-"
    ])
    root = tk.Tk()
    root.title("Drag crop rectangle")
    image = tk.PhotoImage(data=frame, format="PPM")
    canvas = tk.Canvas(root, width=dw, height=dh, highlightthickness=0)
    canvas.pack()
    canvas.create_image(0, 0, anchor="nw", image=image)
    rectangle = canvas.create_rectangle(0, 0, dw - 1, dh - 1, outline="#55ff88", width=2)
    anchor = None
    selection = None
    result = None
    status = tk.StringVar(value="Drag a rectangle, then press Enter to use it. Esc cancels.")
    tk.Label(root, textvariable=status).pack()

    def point(event):
        return max(0, min(dw, event.x)), max(0, min(dh, event.y))

    def down(event):
        nonlocal anchor, selection
        anchor = point(event)
        selection = None

    def move(event):
        nonlocal selection
        if anchor is None:
            return
        x, y = point(event)
        x0, x1 = sorted((anchor[0], x))
        y0, y1 = sorted((anchor[1], y))
        canvas.coords(rectangle, x0, y0, x1, y1)
        sx = int(x0 * width / dw) // 2 * 2
        sy = int(y0 * height / dh) // 2 * 2
        ex = int(x1 * width / dw) // 2 * 2
        ey = int(y1 * height / dh) // 2 * 2
        selection = [sx, sy, ex - sx, ey - sy] if ex - sx >= 2 and ey - sy >= 2 else None
        if selection:
            status.set(f"Crop {selection[2]}x{selection[3]} at {sx}, {sy}  |  Enter to apply")

    def accept(event=None):
        nonlocal result
        if selection:
            result = selection
            root.destroy()

    canvas.bind("<ButtonPress-1>", down)
    canvas.bind("<B1-Motion>", move)
    canvas.bind("<ButtonRelease-1>", move)
    root.bind("<Return>", accept)
    root.bind("<Escape>", lambda event: root.destroy())
    tk.Button(root, text="Apply crop", command=accept).pack(side="left")
    tk.Button(root, text="Cancel", command=root.destroy).pack(side="right")
    root.mainloop()
    return result
