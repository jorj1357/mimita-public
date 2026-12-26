from __future__ import annotations

import time

SCRIPT_STARTED = time.monotonic()

import argparse
import json
from pathlib import Path

from automation.auto_cut import example_keep_ranges, print_keep_ranges
from automation.boring_parts import print_boring_parts, suggest_boring_parts
from automation.silence_detection import detect_silence, print_silence_ranges
from automation.stitcher import stitch_ranges
from automation.transcript import get_transcript, print_transcript
from core.debug import debug, error
from core.ffmpeg import ensure_ffmpeg_available
from core.ffprobe import ensure_ffprobe_available
from core.ffprobe import get_duration
from core.interactive import build_batch_defaults, build_render_plan, choose_pipeline_mode, collect_dropped_paths
from core.render_plan import load_render_plan, render_plan_to_dict
from core.terminal_output import offer_compression, report_export
from editing.renderer import render_video


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description="ClipForge CMD video automation tool")
    parser.add_argument("--dry-run", action="store_true", help="Print the RenderPlan and ffmpeg command without rendering")
    parser.add_argument("--preset", help="Use a named overlay preset and skip optional manual overlay questions")
    parser.add_argument("--batch-fast", action="store_true", help="Ask shared defaults once and apply them to every dropped video")
    parser.add_argument("--full", action="store_true", help="Ask all overlay, music and branding questions")
    parser.add_argument("--plan", type=Path, help="Rerender from a previously saved render plan JSON")
    parser.add_argument("--marker-editor", action="store_true", help="Open the interactive marker clip editor")
    parser.add_argument("media", nargs="?", type=Path, help="Video or saved plan for the marker editor")
    return parser.parse_args()


def main() -> int:
    args = parse_args()
    debug("Starting ClipForge CMD")
    if not ensure_ffmpeg_available() or not ensure_ffprobe_available():
        error("ffmpeg and ffprobe must be installed and available on PATH.")
        return 1

    if args.marker_editor:
        from editing.marker_ui import open_marker_editor
        open_marker_editor(args.media or args.plan)
        return 0

    if args.plan:
        try:
            plan = load_render_plan(args.plan)
            if args.dry_run:
                debug(json.dumps(render_plan_to_dict(plan), indent=2), "plan")
            render_and_report(plan, dry_run=args.dry_run)
            return 0
        except Exception as exc:
            error(f"Failed to rerender plan {args.plan}: {exc}")
            return 1

    paths = [args.media.resolve()] if args.media else collect_dropped_paths()
    if not paths:
        error("No valid videos were provided.")
        return 1

    mode = choose_pipeline_mode()
    if mode != "1":
        return run_automation_mode(mode, paths, dry_run=args.dry_run)

    batch_defaults = build_batch_defaults(args.preset) if args.batch_fast else None

    for index, path in enumerate(paths, start=1):
        debug(f"Processing video {index} of {len(paths)}:", "info")
        debug(str(path), "info")
        try:
            plan = build_render_plan(
                path,
                index,
                len(paths),
                preset_name=args.preset,
                batch_defaults=batch_defaults,
                quick=not (args.full or args.preset or args.batch_fast),
            )
            if args.dry_run:
                debug(json.dumps(render_plan_to_dict(plan), indent=2), "plan")
            render_and_report(plan, dry_run=args.dry_run)
        except KeyboardInterrupt:
            error("Cancelled by user.")
            return 130
        except Exception as exc:
            error(f"Failed to process {path}: {exc}")

    debug("All queued videos have been processed.", "done")
    return 0


def render_and_report(plan, dry_run: bool = False) -> None:
    started = time.monotonic()
    render_video(plan, dry_run=dry_run)
    if not dry_run:
        finished = time.monotonic()
        report_export(plan.output_path, finished - started, finished - SCRIPT_STARTED)
        offer_compression(plan.output_path)


def run_automation_mode(mode: str, paths: list[Path], dry_run: bool = False) -> int:
    for index, path in enumerate(paths, start=1):
        debug(f"Automation video {index} of {len(paths)}: {path}", "automation")
        try:
            if mode == "2":
                ranges = detect_silence(path)
                print_silence_ranges(ranges)
            elif mode == "3":
                transcript = get_transcript(path)
                print_transcript(transcript)
            elif mode == "4":
                ranges = suggest_boring_parts(path)
                print_boring_parts(ranges)
            elif mode == "5":
                duration = get_duration(path)
                keep_ranges = example_keep_ranges(duration)
                print_keep_ranges(keep_ranges)
                stitch_ranges(path, keep_ranges, dry_run=dry_run)
            else:
                error(f"Unknown automation mode: {mode}")
                return 1
        except KeyboardInterrupt:
            error("Cancelled by user.")
            return 130
        except Exception as exc:
            error(f"Automation failed for {path}: {exc}")
    debug("Automation mode finished.", "done")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
