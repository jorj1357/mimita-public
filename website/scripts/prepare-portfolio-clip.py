"""Prepare a square portfolio clip from a local video you are authorized to use.

Example
    python website/scripts/prepare-portfolio-clip.py "recording.mp4" jorj1357 --start 12 --duration 20
"""

import argparse
from collections import Counter
from pathlib import Path
import re
import shutil
import subprocess
import sys


ASSETS = Path(__file__).resolve().parents[1] / "src" / "assets" / "portfolio-clips"


def detect_borders(ffmpeg, source, start, duration):
    """Crop only substantial black borders consistently seen in the sample."""
    command = [
        ffmpeg, "-hide_banner", "-ss", str(start), "-i", str(source),
        "-t", str(min(duration, 5)), "-vf", "cropdetect=24:2:0",
        "-an", "-f", "null", "-",
    ]
    result = subprocess.run(command, capture_output=True, text=True, errors="replace", check=True)
    matches = re.findall(r"crop=(\d+):(\d+):(\d+):(\d+)", result.stderr)
    if not matches:
        return None
    (width, height, x, y), count = Counter(matches).most_common(1)[0]
    if count < len(matches) * 0.8:
        return None
    width, height, x, y = map(int, (width, height, x, y))
    if x > width * 0.03 or y > height * 0.03:
        return f"crop={width}:{height}:{x}:{y}"
    return None


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path, help="Local video file")
    projects = ["jorj1357", "3cage", "roblox"]
    parser.add_argument("project", nargs="?", choices=projects)
    parser.add_argument("--start", type=float, help="Start time in seconds")
    parser.add_argument("--duration", type=float, default=20, help="Clip length in seconds")
    parser.add_argument("--output", type=Path, help="Override the portfolio asset path")
    parser.add_argument("--replace", action="store_true", help="Replace an existing output")
    args = parser.parse_args()
    if args.project is None:
        print("Choose a project")
        for index, project in enumerate(projects, 1):
            print(f"  {index}. {project}")
        choice = input("Project number: ").strip()
        if choice not in ("1", "2", "3"):
            parser.error("Choose 1, 2 or 3")
        args.project = projects[int(choice) - 1]
    if args.start is None:
        args.start = 268 if args.project == "roblox" else 0
    ffmpeg = shutil.which("ffmpeg")
    if not ffmpeg:
        parser.error("FFmpeg must be installed and available on PATH")
    if not args.source.is_file():
        parser.error("The source must be an existing local file")
    if args.start < 0 or args.duration <= 0:
        parser.error("Start must be nonnegative and duration must be positive")
    output = args.output or ASSETS / f"{args.project}.mp4"
    if output.resolve() == args.source.resolve():
        parser.error("Output must differ from the source")
    if output.exists() and not args.replace:
        parser.error("Output already exists. Use --replace to overwrite it")
    output.parent.mkdir(parents=True, exist_ok=True)
    try:
        crop = detect_borders(ffmpeg, args.source, args.start, args.duration)
        filters = ([crop] if crop else []) + ["scale=720:720", "setsar=1"]
        subprocess.run([
            ffmpeg, "-hide_banner", "-loglevel", "error", "-y" if args.replace else "-n",
            "-ss", str(args.start), "-i", str(args.source), "-t", str(args.duration),
            "-map", "0:v:0", "-map", "0:a:0?", "-vf", ",".join(filters),
            "-c:v", "libx264", "-preset", "fast", "-crf", "22", "-pix_fmt", "yuv420p",
            "-c:a", "aac", "-movflags", "+faststart", str(output),
        ], check=True)
    except subprocess.CalledProcessError as error:
        print(f"FFmpeg failed with exit code {error.returncode}", file=sys.stderr)
        return 1
    print(f"Prepared {output}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
