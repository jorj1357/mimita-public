"""R-DASHBOARD-BUILD-REQUEST-01: bounded control retries before dispatch."""
from __future__ import annotations

import datetime
import json
import os
from pathlib import Path
import socket
import time
import uuid
from .control_transport import receive_control_message

JOURNAL = Path(__file__).resolve().parents[2] / ".dev" / "build-control-attempts.jsonl"


def utc_stamp():
    return datetime.datetime.now(datetime.timezone.utc).isoformat(timespec="milliseconds").replace("+00:00", "Z")


def append_event(event):
    """One append per record, shared by the CLI, daemon and dashboard."""
    try:
        JOURNAL.parent.mkdir(parents=True, exist_ok=True)
        data = (json.dumps(event, ensure_ascii=True) + "\n").encode("utf-8")
        fd = os.open(JOURNAL, os.O_WRONLY | os.O_CREAT | os.O_APPEND | getattr(os, "O_BINARY", 0), 0o600)
        try:
            os.write(fd, data)
        finally:
            os.close(fd)
    except OSError:
        pass


def recent_events(limit=100):
    try:
        with JOURNAL.open("rb") as stream:
            stream.seek(0, 2)
            size = stream.tell()
            stream.seek(max(0, size - 131072))
            if size > 131072:
                stream.readline()
            lines = stream.read().splitlines()
        result = []
        for line in lines:
            try:
                item = json.loads(line)
                if isinstance(item, dict):
                    result.append(item)
            except (ValueError, UnicodeError):
                continue
        return result[-limit:]
    except OSError:
        return []


def record_result(request, status, reason):
    if not request.get("build_control_attempt"):
        return
    try:
        attempt_time = datetime.datetime.fromisoformat(
            request["build_control_attempt_utc"].replace("Z", "+00:00"))
        elapsed = max(0, (datetime.datetime.now(datetime.timezone.utc) - attempt_time).total_seconds())
    except (KeyError, ValueError, TypeError):
        elapsed = None
    append_event({
        "event": "build.control.result", "utc": utc_stamp(),
        "attempt_utc": request.get("build_control_attempt_utc"),
        "attempt": request.get("build_control_attempt"),
        "request_id": request.get("request_id"), "action": request.get("action"),
        "status": status, "reason": str(reason)[:1000],
        "elapsed_s": round(elapsed, 3) if elapsed is not None else None,
    })


class BuildControlRetry:
    def __init__(self, action, request_id=None, *, sleep=time.sleep, connect=socket.create_connection):
        self.action = action
        self.request_id = request_id or "build-control-" + uuid.uuid4().hex[:12]
        self.attempt = 0
        self.attempt_utc = ""
        self.started = 0.0
        self.sleep = sleep
        self.connect = connect

    def event(self, status, reason=""):
        append_event({
            "event": "build.control." + ("attempt" if status == "attempting" else
                                       "acknowledged" if status == "acknowledged" else "result"),
            "utc": utc_stamp(), "attempt_utc": self.attempt_utc,
            "attempt": self.attempt, "request_id": self.request_id,
            "action": self.action, "status": status, "reason": str(reason)[:1000],
            "elapsed_s": round(max(0, time.monotonic() - self.started), 3),
        })

    def begin(self):
        if self.attempt:
            self.sleep(min(8, 2 ** (self.attempt - 1)))
        self.attempt += 1
        self.attempt_utc = utc_stamp()
        self.started = time.monotonic()
        self.event("attempting")

    def prepare(self, prepare):
        while self.attempt < 5:
            self.begin()
            current = prepare()
            if current and current.get("control_port") and current.get("control_token"):
                return current
            self.event("retrying" if self.attempt < 5 else "unavailable",
                       "Daemon control endpoint unavailable before sending")
        return None

    def send(self, current, payload, refresh):
        while self.attempt <= 5:
            current = current or {}
            port, token = current.get("control_port"), current.get("control_token")
            try:
                if not port or not token:
                    raise OSError("missing control endpoint")
                connection = self.connect(("127.0.0.1", int(port)), timeout=5)
            except (OSError, ValueError) as error:
                self.event("retrying" if self.attempt < 5 else "unavailable", str(error))
                if self.attempt >= 5:
                    return None
                self.begin()
                current = refresh()
                continue
            request = dict(payload, token=token, request_id=self.request_id,
                           build_control_attempt=self.attempt,
                           build_control_attempt_utc=self.attempt_utc)
            try:
                with connection:
                    connection.sendall((json.dumps(request) + "\n").encode("utf-8"))
                    response = receive_control_message(connection)
            except (OSError, ValueError, UnicodeError) as error:
                self.event("unknown", "Request may have been sent; check daemon status: " + str(error))
                return None
            self.event("acknowledged" if response.get("accepted") else "rejected",
                       response.get("error") or response.get("message") or
                       ("Queued by daemon" if response.get("accepted") else "Daemon rejected request"))
            return response
        return None
