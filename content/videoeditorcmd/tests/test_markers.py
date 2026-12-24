"""Decoded preview/export regression for the external clip editor."""
from __future__ import annotations

import math
import json
import os
import struct
import subprocess
import tempfile
import unittest
import wave
import zlib
from contextlib import nullcontext
from pathlib import Path

from core.marker_project import Marker, MarkerPreset, marker_instances, opacity_at
from core.render_plan import RenderPlan, load_render_plan, save_render_plan
from editing.renderer import build_ffmpeg_command, build_preview_command


def ffmpeg(*args):
    return subprocess.run(["ffmpeg", "-hide_banner", "-loglevel", "error", "-y", *map(str, args)],
                          check=True, capture_output=True).stdout


def red_png(path):
    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data) & 0xffffffff)
    pixels = (b"\x00" + b"\xff\x00\x00" * 32) * 32
    path.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", 32, 32, 8, 2, 0, 0, 0))
                     + chunk(b"IDAT", zlib.compress(pixels)) + chunk(b"IEND", b""))


def frame(path, time):
    return ffmpeg("-ss", time, "-i", path, "-frames:v", 1, "-vf", "scale=160:90",
                  "-pix_fmt", "rgb24", "-f", "rawvideo", "-")


def audio(path):
    data = ffmpeg("-i", path, "-vn", "-ac", 1, "-ar", 48000, "-f", "f32le", "-")
    return memoryview(data).cast("f")


def rms(samples, start, end):
    part = samples[round(start * 48000):round(end * 48000)]
    return math.sqrt(sum(x * x for x in part) / len(part))


class MarkerTests(unittest.TestCase):
    def test_source_audio_in_seek_window(self):
        from dataclasses import replace
        with tempfile.TemporaryDirectory() as tmp:
            p = Path(tmp)
            source = p / "source.mp4"
            ffmpeg("-f", "lavfi", "-i", "color=c=black:s=160x90:r=10:d=3",
                   "-f", "lavfi", "-i", "sine=frequency=440:sample_rate=48000:duration=3",
                   "-c:v", "libx264", "-c:a", "aac", "-shortest", source)
            plan = RenderPlan(source, p / "export.mp4", .5, 2.5, 2, 160, 90, "stretch",
                              encoder_settings={"video_encoder": "libx264", "preset_arg": "ultrafast"})
            for markers in ([], [Marker(.9, "title")]):
                plan.markers = markers
                plan.marker_presets = {"title": MarkerPreset("title", text="X", duration=.5, fade_duration=.2)}
                subprocess.run(build_ffmpeg_command(plan), check=True, capture_output=True)
                preview = p / "preview.mp4"
                result = subprocess.run(build_preview_command(replace(plan, output_path=preview), .7, 1),
                                        capture_output=True, text=True)
                self.assertEqual(result.returncode, 0, result.stderr[-2000:])
                a, b = frame(plan.output_path, 1.1), frame(preview, .4)
                self.assertEqual(len(a), len(b))
                self.assertLess(sum(abs(x-y) for x, y in zip(a, b)) / len(a), 8)
                self.assertAlmostEqual(rms(audio(plan.output_path), .8, 1), rms(audio(preview), .1, .3), delta=.01)

    def test_instances_and_roundtrip(self):
        preset = MarkerPreset("hit", duration=1, fade_duration=.5)
        markers = [Marker(t, "hit") for t in (20, 21, 21.5)]
        self.assertEqual(len(marker_instances({"hit": preset}, markers, 24)), 3)
        self.assertAlmostEqual(opacity_at(preset, .75), .5)
        preset.retrigger = False
        self.assertEqual([m.time for m, _ in marker_instances({"hit": preset}, markers, 24)], [20, 21])
        markers[-1].overrides = {"retrigger": True}
        self.assertEqual(len(marker_instances({"hit": preset}, markers, 24)), 3)
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp)
            plan = RenderPlan(path / "in.mp4", path / "out.mp4", 0, 24, 24, 160, 90, "stretch",
                              marker_presets={"hit": preset}, markers=markers)
            saved = save_render_plan(plan, path / "plan.json")
            loaded = load_render_plan(saved)
            self.assertEqual(loaded.markers, markers)
            self.assertEqual(loaded.marker_presets, plan.marker_presets)

    def test_decoded_preview_matches_export(self):
        proof_dir = os.environ.get("MIMITA_MARKER_PROOF_DIR")
        if proof_dir:
            target = Path(proof_dir).resolve()
            target.mkdir(parents=True, exist_ok=True)
            if any(target.iterdir()):
                self.fail("Proof directory must be empty")
        with (nullcontext(proof_dir) if proof_dir else tempfile.TemporaryDirectory()) as tmp:
            p = Path(tmp)
            measurements = {"marker_seconds": [20, 21, 21.5], "frame_mean_absolute_error": {}, "audio_rms": {}}
            source, image, sound = p / "source.mp4", p / "red.png", p / "hit.wav"
            ffmpeg("-f", "lavfi", "-i", "color=c=black:s=160x90:r=10:d=24",
                   "-c:v", "libx264", "-pix_fmt", "yuv420p", source)
            red_png(image)
            with wave.open(str(sound), "wb") as out:
                out.setparams((1, 2, 48000, 0, "NONE", "not compressed"))
                out.writeframes(b"".join(struct.pack("<h", round(4000 * math.sin(2 * math.pi * 440 * n / 48000)))
                                         for n in range(48000)))
            preset = MarkerPreset("hit", str(sound), str(image), "X", duration=1, fade_duration=.5)
            plan = RenderPlan(source, p / "export.mp4", 0, 24, 24, 160, 90, "stretch",
                              source_has_audio=False, marker_presets={"hit": preset},
                              markers=[Marker(t, "hit") for t in (20, 21, 21.5)],
                              encoder_settings={"video_encoder": "libx264", "preset_arg": "ultrafast", "crf_arg": 16})
            if proof_dir:
                save_render_plan(plan, p / "proof-plan.json")
            export = build_ffmpeg_command(plan)
            export[1:1] = ["-loglevel", "error", "-filter_complex_threads", "1"]
            subprocess.run(export, check=True, capture_output=True)
            from dataclasses import replace
            preview = p / "preview.mp4"
            command = build_preview_command(replace(plan, output_path=preview), 19, 5)
            command[1:1] = ["-loglevel", "error"]
            result = subprocess.run(command, capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stderr)
            for t in (19.8, 20, 20.3, 20.7, 20.9, 21, 21.5, 21.8, 22.2, 22.6):
                a, b = frame(plan.output_path, t), frame(preview, t - 19)
                self.assertEqual(len(a), 160 * 90 * 3)
                self.assertEqual(len(a), len(b))
                difference = sum(abs(x - y) for x, y in zip(a, b)) / len(a)
                measurements["frame_mean_absolute_error"][str(t)] = round(difference, 3)
                self.assertLess(difference, 8, (t, difference))
            def red_at(t):
                f = frame(plan.output_path, t)
                return f[(25 * 160 + 58) * 3]
            self.assertLess(red_at(19.8), 20)
            self.assertGreater(red_at(20.2), 180)
            self.assertLess(red_at(20.9), red_at(20.2) - 70)
            self.assertGreater(red_at(21.5), 180)
            self.assertLess(red_at(22.6), 20)
            text_frame = frame(plan.output_path, 20.2)
            self.assertGreater(sum(1 for i in range(0, len(text_frame), 3)
                                   if min(text_frame[i:i+3]) > 150), 5)
            for path, offset in ((plan.output_path, 0), (preview, 19)):
                samples = audio(path)
                measurements["audio_rms"][path.name] = {
                    str(t): round(rms(samples, t-offset, t+.05-offset), 5)
                    for t in (19.7, 20.1, 20.85, 21.55, 22.7)}
                self.assertLess(rms(samples, 19.7-offset, 19.9-offset), .005)
                self.assertGreater(rms(samples, 20.1-offset, 20.3-offset), .04)
                self.assertLess(rms(samples, 20.85-offset, 20.95-offset), .04)
                self.assertGreater(rms(samples, 21.55-offset, 21.7-offset), .06)
                self.assertLess(rms(samples, 22.65-offset, 22.8-offset), .005)
            # A preview window may begin during an already fading instance.
            middle = p / "middle.mp4"
            command = build_preview_command(replace(plan, output_path=middle), 21.2, 2)
            result = subprocess.run(command, capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stderr[-2000:])
            for t in (21.3, 21.6, 21.9, 22.2):
                a, b = frame(plan.output_path, t), frame(middle, t - 21.2)
                self.assertEqual(len(a), len(b))
                self.assertLess(sum(abs(x-y) for x, y in zip(a, b)) / len(a), 8)
            if proof_dir:
                (p / "measurements.json").write_text(json.dumps(measurements, indent=2), encoding="utf-8")


if __name__ == "__main__":
    unittest.main()
