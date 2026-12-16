#!/usr/bin/env python3
"""Independent C09 real-3D 4s 1920x1080@60 export performance verifier.

Reads only the exported MP4 via external tools/ffmpeg.exe and the client
events.jsonl journal written by the runtime; it does not import C09 code.
Checks full decode/frame count/audio sync/duration/real-3D frame content,
provider remap/camera event metadata, split timing breakdown, and compares
worker_ms against the recorded 93.2s placeholder-footage baseline.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import re
import shutil
import subprocess
import sys
import tempfile
import wave
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
BASELINE_EVIDENCE = ROOT / "docs/evidence/creative-c07/measure-events-20261216_080340.json"


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as handle:
        for chunk in iter(lambda: handle.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def load_events(path: Path) -> list[tuple[str, dict]]:
    events = []
    with path.open(encoding="utf-8", errors="replace") as handle:
        for line in handle:
            line = line.strip()
            if not line:
                continue
            try:
                record = json.loads(line)
            except json.JSONDecodeError:
                continue
            name = record.get("event")
            fields = record.get("fields")
            if isinstance(name, str) and isinstance(fields, dict):
                events.append((name, fields))
    return events


def decode_rgb(ffmpeg: str, mp4: Path, frame: int, width: int, height: int,
               temp_dir: Path) -> bytes:
    raw_path = temp_dir / f"perf-frame-{frame}.rgb"
    candidates: list[str] = []

    def add(path: str | None) -> None:
        if path and path not in candidates and Path(path).is_file():
            candidates.append(path)

    add(ffmpeg)
    add(shutil.which("ffmpeg"))
    try:
        import imageio_ffmpeg
        add(imageio_ffmpeg.get_ffmpeg_exe())
    except Exception:
        pass
    errors: list[str] = []
    for candidate in candidates:
        if raw_path.exists():
            raw_path.unlink()
        proc = subprocess.run(
            [candidate, "-y", "-v", "error", "-i", str(mp4),
             "-vf", f"select=eq(n\\,{frame})", "-frames:v", "1",
             "-f", "rawvideo", "-pix_fmt", "rgb24", str(raw_path)],
            capture_output=True, text=True, timeout=180)
        if proc.returncode == 0 and raw_path.is_file():
            data = raw_path.read_bytes()
            if len(data) != width * height * 3:
                raise RuntimeError(f"frame {frame} size {len(data)} != {width * height * 3}")
            return data
        errors.append(f"{candidate}: rc={proc.returncode} {proc.stderr.strip()[:200]}")
    raise RuntimeError(f"frame {frame} extraction failed: {' | '.join(errors)}")


def frame_metrics(width: int, height: int, rgb: bytes) -> dict:
    pixels = width * height
    non_black = 0
    colors = set()
    luma = 0.0
    hdiff = 0.0
    hcount = 0
    # sample every 4th pixel for color/difference metrics over 1920x1080
    step = 4
    for y in range(0, height, 2):
        row = y * width * 3
        for x in range(0, width, 2):
            p = row + x * 3
            r, g, b = rgb[p], rgb[p + 1], rgb[p + 2]
            if r or g or b:
                non_black += 1
            colors.add((r, g, b))
            luma += 0.2126 * r + 0.7152 * g + 0.0722 * b
            q = row + min(width - 1, x + step) * 3
            hdiff += abs(r - rgb[q]) + abs(g - rgb[q + 1]) + abs(b - rgb[q + 2])
            hcount += 3
    sampled = ((height + 1) // 2) * ((width + 1) // 2)
    return {
        "width": width, "height": height,
        "non_black_ratio": non_black / max(1, sampled),
        "distinct_colors_sampled": len(colors),
        "mean_luma": luma / max(1, sampled),
        "mean_abs_horizontal_diff": hdiff / max(1, hcount),
    }


def verify_video(ffmpeg: str, mp4: Path, temp_dir: Path) -> dict:
    result = {"path": str(mp4), "ok": False, "errors": []}
    if not mp4.is_file():
        result["errors"].append("MP4 output missing")
        return result
    result["byte_size"] = mp4.stat().st_size
    result["sha256"] = sha256_file(mp4)
    progress_path = temp_dir / "perf-progress.txt"
    probe = subprocess.run(
        [ffmpeg, "-hide_banner", "-nostats", "-progress", str(progress_path),
         "-i", str(mp4), "-c:v", "libx264", "-preset", "ultrafast",
         "-c:a", "aac", "-f", "null", "-"],
        capture_output=True, text=True, timeout=300)
    result["full_decode_exit"] = probe.returncode
    result["full_decode_stderr"] = probe.stderr.strip()[:500]
    if probe.returncode != 0:
        result["errors"].append(f"full decode failed exit={probe.returncode}")
    text = probe.stderr
    stream = re.search(r"Stream #\d+:\d+.*Video:\s*([A-Za-z0-9_]+).*?(\d{2,5})x(\d{2,5}).*?([0-9.]+)\s*fps", text)
    if stream:
        result["codec"] = stream.group(1)
        result["width"] = int(stream.group(2))
        result["height"] = int(stream.group(3))
        result["fps"] = float(stream.group(4))
    else:
        result["errors"].append("could not parse video stream metadata")
    dur = re.search(r"Duration:\s*(\d+):(\d+):(\d+(?:\.\d+)?)", text)
    if dur:
        result["container_duration_ms"] = ((int(dur.group(1)) * 60 + int(dur.group(2))) * 60 +
                                           float(dur.group(3))) * 1000.0
    progress_text = progress_path.read_text(encoding="utf-8", errors="ignore") if progress_path.is_file() else ""
    frames = [int(v) for v in re.findall(r"^frame=\s*(\d+)", progress_text, re.M)]
    result["decoded_frames"] = max(frames) if frames else 0
    if result["decoded_frames"] != 240:
        result["errors"].append(f"decoded frames {result['decoded_frames']} != 240")
    if result.get("width") != 1920 or result.get("height") != 1080:
        result["errors"].append(f"resolution {result.get('width')}x{result.get('height')} != 1920x1080")
    if abs(result.get("fps", 0.0) - 60.0) > 0.1:
        result["errors"].append(f"fps {result.get('fps')} != 60")
    expected_ms = 4000.0
    if abs(result.get("container_duration_ms", 0.0) - expected_ms) > 1000.0 / 60.0 + 5.0:
        result["errors"].append(f"duration {result.get('container_duration_ms')} != 4000ms")
    wav_path = temp_dir / "perf-audio.wav"
    audio = subprocess.run(
        [ffmpeg, "-y", "-v", "error", "-i", str(mp4), "-vn", "-ac", "2",
         "-ar", "48000", "-c:a", "pcm_s16le", str(wav_path)],
        capture_output=True, text=True, timeout=180)
    if audio.returncode != 0 or not wav_path.is_file():
        result["errors"].append(f"audio decode failed: {audio.stderr.strip()[:200]}")
    else:
        with wave.open(str(wav_path), "rb") as wav:
            result["audio_rate"] = wav.getframerate()
            result["audio_channels"] = wav.getnchannels()
            result["audio_frames"] = wav.getnframes()
            result["audio_duration_ms"] = wav.getnframes() * 1000.0 / wav.getframerate()
        expected_audio = 4 * 48000
        result["audio_sync_error_samples"] = abs(result["audio_frames"] - expected_audio)
        if result["audio_rate"] != 48000 or result["audio_channels"] != 2:
            result["errors"].append("audio is not 48000 stereo")
        if result["audio_sync_error_samples"] > 48000.0 / 60.0 + 2048.0:
            result["errors"].append(
                f"audio sync error {result['audio_sync_error_samples']} exceeds tolerance")
    try:
        frame_rgb = decode_rgb(ffmpeg, mp4, 120, 1920, 1080, temp_dir)
        metrics = frame_metrics(1920, 1080, frame_rgb)
        result["decoded_frame_120"] = metrics
        if metrics["non_black_ratio"] < 0.5:
            result["errors"].append("decoded frame 120 mostly black")
        if metrics["distinct_colors_sampled"] < 500:
            result["errors"].append(
                f"decoded frame 120 distinct colors too low: {metrics['distinct_colors_sampled']}")
        if metrics["mean_abs_horizontal_diff"] < 0.5:
            result["errors"].append("decoded frame 120 looks like a smooth placeholder")
    except Exception as exc:  # noqa: BLE001
        result["errors"].append(f"decoded frame metric check failed: {exc}")
    result["ok"] = not result["errors"]
    return result


def verify_events(events_path: Path) -> dict:
    result = {"path": str(events_path), "ok": False, "errors": []}
    events = load_events(events_path)
    by_name: dict[str, list[dict]] = {}
    for name, fields in events:
        by_name.setdefault(name, []).append(fields)
    validated = [f for f in by_name.get("creative.render.validated", [])
                 if f.get("project_id") == "c09_perf_real3d"]
    if not validated:
        result["errors"].append("creative.render.validated event for c09_perf_real3d missing")
        return result
    v = validated[-1]
    timing_fields = [
        "worker_ms", "provider_ms", "provider_reconstruct_ms",
        "provider_render_ms", "provider_readback_ms", "provider_raw_write_ms",
        "composite_ms", "audio_mix_ms", "encode_ms", "validate_ms",
    ]
    breakdown = {k: v.get(k) for k in timing_fields}
    result["breakdown"] = breakdown
    for key in timing_fields:
        if not isinstance(v.get(key), (int, float)) or v.get(key, -1) < 0:
            result["errors"].append(f"timing field missing/invalid: {key}")
    baseline = None
    if BASELINE_EVIDENCE.is_file():
        try:
            base = json.loads(BASELINE_EVIDENCE.read_text(encoding="utf-8"))
            baseline = {
                "path": str(BASELINE_EVIDENCE),
                "worker_ms": base.get("worker_ms") or base.get("metrics", {}).get("worker_ms"),
                "render_ms": base.get("render_ms") or base.get("metrics", {}).get("render_ms"),
                "encode_ms": base.get("encode_ms") or base.get("metrics", {}).get("encode_ms"),
                "validate_ms": base.get("validate_ms") or base.get("metrics", {}).get("validate_ms"),
                "audio_mix_ms": base.get("audio_mix_ms") or base.get("metrics", {}).get("audio_mix_ms"),
            }
        except Exception:  # noqa: BLE001
            baseline = None
    result["baseline"] = baseline
    worker_ms = breakdown.get("worker_ms")
    baseline_ms = 93215.88
    if baseline and isinstance(baseline.get("worker_ms"), (int, float)):
        baseline_ms = float(baseline["worker_ms"])
    if isinstance(worker_ms, (int, float)):
        result["worker_ms"] = worker_ms
        result["baseline_worker_ms"] = baseline_ms
        result["speedup_vs_baseline"] = baseline_ms / worker_ms if worker_ms > 0 else 0.0
        result["reduction_percent"] = (1.0 - worker_ms / baseline_ms) * 100.0 if baseline_ms > 0 else 0.0
        if worker_ms >= baseline_ms:
            result["errors"].append(
                f"real 3D export worker_ms {worker_ms:.1f} did not beat placeholder baseline {baseline_ms:.1f}")
    completed = [f for f in by_name.get("creative.render.completed", [])
                 if f.get("project_id") == "c09_perf_real3d"]
    max_poll = v.get("main_thread_poll_max_ms")
    if max_poll is None and completed:
        max_poll = completed[-1].get("main_thread_poll_max_ms")
    result["main_thread_poll_max_ms"] = max_poll
    if not isinstance(max_poll, (int, float)) or max_poll > 5.0:
        result["errors"].append(f"main thread poll max invalid or blocking: {max_poll}")
    layers = v.get("replay_provider_layers") or []
    if len(layers) != 1 or layers[0].get("layer_id") != "replay_main":
        result["errors"].append("replay provider layer summary missing")
    else:
        layer = layers[0]
        result["provider_layer"] = layer
        if layer.get("frame_count") != 240 or layer.get("outcome") != "rendered":
            result["errors"].append("provider layer did not render all 240 frames")
        if layer.get("source_hash") and len(str(layer["source_hash"])) != 64:
            result["errors"].append("provider source hash invalid")
    frames = [f for f in by_name.get("creative.render.replay_frame", [])
              if f.get("project_id") == "c09_perf_real3d"]
    result["replay_frame_events"] = len(frames)
    by_timeline = {int(f.get("timeline_us", -1)): f for f in frames}
    first = by_timeline.get(0)
    mid = by_timeline.get(2000000)
    last = by_timeline.get(3983333)
    if not first or not mid or not last:
        result["errors"].append(
            f"provider sample events missing first/mid/last: {sorted(by_timeline.keys())}")
    else:
        if first.get("source_time_us") != 0 or first.get("source_tick") != 0:
            result["errors"].append("first provider source time mismatch")
        if mid.get("source_time_us") != 1000000 or mid.get("source_tick") != 60:
            result["errors"].append(
                f"mid remapped source time mismatch: {mid.get('source_time_us')}/{mid.get('source_tick')}")
        if last.get("source_time_us") != 1991667 or last.get("source_tick") != 119:
            result["errors"].append(
                f"last remapped source time mismatch: {last.get('source_time_us')}/{last.get('source_tick')}")
        if mid.get("map_path") != "assets/maps/grasslands.glb" or mid.get("camera_id") != "camera-main":
            result["errors"].append("mid provider map/camera identity mismatch")
        if abs(float(mid.get("camera_fov", 0)) - 79.0) > 0.05 or abs(float(mid.get("camera_roll", 0)) - 3.0) > 0.05:
            result["errors"].append("mid provider C04 camera FOV/roll mismatch")
        if len(mid.get("visible_actor_ids") or []) != 2:
            result["errors"].append("mid provider did not include both recorded actors")
        if (mid.get("source_time_us") != 1000000 or not mid.get("hidden_actor_ids") == []):
            result["errors"].append("mid provider hidden actor list unexpectedly non-empty")
    result["ok"] = not result["errors"]
    return result


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--mp4", default=str(ROOT / "replays/exports/c09-perf/c09_real3d_1080p60.mp4"))
    parser.add_argument("--events", required=True, help="client events.jsonl journal")
    parser.add_argument("--out", default="")
    args = parser.parse_args()
    mp4 = Path(args.mp4)
    if not mp4.is_absolute():
        mp4 = ROOT / mp4
    events_path = Path(args.events)
    if not events_path.is_absolute():
        events_path = ROOT / events_path
    ffmpeg = str(ROOT / "tools" / "ffmpeg.exe")
    report = {"mp4": str(mp4), "events": str(events_path), "ffmpeg": ffmpeg, "checks": {}}
    with tempfile.TemporaryDirectory(prefix="c09-perf-verify-") as tmp:
        temp_dir = Path(tmp)
        report["checks"]["video"] = verify_video(ffmpeg, mp4, temp_dir)
    report["checks"]["events"] = verify_events(events_path)
    report["ok"] = all(check.get("ok") for check in report["checks"].values())
    if args.out:
        out_path = Path(args.out)
        if not out_path.is_absolute():
            out_path = ROOT / out_path
        out_path.parent.mkdir(parents=True, exist_ok=True)
        out_path.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(report, indent=2))
    return 0 if report["ok"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
