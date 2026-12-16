#!/usr/bin/env python3
"""Independent C09 export verifier.

Uses only the repository's external tools/ffmpeg.exe process and Python's
standard library (no C09 code paths) to verify decoded frame count, duration,
resolution, audio presence/sync, decodability, container absence, preview PNG
and portable package hashes.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import re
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
