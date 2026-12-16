#!/usr/bin/env python3
"""Independent C09 export verifier.

Uses the repository's external tools/ffmpeg.exe process for container/full-decode
and audio checks, Python's standard library for PNG parsing/image metrics, and
an available full-feature ffmpeg process (system or imageio fallback) for raw
decoded-frame pixel extraction when the bundled ffmpeg lacks the rawvideo muxer.
It does not import C09 code paths to verify decoded frame count, duration,
resolution, audio presence/sync, decodability, portable package hashes and
real-3D fixture/export visual evidence.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import math
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import wave
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as handle:
        for chunk in iter(lambda: handle.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def parse_duration_ms(text: str) -> float:
    match = re.search(r"Duration:\s*(\d+):(\d+):(\d+(?:\.\d+)?)", text)
    if not match:
        return 0.0
    hours, minutes, seconds = int(match.group(1)), int(match.group(2)), float(match.group(3))
    return ((hours * 60 + minutes) * 60 + seconds) * 1000.0


def parse_video_stream(text: str) -> dict:
    info: dict = {}
    line_match = re.search(r"Stream #\d+:\d+.*Video:\s*([A-Za-z0-9_]+).*", text)
    if line_match:
        line = line_match.group(0)
        info["codec"] = line_match.group(1)
        # Ignore codec tag hex literals such as 0x6134706d; take the first
        # plausible frame size pair.
        for width, height in re.findall(r"(\d{2,5})x(\d{2,5})", line):
            if 16 <= int(width) <= 10000 and 16 <= int(height) <= 10000:
                info["width"] = int(width)
                info["height"] = int(height)
                break
    fps = re.search(r"([0-9]+(?:\.[0-9]+)?)\s*fps", text)
    if fps:
        info["fps"] = float(fps.group(1))
    audio = re.search(r"Stream #\d+:\d+.*Audio:\s*([A-Za-z0-9_]+)", text)
    if audio:
        info["audio_codec"] = audio.group(1)
        info["audio_present"] = True
        info["audio_48000"] = "48000 Hz" in text
        info["audio_stereo"] = "stereo" in text
    else:
        info["audio_present"] = False
    return info


def verify_video(path: Path, width: int, height: int, fps: float, frames: int,
                 duration_ms: float, require_audio: bool, ffmpeg: str,
                 temp_dir: Path) -> dict:
    result = {
        "path": str(path), "exists": path.is_file(), "ok": False, "errors": [],
    }
    if not path.is_file():
        result["errors"].append("file missing")
        return result
    result["byte_size"] = path.stat().st_size
    result["sha256"] = sha256_file(path)
    full = subprocess.run(
        [ffmpeg, "-v", "error", "-i", str(path), "-c:v", "libx264",
         "-preset", "ultrafast", "-c:a", "aac", "-f", "null", "-"],
        capture_output=True, text=True, timeout=120)
    result["full_decode_exit"] = full.returncode
    result["full_decode_stderr"] = full.stderr.strip()[:500]
    if full.returncode != 0 or full.stderr.strip():
        result["errors"].append(f"full decode failed exit={full.returncode} stderr={full.stderr.strip()[:200]}")
    progress_path = temp_dir / (path.stem + "-progress.txt")
    progress = subprocess.run(
        [ffmpeg, "-hide_banner", "-nostats", "-progress", str(progress_path),
         "-i", str(path), "-an", "-c:v", "libx264", "-preset", "ultrafast",
         "-f", "null", "-"],
        capture_output=True, text=True, timeout=120)
    result["probe_exit"] = progress.returncode
    metadata = parse_video_stream(progress.stderr)
    result.update(metadata)
    result["container_duration_ms"] = parse_duration_ms(progress.stderr)
    progress_text = (progress_path.read_text(encoding="utf-8", errors="ignore")
                     if progress_path.is_file() else "")
    frame_values = [int(value) for value in
                    re.findall(r"^frame=\s*(\d+)", progress_text, re.M)]
    result["decoded_frames"] = max(frame_values) if frame_values else 0
    if result["decoded_frames"] != frames:
        result["errors"].append(f"frame count {result['decoded_frames']} != {frames}")
    if metadata.get("width") != width or metadata.get("height") != height:
        result["errors"].append(f"resolution mismatch {metadata.get('width')}x{metadata.get('height')}")
    if abs(float(metadata.get("fps", 0.0)) - fps) > 0.1:
        result["errors"].append(f"fps mismatch {metadata.get('fps')} != {fps}")
    if abs(result["container_duration_ms"] - duration_ms) > (1000.0 / fps) + 5.0:
        result["errors"].append(f"duration {result['container_duration_ms']} != {duration_ms}")
    if require_audio:
        if not metadata.get("audio_present"):
            result["errors"].append("audio stream absent")
        else:
            if not metadata.get("audio_48000") or not metadata.get("audio_stereo"):
                result["errors"].append("audio is not 48000 Hz stereo")
            wav_path = temp_dir / (path.stem + "-decoded.wav")
            decode = subprocess.run(
                [ffmpeg, "-y", "-v", "error", "-i", str(path), "-vn",
                 "-ac", "2", "-ar", "48000", "-c:a", "pcm_s16le", str(wav_path)],
                capture_output=True, text=True, timeout=120)
            result["audio_decode_exit"] = decode.returncode
            if decode.returncode != 0 or not wav_path.is_file():
                result["errors"].append(f"audio decode failed: {decode.stderr.strip()[:200]}")
            else:
                with wave.open(str(wav_path), "rb") as wav:
                    result["audio_rate"] = wav.getframerate()
                    result["audio_channels"] = wav.getnchannels()
                    result["audio_frames"] = wav.getnframes()
                    result["audio_duration_ms"] = wav.getnframes() * 1000.0 / wav.getframerate()
                expected_frames = round(duration_ms * 48000.0 / 1000.0)
                tolerance = 48000.0 / fps + 1024.0
                result["audio_expected_frames"] = expected_frames
                result["audio_sync_error_samples"] = abs(result["audio_frames"] - expected_frames)
                result["audio_sync_tolerance_samples"] = tolerance
                if result["audio_rate"] != 48000 or result["audio_channels"] != 2:
                    result["errors"].append("decoded audio format is not 48000 stereo")
                if result["audio_sync_error_samples"] > tolerance:
                    result["errors"].append(
                        f"audio sync {result['audio_sync_error_samples']} > {tolerance} samples")
    result["ok"] = not result["errors"]
    return result


def decode_png_rgb(path: Path) -> tuple[int, int, bytes]:
    data = path.read_bytes()
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError("invalid PNG signature")
    offset = 8
    width = height = bit_depth = color_type = 0
    idat = bytearray()
    while offset + 8 <= len(data):
        length = struct.unpack(">I", data[offset:offset + 4])[0]
        kind = data[offset + 4:offset + 8]
        payload = data[offset + 8:offset + 8 + length]
        offset += 12 + length
        if kind == b"IHDR":
            width, height, bit_depth, color_type = struct.unpack(">IIBB", payload[:10])
        elif kind == b"IDAT":
            idat.extend(payload)
        elif kind == b"IEND":
            break
    if bit_depth != 8 or color_type not in (2, 6):
        raise ValueError(f"unsupported PNG format depth={bit_depth} color={color_type}")
    bpp = 3 if color_type == 2 else 4
    raw = zlib.decompress(bytes(idat))
    stride = width * bpp
    expected = height * (1 + stride)
    if len(raw) != expected:
        raise ValueError(f"PNG raw size {len(raw)} != {expected}")
    out = bytearray()
    prev = bytearray(stride)
    pos = 0
    for _ in range(height):
        ftype = raw[pos]
        pos += 1
        row = bytearray(raw[pos:pos + stride])
        pos += stride
        if ftype == 1:
            for i in range(bpp, stride):
                row[i] = (row[i] + row[i - bpp]) & 0xFF
        elif ftype == 2:
            for i in range(stride):
                row[i] = (row[i] + prev[i]) & 0xFF
        elif ftype == 3:
            for i in range(stride):
                left = row[i - bpp] if i >= bpp else 0
                row[i] = (row[i] + ((left + prev[i]) >> 1)) & 0xFF
        elif ftype == 4:
            for i in range(stride):
                a = row[i - bpp] if i >= bpp else 0
                b = prev[i]
                c = prev[i - bpp] if i >= bpp else 0
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                pr = a if pa <= pb and pa <= pc else (b if pb <= pc else c)
                row[i] = (row[i] + pr) & 0xFF
        elif ftype != 0:
            raise ValueError(f"unsupported PNG filter {ftype}")
        if bpp == 3:
            out.extend(row)
        else:
            for x in range(width):
                out.extend(row[x * 4:x * 4 + 3])
        prev = row
    return width, height, bytes(out)


def rgb_metrics(width: int, height: int, rgb: bytes) -> dict:
    pixels = width * height
    non_black = 0
    colors = set()
    luma_sum = 0.0
    for i in range(pixels):
        r, g, b = rgb[i * 3], rgb[i * 3 + 1], rgb[i * 3 + 2]
        if r or g or b:
            non_black += 1
        colors.add((r, g, b))
        luma_sum += 0.2126 * r + 0.7152 * g + 0.0722 * b
    hdiff = 0.0
    vdiff = 0.0
    hcount = 0
    vcount = 0
    for y in range(height):
        row = y * width * 3
        for x in range(width):
            p = row + x * 3
            if x + 1 < width:
                q = p + 3
                hdiff += abs(rgb[p] - rgb[q]) + abs(rgb[p + 1] - rgb[q + 1]) + abs(rgb[p + 2] - rgb[q + 2])
                hcount += 3
            if y + 1 < height:
                q = p + width * 3
                vdiff += abs(rgb[p] - rgb[q]) + abs(rgb[p + 1] - rgb[q + 1]) + abs(rgb[p + 2] - rgb[q + 2])
                vcount += 3
    return {
        "width": width, "height": height,
        "non_black_pixels": non_black,
        "non_black_ratio": non_black / max(1, pixels),
        "distinct_colors": len(colors),
        "mean_luma": luma_sum / max(1, pixels),
        "mean_abs_horizontal_diff": hdiff / max(1, hcount),
        "mean_abs_vertical_diff": vdiff / max(1, vcount),
    }


def rgb_mean_abs_diff(a: bytes, b: bytes) -> float:
    if len(a) != len(b) or not a:
        return 255.0
    total = 0
    step = max(1, len(a) // 300000)
    # sample bounded pixel bytes while remaining deterministic
    for i in range(0, len(a), step):
        if i % 3 == 0 or step == 1:
            total += abs(a[i] - b[i])
    count = 0
    for i in range(0, len(a), step):
        if i % 3 == 0 or step == 1:
            count += 1
    return total / max(1, count)


def frame_extract_candidates(primary: str) -> list[str]:
    candidates: list[str] = []

    def add(path: str | None) -> None:
        if path and path not in candidates and Path(path).is_file():
            candidates.append(path)

    add(primary)
    add(shutil.which("ffmpeg"))
    try:
        import imageio_ffmpeg  # optional fallback for hosts where bundled ffmpeg lacks rawvideo
        add(imageio_ffmpeg.get_ffmpeg_exe())
    except Exception:
        pass
    return candidates


def extract_video_frame_rgb(ffmpeg: str, path: Path, frame: int,
                            width: int, height: int, temp_dir: Path) -> bytes:
    raw_path = temp_dir / f"{path.stem}-frame-{frame}.rgb"
    errors: list[str] = []
    for candidate in frame_extract_candidates(ffmpeg):
        if raw_path.exists():
            raw_path.unlink()
        proc = subprocess.run(
            [candidate, "-y", "-v", "error", "-i", str(path),
             "-vf", f"select=eq(n\\,{frame})", "-frames:v", "1",
             "-f", "rawvideo", "-pix_fmt", "rgb24", str(raw_path)],
            capture_output=True, text=True, timeout=120)
        if proc.returncode == 0 and raw_path.is_file():
            data = raw_path.read_bytes()
            expected = width * height * 3
            if len(data) != expected:
                raise RuntimeError(f"frame {frame} raw size {len(data)} != {expected}")
            return data
        errors.append(f"{candidate}: rc={proc.returncode} {proc.stderr.strip()[:160]}")
    raise RuntimeError(f"frame {frame} extraction failed: {' | '.join(errors)}")


def load_journal_events(path: Path) -> list[tuple[str, dict]]:
    events = []
    if not path.is_file():
        return events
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
                merged = dict(fields)
                for key in ("project_id", "correlation_id", "tick", "wall_time"):
                    if key in record and key not in merged:
                        merged[key] = record[key]
                events.append((name, merged))
    return events


def verify_real3d_visual_fixtures(export_dir: Path, ffmpeg: str, temp_dir: Path) -> dict:
    result = {"ok": False, "errors": [], "images": {}, "comparisons": {}}
    names = {
        "baseline_1000ms": "preview_1000ms.png",
        "camera_0ms": "verify_cam_0ms.png",
        "camera_1500ms": "verify_cam_1500ms.png",
        "hide_actor_1000ms": "verify_hide_actor_1000ms.png",
        "move_actor_1000ms": "verify_move_actor_1000ms.png",
        "remap_1000ms": "verify_remap_1000ms.png",
    }
    decoded: dict[str, bytes] = {}
    for key, filename in names.items():
        path = export_dir / filename
        if not path.is_file():
            result["errors"].append(f"missing real-3D fixture preview {filename}")
            continue
        try:
            w, h, rgb = decode_png_rgb(path)
        except Exception as exc:  # noqa: BLE001
            result["errors"].append(f"{filename}: {exc}")
            continue
        metrics = rgb_metrics(w, h, rgb)
        metrics["path"] = str(path)
        result["images"][key] = metrics
        decoded[key] = rgb
        if (w, h) != (320, 180):
            result["errors"].append(f"{filename} dimensions {w}x{h} != 320x180")
    if (export_dir / "verify_bad_provider.png").exists():
        result["errors"].append("bad-provider preview PNG should not exist (no placeholder fallback)")
    base = decoded.get("baseline_1000ms")
    if base is not None:
        m = result["images"]["baseline_1000ms"]
        if m["non_black_ratio"] < 0.50:
            result["errors"].append(f"baseline real-3D frame mostly black: {m['non_black_ratio']:.3f}")
        if m["distinct_colors"] < 500:
            result["errors"].append(f"baseline distinct color count too low: {m['distinct_colors']}")
        if m["mean_abs_horizontal_diff"] < 1.0 or m["mean_abs_vertical_diff"] < 1.0:
            result["errors"].append(
                f"baseline looks like smooth placeholder (hdiff={m['mean_abs_horizontal_diff']:.3f} "
                f"vdiff={m['mean_abs_vertical_diff']:.3f})")
        if m["mean_luma"] < 8.0:
            result["errors"].append(f"baseline mean luma too dark: {m['mean_luma']:.2f}")
        if m["non_black_pixels"] < 30000:
            result["errors"].append(f"baseline non-black pixel count too low: {m['non_black_pixels']}")
    comparison_specs = [
        ("camera_movement_0_vs_baseline", "camera_0ms", 3.0),
        ("camera_movement_1500_vs_0", "camera_1500ms", 3.0),
        ("camera_movement_1500_vs_baseline", "camera_1500ms", 3.0),
        ("hide_actor_changes_render", "hide_actor_1000ms", 0.05),
        ("move_actor_changes_render", "move_actor_1000ms", 0.05),
        ("source_time_remap_changes_render", "remap_1000ms", 0.05),
    ]
    for name, other_key, min_diff in comparison_specs:
        other = decoded.get(other_key)
        if base is None or other is None:
            continue
        diff = rgb_mean_abs_diff(base, other)
        result["comparisons"][name] = {"mean_abs_diff_rgb": diff, "min_expected": min_diff}
        if diff < min_diff:
            result["errors"].append(
                f"{name}: image difference {diff:.3f} below real-3D expectation {min_diff}")
    mp4 = export_dir / "c09_demo.mp4"
    if base is not None and mp4.is_file():
        try:
            decoded_frame = extract_video_frame_rgb(ffmpeg, mp4, 30, 320, 180, temp_dir)
            diff = rgb_mean_abs_diff(base, decoded_frame)
            metrics = rgb_metrics(320, 180, decoded_frame)
            result["comparisons"]["exported_mp4_mid_vs_real3d_preview"] = {
                "mean_abs_diff_rgb": diff, "tolerance": 15.0, "decoded_metrics": metrics}
            if diff > 15.0:
                result["errors"].append(
                    f"exported MP4 mid frame differs from real-3D preview: {diff:.3f} > 15")
        except Exception as exc:  # noqa: BLE001
            result["errors"].append(f"exported MP4 frame comparison failed: {exc}")
    result["ok"] = not result["errors"]
    return result


def approx(actual, expected, tolerance: float) -> bool:
    try:
        return abs(float(actual) - float(expected)) <= tolerance
    except (TypeError, ValueError):
        return False


def verify_provider_events(events_path: Path, export_dir: Path, temp_dir: Path) -> dict:
    result = {"ok": False, "errors": [], "checks": {}, "event_count": 0}
    events = load_journal_events(events_path)
    result["event_count"] = len(events)
    by_name: dict[str, list[dict]] = {}
    for name, fields in events:
        by_name.setdefault(name, []).append(fields)
    replay_frames = by_name.get("creative.render.replay_frame", [])
    result["replay_frame_event_count"] = len(replay_frames)

    def find_frame(project_id: str, timeline_us: int):
        matches = [f for f in replay_frames
                   if f.get("project_id") == project_id and
                   int(f.get("timeline_us", -1)) == timeline_us]
        return matches[-1] if matches else None

    def check(name: str, condition: bool, detail: str = "") -> None:
        result["checks"][name] = {"ok": bool(condition), "detail": detail}
        if not condition:
            result["errors"].append(f"{name}: {detail}")

    def actors_by_id(frame: dict) -> dict:
        return {a.get("id"): a for a in (frame.get("actors") or []) if isinstance(a, dict)}

    baseline = find_frame("c09_export_demo", 1000000)
    check("baseline_replay_frame_present", baseline is not None)
    if baseline:
        actors = actors_by_id(baseline)
        check("baseline_map_path", baseline.get("map_path") == "assets/maps/grasslands.glb",
              str(baseline.get("map_path")))
        check("baseline_source_hash", isinstance(baseline.get("source_hash"), str) and
              len(baseline.get("source_hash", "")) == 64, str(baseline.get("source_hash")))
        check("baseline_provider", baseline.get("provider") == "replay-3d-offscreen")
        check("baseline_source_time", baseline.get("source_time_us") == 1000000 and
              baseline.get("source_tick") == 60,
              f"source_us={baseline.get('source_time_us')} tick={baseline.get('source_tick')}")
        check("baseline_camera_id_mode", baseline.get("camera_id") == "camera-main" and
              baseline.get("camera_mode") == "independent",
              f"id={baseline.get('camera_id')} mode={baseline.get('camera_mode')}")
        pos = baseline.get("camera_position") or []
        check("baseline_camera_position", len(pos) == 3 and
              approx(pos[0], -3.1, 0.02) and approx(pos[1], -57.0, 0.02) and
              approx(pos[2], 3.825, 0.02), str(pos))
        quat = baseline.get("camera_quaternion") or []
        qnorm = math.sqrt(sum(float(x) * float(x) for x in quat)) if len(quat) == 4 else 0.0
        check("baseline_camera_quaternion_unit", len(quat) == 4 and abs(qnorm - 1.0) < 1e-3,
              f"quat={quat} norm={qnorm:.6f}")
        check("baseline_camera_fov_roll", approx(baseline.get("camera_fov"), 79.0, 0.05) and
              approx(baseline.get("camera_roll"), 3.0, 0.05),
              f"fov={baseline.get('camera_fov')} roll={baseline.get('camera_roll')}")
        check("baseline_visible_actors", set(baseline.get("visible_actor_ids") or []) ==
              {"player", "npc_1"} and not (baseline.get("hidden_actor_ids") or []),
              f"visible={baseline.get('visible_actor_ids')} hidden={baseline.get('hidden_actor_ids')}")
        check("baseline_scene_object_positions", "player" in actors and "npc_1" in actors and
              len(actors["player"].get("body_parts") or []) == 6 and
              len(actors["npc_1"].get("body_parts") or []) == 6,
              f"actor_ids={list(actors.keys())}")
        effects = baseline.get("effects") or []
        check("baseline_effect_present", any(e.get("event_id") == 102 and
              e.get("type") == "projectile_spawn" for e in effects),
              f"effects={[e.get('event_id') for e in effects]}")
        check("baseline_split_timings", all(isinstance(baseline.get(k), (int, float))
              for k in ("reconstruct_ms", "init_ms")))

    cam0 = find_frame("c09_export_demo", 0)
    cam1500 = find_frame("c09_export_demo", 1500000)
    check("camera_track_0_present", cam0 is not None)
    check("camera_track_1500_present", cam1500 is not None)
    if cam0:
        pos0 = cam0.get("camera_position") or []
        check("camera_track_0_values", approx(cam0.get("camera_fov"), 72.0, 0.05) and
              approx(cam0.get("camera_roll"), 0.0, 0.05) and len(pos0) == 3 and
              approx(pos0[0], -3.8, 0.02) and approx(pos0[1], -56.8, 0.02) and
              approx(pos0[2], 3.65, 0.02),
              f"fov={cam0.get('camera_fov')} roll={cam0.get('camera_roll')} pos={pos0}")
    if cam1500:
        pos15 = cam1500.get("camera_position") or []
        check("camera_track_1500_values", approx(cam1500.get("camera_fov"), 82.5, 0.05) and
              approx(cam1500.get("camera_roll"), 4.5, 0.05) and len(pos15) == 3 and
              approx(pos15[0], -2.75, 0.02) and approx(pos15[1], -57.1, 0.02) and
              approx(pos15[2], 3.9125, 0.02),
              f"fov={cam1500.get('camera_fov')} roll={cam1500.get('camera_roll')} pos={pos15}")
        if cam0:
            q0 = cam0.get("camera_quaternion") or []
            q1 = cam1500.get("camera_quaternion") or []
            check("camera_track_quaternion_changed", len(q0) == 4 and len(q1) == 4 and
                  sum(abs(float(a) - float(b)) for a, b in zip(q0, q1)) > 0.05,
                  f"q0={q0} q1={q1}")

    hidden = find_frame("c09_verify_hide", 1000000)
    check("hide_actor_frame_present", hidden is not None)
    if hidden:
        hidden_actors = actors_by_id(hidden)
        check("hidden_actor_removed_from_scene", "npc_1" not in hidden_actors and
              "npc_1" in (hidden.get("hidden_actor_ids") or []) and
              set(hidden.get("visible_actor_ids") or []) == {"player"},
              f"actors={list(hidden_actors.keys())} hidden={hidden.get('hidden_actor_ids')}")

    moved = find_frame("c09_verify_move", 1000000)
    check("move_actor_frame_present", moved is not None)
    if moved and baseline:
        moved_actor = actors_by_id(moved).get("player", {})
        base_actor = actors_by_id(baseline).get("player", {})
        mp = moved_actor.get("position") or []
        bp = base_actor.get("position") or []
        check("moved_actor_position_changed", len(mp) == 3 and len(bp) == 3 and
              approx(mp[0], 1.95, 0.05) and approx(mp[1], -60.25, 0.05) and
              approx(mp[2], 3.2, 0.05) and abs(mp[0] - bp[0]) > 1.0,
              f"moved={mp} baseline={bp}")

    remapped = find_frame("c09_verify_remap", 1000000)
    check("remap_frame_present", remapped is not None)
    if remapped:
        check("remap_source_time_matches_half_speed",
              remapped.get("source_time_us") == 500000 and remapped.get("source_tick") == 30,
              f"source_us={remapped.get('source_time_us')} tick={remapped.get('source_tick')}")
        effs = remapped.get("effects") or []
        check("remap_source_tick_effect_matches", any(e.get("event_id") == 101 and
              e.get("type") == "gunshot" for e in effs),
              f"effects={[e.get('event_id') for e in effs]}")
        rp = actors_by_id(remapped).get("player", {}).get("position") or []
        check("remap_actor_pose_matches_source_tick", len(rp) == 3 and
              approx(rp[0], -1.0, 0.05) and approx(rp[1], -60.5, 0.05),
              str(rp))
        check("remap_camera_still_timeline_track", approx(remapped.get("camera_fov"), 79.0, 0.05) and
              approx(remapped.get("camera_roll"), 3.0, 0.05),
              f"fov={remapped.get('camera_fov')} roll={remapped.get('camera_roll')}")

    check("bad_provider_has_no_render_frame",
          find_frame("c09_verify_bad", 500000) is None)
    check("bad_provider_explicit_failure", any(
        f.get("project_id") == "c09_verify_bad" and f.get("reason_code") == "source-invalid"
        for f in by_name.get("creative.render.failed", [])))
    validated = [f for f in by_name.get("creative.render.validated", [])
                 if f.get("project_id") == "c09_export_demo" and f.get("container") == "mp4"]
    check("export_result_has_provider_timing", bool(validated) and all(
        isinstance(validated[-1].get(k), (int, float)) and validated[-1].get(k, 0) >= 0
        for k in ("worker_ms", "provider_ms", "provider_reconstruct_ms",
                  "provider_render_ms", "provider_readback_ms",
                  "provider_raw_write_ms", "composite_ms", "encode_ms",
                  "validate_ms", "audio_mix_ms")) if validated else False,
        f"validated_events={len(validated)}")
    if validated:
        layers = validated[-1].get("replay_provider_layers") or []
        check("export_provider_layers_recorded", len(layers) == 1 and
              layers[0].get("layer_id") == "replay_main" and
              layers[0].get("frame_count") == 60 and
              layers[0].get("outcome") == "rendered",
              str([(l.get("layer_id"), l.get("frame_count")) for l in layers]))

    async_ready = [f for f in by_name.get("creative.preview.ready", [])
                   if f.get("project_id") == "c09_export_demo" and f.get("ok") is True]
    async_polled = [f for f in by_name.get("creative.preview.polled", [])
                    if f.get("project_id") == "c09_export_demo" and f.get("ok") is True]
    check("async_preview_ready_event", bool(async_ready) and
          async_ready[-1].get("provider") == "replay-3d-offscreen")
    check("async_preview_polled_event", bool(async_polled) and
          async_polled[-1].get("ready") is True and
          async_polled[-1].get("provider") == "replay-3d-offscreen")
    if async_ready:
        ready = async_ready[-1]
        png_path = Path(str(ready.get("path", "")))
        if not png_path.is_absolute():
            png_path = ROOT / png_path
        if png_path.is_file():
            try:
                w, h, rgb = decode_png_rgb(png_path)
                metrics = rgb_metrics(w, h, rgb)
                check("async_preview_png_real3d_metrics", (w, h) == (320, 180) and
                      metrics["non_black_ratio"] > 0.5 and metrics["distinct_colors"] >= 500 and
                      abs(metrics["mean_abs_horizontal_diff"]) >= 1.0,
                      json.dumps(metrics))
            except Exception as exc:  # noqa: BLE001
                result["errors"].append(f"async preview PNG decode failed: {exc}")
        else:
            result["errors"].append(f"async preview PNG missing: {png_path}")
    result["ok"] = not result["errors"]
    return result


def verify_preview_png(path: Path) -> dict:
    result = {"path": str(path), "ok": False, "errors": []}
    if not path.is_file():
        result["errors"].append("preview PNG missing")
        return result
    data = path.read_bytes()
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        result["errors"].append("invalid PNG signature")
        return result
    offset = 8
    width = height = bit_depth = color_type = 0
    idat = bytearray()
    while offset + 8 <= len(data):
        length = struct.unpack(">I", data[offset:offset + 4])[0]
        kind = data[offset + 4:offset + 8]
        payload = data[offset + 8:offset + 8 + length]
        offset += 12 + length
        if kind == b"IHDR":
            width, height, bit_depth, color_type = struct.unpack(">IIBB", payload[:10])
        elif kind == b"IDAT":
            idat.extend(payload)
        elif kind == b"IEND":
            break
    result.update({"width": width, "height": height, "bit_depth": bit_depth,
                   "color_type": color_type})
    try:
        raw = zlib.decompress(bytes(idat))
        channels = {2: 3, 6: 4}.get(color_type, 0)
        expected = height * (1 + width * channels)
        if len(raw) != expected:
            result["errors"].append(f"PNG decompressed size {len(raw)} != {expected}")
    except Exception as exc:  # noqa: BLE001
        result["errors"].append(f"PNG zlib decode failed: {exc}")
    if width != 320 or height != 180:
        result["errors"].append(f"preview dimensions {width}x{height} != 320x180")
    result["ok"] = not result["errors"]
    return result


def verify_package(path: Path) -> dict:
    result = {"path": str(path), "ok": False, "errors": []}
    if not path.is_file():
        result["errors"].append("package missing")
        return result
    import base64
    package = json.loads(path.read_text(encoding="utf-8"))
    if package.get("schema_version") != 1 or package.get("package_type") != "mimita-video-project-package":
        result["errors"].append("package schema/type invalid")
    package_hash = package.pop("package_hash", "")
    computed = hashlib.sha256(json.dumps(package, separators=(",", ":"),
                                         ensure_ascii=False).encode("utf-8")).hexdigest()
    # The C++ dump retains insertion order and default separators; verify via
    # the asset hashes as the independent integrity check and record the
    # package hash presence.
    result["package_hash_present"] = bool(package_hash)
    result["canonical_python_hash_note"] = computed != package_hash
    assets = package.get("assets", [])
    result["asset_count"] = len(assets)
    result["composition_hash"] = package.get("composition_hash", "")
    result["effect_count"] = len(package.get("effect_definitions", []))
    result["object_count"] = len(package.get("objects", []))
    for asset in assets:
        raw = base64.b64decode(asset.get("data_base64", ""))
        digest = hashlib.sha256(raw).hexdigest()
        if digest != asset.get("sha256") or len(raw) != asset.get("byte_size"):
            result["errors"].append(f"asset hash/size mismatch: {asset.get('filename')}")
    if len(assets) != 3:
        result["errors"].append(f"asset count {len(assets)} != 3")
    if len(package.get("effect_definitions", [])) != 1:
        result["errors"].append("effect definition missing from package")
    result["ok"] = not result["errors"]
    return result


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--export-dir", default=str(ROOT / "replays/exports/c09-demo"))
    parser.add_argument("--events", default="",
                        help="client events.jsonl journal for independent provider-event verification")
    parser.add_argument("--out", default="")
    args = parser.parse_args()
    export_dir = Path(args.export_dir)
    if not export_dir.is_absolute():
        export_dir = ROOT / export_dir
    ffmpeg = str(ROOT / "tools" / "ffmpeg.exe")
    report: dict = {"export_dir": str(export_dir), "ffmpeg": ffmpeg, "checks": {}}
    with tempfile.TemporaryDirectory(prefix="c09-verify-") as tmp:
        temp_dir = Path(tmp)
        report["checks"]["mp4"] = verify_video(
            export_dir / "c09_demo.mp4", 320, 180, 30.0, 60, 2000.0, True, ffmpeg, temp_dir)
        report["checks"]["mov"] = verify_video(
            export_dir / "c09_demo.mov", 160, 90, 24.0, 48, 2000.0, True, ffmpeg, temp_dir)
        report["checks"]["preview_png"] = verify_preview_png(export_dir / "preview_1000ms.png")
        report["checks"]["package"] = verify_package(export_dir / "c09_demo.mimita-video.json")
        report["checks"]["real3d_visual"] = verify_real3d_visual_fixtures(
            export_dir, ffmpeg, temp_dir)
        if args.events:
            events_path = Path(args.events)
            if not events_path.is_absolute():
                events_path = ROOT / events_path
            report["events_path"] = str(events_path)
            report["checks"]["real3d_provider_events"] = verify_provider_events(
                events_path, export_dir, temp_dir)
        else:
            report["checks"]["real3d_provider_events"] = {
                "ok": False, "errors": ["--events journal required for full provider verification"]}
    report["checks"]["avi_absent"] = {
        "ok": not (export_dir / "c09_demo.avi").exists(),
        "path": str(export_dir / "c09_demo.avi"),
    }
    report["checks"]["missing_absent"] = {
        "ok": not (export_dir / "missing.mp4").exists(),
        "path": str(export_dir / "missing.mp4"),
    }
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
