#!/usr/bin/env python3
"""Isolated real-client proof for social presence, counts and social join -> playable.

Starts a local mock website social service, local coordinator and pinned dev-loop
isolated runs. Never touches production Discord/website or other agents' runs.
"""
from __future__ import annotations

import argparse
import importlib.util
import json
import os
import subprocess
import sys
import threading
import time
import urllib.request
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DEV_LOOP = ROOT / "devscripts" / "dev-loop.py"
COORDINATOR = ROOT / "coordinator-server" / "server.js"

spec = importlib.util.spec_from_file_location("snj", ROOT / "devscripts" / "server-notice-join-test.py")
snj = importlib.util.module_from_spec(spec)
spec.loader.exec_module(snj)


class MockSocial:
    def __init__(self, target_room: str):
        self.target_room = target_room
        self.requests: list[dict] = []
        self.leases: dict[str, dict] = {}
        self.lock = threading.Lock()
        self.ref_token = "mock-join-ref-0001"
        outer = self

        class Handler(BaseHTTPRequestHandler):
            def log_message(self, *args):
                return

            def send_json(self, code: int, payload: dict):
                raw = json.dumps(payload).encode("utf-8")
                self.send_response(code)
                self.send_header("Content-Type", "application/json")
                self.send_header("Content-Length", str(len(raw)))
                self.end_headers()
                self.wfile.write(raw)

            def do_GET(self):
                auth = self.headers.get("Authorization", "")
                outer.requests.append({"method": "GET", "path": self.path, "has_auth": bool(auth)})
                if self.path.startswith("/api/social/counts"):
                    with outer.lock:
                        now = time.time()
                        online = len({v["identity"] for v in outer.leases.values()
                                      if v["expires"] > now and v["visibility"] == "visible"})
                    return self.send_json(200, {
                        "success": True, "online_players": online,
                        "as_of_utc": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
                        "freshness_ttl_ms": 45000, "authenticated": bool(auth)
                    })
                if self.path.startswith("/api/social/friends/presence"):
                    with outer.lock:
                        now = time.time()
                        online = len({v["identity"] for v in outer.leases.values()
                                      if v["expires"] > now and v["visibility"] == "visible"})
                    return self.send_json(200, {
                        "success": True, "online_players": online,
                        "mimita_friends_online": 1, "friends_playing_mimita": 1,
                        "as_of_utc": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
                        "freshness_ttl_ms": 45000, "authenticated": True,
                        "friends": [{
                            "id": 2, "username": "FriendHost", "display_name": "FriendHost",
                            "discord_linked": True, "discord_user_id": "999",
                            "online": True, "playing": True, "join_available": True,
                            "state": "playing", "map": "rl_arena", "gamemode": "vehicle_match",
                            "server_name": "Server Join Regression", "players": 1, "max_players": 8
                        }]
                    })
                if self.path.startswith("/api/social/discord/link"):
                    return self.send_json(200, {"success": True, "linked": False})
                return self.send_json(404, {"success": False})

            def do_POST(self):
                length = int(self.headers.get("Content-Length", "0") or 0)
                try:
                    body = json.loads(self.rfile.read(length) or b"{}")
                except Exception:
                    body = {}
                auth = self.headers.get("Authorization", "").replace("Bearer ", "")
                outer.requests.append({"method": "POST", "path": self.path, "body": body,
                                       "has_auth": bool(auth)})
                if self.path == "/api/social/guest":
                    return self.send_json(200, {"success": True, "guest_token": "guest-mock-token", "expires_in": 86400})
                if self.path == "/api/social/presence/heartbeat":
                    identity = "account:mock-1" if auth == "mock-account-token" else "guest:" + (auth or "none")
                    with outer.lock:
                        outer.leases[(identity, body.get("session_id", ""))] = {
                            "identity": identity, "state": body.get("state", "menu"),
                            "visibility": body.get("visibility", "visible"),
                            "expires": time.time() + 45.0, "body": body
                        }
                        online = len({v["identity"] for v in outer.leases.values()
                                      if v["expires"] > time.time() and v["visibility"] == "visible"})
                    return self.send_json(200, {"success": True, "online_players": online, "ttl_ms": 45000})
                if self.path == "/api/social/presence/leave":
                    with outer.lock:
                        for key in list(outer.leases):
                            if key[1] == body.get("session_id"):
                                outer.leases.pop(key, None)
                    return self.send_json(200, {"success": True})
                if self.path == "/api/social/join-references":
                    return self.send_json(200, {"success": True, "join_ref": outer.ref_token,
                                                "ref_id": "mockref1", "expires_in_ms": 120000,
                                                "refresh_after_ms": 60000})
                if self.path == "/api/social/join-references/revoke":
                    return self.send_json(200, {"success": True, "revoked": 0})
                if self.path in ("/api/social/join/resolve", "/api/social/join/request"):
                    return self.send_json(200, {
                        "success": True, "outcome": "accepted", "reason_code": "ok",
                        "room_code": outer.target_room, "server_name": "Server Join Regression",
                        "map": "rl_arena", "gamemode": "vehicle_match",
                        "password_protected": False, "players": 1, "max_players": 8,
                        "protocol_version": 0
                    })
                if self.path == "/api/social/discord/token":
                    return self.send_json(404, {"success": False, "success_code": "not_linked"})
                if self.path == "/api/social/discord/link":
                    return self.send_json(400, {"success": False, "error_code": "mock_link"})
                return self.send_json(404, {"success": False})

            def do_DELETE(self):
                outer.requests.append({"method": "DELETE", "path": self.path})
                return self.send_json(200, {"success": True, "unlinked": True})

        self.server = ThreadingHTTPServer(("127.0.0.1", 0), Handler)
        self.port = int(self.server.server_address[1])
        self.thread = threading.Thread(target=self.server.serve_forever, daemon=True)
        self.thread.start()

    @property
    def base(self):
        return f"http://127.0.0.1:{self.port}"

    def close(self):
        self.server.shutdown()
        self.server.server_close()


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--mode", choices=["guest", "discord", "friend"], default="discord")
    parser.add_argument("--mutation", default="")
    parser.add_argument("--build-id", default="")
    parser.add_argument("--game-generation", default="")
    parser.add_argument("--out", default="")
    parser.add_argument("--keep", action="store_true")
    parser.add_argument("--timeout", type=float, default=140.0)
    args = parser.parse_args()

    env = dict(os.environ)
    env["MIMITA_AGENT_ID"] = env.get("MIMITA_AGENT_ID", "social-play-test")
    if args.mutation:
        env["MIMITA_TEST_SOCIAL_MUTATION"] = args.mutation
    else:
        env.pop("MIMITA_TEST_SOCIAL_MUTATION", None)
    result = {"ok": False, "mode": args.mode, "mutation": args.mutation}
    coord_port = snj.free_port()
    coord_env = dict(env)
    coord_env["COORDINATOR_PORT"] = str(coord_port)
    coord_env.pop("MIMITA_DISCORD_WEBHOOK_URL", None)
    coord_env.pop("MIMITA_DISCORD_SERVER_ROLE_ID", None)
    target_run = watcher_run = ""
    coordinator = None
    mock = None
    target_room = ""
    try:
        mock = MockSocial("PENDING")
        env["MIMITA_SOCIAL_URL"] = mock.base
        env["MIMITA_DISCORD_PRESENCE_PROOF"] = "1"
        env["MIMITA_TEST_MUTE_AUDIO"] = "1"
        coordinator = subprocess.Popen(["node", str(COORDINATOR)], cwd=str(ROOT),
                                       env=coord_env, stdout=subprocess.DEVNULL,
                                       stderr=subprocess.STDOUT)
        base = f"http://127.0.0.1:{coord_port}"
        env["MIMITA_COORDINATOR_URL"] = base
        snj.wait_coordinator(base)
        pin = []
        if args.build_id:
            pin += ["--test-build-id", args.build_id]
        if args.game_generation:
            pin += ["--test-game-generation", str(args.game_generation)]

        if args.mode in ("discord", "friend"):
            target = snj.run_json([
                str(DEV_LOOP), "--start-test-run", "--json", "--test-headless",
                "--test-profile", "server-join-regression", "--test-launch-mode", "83",
                "--test-map", "rl_arena",
            ] + pin, env)
            target_run = target["run_id"]
            target_journal = Path(target["server_journal_path"])
            result["target_run"] = target_run
            result["target_journal"] = str(target_journal)
            reg = snj.wait_for(target_journal, "network.room.registered",
                               lambda r: bool(snj.fields(r).get("room_code")), timeout=35)
            target_room = str(snj.fields(reg).get("room_code") or "")
            mock.target_room = target_room
            result["target_room"] = target_room
            # Wait until listed/ready in coordinator.
            end = time.time() + 10
            while time.time() < end:
                if any(str(x.get("code")) == target_room for x in snj.coordinator_list(base)):
                    break
                time.sleep(0.1)

        if args.mode != "guest":
            env["MIMITA_SOCIAL_TEST_TOKEN"] = "mock-account-token"
        else:
            env.pop("MIMITA_SOCIAL_TEST_TOKEN", None)

        watcher = snj.run_json([
            str(DEV_LOOP), "--start-test-run", "--json", "--test-headless",
            "--test-profile", "rpg-grasslands", "--test-launch-mode", "82",
            "--test-map", "grasslands",
        ] + pin, env)
        watcher_run = watcher["run_id"]
        watcher_journal = Path(watcher["client_journal_path"])
        result["watcher_run"] = watcher_run
        result["watcher_journal"] = str(watcher_journal)
        result["social_base"] = mock.base
        snj.wait_for(watcher_journal, "network.client.join.playable", timeout=45)
        started = snj.wait_for(watcher_journal, "social.presence.session.started", timeout=30)
        result["presence_started"] = snj.fields(started)
        if args.mode == "guest":
            counts = snj.wait_for(watcher_journal, "social.presence.counts", timeout=30)
            result["counts_event"] = snj.fields(counts)
            # Wait for a second heartbeat to prove recurring lease updates.
            hb_before = len([r for r in mock.requests if r["path"] == "/api/social/presence/heartbeat"])
            end = time.time() + 22
            while time.time() < end:
                hb_now = len([r for r in mock.requests if r["path"] == "/api/social/presence/heartbeat"])
                if hb_now >= hb_before + 1:
                    break
                time.sleep(0.25)
            heartbeats = [r for r in mock.requests if r["path"] == "/api/social/presence/heartbeat"]
            result["heartbeat_requests"] = len(heartbeats)
            result["mock_leases"] = len(mock.leases)
            if len(heartbeats) < 2:
                raise AssertionError("client did not send recurring presence heartbeat")
            if not any(r.get("body", {}).get("state") == "playing" for r in heartbeats):
                raise AssertionError("client presence never reported playing state")
            result["ok"] = True
        else:
            friends = snj.wait_for(watcher_journal, "social.presence.counts", timeout=30,
                                   predicate=lambda r: snj.fields(r).get("mimita_friends_online") == 1)
            result["friends_counts_event"] = snj.fields(friends)
            if args.mode == "discord":
                snj.send_command(env, watcher_run, f"social joinref {mock.ref_token}")
            else:
                snj.send_command(env, watcher_run, "social joinfriend 2")
            requested = snj.wait_for(watcher_journal, "social.discord.join.requested", timeout=12)
            result["join_requested"] = snj.fields(requested)
            joiner = snj.wait_for(watcher_journal, "social.discord.join.result",
                                  predicate=lambda r: snj.fields(r).get("outcome") == "accepted", timeout=15)
            result["join_result"] = snj.fields(joiner)
            queued = snj.wait_for(watcher_journal, "network.client.join.queued",
                                  predicate=lambda r: snj.fields(r).get("source") in ("discord_join", "friend_join") and
                                  snj.fields(r).get("room_code") == target_room, timeout=10)
            result["join_queued"] = snj.fields(queued)
            jrid = snj.fields(queued).get("join_request_id")
            accepted = snj.wait_for(watcher_journal, "network.client.join.accepted",
                                    predicate=lambda r: snj.fields(r).get("join_request_id") == jrid, timeout=25)
            assigned = snj.fields(accepted).get("assigned_player_id")
            registered = snj.wait_for(target_journal, "network.server.player.registered",
                                      predicate=lambda r: snj.fields(r).get("room_code") == target_room and
                                      snj.fields(r).get("player_id") == assigned, timeout=12)
            result["registered_player"] = snj.fields(registered)
            playable = snj.wait_for(watcher_journal, "network.client.join.playable",
                                    predicate=lambda r: snj.fields(r).get("join_request_id") == jrid, timeout=30)
            result["playable_event"] = snj.fields(playable)
            result["ok"] = True
        result["first_failing_stage"] = ""
    except Exception as error:
        result["ok"] = False
        result["first_failing_stage"] = type(error).__name__
        result["error"] = str(error)
    finally:
        if not args.keep:
            for run_id in [target_run, watcher_run]:
                if run_id:
                    try:
                        subprocess.run([sys.executable, str(DEV_LOOP), "--stop-test-run", run_id],
                                       cwd=str(ROOT), env=env, capture_output=True, text=True, timeout=40)
                    except Exception:
                        pass
            if coordinator:
                coordinator.terminate()
                try:
                    coordinator.wait(timeout=3)
                except Exception:
                    coordinator.kill()
            if mock:
                mock.requests.append({"closed": True})
                mock.close()
    if mock:
        result["mock_request_count"] = len(mock.requests)
        result["mock_paths"] = sorted({r.get("path", "") for r in mock.requests})
    text = json.dumps(result, indent=2)
    if args.out:
        Path(args.out).parent.mkdir(parents=True, exist_ok=True)
        Path(args.out).write_text(text + "\n", encoding="utf-8")
    print(text)
    return 0 if result["ok"] else 1


if __name__ == "__main__":
    sys.exit(main())
