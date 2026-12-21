"""Attempt-scoped human build stop requests."""

from datetime import datetime, timezone
import os
import signal
import subprocess
import threading
import uuid


class BuildStopController:
    def __init__(self):
        self._lock = threading.Lock()
        self._target = {}
        self.event = None

    def begin(self, kind, attempt_id):
        with self._lock:
            self.event = threading.Event()
            self._target = {"token": uuid.uuid4().hex, "kind": kind,
                            "attempt_id": attempt_id, "stop_requested": False}
            return self.event

    def snapshot(self):
        with self._lock:
            return dict(self._target)

    def request(self, token):
        with self._lock:
            if not token or token != self._target.get("token") or self.event is None:
                return False, "Build changed or no build is active", {}
            if self.event.is_set():
                return True, "Stop already requested", dict(self._target)
            self._target.update({
                "stop_requested": True,
                "requested_by": "human",
                "reason": "human_request_stop",
                "requested_utc": datetime.now(timezone.utc).isoformat(
                    timespec="milliseconds").replace("+00:00", "Z"),
            })
            self.event.set()
            return True, "Human requested build stop", dict(self._target)

    def finish(self, event):
        with self._lock:
            if self.event is event:
                self.event = None
                self._target = {}


def watch_build_process(process, stop_event):
    """Stop only the subprocess tree created for this build."""
    done = threading.Event()
    if stop_event is None:
        return done, None

    def watch():
        while not done.wait(0.1):
            if process.poll() is not None:
                return
            if not stop_event.is_set():
                continue
            try:
                if os.name == "nt":
                    subprocess.run(
                        ["taskkill", "/F", "/T", "/PID", str(process.pid)],
                        stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                        timeout=5, creationflags=subprocess.CREATE_NO_WINDOW)
                else:
                    os.killpg(process.pid, signal.SIGKILL)
            except (OSError, subprocess.SubprocessError):
                pass
            if process.poll() is None:
                try:
                    process.kill()
                except OSError:
                    pass
            return

    thread = threading.Thread(target=watch, name="build-stop-watch", daemon=True)
    thread.start()
    return done, thread
