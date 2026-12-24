import json
import math
import shutil
import struct
import subprocess
import tempfile
import unittest
import wave
from dataclasses import replace
from pathlib import Path

from core.music_library import MusicEntry, load_music, save_music
from core.render_plan import MediaOverlaySettings, RenderPlan, load_render_plan, save_render_plan
from editing.renderer import build_ffmpeg_command, build_preview_command


class MusicPickerTests(unittest.TestCase):
    def test_legacy_library_and_roundtrip(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "music.json"
            path.write_text(json.dumps({"entries": [{"id": 3, "name": "old", "path": "song.wav", "offset": 1.25}]}))
            entry = load_music(path)[0]
            self.assertEqual(entry.start, 1.25)
            entry.end = 3.5
            save_music([entry], path)
            self.assertEqual(load_music(path), [entry])
            self.assertEqual(entry.duration_for(1), 1)
            with self.assertRaises(ValueError):
                MusicEntry(1, "bad", "song", 3, 2).validate()

    @unittest.skipUnless(shutil.which("ffmpeg"), "ffmpeg required")
    def test_decoded_music_range_preview_export(self):
        def run(args):
            result = subprocess.run(args, capture_output=True)
            self.assertEqual(result.returncode, 0, result.stderr.decode(errors="replace")[-3000:])
            return result.stdout

        def samples(path):
            raw = run(["ffmpeg", "-v", "error", "-i", str(path), "-vn", "-ac", "1", "-ar", "48000", "-f", "f32le", "-"])
            return memoryview(raw).cast("f")

        def rms(data, start, end):
            window = data[round(start * 48000):round(end * 48000)]
            return math.sqrt(sum(x*x for x in window) / len(window))

        with tempfile.TemporaryDirectory() as tmp:
            p = Path(tmp)
            source, song = p / "source.mp4", p / "song.wav"
            run(["ffmpeg", "-v", "error", "-y", "-f", "lavfi", "-i", "color=black:s=160x90:r=10:d=4",
                 "-c:v", "libx264", "-preset", "ultrafast", str(source)])
            with wave.open(str(song), "wb") as out:
                out.setparams((1, 2, 48000, 0, "NONE", "not compressed"))
                out.writeframes(b"".join(struct.pack("<h", 0 if n < 48000 else round(8000 * math.sin(2 * math.pi * 440 * n / 48000)))
                                         for n in range(4 * 48000)))
            music = MediaOverlaySettings(song, start_time=1.25, duration=1.5, has_visual=False,
                                        has_audio=True, seek_audio=True)
            plan = RenderPlan(source, p / "export.mp4", 0, 4, 4, 160, 90, "stretch",
                              source_has_audio=False, background_music=music,
                              encoder_settings={"video_encoder": "libx264", "preset_arg": "ultrafast"})
            plan = load_render_plan(save_render_plan(plan, p / "plan.json"))
            self.assertEqual(plan.background_music, music)
            run(build_ffmpeg_command(plan))
            preview = p / "preview.mp4"
            run(build_preview_command(replace(plan, output_path=preview), .5, 3))
            export_audio, preview_audio = samples(plan.output_path), samples(preview)
            self.assertGreater(rms(export_audio, .2, .4), .05)
            self.assertLess(rms(export_audio, 3, 3.3), .002)
            self.assertAlmostEqual(rms(export_audio, .7, .9), rms(preview_audio, .2, .4), delta=.01)
            self.assertLess(rms(preview_audio, 2.5, 2.8), .002)
