from datetime import datetime, timezone
import json
import os
from pathlib import Path
import signal
import subprocess
import threading
import time
import uuid


def _utc_now():
    return datetime.now(timezone.utc).isoformat(timespec="milliseconds").replace("+00:00", "Z")


class BuildStopController:
    def __init__(self, root=None, sample_seconds=5.0):
        self._lock = threading.Lock()
        self.root = Path(root) if root is not None else None
        self.sample_seconds = sample_seconds
        self._target = {}
        self._progress = {}
        self._output = []
        self._context = {}
        self._done = None
        self._last_journal = ""
        self.event = None

    def _append(self, name, **fields):
        path = self._target.get("journal_path")
        if not path:
            return
        record = {"event": name, "time_utc": _utc_now(),
                  "attempt_id": self._target.get("attempt_id"),
                  "kind": self._target.get("kind"), **fields}
        try:
            destination = Path(path)
            destination.parent.mkdir(parents=True, exist_ok=True)
            with destination.open("a", encoding="utf-8", newline="\n") as stream:
                stream.write(json.dumps(record, separators=(",", ":")) + "\n")
        except OSError:
            # Evidence must not prevent a human from stopping a build.
            pass

    def _matching_progress(self):
        if self.root and self._target.get("kind") == "game-dll":
            try:
                data = json.loads((self.root / "build/game/progress.json").read_text(
                    encoding="utf-8"))
                if isinstance(data, dict) and data.get("build_attempt_id") == self._target.get("attempt_id"):
                    return data
            except (OSError, ValueError):
                pass
            return {}
        return dict(self._progress)

    def begin(self, kind, attempt_id, context=None):
        with self._lock:
            self.event = threading.Event()
            self._target = {"token": uuid.uuid4().hex, "kind": kind,
                            "attempt_id": attempt_id, "stop_requested": False}
            self._context = dict(context or {})
            self._progress = {}
            self._output = []
            self._done = threading.Event()
            if self.root:
                # The token also distinguishes repeated EXE builds of one generation.
                folder = self.root / ".dev/build-events" / self._target["token"]
                self._target["journal_path"] = str(folder / "events.jsonl")
                self._last_journal = self._target["journal_path"]
                self._append("build.started", context=self._context)
                threading.Thread(target=self._sample, args=(self._done,),
                                 name="build-evidence", daemon=True).start()
            return self.event

    def _sample(self, done):
        previous = None
        phase_since = time.monotonic()
        last_write = 0.0
        while not done.is_set():
            with self._lock:
                if done is not self._done or done.is_set():
                    return
                progress = self._matching_progress()
                key = tuple(str(progress.get(k) or "") for k in
                            ("phase", "subphase", "current", "completed", "compiled", "skipped"))
                now = time.monotonic()
                if key != previous:
                    previous = key
                    phase_since = now
                    changed = True
                else:
                    changed = False
                if changed or now - last_write >= 30:
                    summary = {k: progress.get(k) for k in (
                        "phase", "subphase", "status", "updated_utc", "elapsed_s",
                        "current", "completed", "total", "compiled", "skipped",
                        "failed", "linker", "link_reason", "subphase_elapsed_ms")
                        if k in progress}
                    self._append("build.progress", progress=summary,
                                 unchanged_seconds=round(now - phase_since, 1),
                                 long_phase_warning=(summary.get("phase") in ("link", "linking")
                                                     and now - phase_since >= 120))
                    last_write = now
            done.wait(self.sample_seconds)

    def progress(self, progress):
        with self._lock:
            if self._target.get("kind") == "exe":
                self._progress = dict(progress)

    def output(self, line):
        with self._lock:
            if self._target:
                self._output.append(str(line).rstrip()[-1000:])
                del self._output[:-20]

    def snapshot(self):
        with self._lock:
            return dict(self._target) if self._target else {"last_journal_path": self._last_journal}

    def request(self, token):
        with self._lock:
            if not token or token != self._target.get("token") or self.event is None:
                return False, "Build changed or no build is active", {}
            if self.event.is_set():
                return True, "Stop already requested", dict(self._target)
            self._target.update({
                "stop_requested": True, "requested_by": "human",
                "reason": "human_request_stop", "requested_utc": _utc_now(),
            })
            self._append("build.stop-requested", request=dict(self._target),
                         context=self._context, progress=self._matching_progress(),
                         output_tail=list(self._output))
            self.event.set()
            return True, "Human requested build stop", dict(self._target)

    def finish(self, event):
        with self._lock:
            if self.event is event:
                if self._done:
                    self._done.set()
                self._append("build.ended", stop_requested=bool(event and event.is_set()))
                self.event = None
                self._target = {}
                self._done = None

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
