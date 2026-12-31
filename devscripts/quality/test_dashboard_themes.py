import json
import struct
from pathlib import Path
from types import SimpleNamespace
import tempfile
import unittest
from unittest.mock import patch

from devscripts.dev_loop import gui
from devscripts.dev_loop.dashboard_host import ClientHost, is_hostable_client, same_process_identity


class DashboardThemeTests(unittest.TestCase):
    def test_presets_and_font_scale(self):
        presets = gui._theme_presets()
        self.assertEqual([p["id"] for p in presets[:2]], ["black-red", "dark-blue"])
        self.assertEqual(presets[0]["colors"]["BLACK"], "#000000")
        self.assertEqual(presets[0]["colors"]["RED"], "#ff0000")
        with patch.object(gui, "FONT_SCALE", 1.5):
            self.assertEqual(gui._scaled_size(10), 15)
        self.assertTrue(gui.DASHBOARD_ICON.is_file())
        self.assertTrue(gui.DASHBOARD_ICON.with_suffix(".png").is_file())

    def test_dashboard_icon_is_a_windows_ico(self):
        header = gui.DASHBOARD_ICON.read_bytes()[:6]
        reserved, kind, count = struct.unpack("<HHH", header)
        self.assertEqual((reserved, kind), (0, 1))
        self.assertGreater(count, 1)
        self.assertEqual(gui.DASHBOARD_ICON.with_suffix(".png").read_bytes()[:8],
                         b"\x89PNG\r\n\x1a\n")

    def test_invalid_theme_file_recovers(self):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "themes.json"
            path.write_text(json.dumps({"themes": [{"id": "broken", "colors": {}}]}),
                            encoding="utf-8")
            with patch.object(gui, "THEME_PATH", path):
                self.assertEqual(gui._theme_presets()[0]["id"], "black-red")

    def test_host_only_accepts_marked_ai_clients(self):
        client = {"pid": 42, "role": "client", "host_identity_verified": True,
                  "process_started_utc": "2026-12-19T12:00:00.000Z",
                  "launch_owner": "AI · agent", "window_placement": {"result": "dashboard_pending"}}
        self.assertTrue(is_hostable_client(client))
        for changes in ({"role": "server"}, {"launch_owner": "human · dashboard"},
                        {"process_started_utc": ""}, {"host_identity_verified": False}, {"window_placement": {}},
                        {"window_placement": {"result": "hidden"}}):
            with self.subTest(changes=changes):
                self.assertFalse(is_hostable_client({**client, **changes}))

    def test_reused_pid_identity_is_rejected(self):
        process = {"pid": 42, "executable": "mimita.exe",
                   "process_started_utc": "2026-12-19T12:00:00.123Z"}
        self.assertTrue(same_process_identity(process, process))
        self.assertFalse(same_process_identity(process, {
            **process, "process_started_utc": "2026-12-19T12:00:01.123Z"}))
        self.assertFalse(same_process_identity(process, {**process, "executable": "other.exe"}))

    def test_attach_compares_start_time_at_launcher_precision(self):
        identity = {"executable": "mimita.exe", "process_started_utc": "2026-12-19T12:00:00.123Z"}
        host = ClientHost()
        with patch.dict("sys.modules", {"devscripts.dev_loop.parallel_test_runs":
                                        SimpleNamespace(_process_identity=lambda pid: identity)}), \
             patch.object(host, "_api", return_value=None), \
             patch.object(host, "_find", side_effect=OSError("window lookup reached")):
            with self.assertRaisesRegex(OSError, "window lookup reached"):
                host.attach(42, "2026-12-19T12:00:00.123456Z", 0, 1, 1)
            with self.assertRaisesRegex(OSError, "Client process identity changed"):
                host.attach(42, "2026-12-19T12:00:00.124000Z", 0, 1, 1)


if __name__ == "__main__":
    unittest.main()
