#!/usr/bin/env python3
"""Local coordinator readiness/capacity/version/Discord contract checks.

Starts only a local coordinator and a local webhook substitute. Never sends a
production Discord request. Set MIMITA_TEST_COORDINATOR_MUTATION on the
coordinator process to prove the checks fail for a broken implementation.
"""
from __future__ import annotations

import argparse
import json
import os
import socket
import subprocess
import sys
import threading
import time
import urllib.error
import urllib.request
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SERVER = ROOT / "coordinator-server" / "server.js"
VALID_SDP = "v=0\r\na=ice-ufrag:abcd\r\na=ice-pwd:0123456789abcdef0123456789abcdef\r\n"


def free_port() -> int:
    with socket.socket() as s:
        s.bind(("127.0.0.1", 0))
        return int(s.getsockname()[1])


class MockWebhook(BaseHTTPRequestHandler):
    posts: list[dict] = []

    def do_POST(self):
        length = int(self.headers.get("Content-Length", "0") or 0)
        raw = self.rfile.read(length)
        try:
            body = json.loads(raw.decode("utf-8"))
        except Exception:
            body = {"raw": raw.decode("utf-8", "replace")}
        MockWebhook.posts.append(body)
        self.send_response(204)
        self.end_headers()

    def log_message(self, *args):
        return


def post(base: str, path: str, body: dict, timeout: float = 5.0) -> dict:
    data = json.dumps(body).encode("utf-8")
    req = urllib.request.Request(base + path, data=data,
                                 headers={"Content-Type": "application/json"}, method="POST")
    with urllib.request.urlopen(req, timeout=timeout) as response:
        return json.loads(response.read().decode("utf-8"))


def wait_http(base: str, timeout: float = 10.0):
    end = time.time() + timeout
    while time.time() < end:
        try:
            post(base, "/api/coordinator/list", {}, timeout=1.0)
            return
        except Exception:
            time.sleep(0.1)
    raise RuntimeError("coordinator did not start")


def assert_true(condition: bool, message: str):
    if not condition:
        raise AssertionError(message)


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--out", default="")
    parser.add_argument("--mutation", default=os.environ.get(
        "MIMITA_TEST_COORDINATOR_MUTATION", ""))
    args = parser.parse_args()

    MockWebhook.posts = []
    webhook_port = free_port()
    webhook = ThreadingHTTPServer(("127.0.0.1", webhook_port), MockWebhook)
    threading.Thread(target=webhook.serve_forever, daemon=True).start()

    coord_port = free_port()
    env = dict(os.environ)
    env["COORDINATOR_PORT"] = str(coord_port)
    env["MIMITA_DISCORD_WEBHOOK_URL"] = f"http://127.0.0.1:{webhook_port}/hook"
    env["MIMITA_DISCORD_SERVER_ROLE_ID"] = "123456789012345678"
    env["MIMITA_TURN_SECRET"] = ""
    env["MIMITA_TEST_COORDINATOR_MUTATION"] = args.mutation
    proc = subprocess.Popen(["node", str(SERVER)], cwd=str(ROOT), env=env,
                            stdout=subprocess.DEVNULL, stderr=subprocess.STDOUT)
    base = f"http://127.0.0.1:{coord_port}"
    checks: list[dict] = []
    try:
        wait_http(base)

        def create_room(suffix: str, *, max_players=2, discord=True, protocol=56):
            r = post(base, "/api/coordinator/ice/host", {
                "host_session_id": "host-" + suffix,
                "ice_description": VALID_SDP,
                "server_name": "Probe " + suffix,
                "host_player_name": "Host",
                "map": "grasslands",
                "gamemode": "sandbox",
                "max_players": max_players,
                "password_protected": True,
                "discord_notification": discord,
                "protocol_version": protocol,
                "content_schema": "packet-registry-v1",
            })
            assert_true(bool(r.get("ok")), "room registration failed")
            return r

        def listed_codes():
            return [s["code"] for s in post(base, "/api/coordinator/list", {})["servers"]]

        room = create_room("ready")
        code = room["room_code"]
        before_ready_listed = code in listed_codes()
        assert_true(not before_ready_listed, "unready room must not be listed")
        checks.append({"check": "ready_not_listed", "ok": True})

        early = post(base, "/api/coordinator/ice/begin-join", {
            "room_code": code, "client_session_id": "early", "protocol_version": 56,
            "ice_description": VALID_SDP})
        assert_true(early.get("error") == "room-not-ready",
                    f"expected room-not-ready before ready, got {early}")
        checks.append({"check": "unready_begin_join_rejected", "ok": True})
        assert_true(len(MockWebhook.posts) == 0, "Discord posted before ready")
        checks.append({"check": "no_discord_before_ready", "ok": True})

        ready = post(base, "/api/coordinator/ice/ready", {
            "room_code": code, "host_session_id": room["host_session_id"]})
        assert_true(bool(ready.get("ok")), "ready failed")
        assert_true(code in listed_codes(), "ready room must be listed")
        checks.append({"check": "ready_listed", "ok": True})

        deadline = time.time() + 3.0
        while time.time() < deadline and len(MockWebhook.posts) < 1:
            time.sleep(0.05)
        time.sleep(0.2)
        assert_true(len(MockWebhook.posts) == 1,
                    f"expected exactly one Discord post, got {len(MockWebhook.posts)}")
        payload = MockWebhook.posts[0]
        assert_true("<@&123456789012345678>" in payload.get("content", ""),
                    "configured role mention missing")
        assert_true(payload.get("allowed_mentions", {}).get("roles") == ["123456789012345678"],
                    "allowed_mentions.roles must contain only the configured role")
        assert_true("<@everyone>" not in payload.get("content", ""), "unwanted everyone mention")
        checks.append({"check": "discord_once_with_optin_role", "ok": True})

        post(base, "/api/coordinator/ice/ready", {
            "room_code": code, "host_session_id": room["host_session_id"]})
        time.sleep(0.2)
        assert_true(len(MockWebhook.posts) == 1, "ready retry duplicated Discord post")
        checks.append({"check": "discord_deduped", "ok": True})

        # Capacity: host poll publishes players=2/max=2; begin-join must stay closed.
        post(base, "/api/coordinator/ice/host-poll", {
            "room_code": code, "host_session_id": room["host_session_id"], "players": 2})
        full = post(base, "/api/coordinator/ice/begin-join", {
            "room_code": code, "client_session_id": "full", "protocol_version": 56,
            "ice_description": VALID_SDP})
        assert_true(full.get("error") == "room-full", f"full room accepted begin-join: {full}")
        checks.append({"check": "full_rejected_before_ice", "ok": True})

        # Capacity room for version test.
        version_room = create_room("version", discord=False, protocol=56)
        vcode = version_room["room_code"]
        post(base, "/api/coordinator/ice/ready", {
            "room_code": vcode, "host_session_id": version_room["host_session_id"]})
        bad_version = post(base, "/api/coordinator/ice/begin-join", {
            "room_code": vcode, "client_session_id": "old", "protocol_version": 55,
            "ice_description": VALID_SDP})
        assert_true(bad_version.get("error") == "incompatible-version",
                    f"wrong protocol accepted begin-join: {bad_version}")
        checks.append({"check": "incompatible_version_rejected", "ok": True})

        # Disabled Discord opt-in must never post.
        disabled = create_room("nodiscord", discord=False)
        dcode = disabled["room_code"]
        post(base, "/api/coordinator/ice/ready", {
            "room_code": dcode, "host_session_id": disabled["host_session_id"]})
        time.sleep(0.2)
        assert_true(len(MockWebhook.posts) == 1, "disabled room sent Discord post")
        checks.append({"check": "discord_opt_off_no_post", "ok": True})

        result = {"ok": True, "mutation": args.mutation, "checks": checks,
                  "posts": len(MockWebhook.posts)}
    except Exception as error:
        result = {"ok": False, "mutation": args.mutation, "checks": checks,
                  "error": str(error), "posts": len(MockWebhook.posts)}
    finally:
        proc.terminate()
        try:
            proc.wait(timeout=3)
        except Exception:
            proc.kill()
        webhook.shutdown()
        webhook.server_close()

    text = json.dumps(result, indent=2)
    if args.out:
        Path(args.out).parent.mkdir(parents=True, exist_ok=True)
        Path(args.out).write_text(text + "\n", encoding="utf-8")
    print(text)
    return 0 if result["ok"] else 1


if __name__ == "__main__":
    sys.exit(main())
