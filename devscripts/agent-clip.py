#!/usr/bin/env python3
"""Assemble framebuffer proof frames into a short MP4 clip (no desktop capture).

Frames are existing screenshots in one run for a named operator step. The clip
manifest records source PNGs, ticks, hashes and the output encoding identity.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import shutil
import subprocess
import tempfile
from datetime import datetime, timezone
from pathlib import Path


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--run-id", required=True)
    parser.add_argument("--step", required=True, help="operator step id, for example move_forward")
    parser.add_argument("--client", help="limit frames to one client instance id, for example client-01")
    parser.add_argument("--fps", type=float, default=4.0)
    parser.add_argument("--out", help="output mp4 (default <run>/evidence/clips/<step>.mp4)")
    args = parser.parse_args()
    logs = Path(__file__).resolve().parents[1] / "logs"
    matches = [p for p in sorted(logs.glob(f"*/{args.run_id}")) if (p / "run.json").is_file()]
    if not matches:
        raise SystemExit(f"run not found: {args.run_id}")
    run_dir = matches[-1].resolve()
    pattern = f"{args.client or '*'}/screenshots/{args.step}-frame_*.png"
    frames = sorted(run_dir.glob(pattern))
    if not frames:
        raise SystemExit(f"no recording frames for step {args.step}")
    ffmpeg = shutil.which("ffmpeg")
    if not ffmpeg:
        raise SystemExit("ffmpeg not found")
    out = Path(args.out).resolve() if args.out else run_dir / "evidence" / "clips" / f"{args.step}.mp4"
    out.parent.mkdir(parents=True, exist_ok=True)
    frame_duration = 1.0 / max(1.0, min(10.0, args.fps))
    with tempfile.TemporaryDirectory(prefix="mimita-clip-") as tmp:
        listing = Path(tmp) / "frames.txt"
        lines = []
        for path in frames:
            sidecar = path.with_suffix(".json")
            tick = 0
            if sidecar.is_file():
                try:
                    tick = int(json.loads(sidecar.read_text(encoding="utf-8")).get("captured_tick") or 0)
                except (ValueError, OSError):
                    tick = 0
            lines.append(f"file '{path.as_posix()}'")
            lines.append(f"duration {frame_duration:.4f}")
        listing.write_text("\n".join(lines) + "\n", encoding="utf-8")
        command = [ffmpeg, "-y", "-hide_banner", "-loglevel", "error", "-f", "concat", "-safe", "0",
                   "-i", str(listing), "-vf", "fps=12,scale=trunc(iw/2)*2:trunc(ih/2)*2",
                   "-c:v", "libx264", "-pix_fmt", "yuv420p", "-movflags", "+faststart", str(out)]
        proc = subprocess.run(command, capture_output=True, text=True)
        if proc.returncode != 0:
            raise SystemExit(proc.stderr.strip() or "ffmpeg failed")
    manifest = {
        "schema_version": 1, "kind": "agent_framebuffer_clip",
        "created_utc": datetime.now(timezone.utc).isoformat().replace("+00:00", "Z"),
        "run_id": args.run_id, "step": args.step,
        "client": args.client or "",
        "source": "client framebuffer PNG samples; not desktop capture",
        "fps": args.fps, "output": str(out),
        "output_sha256": hashlib.sha256(out.read_bytes()).hexdigest(),
        "frames": [
            {"png": str(path), "sidecar": str(path.with_suffix(".json")),
             "png_sha256": hashlib.sha256(path.read_bytes()).hexdigest()}
            for path in frames
        ],
    }
    out.with_suffix(".json").write_text(json.dumps(manifest, indent=2), encoding="utf-8")
    print(f"Clip: {out}")
    print(f"Frames: {len(frames)} · manifest: {out.with_suffix('.json')}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
