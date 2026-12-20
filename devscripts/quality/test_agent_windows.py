"""Focused checks for agent window placement and process attribution."""

import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "devscripts"))
sys.path.insert(0, str(ROOT))

from devscripts.dev_loop import agent_windows
from devscripts.dev_loop.dashboard_host import is_agent_server, is_hostable_client, server_output
from devscripts.dev_loop.parallel_test_runs import annotate_parallel_processes


class AgentWindowTests(unittest.TestCase):
    def test_container_only_accepts_verified_agent_processes(self):
        row = {"host_identity_verified": True, "process_started_utc": "started",
               "pid": 42, "launch_owner": "AI · test", "role": "client",
               "window_placement": {"result": "dashboard_pending"}}
        self.assertTrue(is_hostable_client(row))
        self.assertFalse(is_hostable_client({**row, "launch_owner": "human · dashboard"}))
        self.assertTrue(is_agent_server({**row, "role": "server"}))
        self.assertFalse(is_agent_server({**row, "role": "server", "host_identity_verified": False}))
        self.assertIn("outside", server_output(ROOT / "AGENTS.md"))

    def test_agent_policy_overrides_mode_environment_without_changing_human_video(self):
        env = {"MIMITA_AGENT_WINDOWED": "0", "MIMITA_SUPPRESS_WINDOW_FOCUS": "0"}
        agent_windows.apply_agent_policy(env, agent=True)
        self.assertEqual(env["MIMITA_AGENT_WINDOWED"], "1")
        self.assertEqual(env["MIMITA_SUPPRESS_WINDOW_FOCUS"], "1")
        self.assertEqual(env["MIMITA_AGENT_HEADLESS_GUI"], "1")
        agent_windows.apply_agent_policy(env, agent=False)
        self.assertEqual(env["MIMITA_AGENT_WINDOWED"], "0")

    def test_unnamed_managed_scenario_uses_container(self):
        row = {"host_identity_verified": True, "process_started_utc": "started",
               "pid": 42, "launch_owner": "unknown", "presentation_policy": "dashboard",
               "role": "client", "window_placement": {"result": "dashboard_pending"}}
        self.assertTrue(is_hostable_client(row))
        self.assertTrue(is_agent_server({**row, "role": "server"}))
        self.assertFalse(is_hostable_client({**row, "host_identity_verified": False}))
        self.assertFalse(is_hostable_client({**row, "presentation_policy": ""}))

    def test_dashboard_can_start_minimized(self):
        from devscripts.dev_loop.cli import create_parser
        self.assertTrue(create_parser().parse_args(["--dashboard", "--start-minimized"]).start_minimized)

    def test_only_real_glfw_windows_can_be_presented(self):
        self.assertTrue(agent_windows.is_game_window("GLFW30", "mimita.exe"))
        for class_name, title in (("GLFW30", "GLFW message window"),
                                  ("GLFW30", " glfw MESSAGE window "),
                                  ("GLFW30", ""), ("IME", "Default IME")):
            with self.subTest(class_name=class_name, title=title):
                self.assertFalse(agent_windows.is_game_window(class_name, title))

    def test_automatic_placement_avoids_primary(self):
        primary = {"device": "primary", "primary": True}
        secondary = {"device": "secondary", "primary": False}
        self.assertEqual(agent_windows.choose_display(
            [primary, secondary], "auto"), secondary)
        self.assertIsNone(agent_windows.choose_display([primary], "auto"))
        self.assertEqual(agent_windows.choose_display([primary], "auto", watch=True), primary)
        self.assertIsNone(agent_windows.choose_display([primary], "missing"))
        self.assertEqual(agent_windows.choose_display([primary], "primary"), primary)

    def test_attribution_requires_matching_process_identity(self):
        process = {"pid": 42, "executable": "mimita.exe",
                   "process_started_utc": "2026-12-19T12:00:00.123456Z"}
        run = {"run_id": "run", "agent": "agent", "purpose": "test",
               "instances": [{"pid": 42, "executable": "mimita.exe", "role": "client",
                              "process_started_utc": "2026-12-19T12:00:00.123Z"}]}
        self.assertEqual(annotate_parallel_processes([process], [run])[0]["launch_owner"],
                         "AI · agent")
        for changed in ({"pid": 43}, {"executable": "other.exe"},
                        {"process_started_utc": "2026-12-19T12:00:01.123456Z"}):
            row = {**process, **changed}
            self.assertNotIn("launch_owner", annotate_parallel_processes([row], [run])[0])


if __name__ == "__main__":
    unittest.main()
