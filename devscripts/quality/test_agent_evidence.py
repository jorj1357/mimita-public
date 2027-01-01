import json
import tempfile
import unittest
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[2]
if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))

from devscripts.dev_loop.evidence_packet import build_packet


def event(name, fields=None, corr="", line=1, tick=0, wall="2026-12-31T00:00:00.000Z"):
    return {"event": name, "event_id": f"E{line}", "correlation_id": corr, "fields": fields or {},
            "tick": tick, "client_tick": 0, "wall_time": wall, "seq": line}


class EvidencePacketTests(unittest.TestCase):
    def _run(self, root: Path, client_events, screenshots=()):
        run = root / "run"
        (run / "client-01").mkdir(parents=True)
        (run / "run.json").write_text(json.dumps({
            "run_id": "run1", "status": "running",
            "build_identity": {"game_generation": 99, "game_dll_sha256": "abc"},
            "instances": [{"instance_id": "client-01", "role": "client", "pid": 1}],
        }), encoding="utf-8")
        with (run / "client-01" / "events.jsonl").open("w", encoding="utf-8") as handle:
            for line, record in enumerate(client_events, 1):
                record.setdefault("seq", line)
                handle.write(json.dumps(record) + "\n")
        if screenshots:
            shots = run / "client-01" / "screenshots"
            shots.mkdir()
            for name, tick in screenshots:
                png = shots / f"{name}.png"
                png.write_bytes(b"not-an-image")
                (shots / f"{name}.json").write_text(json.dumps({
                    "result": "captured", "captured_tick": tick, "png": str(png),
                    "journal_path": str(run / "client-01" / "events.jsonl"),
                }), encoding="utf-8")
        return run

    def test_click_requires_owner_and_visible_sample(self):
        with tempfile.TemporaryDirectory() as tmp:
            events = [
                event("dev-loop.command.delivered", {"command": "agent.gui_button a click"}, "c1", 1),
                event("terminal.command.received", {"command": "agent.gui_button", "arguments": ["a", "click"]}, "c1", 2),
                event("agent.gui.button", {"element_id": "a", "operation": "click"}, "c1", 3),
                event("gui.button.clicked", {"widget_id": "a"}, "other", 4, tick=51),
                event("terminal.command.received", {"command": "other"}, "c2", 5, wall="2026-12-31T00:00:02.000Z"),
            ]
            run = self._run(Path(tmp), events, [("shot", 60)])
            packet = build_packet(run, [{"id": "click", "command": "agent.gui_button a click",
                                         "correlation_id": "c1", "visible": True}])
            step = packet["steps"][0]
            self.assertEqual(step["verdict"], "evidenced")
            self.assertEqual(step["stages"]["consumed"]["evidence"][0]["event"], "gui.button.clicked")
            self.assertEqual(step["stages"]["visible"]["status"], "present")

    def test_missing_widget_fails_at_delivery(self):
        with tempfile.TemporaryDirectory() as tmp:
            events = [
                event("dev-loop.command.delivered", {"command": "agent.gui_button missing click"}, "c1", 1),
                event("terminal.command.received", {"command": "agent.gui_button", "arguments": ["missing", "click"]}, "c1", 2),
                event("agent.gui.button.failed", {"element_id": "missing"}, "c1", 3),
            ]
            run = self._run(Path(tmp), events)
            step = build_packet(run)["steps"][0]
            self.assertEqual(step["verdict"], "failed")
            self.assertEqual(step["first_missing_stage"], "delivered")
            self.assertEqual(step["failure_reason"], "target_missing")

    def test_prior_state_event_is_not_current_state_change(self):
        with tempfile.TemporaryDirectory() as tmp:
            events = [
                event("editor.project.saved", {"result": "old"}, "", 1, wall="2026-12-31T00:00:00.000Z"),
                event("dev-loop.command.delivered", {"command": "editor save"}, "c1", 2, wall="2026-12-31T00:00:01.000Z"),
                event("terminal.command.received", {"command": "editor", "arguments": ["save"]}, "c1", 3, wall="2026-12-31T00:00:01.000Z"),
                event("terminal.command.resolved", {"command": "editor"}, "c1", 4, wall="2026-12-31T00:00:01.000Z"),
            ]
            run = self._run(Path(tmp), events)
            step = build_packet(run, [{"id": "save", "command": "editor save", "correlation_id": "c1",
                                       "expect": {"consumed": ["editor.request.completed"],
                                                  "state_changed": ["editor.project.saved"]}}])["steps"][0]
            self.assertEqual(step["verdict"], "failed")
            self.assertEqual(step["first_missing_stage"], "consumed")

    def test_truncated_long_command_evidence_keeps_correlation_stages(self):
        with tempfile.TemporaryDirectory() as tmp:
            events = [
                event("dev-loop.command.delivered", {"truncated": True, "original_bytes": 30984,
                                                     "event": "dev-loop.command.delivered"}, "c-long", 1),
                event("terminal.command.received", {"truncated": True, "original_bytes": 30984,
                                                    "event": "terminal.command.received"}, "c-long", 2),
                event("terminal.command.resolved", {"truncated": True, "original_bytes": 30984,
                                                    "event": "terminal.command.resolved"}, "c-long", 3),
                event("terminal.command.completed", {"command": "worldproject",
                                                     "request_id": "c-long", "success": True}, "c-long", 4),
            ]
            run = self._run(Path(tmp), events)
            step = build_packet(run, [{
                "id": "long-save",
                "command": "worldproject script-save tdm-luau tdm-client scripts/tdm-client.luau -- source",
                "correlation_id": "c-long",
            }])["steps"][0]
            self.assertEqual(step["verdict"], "evidenced")
            self.assertEqual(step["stages"]["requested"]["status"], "present")
            self.assertEqual(step["stages"]["delivered"]["status"], "present")

    def test_move_requires_final_displacement(self):
        with tempfile.TemporaryDirectory() as tmp:
            events = [
                event("dev-loop.command.delivered", {"command": "agent.move 1 0 30"}, "m1", 1),
                event("terminal.command.received", {"command": "agent.move", "arguments": ["1", "0", "30"]}, "m1", 2),
                event("agent.move.applied", {"phase": "start", "player_position": [0, 0, 0]}, "m1", 3, tick=10),
                event("agent.move.applied", {"phase": "end", "player_position": [3, 4, 0]}, "m1", 4, tick=40),
            ]
            run = self._run(Path(tmp), events)
            step = build_packet(run, [{"id": "move", "command": "agent.move 1 0 30",
                                       "correlation_id": "m1"}])["steps"][0]
            self.assertEqual(step["verdict"], "evidenced")
            self.assertEqual(step["stages"]["state_changed"]["status"], "present")
            self.assertAlmostEqual(step["stages"]["state_changed"]["displacement_m"], 5.0)


if __name__ == "__main__":
    unittest.main()
