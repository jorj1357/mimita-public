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
