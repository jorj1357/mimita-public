"""Dev-loop-owned background script jobs.

The root dev-loop daemon is the only process owner. Each job runs in its own
Windows Job Object with a hidden console; descendants inherit both the job and
the invisible console, so nested Python or helper processes stay windowless
and are stopped with the job. stdout and stderr are combined into a persisted
log and mirrored through the daemon status for the dashboard.
"""

from __future__ import annotations

import ctypes
import datetime
import json
import os
import re
import subprocess
import sys
import threading
import time
import uuid
from collections import deque
from pathlib import Path

from .process import hidden_creationflags, hidden_startupinfo

CREATE_SUSPENDED = 0x00000004
CREATE_NEW_PROCESS_GROUP = 0x00000200
JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE = 0x00002000
JOB_OBJECT_EXTENDED_LIMIT_INFORMATION_CLASS = 9
JOB_OBJECT_BASIC_PROCESS_ID_LIST_CLASS = 3
ACTIVE_STATUSES = {"starting", "running", "stopping"}
TERMINAL_STATUSES = {"exited", "failed", "stopped", "orphaned"}
TAIL_LINES = 40
MAX_JOBS = 24
JOB_ID_RE = re.compile(r"^job-[A-Za-z0-9_.-]+$")


def _utc_now() -> str:
    return datetime.datetime.now(datetime.timezone.utc).isoformat(
        timespec="milliseconds").replace("+00:00", "Z")


def _process_identity(pid: int) -> dict:
    """Return executable and process-start identity for a PID (Windows)."""
    if os.name != "nt" or pid <= 0:
        return {}
    class FileTime(ctypes.Structure):
        _fields_ = [("low", ctypes.c_ulong), ("high", ctypes.c_ulong)]

    try:
        kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
        kernel32.OpenProcess.argtypes = [ctypes.c_ulong, ctypes.c_int, ctypes.c_ulong]
        kernel32.OpenProcess.restype = ctypes.c_void_p
        kernel32.QueryFullProcessImageNameW.argtypes = [
            ctypes.c_void_p, ctypes.c_ulong, ctypes.c_wchar_p,
            ctypes.POINTER(ctypes.c_ulong)]
        kernel32.QueryFullProcessImageNameW.restype = ctypes.c_int
        kernel32.GetProcessTimes.argtypes = [
            ctypes.c_void_p, ctypes.POINTER(FileTime), ctypes.POINTER(FileTime),
            ctypes.POINTER(FileTime), ctypes.POINTER(FileTime)]
        kernel32.GetProcessTimes.restype = ctypes.c_int
        kernel32.CloseHandle.argtypes = [ctypes.c_void_p]
        kernel32.CloseHandle.restype = ctypes.c_int

        handle = kernel32.OpenProcess(0x1000, 0, int(pid))
        if not handle:
            return {}
        try:
            image = ctypes.create_unicode_buffer(32768)
            size = ctypes.c_ulong(len(image))
            created = FileTime()
            exited = FileTime()
            kernel = FileTime()
            user = FileTime()
            if not kernel32.QueryFullProcessImageNameW(
                    handle, 0, image, ctypes.byref(size)):
                return {}
            if not kernel32.GetProcessTimes(
                    handle, ctypes.byref(created), ctypes.byref(exited),
                    ctypes.byref(kernel), ctypes.byref(user)):
                return {}
            ticks = (int(created.high) << 32) | int(created.low)
            started = (datetime.datetime(1601, 1, 1, tzinfo=datetime.timezone.utc)
                       + datetime.timedelta(microseconds=ticks // 10))
            return {
                "executable": image.value,
                "process_started_utc": started.isoformat(
                    timespec="milliseconds").replace("+00:00", "Z"),
            }
        finally:
            kernel32.CloseHandle(handle)
    except (AttributeError, OSError, TypeError, ValueError):
        return {}


def _pid_alive(pid: int) -> bool:
    if pid <= 0:
        return False
    if os.name != "nt":
        try:
            os.kill(pid, 0)
            return True
        except OSError:
            return False
    kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
    kernel32.OpenProcess.argtypes = [ctypes.c_ulong, ctypes.c_int, ctypes.c_ulong]
    kernel32.OpenProcess.restype = ctypes.c_void_p
    kernel32.GetExitCodeProcess.argtypes = [
        ctypes.c_void_p, ctypes.POINTER(ctypes.c_ulong)]
    kernel32.GetExitCodeProcess.restype = ctypes.c_int
    kernel32.CloseHandle.argtypes = [ctypes.c_void_p]
    handle = kernel32.OpenProcess(0x1400, 0, int(pid))
    if not handle:
        return False
    try:
        code = ctypes.c_ulong(0)
        if not kernel32.GetExitCodeProcess(handle, ctypes.byref(code)):
            return False
        return code.value == 259
    finally:
        kernel32.CloseHandle(handle)


if os.name == "nt":
    class _JOBOBJECT_BASIC_LIMIT_INFORMATION(ctypes.Structure):
        _fields_ = [
            ("PerProcessUserTimeLimit", ctypes.c_longlong),
            ("PerJobUserTimeLimit", ctypes.c_longlong),
            ("LimitFlags", ctypes.c_ulong),
            ("MinimumWorkingSetSize", ctypes.c_size_t),
            ("MaximumWorkingSetSize", ctypes.c_size_t),
            ("ActiveProcessLimit", ctypes.c_ulong),
            ("Affinity", ctypes.c_size_t),
            ("PriorityClass", ctypes.c_ulong),
            ("SchedulingClass", ctypes.c_ulong),
        ]

    class _IO_COUNTERS(ctypes.Structure):
        _fields_ = [
            (name, ctypes.c_ulonglong) for name in (
                "ReadOperationCount", "WriteOperationCount", "OtherOperationCount",
                "ReadTransferCount", "WriteTransferCount", "OtherTransferCount")
        ]

    class _JOBOBJECT_EXTENDED_LIMIT_INFORMATION(ctypes.Structure):
        _fields_ = [
            ("BasicLimitInformation", _JOBOBJECT_BASIC_LIMIT_INFORMATION),
            ("IoInfo", _IO_COUNTERS),
            ("ProcessMemoryLimit", ctypes.c_size_t),
            ("JobMemoryLimit", ctypes.c_size_t),
            ("PeakProcessMemoryUsed", ctypes.c_size_t),
            ("PeakJobMemoryUsed", ctypes.c_size_t),
        ]


class WindowsJob:
    """Owned Windows Job Object; closing it kills every remaining process."""

    def __init__(self) -> None:
        if os.name != "nt":
            self.handle = None
            return
        self.kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
        self.kernel32.CreateJobObjectW.argtypes = [
            ctypes.c_void_p, ctypes.c_wchar_p]
        self.kernel32.CreateJobObjectW.restype = ctypes.c_void_p
        self.kernel32.SetInformationJobObject.argtypes = [
            ctypes.c_void_p, ctypes.c_int, ctypes.c_void_p, ctypes.c_ulong]
        self.kernel32.SetInformationJobObject.restype = ctypes.c_int
        self.kernel32.AssignProcessToJobObject.argtypes = [
            ctypes.c_void_p, ctypes.c_void_p]
        self.kernel32.AssignProcessToJobObject.restype = ctypes.c_int
        self.kernel32.TerminateJobObject.argtypes = [
            ctypes.c_void_p, ctypes.c_ulong]
        self.kernel32.TerminateJobObject.restype = ctypes.c_int
        self.kernel32.QueryInformationJobObject.argtypes = [
            ctypes.c_void_p, ctypes.c_int, ctypes.c_void_p, ctypes.c_ulong,
            ctypes.POINTER(ctypes.c_ulong)]
        self.kernel32.QueryInformationJobObject.restype = ctypes.c_int
        self.kernel32.CloseHandle.argtypes = [ctypes.c_void_p]
        self.kernel32.CloseHandle.restype = ctypes.c_int

        self.handle = self.kernel32.CreateJobObjectW(None, None)
        if not self.handle:
            raise OSError(ctypes.get_last_error(), "CreateJobObjectW failed")
        info = _JOBOBJECT_EXTENDED_LIMIT_INFORMATION()
        info.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE
        if not self.kernel32.SetInformationJobObject(
                self.handle, JOB_OBJECT_EXTENDED_LIMIT_INFORMATION_CLASS,
                ctypes.byref(info), ctypes.sizeof(info)):
            error = ctypes.get_last_error()
            self.kernel32.CloseHandle(self.handle)
            self.handle = None
            raise OSError(error, "SetInformationJobObject failed")

    def assign(self, process_handle: int) -> None:
        if not self.handle or os.name != "nt":
            return
        if not self.kernel32.AssignProcessToJobObject(
                self.handle, ctypes.c_void_p(int(process_handle))):
            raise OSError(ctypes.get_last_error(), "AssignProcessToJobObject failed")

    def terminate(self, exit_code: int = 1) -> None:
        if self.handle and os.name == "nt":
            self.kernel32.TerminateJobObject(self.handle, int(exit_code))

    def process_ids(self) -> list[int]:
        if not self.handle or os.name != "nt":
            return []
        max_pids = 256
        raw = (ctypes.c_byte * (8 + ctypes.sizeof(ctypes.c_size_t) * max_pids))()
        ctypes.cast(raw, ctypes.POINTER(ctypes.c_ulong))[0] = max_pids
        returned = ctypes.c_ulong(0)
        ok = self.kernel32.QueryInformationJobObject(
            self.handle, JOB_OBJECT_BASIC_PROCESS_ID_LIST_CLASS,
            ctypes.byref(raw), ctypes.sizeof(raw), ctypes.byref(returned))
        if not ok:
            return []
        count = min(int(ctypes.cast(
            ctypes.addressof(raw) + 4,
            ctypes.POINTER(ctypes.c_ulong))[0]), max_pids)
        values = ctypes.cast(
            ctypes.addressof(raw) + 8,
            ctypes.POINTER(ctypes.c_size_t))
        return [int(values[index]) for index in range(count)]

    def close(self) -> None:
        if self.handle and os.name == "nt":
            self.kernel32.CloseHandle(self.handle)
        self.handle = None


def _resume_process(process_handle: int) -> None:
    if os.name != "nt":
        return
    ntdll = ctypes.WinDLL("ntdll")
    ntdll.NtResumeProcess.argtypes = [ctypes.c_void_p]
    ntdll.NtResumeProcess.restype = ctypes.c_long
    status = int(ntdll.NtResumeProcess(ctypes.c_void_p(int(process_handle))))
    if status != 0:
        raise OSError(f"NtResumeProcess failed (NTSTATUS 0x{status & 0xFFFFFFFF:08x})")


class _LiveJob:
    def __init__(self, record: dict, process: subprocess.Popen,
                 windows_job: WindowsJob | None, log_path: Path, state_path: Path,
                 manager: "JobManager") -> None:
        self.record = record
        self.process = process
        self.windows_job = windows_job
        self.log_path = log_path
        self.state_path = state_path
        self.manager = manager
        self.tail: deque[str] = deque(maxlen=TAIL_LINES)
        self.pending_text = ""
        self.reader: threading.Thread | None = None
        self.waiter: threading.Thread | None = None

    def start_threads(self) -> None:
        self.reader = threading.Thread(
            target=self._read_output, name=f"job-output-{self.record['job_id']}",
            daemon=True)
        self.waiter = threading.Thread(
            target=self._wait, name=f"job-wait-{self.record['job_id']}",
            daemon=True)
        self.reader.start()
        self.waiter.start()

    def _read_output(self) -> None:
        stream = self.process.stdout
        if stream is None:
            return
        try:
            fd = stream.fileno()
        except (OSError, ValueError):
            return
        with self.log_path.open("wb") as log:
            try:
                while True:
                    try:
                        chunk = os.read(fd, 4096)
                    except OSError:
                        break
                    if not chunk:
                        break
                    log.write(chunk)
                    log.flush()
                    text = chunk.decode("utf-8", errors="replace")
                    self.manager._append_output(self, text)
            finally:
                try:
                    stream.close()
                except OSError:
                    pass
        self.manager._flush_output_tail(self)

    def _wait(self) -> None:
        try:
            returncode = self.process.wait()
        except Exception:
            returncode = -1
        if self.reader is not None:
            self.reader.join(timeout=5.0)
        self.manager._finalize(self, returncode)


class JobManager:
    """Owns background script jobs for one root dev-loop daemon."""

    def __init__(self, root: Path, *, event_sink=None) -> None:
        self.root = Path(root).resolve()
        self.state_root = self.root / ".dev" / "script-jobs"
        self.lock = threading.RLock()
        self._live: dict[str, _LiveJob] = {}
        self._records: dict[str, dict] = {}
        self.event_sink = event_sink
        self._load_persisted()

    def _emit(self, event: str, fields: dict, reason: str) -> None:
        try:
            self.state_root.mkdir(parents=True, exist_ok=True)
            record = {
                "event": event,
                "fields": dict(fields or {}),
                "reason": str(reason or ""),
                "wall_time": _utc_now(),
            }
            with (self.state_root / "events.jsonl").open(
                    "a", encoding="utf-8", newline="\n") as journal:
                journal.write(json.dumps(record, separators=(",", ":")) + "\n")
        except OSError:
            pass
        if self.event_sink is None:
            return
        try:
            self.event_sink(event, fields, reason)
        except Exception:
            pass

    def _job_dir(self, job_id: str) -> Path:
        if not JOB_ID_RE.match(str(job_id or "")):
            raise ValueError("invalid job id")
        return self.state_root / job_id

    def _write_state(self, record: dict) -> None:
        state_path = Path(str(record.get("state_path") or ""))
        try:
            state_path.parent.mkdir(parents=True, exist_ok=True)
            temporary = state_path.with_suffix(".json.tmp")
            temporary.write_text(json.dumps(record, indent=2) + "\n",
                                 encoding="utf-8")
            os.replace(temporary, state_path)
        except OSError:
            pass

    def _load_persisted(self) -> None:
        if not self.state_root.is_dir():
            return
        rows = []
        for path in self.state_root.glob("job-*/state.json"):
            try:
                record = json.loads(path.read_text(encoding="utf-8"))
            except (OSError, json.JSONDecodeError):
                continue
            if not isinstance(record, dict) or not record.get("job_id"):
                continue
            record["state_path"] = str(path)
            record["log_path"] = str(path.with_name("output.log"))
            if record.get("status") in ACTIVE_STATUSES:
                pid = int(record.get("pid") or 0)
                record["status"] = "orphaned"
                record["error"] = (
                    "daemon restarted; previous job is no longer owned"
                    if _pid_alive(pid) or not pid else
                    "daemon restarted after job process exited")
                record["orphan_pid_alive"] = bool(_pid_alive(pid))
                record["finished_utc"] = record.get("finished_utc") or _utc_now()
                self._write_state(record)
            rows.append((str(record.get("created_utc") or ""), record))
        rows.sort(key=lambda item: item[0], reverse=True)
        for _stamp, record in rows[:MAX_JOBS]:
            self._records[str(record["job_id"])] = record

    def _prune(self) -> None:
        if len(self._records) <= MAX_JOBS:
            return
        ordered = sorted(
            self._records.values(),
            key=lambda row: str(row.get("created_utc") or ""))
        for record in ordered[:-MAX_JOBS]:
            job_id = str(record.get("job_id") or "")
            if job_id in self._live:
                continue
            self._records.pop(job_id, None)

    def _append_output(self, live: _LiveJob, text: str) -> None:
        if not text:
            return
        with self.lock:
            live.pending_text += text
            lines = live.pending_text.splitlines(keepends=True)
            if lines and not lines[-1].endswith(("\n", "\r")):
                live.pending_text = lines.pop()
            else:
                live.pending_text = ""
            for line in lines:
                live.tail.append(line.rstrip("\r\n"))
            record = live.record
            record["output_bytes"] = int(record.get("output_bytes") or 0) + len(
                text.encode("utf-8", errors="replace"))
            record["output_updated_utc"] = _utc_now()

    def _flush_output_tail(self, live: _LiveJob) -> None:
        with self.lock:
            if live.pending_text:
                live.tail.append(live.pending_text.rstrip("\r\n"))
                live.pending_text = ""
            live.record["output_tail"] = list(live.tail)

    def start(self, command, *, owner: str = "unknown", label: str = "",
              cwd: str = "", request_id: str = "",
              env_extra: dict | None = None) -> dict:
        if isinstance(command, str):
            raise ValueError("job command must be an argument list")
        command = [str(item) for item in (command or []) if str(item)]
        if not command:
            raise ValueError("job command is empty")
        cwd_text = str(cwd or "").strip()
        if cwd_text:
            candidate = Path(cwd_text)
            cwd_path = (candidate if candidate.is_absolute()
                        else self.root / candidate).resolve()
            if not cwd_path.is_relative_to(self.root):
                raise ValueError("job cwd must stay inside the repository")
        else:
            cwd_path = self.root
        if not cwd_path.is_dir():
            raise ValueError(f"job cwd does not exist: {cwd_path}")

        stamp = datetime.datetime.now(datetime.timezone.utc)
        job_id = f"job-{stamp:%Y%m%dT%H%M%S}-{uuid.uuid4().hex[:8]}"
        job_dir = self._job_dir(job_id)
        job_dir.mkdir(parents=True, exist_ok=True)
        log_path = job_dir / "output.log"
        state_path = job_dir / "state.json"
        log_path.write_bytes(b"")
        record = {
            "job_id": job_id,
            "owner": str(owner or "unknown").strip() or "unknown",
            "label": str(label or "").strip(),
            "command": command,
            "command_line": subprocess.list2cmdline(command),
            "cwd": str(cwd_path),
            "request_id": str(request_id or ""),
            "created_utc": _utc_now(),
            "started_utc": "",
            "finished_utc": "",
            "status": "starting",
            "pid": 0,
            "process_started_utc": "",
            "executable": "",
            "exit_code": None,
            "log_path": str(log_path),
            "state_path": str(state_path),
            "output_bytes": 0,
            "output_tail": [],
            "process_ids": [],
            "active_process_count": 0,
            "windows_job": False,
            "stop_requested_utc": "",
            "error": "",
        }
        env = dict(os.environ)
        env["MIMITA_DEV_LOOP_JOB_ID"] = job_id
        if isinstance(env_extra, dict):
            for key, value in env_extra.items():
                env[str(key)] = str(value)

        windows_job: WindowsJob | None = None
        process: subprocess.Popen | None = None
        try:
            windows_job = WindowsJob() if os.name == "nt" else None
            kwargs = {
                "cwd": str(cwd_path),
                "env": env,
                "stdin": subprocess.DEVNULL,
                "stdout": subprocess.PIPE,
                "stderr": subprocess.STDOUT,
                "creationflags": hidden_creationflags(),
                "startupinfo": hidden_startupinfo(),
            }
            if os.name == "nt":
                kwargs["creationflags"] = (
                    int(kwargs["creationflags"]) | CREATE_SUSPENDED
                    | CREATE_NEW_PROCESS_GROUP)
            process = subprocess.Popen(command, **kwargs)
            if windows_job is not None:
                windows_job.assign(int(process._handle))
                _resume_process(int(process._handle))
            record["pid"] = int(process.pid)
            identity = _process_identity(int(process.pid))
            record["process_started_utc"] = str(
                identity.get("process_started_utc") or "")
            record["executable"] = str(identity.get("executable") or "")
            record["windows_job"] = windows_job is not None
            record["started_utc"] = _utc_now()
            record["status"] = "running"
        except Exception as error:
            if process is not None:
                try:
                    process.kill()
                    process.wait(timeout=2)
                except Exception:
                    pass
            if windows_job is not None:
                try:
                    windows_job.terminate(1)
                    windows_job.close()
                except Exception:
                    pass
            record["status"] = "failed"
            record["error"] = f"{type(error).__name__}: {error}"
            record["finished_utc"] = _utc_now()
            self._write_state(record)
            with self.lock:
                self._records[job_id] = record
            self._emit("dev-loop.job.start.failed",
                       {"job_id": job_id, "owner": record["owner"],
                        "error": record["error"]},
                       "script job failed before process start")
            raise

        live = _LiveJob(record, process, windows_job, log_path, state_path, self)
        with self.lock:
            self._records[job_id] = record
            self._live[job_id] = live
            self._write_state(record)
        live.start_threads()
        self._emit("dev-loop.job.started",
                   {"job_id": job_id, "owner": record["owner"],
                    "pid": record["pid"], "command": record["command"],
                    "log_path": record["log_path"],
                    "windows_job": bool(record["windows_job"])},
                   "dev-loop-owned script job started hidden")
        return self._snapshot_record(record)

    def _snapshot_record(self, record: dict) -> dict:
        data = dict(record)
        job_id = str(data.get("job_id") or "")
        live = self._live.get(job_id)
        if live is not None:
            data["output_tail"] = list(live.tail)
            if live.pending_text:
                data["output_tail"] = (data["output_tail"]
                                       + [live.pending_text.rstrip("\r\n")])[-TAIL_LINES:]
            if live.windows_job is not None and live.windows_job.handle:
                pids = live.windows_job.process_ids()
                data["process_ids"] = pids
                data["active_process_count"] = len(pids)
        return data

    def _finalize(self, live: _LiveJob, returncode: int) -> None:
        record = live.record
        stop_requested = bool(record.get("stop_requested_utc"))
        pid = int(record.get("pid") or 0)
        # Root exit means the job is done; closing the owned job object also
        # terminates any remaining descendants so they cannot leak.
        if live.windows_job is not None:
            try:
                live.windows_job.close()
            except Exception:
                pass
        with self.lock:
            record["exit_code"] = int(returncode)
            record["finished_utc"] = _utc_now()
            record["output_tail"] = list(live.tail)
            record["process_ids"] = []
            record["active_process_count"] = 0
            if stop_requested:
                record["status"] = "stopped"
            elif int(returncode) == 0:
                record["status"] = "exited"
            else:
                record["status"] = "failed"
                if not record.get("error"):
                    record["error"] = f"exit code {returncode}"
            self._write_state(record)
            self._live.pop(str(record.get("job_id") or ""), None)
            if pid and not _pid_alive(pid) and not record.get("process_started_utc"):
                record["process_started_utc"] = str(
                    _process_identity(pid).get("process_started_utc") or "")
        self._emit("dev-loop.job.finished",
                   {"job_id": record.get("job_id"),
                    "owner": record.get("owner"),
                    "status": record.get("status"),
                    "pid": record.get("pid"),
                    "exit_code": record.get("exit_code"),
                    "log_path": record.get("log_path")},
                   "dev-loop-owned script job finished")

    def snapshot(self, *, include_tail: bool = True, limit: int = MAX_JOBS,
                 refresh: bool = True) -> list[dict]:
        with self.lock:
            rows = []
            for record in self._records.values():
                data = self._snapshot_record(record) if refresh else dict(record)
                if not include_tail:
                    data.pop("output_tail", None)
                rows.append(data)
            rows.sort(key=lambda row: str(row.get("created_utc") or ""),
                      reverse=True)
            return rows[:max(1, int(limit))]

    def get(self, job_id: str) -> dict | None:
        with self.lock:
            record = self._records.get(str(job_id or ""))
            return self._snapshot_record(record) if record else None

    def log_path(self, job_id: str) -> Path:
        with self.lock:
            record = self._records.get(str(job_id or ""))
        if not record:
            raise KeyError(f"unknown job {job_id!r}")
        path = Path(str(record.get("log_path") or ""))
        if not path.is_file():
            raise FileNotFoundError(f"job log missing: {path}")
        return path

    def stop(self, job_id: str, *, reason: str = "stop_requested") -> dict:
        job_id = str(job_id or "")
        with self.lock:
            record = self._records.get(job_id)
            live = self._live.get(job_id)
            if not record:
                raise KeyError(f"unknown job {job_id!r}")
            if live is None or live.process.poll() is not None:
                return self._snapshot_record(record)
            record["stop_requested_utc"] = record.get("stop_requested_utc") or _utc_now()
            record["stop_reason"] = str(reason or "")
            record["status"] = "stopping"
            self._write_state(record)
        self._emit("dev-loop.job.stop_requested",
                   {"job_id": job_id, "pid": record.get("pid"),
                    "owner": record.get("owner"), "reason": reason},
                   "script job stop requested")
        try:
            if live.windows_job is not None:
                live.windows_job.terminate(1)
            else:
                live.process.terminate()
        except Exception as error:
            with self.lock:
                record["error"] = f"stop failed: {error}"
        return self.get(job_id) or record

    def stop_all(self, *, reason: str = "daemon_shutdown",
                 timeout: float = 5.0) -> list[dict]:
        with self.lock:
            active = list(self._live)
        results = []
        for job_id in active:
            try:
                results.append(self.stop(job_id, reason=reason))
            except KeyError:
                continue
        deadline = time.monotonic() + max(0.1, timeout)
        while time.monotonic() < deadline:
            with self.lock:
                if not self._live:
                    break
            time.sleep(0.05)
        with self.lock:
            remaining = list(self._live.items())
        for job_id, live in remaining:
            try:
                if live.windows_job is not None:
                    live.windows_job.terminate(1)
                else:
                    live.process.kill()
            except Exception:
                pass
        return results
