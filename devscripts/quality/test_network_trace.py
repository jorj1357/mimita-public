from __future__ import annotations

import importlib.util
import unittest
from pathlib import Path


MODULE_PATH = Path(__file__).resolve().parents[1] / "network_trace.py"
SPEC = importlib.util.spec_from_file_location("network_trace", MODULE_PATH)
assert SPEC and SPEC.loader
network_trace = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(network_trace)


def event(name: str, second: float, *, role: str = "client",
          process: str = "client", instance: str = "client-01",
          fields: dict | None = None, pid: int = 1) -> dict:
    return {
        "event": name,
        "t": second,
        "wall_time": f"2026-12-08T00:00:{int(second):02d}Z",
        "run_id": "join-test",
        "instance_id": instance,
        "process": process,
        "pid": pid,
        "fields": {"role": role, **(fields or {})},
    }


def successful_join() -> list[dict]:
    return [
        event("network.client.connect.requested", 1,
              fields={"server_address": "127.0.0.1:1357", "map": "arena"}),
        event("network.client.connect.preflight", 2),
        event("network.client.transport.ready", 3),
        event("network.client.hello.sent", 4),
        event("network.server.client-hello-accepted", 5,
              role="server", process="server", fields={"player_id": 1}),
        event("network.server.client-hello-welcome-send", 6,
              role="server", process="server", fields={"send_succeeded": True}),
        event("network.client.first-packet.received", 7,
              fields={"packet_type": 2}),
        event("network.client.join.accepted", 8),
        event("network.client.map.ready_sent", 9),
        event("network.server.map.ready_received", 10,
              role="server", process="server"),
        event("network.server.spawn.assigned", 11,
              role="server", process="server"),
        event("network.client.spawn.applied", 12),
    ]


class InitialJoinTraceTests(unittest.TestCase):
    def test_complete_legacy_welcome_join_passes(self) -> None:
        joins, errors = network_trace.validate_initial_joins(successful_join())
        self.assertEqual(errors, [])
        self.assertEqual(joins[0]["outcome"], "accepted")
        self.assertEqual(joins[0]["first_missing_stage"], "")

    def test_waiting_for_server_reports_first_missing_server_stage(self) -> None:
        records = successful_join()[:4]
        joins, errors = network_trace.validate_initial_joins(records)
        self.assertEqual(joins[0]["outcome"], "incomplete")
        self.assertEqual(joins[0]["first_missing_stage"], "server received request")
        self.assertIn("first missing stage: server received request", errors[0])

    def test_explicit_rejection_is_a_terminal_join_outcome(self) -> None:
        records = successful_join()[:4] + [
            event("network.server.join.rejected", 5, role="server", process="server"),
            event("network.client.join.rejected", 6,
                  fields={"reason_code": "server_full"}),
        ]
        joins, errors = network_trace.validate_initial_joins(records)
        self.assertEqual(joins[0]["outcome"], "rejected")
        self.assertEqual(errors, [])

    def test_non_acceptance_first_packet_does_not_count_as_join(self) -> None:
        records = successful_join()
        records[6] = event("network.client.first-packet.received", 7,
                           fields={"packet_type": 3})
        joins, errors = network_trace.validate_initial_joins(records)
        self.assertEqual(
            joins[0]["first_missing_stage"],
            "WELCOME or JOIN_ACCEPT packet (type 2 or 21)",
        )
        self.assertTrue(errors)

    def test_timeout_exposes_the_stage_that_was_waiting(self) -> None:
        records = successful_join()[:4] + [
            event("network.client.connect.timed-out", 5,
                  fields={"stage": "WaitJoinAccept", "reason_code": "connect_timeout"}),
        ]
        joins, _ = network_trace.validate_initial_joins(records)
        self.assertEqual(joins[0]["outcome"], "timed_out")
        self.assertEqual(joins[0]["timeout_stage"], "WaitJoinAccept")


class ServerCreationTraceTests(unittest.TestCase):
    def launch(self) -> dict:
        return event("network.gui-server.launch", 1,
                     fields={"server_pid": 42})

    def test_slow_server_creation_remains_in_progress_without_join_timeout(self) -> None:
        records = [
            self.launch(),
            event("network.room-code.wait.started", 2,
                  fields={"server_pid": 42}),
            event("server.startup.stage", 10, role="server", process="server",
                  instance="server-01", pid=42,
                  fields={"stage": "map_load", "result": "progress"}),
        ]
        phases, errors = network_trace.validate_local_server_startup_order(records)
        self.assertEqual(errors, [])
        self.assertEqual(phases[0]["phase"], "creating_room")

    def test_connect_after_server_readiness_passes(self) -> None:
        records = [
            self.launch(),
            event("network.server.local-gameplay-ready", 8, role="server",
                  process="server", instance="server-01", pid=42),
            event("network.client.connect.requested", 9,
                  fields={"server_address": "127.0.0.1:1357"}),
        ]
        phases, errors = network_trace.validate_local_server_startup_order(records)
        self.assertEqual(errors, [])
        self.assertEqual(phases[0]["phase"], "connecting")

    def test_connect_before_readiness_fails_with_first_ordering_error(self) -> None:
        records = [
            self.launch(),
            event("network.client.connect.requested", 2,
                  fields={"server_address": "127.0.0.1:1357"}),
            event("network.server.local-gameplay-ready", 8, role="server",
                  process="server", instance="server-01", pid=42),
        ]
        _, errors = network_trace.validate_local_server_startup_order(records)
        self.assertEqual(len(errors), 1)
        self.assertIn("before network.server.local-gameplay-ready", errors[0])


class SessionDamageTraceTests(unittest.TestCase):
    def test_leave_discards_damage_before_next_join(self) -> None:
        records = [
            event("network.client.disconnect.requested", 1),
            event("network.client.damage.queue.cleared", 2,
                  fields={"reason_code": "leave",
                          "local_entries_discarded": 2,
                          "remote_entries_discarded": 3}),
            event("network.client.connect.requested", 3),
        ]
        self.assertEqual(
            network_trace.validate_damage_queue_teardown(records), [])

    def test_missing_damage_discard_before_rejoin_fails(self) -> None:
        records = [
            event("network.client.disconnect.requested", 1),
            event("network.client.connect.requested", 3),
        ]
        errors = network_trace.validate_damage_queue_teardown(records)
        self.assertEqual(len(errors), 1)
        self.assertIn("damage.queue.cleared", errors[0])


if __name__ == "__main__":
    unittest.main()
