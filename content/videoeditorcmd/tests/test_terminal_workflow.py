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
