"""Focused tests for agent-wake prompt delivery."""

from __future__ import annotations

import importlib.util
import os
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

ROOT = Path(__file__).resolve().parents[2]
if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))


def load_agent_wake():
    spec = importlib.util.spec_from_file_location(
        "mimita_agent_wake", ROOT / "devscripts" / "agent-wake.py")
    module = importlib.util.module_from_spec(spec)
    assert spec.loader is not None
    spec.loader.exec_module(module)
    return module


class WakePromptTests(unittest.TestCase):
    def setUp(self) -> None:
        self.module = load_agent_wake()
        self._saved_env = {
            key: os.environ.get(key)
            for key in ("MIMITA_WAKE_DISABLED", "MIMITA_AGENT_WAKE_ROOT")
        }
        os.environ.pop("MIMITA_WAKE_DISABLED", None)
        os.environ.pop("MIMITA_AGENT_WAKE_ROOT", None)

    def tearDown(self) -> None:
        for key, value in self._saved_env.items():
            if value is None:
                os.environ.pop(key, None)
            else:
                os.environ[key] = value

    def request(self, **overrides) -> dict:
        request = {
            "id": "wake-0123456789ab",
            "agent": "build-wait-reviewer",
            "issue": "issue-0123456789ab",
            "log_path": str(ROOT / ".dev" / "agent-wake" / "logs" / "x.log"),
            "prompt": "Review build/test wait issue issue-0123456789ab.",
        }
        request.update(overrides)
        return request

    def test_first_line_names_wake_agent_and_issue(self) -> None:
        request = self.request()
        first = self.module._prompt(request).splitlines()[0]
        self.assertIn("wake-0123456789ab", first)
        self.assertIn("build-wait-reviewer", first)
        self.assertIn("issue-0123456789ab", first)
        self.assertIn("task:", first)
        self.assertIn("x.prompt.txt", first)
        self.assertNotIn("bounded test activation", first)

    def test_first_line_recovers_context_when_issue_is_empty(self) -> None:
        request = self.request(
            issue="",
            prompt="New high-priority user context ctx-c6e9ba0bd914.\n\n"
                   "Acknowledge it after routing or repairing ownership.",
        )
        first = self.module._prompt(request).splitlines()[0]
        self.assertIn("context ctx-c6e9ba0bd914", first)
        self.assertIn("task: New high-priority user context", first)

    def test_full_prompt_requires_prior_mention_recognition(self) -> None:
        prompt = self.module._prompt(self.request())
        self.assertIn("Prior-mention recognition", prompt)
        self.assertIn("user_context_recurrence", prompt)
        self.assertIn("issue brief <id> --cold", prompt)
        self.assertIn("Same stable source_ref retries count once", prompt)
        self.assertIn("confirmed number of matching", prompt)
        self.assertIn("label the count uncertain", prompt)

    def test_full_prompt_still_contains_requested_work(self) -> None:
        request = self.request(
            prompt="X" * 400 + "\nRequested work marker")
        prompt = self.module._prompt(request)
        self.assertIn("Wake request: wake-0123456789ab", prompt)
        self.assertIn("Requested work:\n" + request["prompt"], prompt)

    def test_run_once_is_noop_when_paused(self) -> None:
        os.environ["MIMITA_WAKE_DISABLED"] = "1"
        result = self.module.run_once()
        self.assertEqual(len(result), 1)
        self.assertTrue(result[0]["disabled"])

    def test_launch_refuses_when_paused(self) -> None:
        os.environ["MIMITA_WAKE_DISABLED"] = "1"
        with self.assertRaises(self.module.WakePaused):
            self.module.launch(self.request())

    def test_add_request_refuses_when_paused(self) -> None:
        os.environ["MIMITA_WAKE_DISABLED"] = "1"
        with self.assertRaises(SystemExit):
            self.module.add_request(self.module.argparse.Namespace())

    def test_desktop_server_is_read_from_latest_main_log(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            log_dir = root / "logs" / "20261206T040831"
            log_dir.mkdir(parents=True)
            (log_dir / "main.log").write_text(
                "server:\n  url: 'http://127.0.0.1:28894',\n  port: '28894'\n",
                encoding="utf-8",
            )
            self.assertEqual(
                self.module._desktop_opencode_server_from_log(root),
                "http://127.0.0.1:28894",
            )

    def test_adapter_uses_desktop_cli_default_service_for_gui_visibility(self) -> None:
        desktop_cli = Path("C:/opencode-desktop/opencode-cli.exe")
        request = self.request(
            opencode_server="http://127.0.0.1:28894",
            prompt="Requested work",
        )
        with mock.patch.object(self.module, "_desktop_opencode_cli",
                               return_value=desktop_cli):
            command = self.module._adapter_command(
                request, "prompt", Path("prompt.txt"))
        self.assertEqual(Path(command[0]), desktop_cli)
        self.assertNotIn("--server", command)
        self.assertNotIn("--standalone", command)
        self.assertNotIn("--dir", command)
        self.assertNotIn("--attach", command)

    def test_adapter_falls_back_to_npm_attach(self) -> None:
        request = self.request(
            opencode_server="http://127.0.0.1:28894",
            prompt="Requested work",
        )
        with mock.patch.object(self.module, "_desktop_opencode_cli",
                               return_value=None), \
                mock.patch.object(self.module.shutil, "which",
                                  return_value="opencode"):
            command = self.module._adapter_command(
                request, "prompt", Path("prompt.txt"))
        self.assertIn("--attach", command)
        self.assertIn("http://127.0.0.1:28894", command)

    def test_dry_run_does_not_claim_request(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            path = Path(temporary) / "wake.json"
            request = self.request(
                _path=str(path),
                status="queued",
                attempts=0,
                claimed_utc="",
                launched_utc="",
                child_pid=0,
            )
            self.module.write_json(path, request)
            self.module.launch(request, dry_run=True)
            saved = self.module.read_json(path)
            self.assertEqual(saved["status"], "queued")
            self.assertEqual(saved["attempts"], 0)
            self.assertEqual(saved["child_pid"], 0)

    def test_tab_url_uses_new_session_and_bounded_prompt(self) -> None:
        request = self.request(surface="tab")
        prompt_path = ROOT / ".dev" / "agent-wake" / "logs" / "x.prompt.txt"
        url = self.module._tab_url(request, prompt_path)
        self.assertTrue(url.startswith("opencode://new-session?"))
        self.assertIn("directory=", url)
        self.assertIn("prompt=", url)
        self.assertIn("wake-0123456789ab", url)
        self.assertIn("x.prompt.txt", url)
        self.assertLess(len(url), 1500)
        self.assertNotIn("Requested+work", url)

    def test_tab_launch_opens_deep_link_without_child(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            path = Path(temporary) / "wake.json"
            request = self.request(
                _path=str(path),
                adapter="opencode",
                surface="tab",
                status="queued",
                attempts=0,
                child_pid=0,
                log_path=str(Path(temporary) / "wake.log"),
            )
            self.module.write_json(path, request)
            opened: list[str] = []
            with mock.patch.object(self.module, "_open_url",
                                   side_effect=opened.append), \
                    mock.patch.object(self.module, "append_event"):
                result = self.module.launch(request)
            saved = self.module.read_json(path)
            self.assertEqual(result["status"], "awaiting-send")
            self.assertEqual(saved["status"], "awaiting-send")
            self.assertEqual(saved["child_pid"], 0)
            self.assertTrue(saved["tab_url"].startswith(
                "opencode://new-session?"))
            self.assertEqual(len(opened), 1)

    def test_tab_dry_run_does_not_open_or_claim(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            path = Path(temporary) / "wake.json"
            request = self.request(
                _path=str(path),
                adapter="opencode",
                surface="tab",
                status="queued",
                attempts=0,
                log_path=str(Path(temporary) / "wake.log"),
            )
            self.module.write_json(path, request)
            with mock.patch.object(self.module, "_open_url") as opened:
                result = self.module.launch(request, dry_run=True)
            saved = self.module.read_json(path)
            self.assertTrue(result["dry_run"])
            self.assertIn("tab_url", result)
            opened.assert_not_called()
            self.assertEqual(saved["status"], "queued")
            self.assertEqual(saved["attempts"], 0)

    def test_reconcile_sessions_links_tab_request(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            path = Path(temporary) / "wake.json"
            request = self.request(
                _path=str(path),
                adapter="opencode",
                surface="tab",
                status="awaiting-send",
                tab_url="opencode://new-session?prompt=x",
            )
            self.module.write_json(path, request)
            rows = [{"id": "ses_test", "title": "MiMITA wake wake-0123456789ab",
                     "directory": str(ROOT)}]
            with mock.patch.object(self.module, "load_requests",
                                   return_value=[self.module.read_json(path)]), \
                    mock.patch.object(self.module, "_cached_session_rows",
                                      return_value=rows), \
                    mock.patch.object(self.module, "append_event") as event:
                result = self.module.reconcile_sessions()
            saved = self.module.read_json(path)
            self.assertEqual(saved["session_id"], "ses_test")
            self.assertEqual(saved["status"], "tab-linked")
            self.assertEqual(len(result), 1)
            event.assert_called_once()
            self.assertEqual(event.call_args.args[0], "wake.session")

    def test_stale_launched_with_session_is_delivered_not_retried(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            path = Path(temporary) / "wake.json"
            request = self.request(
                _path=str(path),
                status="launched",
                child_pid=999999999,
                session_id="ses_test",
            )
            self.module.write_json(path, request)
            with mock.patch.object(
                    self.module, "load_requests",
                    return_value=[self.module.read_json(path)]), \
                    mock.patch.object(self.module, "append_event") as event:
                result = self.module.reconcile_launched()
            saved = self.module.read_json(path)
            self.assertEqual(saved["status"], "delivered")
            self.assertIsNotNone(saved.get("delivered_utc"))
            self.assertEqual(len(result), 1)
            self.assertEqual(event.call_args.args[0], "wake.delivered")

    def test_pause_resume_status_roundtrip(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            os.environ["MIMITA_AGENT_WAKE_ROOT"] = str(
                Path(temporary) / "agent-wake")
            state = self.module.wake_state
            self.assertFalse(state.is_paused()[0])
            state.set_paused("unit-test", "pause roundtrip")
            paused, reason = state.is_paused()
            self.assertTrue(paused)
            self.assertEqual(reason, "pause roundtrip")
            info = self.module.status()
            self.assertTrue(info["paused"])
            self.assertIn("requests", info)
            state.clear_paused("unit-test")
            self.assertFalse(state.is_paused()[0])


if __name__ == "__main__":
    unittest.main()
