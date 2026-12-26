# Fast terminal video workflow

## Decision record

- Problem and evidence. The CLI encoded an intermediate trim and optional
  crop before the final render. Time entry supported colon notation only.
  The user requested quick unit time entry, drag cropping, timing, Explorer
  selection and an optional 8 MB export. Codex session 16f5b884d188.
- Options considered. A full GUI would add startup and interaction overhead.
  Keeping intermediate encodes would repeat work. A separate compressor
  implementation would duplicate the existing script.
- Choice. Use the existing render graph directly, a one-frame Tk crop picker,
  and the existing compressor as an importable function. Keep the full
  overlay workflow available with `--full`.
- Falsifiable check. Parse the supplied times to 3672 and 3812 seconds,
  round-trip a crop rectangle and decode the export, and verify timing
  records and the compression opt-out.
- Specification. `docs/specs/creator-tools/video-editor.md`,
  R-VIDEO-TERMINAL-01.

## Evidence

- Four focused terminal workflow tests passed. A generated two-second
  source was trimmed and cropped into a one-second MP4 and decoded with
  FFmpeg successfully.
- The first full suite run had one assertion failure from an outdated
  expected filter string. After correction all 9 tests passed in 11.457 seconds.
- Interactive Tk dragging and Windows Explorer selection require human
  verification. The 8 MB target remains approximate.

## Changes

- `main.py` and `core/interactive.py` select the quick workflow and report
  successful exports.
- `core/timecode.py` accepts unit times. `core/render_plan.py` persists
  the crop rectangle.
- `editing/crop_modes.py` and `editing/filtergraph.py` apply crop modes.
  New `editing/quick_crop.py` provides the drag picker.
- New `core/terminal_output.py` records elapsed times and offers compression.
  `compress-8mb-v1.py` supports importing and CPU fallback.
- `README.md` documents usage. New `tests/test_terminal_workflow.py`
  checks parsing, persistence, reporting and FFmpeg filtering.
- No game DLL build was needed for this standalone Python tool.

## Exact change excerpts

### `content/videoeditorcmd/main.py`

Before: no prior text
After lines 2-5
```text

import time

SCRIPT_STARTED = time.monotonic()
```

Before: no prior text
After lines 22-22
```text
from core.terminal_output import offer_compression, report_export
```

Before: no prior text
After lines 31-31
```text
    parser.add_argument("--full", action="store_true", help="Ask all overlay, music and branding questions")
```

Before lines 49-49
```text
            render_video(plan, dry_run=args.dry_run)
```
After lines 55-55
```text
            render_and_report(plan, dry_run=args.dry_run)
```

Before lines 55-55
```text
    paths = collect_dropped_paths()
```
After lines 61-61
```text
    paths = [args.media.resolve()] if args.media else collect_dropped_paths()
```

Before: no prior text
After lines 82-82
```text
                quick=not (args.full or args.preset or args.batch_fast),
```

Before lines 79-79
```text
            render_video(plan, dry_run=args.dry_run)
```
After lines 86-86
```text
            render_and_report(plan, dry_run=args.dry_run)
```

Before: no prior text
After lines 95-103
```text


def render_and_report(plan, dry_run: bool = False) -> None:
    started = time.monotonic()
    render_video(plan, dry_run=dry_run)
    if not dry_run:
        finished = time.monotonic()
        report_export(plan.output_path, finished - started, finished - SCRIPT_STARTED)
        offer_compression(plan.output_path)
```

### `content/videoeditorcmd/core/interactive.py`

Before: no prior text
After lines 6-6
```text
from functools import lru_cache
```

Before lines 24-24
```text
from editing.manual_crop import export_trimmed_clip, run_manual_crop
```
After lines 25-26
```text
from editing.quick_crop import pick_crop
from editing.manual_crop import get_video_dimensions
```

Before: no prior text
After lines 40-42
```text
    "4": ("16:9", 1920, 1080),
    "5": ("4:5", 1080, 1350),
    "6": ("21:9", 2520, 1080),
```

Before: no prior text
After lines 80-84
```text


@lru_cache(maxsize=1)
def _encoder_settings() -> dict[str, str | int]:
    return detect_encoder()
```

Before lines 188-189
```text
        "Output ratio?\n1 = 9:16\n2 = 4:3\n3 = 1:1\nPress Enter = 1\n> ",
        {"1", "2", "3"},
```
After lines 198-200
```text
        "Output ratio?\n1 = 9:16\n2 = 4:3\n3 = 1:1\n4 = 16:9\n5 = 4:5\n6 = 21:9\n"
        "7 = source dimensions\n8 = custom dimensions\nPress Enter = 1\n> ",
        set("12345678"),
```

Before: no prior text
After lines 203-213
```text
    if choice == "7":
        return "source", 0, 0
    if choice == "8":
        while True:
            try:
                width, height = map(int, _input("Width height in pixels\n> ").split())
                if min(width, height) < 2 or width % 2 or height % 2:
                    raise ValueError
                return "custom", width, height
            except ValueError:
                warn("Enter two positive even dimensions, e.g. 1920 1080.")
```

Before lines 197-198
```text
        "Crop/stretch mode?\n1 = center crop / cut\n2 = stretch to fit\nPress Enter = 1\n> ",
        {"1", "2"},
```
After lines 219-222
```text
        "Crop mode?\n1 = center crop\n2 = stretch\n3 = fit with black bars\n"
        "4 = left crop\n5 = right crop\n6 = top crop\n7 = bottom crop\n"
        "8 = drag crop rectangle\nPress Enter = 1\n> ",
        set("12345678"),
```

Before lines 201-201
```text
    return "center_crop" if choice == "1" else "stretch"
```
After lines 225-225
```text
    return dict(zip("12345678", ("center_crop", "stretch", "fit", "left", "right", "top", "bottom", "manual")))[choice]
```

Before lines 207-207
```text
        raw = _input("What section should be clipped?\nExample: 00:03:30 to 00:03:45\n> ")
```
After lines 231-231
```text
        raw = _input("Clip start (e.g. 1h 1m 12s), or start to end. Enter = 0\n> ")
```

Before lines 209-209
```text
            start, end = parse_range(raw)
```
After lines 233-240
```text
            if " to " in raw.lower():
                start, end = parse_range(raw)
            else:
                start = parse_timecode(raw) if raw else 0.0
                end_raw = _input("Clip end (e.g. 1h 3m 32s), Enter = video end\n> ")
                end = parse_timecode(end_raw) if end_raw else source_duration
            if end <= start:
                raise ValueError("End must be after start.")
```

Before: no prior text
After lines 545-545
```text
    quick: bool = False,
```

Before lines 522-529
```text
    working_path = export_trimmed_clip(input_path, start, end)
    debug(f"Working clip: {working_path}", "plan")

    cropped = run_manual_crop(working_path)
    if cropped:
        debug(f"Using precropped working clip: {cropped}", "crop")
        working_path = cropped

```
After: removed

Before lines 537-537
```text
        preset = resolve_preset(preset_name, ask_if_missing=preset_name is None)
```
After lines 561-561
```text
        preset = resolve_preset(preset_name, ask_if_missing=preset_name is None and not quick)
```

Before lines 541-541
```text
    if batch_defaults:
```
After lines 565-575
```text
    crop_rect = None
    if ratio_name == "source":
        width, height = get_video_dimensions(input_path)
        width, height = width // 2 * 2, height // 2 * 2
    if crop_mode == "manual":
        crop_rect = pick_crop(input_path, start)
        crop_mode = "fit" if crop_rect else "center_crop"

    if quick:
        text_overlay = TextOverlaySettings()
    elif batch_defaults:
```

Before lines 547-547
```text
    if batch_defaults or preset_name:
```
After lines 581-581
```text
    if quick or batch_defaults or preset_name:
```

Before lines 552-552
```text
    music = _ask_custom_music(clip_duration)
```
After lines 586-586
```text
    music = None if quick else _ask_custom_music(clip_duration)
```

Before lines 554-554
```text
    branding = batch_defaults.branding if batch_defaults else (_ask_branding() if not preset_name else BrandingSettings())
```
After lines 588-588
```text
    branding = batch_defaults.branding if batch_defaults else (_ask_branding() if not preset_name and not quick else BrandingSettings())
```

Before lines 556-556
```text
    encoder_settings = detect_encoder()
```
After lines 590-590
```text
    encoder_settings = dict(_encoder_settings())
```

Before lines 563-563
```text
        input_path=working_path,
```
After lines 597-597
```text
        input_path=input_path,
```

Before lines 565-566
```text
        source_start=0.0,
        source_end=clip_duration,
```
After lines 599-600
```text
        source_start=start,
        source_end=end,
```

Before: no prior text
After lines 612-612
```text
        crop_rect=crop_rect,
```

### `content/videoeditorcmd/core/timecode.py`

Before: no prior text
After lines 2-4
```text

import math
import re
```

Before: no prior text
After lines 11-18
```text
    if re.search(r"[hms]", text, re.IGNORECASE):
        match = re.fullmatch(r"\s*(?:(\d+(?:\.\d+)?)\s*h\s*)?(?:(\d+(?:\.\d+)?)\s*m\s*)?(?:(\d+(?:\.\d+)?)\s*s\s*)?", text, re.IGNORECASE)
        if not match or not any(match.groups()):
            raise ValueError(f"invalid timecode: {value}")
        seconds = sum(float(n or 0) * unit for n, unit in zip(match.groups(), (3600, 60, 1)))
        if not math.isfinite(seconds):
            raise ValueError("timecode must be finite")
        return seconds
```

Before lines 20-20
```text
    if seconds < 0:
```
After lines 31-31
```text
    if not math.isfinite(seconds) or seconds < 0:
```

### `content/videoeditorcmd/core/render_plan.py`

Before: no prior text
After lines 59-59
```text
    crop_rect: list[int] | None = None  # x, y, width, height in source pixels
```

Before: no prior text
After lines 130-130
```text
        crop_rect=data.get("crop_rect"),
```

### `content/videoeditorcmd/editing/crop_modes.py`

Before lines 4-4
```text
def base_video_filter(width: int, height: int, crop_mode: str) -> str:
```
After lines 4-10
```text
def base_video_filter(width: int, height: int, crop_mode: str, crop_rect: list[int] | None = None) -> str:
    prefix = ""
    if crop_rect:
        x, y, w, h = map(int, crop_rect)
        if min(x, y) < 0 or min(w, h) < 2:
            raise ValueError("Invalid crop rectangle")
        prefix = f"crop={w}:{h}:{x}:{y},"
```

Before lines 6-7
```text
        return f"scale={width}:{height},setsar=1"
    return (
```
After lines 12-18
```text
        return prefix + f"scale={width}:{height},setsar=1"
    if crop_mode in ("fit", "original"):
        return prefix + (f"scale={width}:{height}:force_original_aspect_ratio=decrease:"
                         f"force_divisible_by=2,pad={width}:{height}:(ow-iw)/2:(oh-ih)/2,setsar=1")
    x = {"left": "0", "right": "iw-ow"}.get(crop_mode, "(iw-ow)/2")
    y = {"top": "0", "bottom": "ih-oh"}.get(crop_mode, "(ih-oh)/2")
    return prefix + (
```

Before lines 9-9
```text
        f"crop={width}:{height},setsar=1"
```
After lines 20-20
```text
        f"crop={width}:{height}:{x}:{y},setsar=1"
```

### `content/videoeditorcmd/editing/filtergraph.py`

Before lines 49-49
```text
        f"[0:v]{base_video_filter(plan.output_width, plan.output_height, plan.crop_mode)}[{video_label}]"
```
After lines 49-49
```text
        f"[0:v]{base_video_filter(plan.output_width, plan.output_height, plan.crop_mode, plan.crop_rect)}[{video_label}]"
```

### `content/videoeditorcmd/compress-8mb-v1.py`

Before lines 21-21
```text
    input_path = Path(input_path.strip().strip('"'))
```
After lines 21-21
```text
    input_path = Path(str(input_path).strip().strip('"'))
```

Before lines 24-25
```text
        input("Press Enter to exit...")
        return
```
After lines 24-24
```text
        raise FileNotFoundError(input_path)
```

Before lines 29-33
```text
    target_kbits = TARGET_MB * 8192
    video_kbps = int((target_kbits / duration) - AUDIO_KBPS)

    if video_kbps < 100:
        video_kbps = 100
```
After lines 28-35
```text
    if duration <= 0:
        raise ValueError("Video duration must be positive")
    # Leave room for the container and bitrate variation.
    target_kbits = TARGET_MB * 8192 * 0.97
    audio_kbps = min(AUDIO_KBPS, max(16, int(target_kbits / duration * 0.2)))
    video_kbps = int(target_kbits / duration - audio_kbps)
    if video_kbps < 1:
        raise ValueError("Video is too long for the requested size")
```

Before: no prior text
After lines 38-41
```text
    index = 2
    while output_path.exists():
        output_path = input_path.with_name(f"{input_path.stem}_8mb_{index}.mp4")
        index += 1
```

Before lines 53-53
```text
        "-b:a", f"{AUDIO_KBPS}k",
```
After lines 59-59
```text
        "-b:a", f"{audio_kbps}k",
```

Before lines 59-59
```text
    run(cmd)
```
After lines 65-74
```text
    try:
        run(cmd)
    except subprocess.CalledProcessError:
        # CUDA/NVENC may be unavailable even when listed by ffmpeg.
        cmd = ["ffmpeg", "-y", "-i", str(input_path), "-c:v", "libx264",
               "-preset", "veryfast", "-b:v", f"{video_kbps}k",
               "-maxrate", f"{video_kbps}k", "-bufsize", f"{video_kbps * 2}k",
               "-c:a", "aac", "-b:a", f"{audio_kbps}k", "-movflags", "+faststart",
               str(output_path)]
        run(cmd)
```

Before lines 62-62
```text

```
After: removed

Before: no prior text
After lines 82-87
```text
    return output_path

if __name__ == "__main__":
    print("Drop video file here, then press Enter:")
    video = input("> ")
    compress_video(video)
```

Before lines 69-72
```text

print("Drop video file here, then press Enter:")
video = input("> ")
compress_video(video)
```
After: removed

### `content/videoeditorcmd/core/terminal_output.py`

Before: no prior text
After lines 1-60
```text
"""Successful export reporting and optional compression."""
import importlib.util
import json
import os
from datetime import datetime, timezone
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
TIMING_LOG = ROOT / "render-times.jsonl"


def reveal_file(path: Path) -> None:
    if os.name != "nt":
        return
    try:
        subprocess.Popen(f'explorer.exe /n,/select,"{path.resolve()}"', close_fds=True)
    except OSError as exc:
        print(f"Could not select output in Explorer: {exc}")


def report_export(path: Path, render_seconds: float, total_seconds: float) -> None:
    path = path.resolve()
    print(f"Rendered {path}, render time {render_seconds:.2f} seconds, "
          f"total time from opening script to rendered video {total_seconds:.2f} seconds")
    entry = {"utc": datetime.now(timezone.utc).isoformat(), "path": str(path),
             "render_seconds": round(render_seconds, 3), "total_seconds": round(total_seconds, 3)}
    try:
        with TIMING_LOG.open("a", encoding="utf-8") as log:
            log.write(json.dumps(entry) + "\n")
    except OSError as exc:
        print(f"Could not save timing: {exc}")
    reveal_file(path)


def offer_compression(path: Path) -> None:
    if not sys.stdin.isatty():
        return
    while True:
        try:
            answer = input("Want to compress to 8MB? 1 = yes, 2 = no, Enter = yes\n> ").strip()
        except EOFError:
            return
        if answer == "2":
            return
        if answer in ("", "1"):
            break
        print("Enter 1 or 2.")
    try:
        spec = importlib.util.spec_from_file_location("clipforge_compressor", ROOT / "compress-8mb-v1.py")
        if spec is None or spec.loader is None:
            raise ImportError("Cannot load compressor")
        module = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(module)
        output = module.compress_video(path)
        if output:
            reveal_file(output)
    except (OSError, ValueError, subprocess.SubprocessError, ImportError) as exc:
        print(f"Compression failed. Original export is preserved: {exc}")
```

### `content/videoeditorcmd/editing/quick_crop.py`

Before: no prior text
After lines 1-70
```text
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
```

### `content/videoeditorcmd/tests/test_terminal_workflow.py`

Before: no prior text
After lines 1-55
```text
import json
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest
from unittest.mock import patch

from core.timecode import parse_timecode, parse_range
from core.render_plan import RenderPlan, render_plan_from_dict, render_plan_to_dict
from core import terminal_output
from editing.crop_modes import base_video_filter


class TerminalWorkflowTests(unittest.TestCase):
    def test_times(self):
        self.assertEqual(parse_timecode("1h 1m 12s"), 3672)
        self.assertEqual(parse_timecode("1h 3m 32s"), 3812)
        self.assertEqual(parse_range("1h 1m 12s to 1h 3m 32s"), (3672, 3812))
        for value in ("nan", "inf", "-1", "1m garbage"):
            with self.assertRaises(ValueError):
                parse_timecode(value)

    def test_crop_round_trip(self):
        plan = RenderPlan(Path("in.mp4"), Path("out.mp4"), 0, 1, 1, 320, 240,
                          "fit", crop_rect=[10, 20, 100, 80])
        restored = render_plan_from_dict(render_plan_to_dict(plan))
        self.assertEqual(restored.crop_rect, plan.crop_rect)
        graph = base_video_filter(320, 240, "fit", restored.crop_rect)
        self.assertTrue(graph.startswith("crop=100:80:10:20,"))
        self.assertIn("pad=320:240", graph)
        self.assertIn("crop=320:240:(iw-ow)/2:(ih-oh)/2,setsar", base_video_filter(320, 240, "center_crop"))

    def test_reporting_and_prompt(self):
        with tempfile.TemporaryDirectory() as tmp:
            log = Path(tmp) / "times.jsonl"
            with patch.object(terminal_output, "TIMING_LOG", log), patch.object(terminal_output, "reveal_file") as reveal:
                terminal_output.report_export(Path(tmp) / "out.mp4", 1.25, 4.5)
                reveal.assert_called_once()
            entry = json.loads(log.read_text())
            self.assertEqual((entry["render_seconds"], entry["total_seconds"]), (1.25, 4.5))
        with patch.object(terminal_output.sys.stdin, "isatty", return_value=True), \
             patch("builtins.input", return_value="2"):
            terminal_output.offer_compression(Path("out.mp4"))

    @unittest.skipUnless(shutil.which("ffmpeg"), "ffmpeg required")
    def test_filter_decodes(self):
        graph = base_video_filter(320, 240, "fit", [10, 20, 100, 80])
        subprocess.run(["ffmpeg", "-v", "error", "-f", "lavfi", "-i",
                        "testsrc2=size=320x240:rate=1", "-vf", graph,
                        "-frames:v", "1", "-f", "null", "-"], check=True)


if __name__ == "__main__":
    unittest.main()
```

### `content/videoeditorcmd/README.md`

Before: no prior text
After lines 38-60
```text

## Quick clips

The default workflow asks for the start and end on separate lines. Enter
`1h 1m 12s`, press Enter, then enter `1h 3m 32s`. A single
`1h 1m 12s to 1h 3m 32s` range also works. Seconds and colon timecodes
are supported. Blank start and end use the beginning and end of the video.

Choose an output size and crop mode. Center, edge-aligned, fit with bars,
stretch and custom dimensions are available. Choose drag crop to open a small
Tk window with one frame. Drag a rectangle and press Enter to apply, or
Escape to cancel. The selected rectangle is fitted to the output without
discarding its edges. The source remains unchanged.

Successful exports print render and total elapsed seconds and append a record
to `render-times.jsonl` beside `main.py`. Windows Explorer opens with the
export selected. Press Enter or 1 to run `compress-8mb-v1.py`, or 2 to skip.
Compression keeps the original export. The 8 MB target is approximate.

Use `python main.py --full` for the overlay, music and branding prompts.
Use `python main.py "C:\\path\\video.mp4"` to supply the source directly.
Tk is only needed for the drag picker. The quick workflow renders directly
from the source in one pass.
```

### `docs/specs/creator-tools/video-editor.md`

Before: no prior text
After lines 2-30
```text

## R-VIDEO-TERMINAL-01 — Fast terminal clipping

The external CLI accepts seconds, colon timecodes and unit times such as
`1h 1m 12s`. Ask for start and end separately, or accept a range in one
entry. Render directly from the source in one export pass. Offer center fill,
fit with padding, stretch, original aspect and a manual rectangle. The optional
manual picker shows one decoded frame in a lightweight window. Drag to select
a rectangle and confirm it; closing cancels the selection. Persist the crop in
the render plan so preview and export use the same filter.

After a successful export print the path, render seconds and elapsed seconds
since script entry. Append both durations and the output path to a JSON lines
log in the tool directory. Select the output in a new Explorer window on
Windows. Offer compression using the existing 8 MB compressor, with Enter or
1 accepting and 2 declining. Preserve the original export.

Good evidence is a parsed unit range, a persisted crop that matches decoded
output, and a successful export with one timing record and a selectable file.
Failures and dry runs must not reveal or compress an incomplete output.
The existing render plan, filter graph and compressor own these operations.

### Decision log — 2026-12-26, terminal workflow

User request in Codex session 16f5b884d188. Keep terminal interaction and use
a small optional Tk rectangle picker. A full editor window adds startup and
interaction cost. Rendering intermediate trims adds another encode. Apply the
crop in the existing export graph and reuse the compressor. Verify time parsing,
crop dimensions, output timing and compression defaults with focused tests.
```

### Changelog

Before: no prior text. Line 1 adds

```text
# Fast terminal video workflow
```
