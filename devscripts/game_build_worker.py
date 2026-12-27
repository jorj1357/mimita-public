#!/usr/bin/env python3
# 2026-11-12
# purpose
# Background whole-game candidate builder. Consumes one coherent source-manifest
# snapshot, compiles the sources owned by "game", links an immutable
# game-g<N>.dll generation, and publishes build/game/current.json.
#
# Fast path:
# - persistent object cache shared across generations (objects/<flags-hash>/)
# - R-DASHBOARD-BUILD-OVERVIEW-01: up to ten resource-aware compile jobs
# - high process priority by default
# - live progress.json + progress.log with per-file timings
#
# It never blocks the simulation thread and never requests an EXE build. The
# live coordinator (devscripts/live.py) spawns this worker in the background.
#
# Coherence: the manifest revision is the identity. Every game source hash is
# verified before compiling and again after linking. A source edit during the
# build is rejected, not silently mixed into the DLL.

from __future__ import annotations

import argparse
from collections import Counter
import ctypes
import hashlib
import json
import os
import queue
import re
import shutil
import subprocess
import traceback
import sys
import threading
import time
from concurrent.futures import CancelledError, ThreadPoolExecutor, as_completed
from datetime import datetime, timezone
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SOURCE_ROOT = ROOT
if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))

ABI_VERSION = 1
GAME_OWNER = "game"
IDENTITY_HEADER = "module-identity.h"
IDENTITY_PROVIDER_SOURCE = "module-identity-provider.cpp"

FOLDED_MODULE_SYMBOLS = {
    "src/mapeditor/map-editor-module.cpp": "GetMimitaMapEditorModuleAPI",
    "src/map/map-geometry-module.cpp": "GetMimitaMapGeometryModuleAPI",
    "src/render/actor-rendering-module.cpp": "GetMimitaActorRenderingModuleAPI",
    "src/render/world-rendering-module.cpp": "GetMimitaWorldRenderingModuleAPI",
    "src/worldgen/infinite-worldgen-module.cpp": "GetMimitaInfiniteWorldgenModuleAPI",
    "src/world/chunk-collision-module.cpp": "GetMimitaChunkCollisionModuleAPI",
    "src/network/network-policy-module.cpp": "GetMimitaNetworkPolicyModuleAPI",
    "src/navigation/navigation-policy-module.cpp": "GetMimitaNavigationPolicyModuleAPI",
    "src/npc/npc-perception-module.cpp": "GetMimitaNpcPerceptionModuleAPI",
    "src/npc/npc-behavior-module.cpp": "GetMimitaNpcBehaviorModuleAPI",
}
IDENTITY_ONLY_SOURCES = {
    "src/physics/movement/actor-contact-policy-module.cpp",
}
IDENTITY_SOURCE_PATHS = set(FOLDED_MODULE_SYMBOLS) | IDENTITY_ONLY_SOURCES

def _self_process_identity() -> dict:
    try:
        from devscripts.process_identity import windows_process_inventory
        rows = windows_process_inventory(pids={os.getpid()})
        for row in rows:
            if int(row.get("pid") or 0) == os.getpid():
                return dict(row)
    except Exception:
        pass
    return {}


class NonBlockingOutput:
    """Best-effort stdout/stderr delivery that never blocks build progress."""

    def __init__(self, stream=None, max_lines: int = 256):
        self._fixed_stream = stream
        self._queue = queue.Queue(maxsize=max(1, int(max_lines)))
        self._lock = threading.Lock()
        self.dropped = 0
        self.written = 0
        self._thread = threading.Thread(
            target=self._run, name="game-build-output", daemon=True)
        self._thread.start()

    def emit(self, text: str, *, stream=None, wait: bool = False,
             timeout: float = 2.0) -> bool:
        target = stream or self._fixed_stream or sys.stdout
        done = threading.Event() if wait else None
        try:
            self._queue.put_nowait((target, str(text), done))
        except queue.Full:
            with self._lock:
                self.dropped += 1
            if done is not None:
                done.set()
            return False
        if done is not None:
            done.wait(max(0.0, float(timeout)))
        return True

    def _run(self) -> None:
        while True:
            target, text, done = self._queue.get()
            try:
                try:
                    target.write(text + "\n")
                    target.flush()
                    with self._lock:
                        self.written += 1
                except (BrokenPipeError, OSError, ValueError):
                    pass
            finally:
                if done is not None:
                    done.set()
                self._queue.task_done()

    def flush(self, timeout: float = 2.0) -> bool:
        deadline = time.monotonic() + max(0.0, float(timeout))
        while self._queue.unfinished_tasks and time.monotonic() < deadline:
            time.sleep(0.01)
        return not self._queue.unfinished_tasks


_OUTPUT_LOCK = threading.Lock()
OUTPUT: NonBlockingOutput | None = None


def _stdout_writer() -> NonBlockingOutput:
    global OUTPUT
    with _OUTPUT_LOCK:
        if OUTPUT is None:
            OUTPUT = NonBlockingOutput()
        return OUTPUT


def _emit_stdout(text: str, *, wait: bool = False, timeout: float = 2.0) -> bool:
    return _stdout_writer().emit(text, wait=wait, timeout=timeout)


def _emit_stderr(text: str, *, wait: bool = False, timeout: float = 2.0) -> bool:
    return _stdout_writer().emit(text, stream=sys.stderr, wait=wait, timeout=timeout)


def safe_print(*args, file=None, sep: str = " ", end: str = "\n",
               flush: bool = False, wait: bool = False) -> None:
    """Print without allowing a blocked stdout/stderr pipe to stall the worker."""
    text = sep.join(str(item) for item in args) + end
    if text.endswith("\n"):
        text = text[:-1]
    target = file if file is not None else sys.stdout
    _stdout_writer().emit(text, stream=target, wait=wait)


_GCC_LOCATION_ERROR = re.compile(
    r"^\s*(?:[A-Za-z]:)?(?:[^:\r\n]+[\\/])*[^:\r\n]+:"
    r"\d+(?::\d+)?:\s*(?:fatal\s+)?error:")
_GCC_FATAL_ERROR = re.compile(r"^\s*[^\r\n]+:\s*fatal\s+error:")


def _link_timeout_seconds() -> float:
    import math
    try:
        value = float(os.environ.get("MIMITA_LINK_TIMEOUT_SECONDS", "600"))
    except ValueError:
        value = 600.0
    return max(30.0, min(1800.0, value)) if math.isfinite(value) else 600.0


def _run_link_tool(command, *, timeout, **kwargs):
    """Bound only the linker tree launched for this attempt."""
    if os.name == "nt":
        kwargs.setdefault("creationflags", subprocess.CREATE_NO_WINDOW)
    else:
        kwargs["start_new_session"] = True
    process = subprocess.Popen(command, **kwargs)
    try:
        output, _ = process.communicate(timeout=timeout)
        return subprocess.CompletedProcess(command, process.returncode, output)
    except subprocess.TimeoutExpired:
        if os.name == "nt":
            try:
                subprocess.run(["taskkill", "/F", "/T", "/PID", str(process.pid)],
                               stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                               timeout=5, creationflags=subprocess.CREATE_NO_WINDOW)
            except (OSError, subprocess.SubprocessError):
                pass
        else:
            import signal
            try:
                os.killpg(process.pid, signal.SIGKILL)
            except ProcessLookupError:
                pass
        if process.poll() is None:
            process.kill()
        try:
            output, _ = process.communicate(timeout=5)
        except subprocess.TimeoutExpired:
            output = ""
        return subprocess.CompletedProcess(command, 124, output)


def _is_gcc_compile_error_diagnostic(line: str) -> bool:
    """Return true only for a compiler diagnostic that makes this TU fail.

    Matching is deliberately limited to GCC/MinGW's location-prefixed errors
    (or location-free fatal errors) so notes and source snippets mentioning
    the word "error" do not cancel a valid compile wave.
    """
    return bool(_GCC_LOCATION_ERROR.match(line) or _GCC_FATAL_ERROR.match(line))


def _run_tracked_compile_process(command, kwargs, *, active_processes,
                                active_lock, stop_event, terminate_process,
                                resource_preempted=None):
    """Run a tracked compiler and stop it as soon as GCC reports a hard error."""
    process = subprocess.Popen(command, **kwargs)
    with active_lock:
        already_stopping = stop_event.is_set()
        if not already_stopping:
            active_processes[process.pid] = process
    if already_stopping:
        terminate_process(process.pid, process)

    output_lines: list[str] = []
    diagnostic_abort = False
    try:
        if process.stdout is None:
            output, _ = process.communicate()
            output_lines.append(output or "")
        else:
            for line in process.stdout:
                output_lines.append(line)
                if (not diagnostic_abort
                        and _is_gcc_compile_error_diagnostic(line)):
                    # GCC has established that this translation unit cannot
                    # compile. Stop remaining parse/codegen work now;
                    # compile_one will cancel sibling TUs on the nonzero exit.
                    diagnostic_abort = True
                    terminate_process(process.pid, process)
            process.wait()
    finally:
        if process.stdout is not None:
            process.stdout.close()
        with active_lock:
            active_processes.pop(process.pid, None)
            preempted = (resource_preempted is not None
                         and process.pid in resource_preempted)
            if preempted:
                resource_preempted.discard(process.pid)
    return_code = process.returncode
    if diagnostic_abort and return_code == 0:
        return_code = 1
    result = subprocess.CompletedProcess(command, return_code,
                                         "".join(output_lines), None)
    result.resource_preempted = preempted
    return result

# This narrow adapter has a deliberately small include surface. Loading the
# full game PCH costs more than parsing its own headers, so benchmark it without
# the PCH while keeping the opt-out isolated to this source and cache key.
PCH_EXCLUDED_SOURCES = {
    "src/npc/npc-world-query.cpp",
    # PCH-off A/B on 2026-11-23: each of these 15 sources compiled faster
    # without the shared PCH; retain these source-specific cache-key variants.
    "src/gui/ui-system.cpp",
    "src/gui/ui-system-buttons.cpp",
    "src/gui/ui-text-input.cpp",
    "src/worldgen/infinite-worldgen-module.cpp",
    "src/render/world-rendering-module.cpp",
    "src/npc/npc-perception-module.cpp",
    "src/map/map-geometry-module.cpp",
    "src/physics/movement/actor-contact-policy-module.cpp",
    "src/world/chunk-collision-module.cpp",
    "src/navigation/navigation-policy-module.cpp",
    "src/gui/ui-tooltip.cpp",
    "src/mapeditor/map-editor-module.cpp",
    "src/network/network-policy-module.cpp",
    "src/render/actor-rendering-module.cpp",
    "src/npc/npc-behavior-module.cpp",
}

# Translating units that include the pinned RocketSim headers. RocketSim needs
# C++20 (MathTypes.h `constexpr Vec()` assigns members in its body, which is
# C++20-only) and GNU extensions (RLConst.h uses M_PI/M_PI_4). MiMITA compiles
# every other TU as C++17, and a global dialect change would invalidate all 739
# objects and cannot finish inside the 3600 s attempt ceiling, so the dialect is
# applied per TU. Evidence: attempts game-dll-20261213T195705449841Z-53c3b1 and
# game-dll-20261213T202924651667Z-3999f3 both failed in
# src/vehicles/vehicle-system.cpp at MathTypes.h:14. Issue: issue-e5a086b0a441.
ROCKETSIM_CXX20_SOURCES = {
    "src/vehicles/vehicle-system.cpp",
    "src/vehicles/rocketsim-backend.cpp",
}

# The shared PCH is built as C++17 and cannot be mixed with a C++20 TU.
PCH_EXCLUDED_SOURCES |= ROCKETSIM_CXX20_SOURCES

INCLUDE_DIRS = [
    "include",
    "src",
    "external/libjuice/include",
    "external/manifold-prebuilt/include",
    "external/recastnavigation/Recast/Include",
    "external/recastnavigation/Detour/Include",
    "external/recastnavigation/DetourTileCache/Include",
    "external/luau/Common/include",
    "external/luau/Ast/include",
    "external/luau/Bytecode/include",
    "external/luau/Compiler/include",
    "external/luau/VM/include",
    "external/openxr/include",
]

DEFINE_FLAGS = [
    "-DGLM_ENABLE_EXPERIMENTAL",
    "-DJUICE_STATIC",
    "-DMANIFOLD_PAR=-1",
    "-DMIMITA_GAME_DLL",
]

LINK_LIBS = [
    "-lglfw3",
    "-lopengl32",
    "-lgdi32",
    "-luser32",
    "-ldwmapi",
    "-lwinhttp",
    "-lws2_32",
    "-ldbghelp",
    "-lpsapi",
    "-lole32",
    "-luuid",
    "-loleaut32",
    "-lmfplat",
    "-lmfreadwrite",
    "-lmfuuid",
    "-lmf",
    "-ld3d11",
    "-ldxgi",
    "-lbcrypt",
    "-lpthread",
    "-lhid",
    "-lsetupapi",
]

PRIORITY_CLASSES = {
    "idle": 0x00000040,
    "below_normal": 0x00004000,
    "normal": 0x00000020,
    "high": 0x00000080,
    "realtime": 0x00000100,
}


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with open(path, "rb") as handle:
        for block in iter(lambda: handle.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def sha256_with_stamp(path: Path) -> tuple[str, int, int]:
    for _ in range(3):
        before = path.stat()
        digest = sha256_file(path)
        after = path.stat()
        if (before.st_size, before.st_mtime_ns) == (after.st_size, after.st_mtime_ns):
            return digest, after.st_size, after.st_mtime_ns
    return digest, after.st_size, after.st_mtime_ns


def read_json(path: Path) -> dict:
    with open(path, "r", encoding="utf-8") as handle:
        return json.load(handle)


def write_json_atomic(path: Path, payload: dict, retries: int = 5,
                      delay: float = 0.01) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    temporary = path.with_name(f"{path.name}.{os.getpid()}.{threading.get_ident()}.tmp")
    temporary.write_text(json.dumps(payload, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    for _ in range(retries):
        try:
            os.replace(temporary, path)
            return
        except PermissionError:
            time.sleep(delay)
    os.replace(temporary, path)


def utc_now() -> str:
    return datetime.now(timezone.utc).isoformat(timespec="milliseconds").replace("+00:00", "Z")


def cache_skipped_translation_unit(*, source_path: str, object_path: str,
                                   dependency_check_ms: float,
                                   check_started_utc: str, check_ended_utc: str,
                                   started_elapsed_ms: float,
                                   ended_elapsed_ms: float,
                                   build_attempt_id: str,
                                   source_generation: int | None,
                                   generation: int | None,
                                   revision: str) -> dict:
    """Describe a freshness check as a TU terminal record without inventing a compile."""
    return {
        "event": "translation_unit.completed",
        "path": source_path,
        "source_path": source_path,
        "object_path": object_path,
        "status": "skipped",
        "cache_result": "hit",
        "compile_invoked": False,
        "seconds": 0.0,
        "compile_ms": 0.0,
        "compile_duration_ms": 0.0,
        "duration_ms": 0.0,
        "queue_wait_ms": 0.0,
        "dependency_check_ms": round(dependency_check_ms, 3),
        "check_started_utc": check_started_utc,
        "check_ended_utc": check_ended_utc,
        "submitted_utc": "",
        "started_utc": check_started_utc,
        "ended_utc": check_ended_utc,
        "started_elapsed_ms": round(started_elapsed_ms, 3),
        "ended_elapsed_ms": round(ended_elapsed_ms, 3),
        "elapsed_ms": round(ended_elapsed_ms, 3),
        "wall_time": check_ended_utc,
        "build_attempt_id": build_attempt_id,
        "source_generation": source_generation,
        "generation": generation,
        "revision": revision,
        "progress_write_ms": 0.0,
        "record_overhead_ms": 0.0,
        "scan_phase": "object_cache_scan",
    }


def parse_gcc_time_report(output: str, *, max_rows: int = 48) -> dict:
    """Parse a bounded GCC ``-ftime-report`` block for timing JSONL.

    Keep the compiler's phase names and wall-time columns instead of retaining
    all successful compiler output. GCC versions vary in their exact padding,
    so each row also keeps a short raw form for later interpretation.
    """
    lines = str(output or "").splitlines()
    start = next((index for index, line in enumerate(lines)
                  if line.strip().lower().startswith("time variable")), None)
    if start is None:
        return {"format": "gcc-ftime-report", "status": "missing", "rows": []}

    headers = [name.lower() for name in re.findall(
        r"\b(?:usr|sys|wall|GGC)\b", lines[start], re.IGNORECASE)]
    if not headers:
        return {
            "format": "gcc-ftime-report",
            "status": "unknown_header",
            "rows": [],
            "header": lines[start].strip()[:240],
        }

    number_pattern = re.compile(
        r"(?P<value>(?:\d+(?:\.\d*)?|\.\d+))\s*"
        r"(?P<unit>[kKmMgG]?)\s*"
        r"(?:\(\s*(?P<percent>\d+)\s*%\s*\))?")
    limit = max(1, int(max_rows))
    rows: list[dict] = []
    truncated = False
    for line in lines[start + 1:]:
        if ":" not in line:
            continue
        phase, values = line.split(":", 1)
        phase = phase.strip()
        if not phase:
            continue
        matches = list(number_pattern.finditer(values))
        if len(matches) < len(headers):
            continue
        parsed = [{
            "value": float(match.group("value")),
            "unit": match.group("unit") or "",
            "percent": (int(match.group("percent"))
                        if match.group("percent") is not None else None),
        } for match in matches[:4]]
        row = {"phase": phase, "raw": line.strip()[:240]}
        for name, value in zip(headers, parsed):
            if name == "usr":
                row["user_seconds"] = value["value"]
                row["user_percent"] = value["percent"]
            elif name == "sys":
                row["system_seconds"] = value["value"]
                row["system_percent"] = value["percent"]
            elif name == "wall":
                row["wall_seconds"] = value["value"]
                row["wall_percent"] = value["percent"]
            elif name == "ggc":
                row["ggc"] = value
        if len(rows) >= limit:
            truncated = True
            break
        rows.append(row)
    result = {
        "format": "gcc-ftime-report",
        "status": "parsed" if rows else "empty",
        "rows": rows,
        "truncated": truncated,
    }
    if not rows:
        # A successful compile may emit a GCC report layout we do not yet
        # understand. Retain only a short excerpt so the format can be fixed
        # from real build evidence without preserving unbounded compiler output.
        excerpt = "\n".join(lines[start:start + 8]).strip()
        if excerpt:
            result["excerpt"] = excerpt[:1600]
    return result


def is_unsupported_time_report(output: str) -> bool:
    """Return true only when the compiler rejects the optional report switch."""
    text = str(output or "").lower()
    mentions_flag = "-ftime-report" in text
    return mentions_flag and any(phrase in text for phrase in (
        "unrecognized command-line option", "unrecognized option",
        "unknown argument", "unknown option", "unsupported option"))


def set_process_priority(level: str) -> dict:
    if os.name != "nt":
        return {"requested": level, "status": "unsupported"}
    try:
        from ctypes import wintypes

        kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
        kernel32.GetCurrentProcess.argtypes = []
        kernel32.GetCurrentProcess.restype = wintypes.HANDLE
        kernel32.SetPriorityClass.argtypes = [wintypes.HANDLE, wintypes.DWORD]
        kernel32.SetPriorityClass.restype = wintypes.BOOL
        kernel32.GetPriorityClass.argtypes = [wintypes.HANDLE]
        kernel32.GetPriorityClass.restype = wintypes.DWORD
        process = kernel32.GetCurrentProcess()
        requested_class = PRIORITY_CLASSES[level]
        applied = bool(kernel32.SetPriorityClass(process, requested_class))
        effective_class = int(kernel32.GetPriorityClass(process))
        error_code = ctypes.get_last_error() if not applied else 0
        return {
            "requested": level,
            "requested_class": requested_class,
            "applied": applied,
            "effective_class": effective_class,
            "status": ("applied" if applied and effective_class == requested_class
                       else "mismatch" if applied else "failed"),
            "winerror": error_code,
        }
    except Exception as error:  # noqa: BLE001 - priority is best effort
        return {"requested": level, "status": "error",
                "error": str(error)[:240]}


def build_tool_creation_flags(level: str) -> int:
    """Set the configured priority on compiler/linker child processes too.

    Windows defaults new compiler processes to NORMAL unless CreateProcess gets
    a priority-class flag. The parent worker's priority is not sufficient.
    """
    if os.name != "nt":
        return 0
    return (getattr(subprocess, "CREATE_NO_WINDOW", 0)
            | PRIORITY_CLASSES[level])


def _windows_host_resource() -> tuple[float, float] | None:
    """Return (cpu_percent, available_mb) without psutil.

    The daemon may run under a Python install that does not have psutil. The
    build still needs a real host sample so it can choose the minimum job count
    and report pressure in the dashboard.
    """
    if os.name != "nt":
        return None
    try:
        import ctypes
        from ctypes import wintypes

        class FILETIME(ctypes.Structure):
            _fields_ = [("dwLowDateTime", wintypes.DWORD),
                        ("dwHighDateTime", wintypes.DWORD)]

        class MEMORYSTATUSEX(ctypes.Structure):
            _fields_ = [
                ("dwLength", wintypes.DWORD),
                ("dwMemoryLoad", wintypes.DWORD),
                ("ullTotalPhys", ctypes.c_ulonglong),
                ("ullAvailPhys", ctypes.c_ulonglong),
                ("ullTotalPageFile", ctypes.c_ulonglong),
                ("ullAvailPageFile", ctypes.c_ulonglong),
                ("ullTotalVirtual", ctypes.c_ulonglong),
                ("ullAvailVirtual", ctypes.c_ulonglong),
                ("ullAvailExtendedVirtual", ctypes.c_ulonglong),
            ]

        kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
        kernel32.GetSystemTimes.argtypes = [
            ctypes.POINTER(FILETIME), ctypes.POINTER(FILETIME),
            ctypes.POINTER(FILETIME)]
        kernel32.GetSystemTimes.restype = wintypes.BOOL
        kernel32.GlobalMemoryStatusEx.argtypes = [
            ctypes.POINTER(MEMORYSTATUSEX)]
        kernel32.GlobalMemoryStatusEx.restype = wintypes.BOOL

        def cpu_times() -> tuple[int, int, int] | None:
            idle = FILETIME()
            kernel = FILETIME()
            user = FILETIME()
            if not kernel32.GetSystemTimes(
                    ctypes.byref(idle), ctypes.byref(kernel),
                    ctypes.byref(user)):
                return None
            to_int = lambda ft: (int(ft.dwHighDateTime) << 32) | int(
                ft.dwLowDateTime)
            return (to_int(idle), to_int(kernel), to_int(user))

        before = cpu_times()
        time.sleep(0.2)
        after = cpu_times()
        if before is None or after is None:
            return None
        idle_delta = after[0] - before[0]
        total_delta = ((after[1] + after[2]) -
                       (before[1] + before[2]))
        if total_delta <= 0:
            return None
        cpu = max(0.0, min(100.0, 100.0 * (total_delta - idle_delta) /
                           total_delta))

        memory = MEMORYSTATUSEX()
        memory.dwLength = ctypes.sizeof(memory)
        if not kernel32.GlobalMemoryStatusEx(ctypes.byref(memory)):
            return None
        available_mb = round(memory.ullAvailPhys / (1024 * 1024), 1)
        return cpu, available_mb
    except Exception:  # noqa: BLE001 - a build must still run
        return None


_HOST_RESOURCE_SAMPLE_LOCK = threading.Lock()
_HOST_RESOURCE_SAMPLE: dict = {
    "monotonic": 0.0, "cpu": None, "available_mb": None, "provider": "",
}
HOST_RESOURCE_SAMPLE_TTL_SECONDS = 1.0


def remember_host_resource_sample(cpu: float | None,
                                  available_mb: float | None) -> None:
    """Share a just-measured host sample with clustered capacity decisions."""
    if cpu is None or available_mb is None:
        return
    with _HOST_RESOURCE_SAMPLE_LOCK:
        _HOST_RESOURCE_SAMPLE.update({
            "monotonic": time.monotonic(),
            "cpu": float(cpu),
            "available_mb": float(available_mb),
            "provider": "shared",
        })


def _fresh_host_resource_sample(
        max_age: float = HOST_RESOURCE_SAMPLE_TTL_SECONDS
) -> tuple[float, float] | None:
    with _HOST_RESOURCE_SAMPLE_LOCK:
        sample = dict(_HOST_RESOURCE_SAMPLE)
    if (sample["cpu"] is None or sample["available_mb"] is None
            or time.monotonic() - float(sample["monotonic"]) > max_age):
        return None
    return float(sample["cpu"]), float(sample["available_mb"])


def memory_aware_jobs(requested: int) -> tuple[int, dict]:
    """Choose compile jobs from total host resources.

    Keep at least one compiler moving even below the memory reserve, with a
    hard maximum of ten jobs. `--jobs` remains a maximum, not a demand.
    """
    from dev_loop.build_resource_sampler import (
        COMPILE_JOB_HARD_MAX, COMPILE_JOB_RAM_PER_JOB_MB,
        COMPILE_JOB_RAM_RESERVE_MB, memory_aware_compile_job_capacity)

    logical = os.cpu_count() or 1
    reserve_mb = COMPILE_JOB_RAM_RESERVE_MB
    per_job_mb = COMPILE_JOB_RAM_PER_JOB_MB
    resource = {
        "policy": "memory_aware",
        "requested_jobs": int(requested),
        "logical_cpus": logical,
        "min_jobs": 1,
        "max_jobs": COMPILE_JOB_HARD_MAX,
        "reserve_mb": reserve_mb,
        "per_job_mb": per_job_mb,
        "available_ram_mb": None,
        "cpu_percent": None,
        "over_limit": False,
        "reason": "",
    }

    cpu: float | None = None
    available_mb: float | None = None
    sample_error = ""
    shared_sample = _fresh_host_resource_sample()
    if shared_sample is not None:
        cpu, available_mb = shared_sample
        resource["sample_source"] = "shared_fresh"
    else:
        try:
            import psutil  # optional local dependency
            cpu = float(psutil.cpu_percent(interval=0.2))
            available_mb = round(
                psutil.virtual_memory().available / (1024 * 1024), 1)
        except Exception as error:  # noqa: BLE001 - a build must still run
            sample_error = str(error)
            native = _windows_host_resource()
            if native is not None:
                cpu, available_mb = native
            else:
                # Without a trustworthy RAM sample, keep the conservative single
                # worker instead of assuming the host can fund more concurrency.
                jobs = 1
                resource.update({"mode": "fallback", "jobs": jobs,
                                 "reason": f"sample_failed: {sample_error}"})
                return jobs, resource
        remember_host_resource_sample(cpu, available_mb)

    auto_jobs = memory_aware_compile_job_capacity(available_mb, logical)
    jobs = memory_aware_compile_job_capacity(available_mb, logical, requested)
    over_limit = cpu >= 85.0 or available_mb < 2048.0
    low_ram_fallback = available_mb < 512.0
    critical = cpu >= 95.0 or low_ram_fallback
    resource.update({
        "mode": "auto" if requested <= 0 else "capped",
        "jobs": jobs,
        "auto_jobs": auto_jobs,
        "cpu_percent": round(cpu, 2),
        "available_ram_mb": available_mb,
        "low_ram_fallback": low_ram_fallback,
        "over_limit": over_limit,
        "critical": critical,
        "reason": "host_saturated_aggressive_jobs" if over_limit
                  else "memory_aware_jobs",
    })
    return jobs, resource


def _adjust_compile_capacity(current: int, ceiling: int, sample: dict,
                             pressure_samples: int) -> tuple[int, int]:
    """Keep ten slots available when healthy and back off under host pressure."""
    ceiling = max(1, int(ceiling))
    current = min(max(1, int(current)), ceiling)
    cpu = sample.get("cpu_percent")
    ram = sample.get("available_ram_mb")
    if isinstance(ram, (int, float)) and ram < 512:
        return 1, 0
    if isinstance(cpu, (int, float)) and cpu >= 90:
        pressure_samples += 1
        return (max(1, current - 2) if pressure_samples >= 2 else current,
                pressure_samples)
    if isinstance(cpu, (int, float)) and cpu < 75:
        healthy_samples = min(0, pressure_samples) - 1
        return (min(ceiling, current + 2) if healthy_samples <= -2 else current,
                healthy_samples)
    return current, 0


class _LiveCompileGate:
    """Limit work admitted to a fixed-size pool while its capacity changes."""

    def __init__(self, capacity: int):
        self._condition = threading.Condition()
        self._capacity = max(1, int(capacity))
        self._active = 0

    def acquire(self, stop_event: threading.Event) -> bool:
        with self._condition:
            while self._active >= self._capacity and not stop_event.is_set():
                self._condition.wait(timeout=0.25)
            if stop_event.is_set():
                return False
            self._active += 1
            return True

    def release(self) -> None:
        with self._condition:
            self._active = max(0, self._active - 1)
            self._condition.notify_all()

    def resize(self, capacity: int) -> int:
        with self._condition:
            old = self._capacity
            self._capacity = max(1, int(capacity))
            self._condition.notify_all()
            return old


class Progress:
    """Thread-safe live progress for one build."""

    def __init__(self, out_root: Path, revision: str, total: int, jobs: int,
                 priority: str, cache_dir: Path, seeded: int,
                 context: dict | None = None, output: NonBlockingOutput | None = None):
        self.out_root = out_root
        self.lock = threading.Lock()
        self.header_cost_dependencies: dict[str, list[str]] | None = None
        self.header_cost_changed_sources: set[str] = set()
        self.path = out_root / "progress.json"
        self.log_path = out_root / "progress.log"
        context = context or {}
        attempt_id = str(context.get("build_attempt_id") or "")
        self.attempt_id = attempt_id
        existing = {}
        if self.path.is_file():
            try:
                candidate = read_json(self.path)
            except (OSError, json.JSONDecodeError):
                candidate = {}
            if attempt_id and str(candidate.get("build_attempt_id") or "") == attempt_id:
                existing = candidate
        self.started_monotonic = float(context.get(
            "attempt_started_monotonic", time.monotonic()))
        self.phase_started_monotonic = time.monotonic()
        timing_value = context.get("timing_path")
        self.timing_path = Path(timing_value) if timing_value else None
        self.stop_heartbeat = threading.Event()
        self.dirty = True
        self.worker_started_monotonic: float | None = None
        self.output = output or _stdout_writer()
        self_identity = _self_process_identity()
        self.data = {
            "status": "running",
            "phase": "toolchain_setup",
            "build_attempt_id": str(context.get("build_attempt_id") or ""),
            "request_ids": list(context.get("request_ids") or []),
            "source_generation": context.get("source_generation"),
            "build_mode": context.get("build_mode", "debug"),
            "generation": None,
            "revision": revision,
            "total": total,
            "completed": 0,
            "compiled": 0,
            "compile_attempted": 0,
            "skipped": 0,
            "failed": 0,
            "cancelled": 0,
            "current": "",
            "last_completed": "",
            "last_completed_path": "",
            "last_completed_utc": "",
            "last_completion_ms": None,
            "last_completion_status": "",
            "last_completion_compile_invoked": False,
            "worker_pid": os.getpid(),
            "worker_executable": str(sys.executable),
            "worker_process_started_utc": str(
                self_identity.get("process_started_utc") or ""),
            "worker_started_utc": utc_now(),
            "heartbeat_utc": "",
            "heartbeat_count": 0,
            "output_lines_dropped": 0,
            "active_sources": [],
            "file_events": [],
            "jobs": jobs,
            "jobs_initial": jobs,
            "jobs_final": jobs,
            "jobs_peak": jobs,
            "worker_capacity_history": [],
            "worker_resource_samples": [],
            "priority": priority,
            "object_cache": str(cache_dir.relative_to(ROOT)) if cache_dir.is_relative_to(ROOT) else str(cache_dir),
            "seeded_objects": seeded,
            "started_utc": str(context.get("started_utc") or utc_now()),
            "updated_utc": utc_now(),
            "phase_started_utc": utc_now(),
            "timeline": existing.get("timeline", []),
            "notes": context.get("notes", []),
            "changed_paths": context.get("changed_paths", []),
            "elapsed_s": 0.0,
            "compile_s": 0.0,
            "compile_sum_ms": 0.0,
            "compile_min_ms": None,
            "compile_max_ms": 0.0,
            "link_s": 0.0,
            "total_s": 0.0,
            "slowest": [],
            "errors": [],
        }
        self.log_path.parent.mkdir(parents=True, exist_ok=True)
        self.log_path.write_text("", encoding="utf-8")
        self._write_locked()
        self.heartbeat = threading.Thread(
            target=self._heartbeat_loop, name="game-build-progress", daemon=True)
        self.heartbeat.start()

    def _timing_locked(self, event: dict) -> None:
        if self.timing_path is None:
            return
        try:
            self.timing_path.parent.mkdir(parents=True, exist_ok=True)
            with self.timing_path.open("a", encoding="utf-8", newline="\n") as handle:
                handle.write(json.dumps(event, separators=(",", ":")) + "\n")
                handle.flush()
        except OSError:
            pass

    def _write_locked(self) -> None:
        if self.data.get("status") == "running":
            self.data["elapsed_s"] = round(
                time.monotonic() - self.started_monotonic, 1)
            self.data["phase_elapsed_ms"] = round(
                (time.monotonic() - self.phase_started_monotonic) * 1000, 3)
        self.data["updated_utc"] = utc_now()
        self.data["output_lines_dropped"] = int(getattr(self.output, "dropped", 0))
        if self.worker_started_monotonic is not None:
            self.data["worker_elapsed_s"] = round(
                time.monotonic() - self.worker_started_monotonic, 3)
        subphase_started = self.data.get("subphase_started_monotonic")
        if subphase_started is not None:
            self.data["subphase_elapsed_ms"] = round(
                (time.monotonic() - float(subphase_started)) * 1000, 3)
        try:
            write_json_atomic(self.path, self.data)
            self.dirty = False
        except OSError:
            self.dirty = True

    def _heartbeat_loop(self) -> None:
        while not self.stop_heartbeat.wait(0.5):
            with self.lock:
                if self.data.get("status") != "running":
                    return
                self.data["heartbeat_utc"] = utc_now()
                self.data["heartbeat_count"] = int(
                    self.data.get("heartbeat_count") or 0) + 1
                # Phase and nested-phase elapsed values move even when the
                # worker has no file-level counter to update. Keep the live
                # snapshot fresh at 2 Hz for the dashboard.
                self._write_locked()

    def _append_locked(self, line: str) -> None:
        with open(self.log_path, "a", encoding="utf-8", buffering=1) as handle:
            handle.write(line + "\n")

    def set(self, **kwargs) -> None:
        with self.lock:
            self.data.update(kwargs)
            self._write_locked()

    def record_worker_capacity(self, capacity: int, resource: dict) -> None:
        """Persist live resource samples and each effective concurrency change."""
        sampled_utc = utc_now()
        with self.lock:
            old_capacity = int(self.data.get("jobs") or 1)
            sample = {
                "time_utc": sampled_utc,
                "capacity": int(capacity),
                "available_ram_mb": resource.get("available_ram_mb"),
                "cpu_percent": resource.get("cpu_percent"),
                "reason": resource.get("reason"),
            }
            samples = self.data.setdefault("worker_resource_samples", [])
            samples.append(sample)
            del samples[:-240]
            self.data["live_job_resource"] = resource
            self.data["live_job_capacity"] = int(capacity)
            if old_capacity != capacity:
                event = {
                    "event": "compile.worker_capacity_changed",
                    "time_utc": sampled_utc,
                    "elapsed_ms": round(
                        (time.monotonic() - self.started_monotonic) * 1000, 3),
                    "old_capacity": old_capacity,
                    "new_capacity": int(capacity),
                    "available_ram_mb": resource.get("available_ram_mb"),
                    "cpu_percent": resource.get("cpu_percent"),
                    "reason": resource.get("reason"),
                }
                history = self.data.setdefault("worker_capacity_history", [])
                history.append(event)
                self.data["jobs"] = int(capacity)
                self.data["jobs_final"] = int(capacity)
                self.data["jobs_peak"] = max(
                    int(self.data.get("jobs_peak") or 1), int(capacity))
                self._timing_locked(event)
                self._append_locked(json.dumps(event, separators=(",", ":")))
            self._write_locked()

    def log(self, line: str) -> None:
        with self.lock:
            self._append_locked(line)
            for line_index, log_line in enumerate(str(line).splitlines() or [""]):
                self._timing_locked({
                    "event": "build.log_line",
                    "line": log_line,
                    "line_index": line_index,
                    "time_utc": utc_now(),
                    "elapsed_ms": round(
                        (time.monotonic() - self.started_monotonic) * 1000, 3),
                    "build_attempt_id": self.data.get("build_attempt_id"),
                    "revision": self.data.get("revision"),
                    "compiler": self.data.get("compiler", ""),
                    "flags_identity": self.data.get("flags_identity", ""),
                })

    def preempt_source(self, path: str) -> None:
        """Remove an interrupted unit from the live count without completing it."""
        with self.lock:
            active = self.data["active_sources"]
            if path in active:
                active.remove(path)
            self.data.setdefault("active_source_started", {}).pop(path, None)
            self.data["current"] = active[-1] if active else ""
            self._timing_locked({"event": "translation_unit.resource_preempted",
                                 "path": path, "time_utc": utc_now()})
            self._write_locked()

    def start_source(self, path: str, *, queue_wait_ms: float = 0.0,
                     submitted_utc: str = "",
                     object_path: str = "") -> tuple[str, float]:
        with self.lock:
            started = time.monotonic()
            started_utc = utc_now()
            active = self.data["active_sources"]
            if path not in active:
                active.append(path)
            self.data["current"] = path
            self.data.setdefault("active_source_started", {})[path] = {
                "started_utc": started_utc,
                "elapsed_ms": round((started - self.started_monotonic) * 1000, 3),
                "queue_wait_ms": round(queue_wait_ms, 3),
                "submitted_utc": submitted_utc,
                "object_path": object_path,
            }
            self._timing_locked({
                "event": "translation_unit.started", "path": path,
                "source_path": path, "object_path": object_path,
                "time_utc": started_utc,
                "elapsed_ms": round((started - self.started_monotonic) * 1000, 3),
                "started_elapsed_ms": round((started - self.started_monotonic) * 1000, 3),
                "queue_wait_ms": round(queue_wait_ms, 3),
                "submitted_utc": submitted_utc,
                "build_attempt_id": self.data.get("build_attempt_id"),
                "revision": self.data.get("revision"),
                "compiler": self.data.get("compiler", ""),
                "flags_identity": self.data.get("flags_identity", ""),
                "source_generation": self.data.get("source_generation"),
                "generation": self.data.get("generation"),
            })
            self._write_locked()
            return started_utc, round((started - self.started_monotonic) * 1000, 3)

    def record(self, status: str, path: str, ms: float, detail: str = "",
               *, check_started_utc: str = "", check_elapsed_ms: float = 0.0,
               queue_wait_ms: float = 0.0, started_utc: str = "",
               started_elapsed_ms: float = 0.0,
               object_path: str = "",
               diagnostics: dict | None = None) -> None:
        with self.lock:
            record_started = time.perf_counter()
            ended_utc = utc_now()
            active_started = self.data.setdefault("active_source_started", {}).pop(path, {})
            active = self.data["active_sources"]
            if path in active:
                active.remove(path)
            self.data["last_completed"] = path
            self.data["current"] = active[-1] if active else ""
            self.data["completed"] += 1
            compile_invoked = bool(active_started)
            if status == "compiled":
                self.data["compiled"] += 1
            if compile_invoked:
                self.data["compile_attempted"] = int(
                    self.data.get("compile_attempted") or 0) + 1
                self.data["compile_sum_ms"] = round(
                    float(self.data.get("compile_sum_ms") or 0) + ms, 3)
                prior_min = self.data.get("compile_min_ms")
                self.data["compile_min_ms"] = round(
                    ms if prior_min is None else min(float(prior_min), ms), 3)
                self.data["compile_max_ms"] = round(
                    max(float(self.data.get("compile_max_ms") or 0), ms), 3)
            elif status == "skipped":
                self.data["skipped"] += 1
            elif status == "failed":
                self.data["failed"] += 1
            elif status == "cancelled":
                self.data["cancelled"] += 1
            if self.data.get("phase") == "compile":
                self.data["pending"] = max(0, int(self.data.get("pending", 0)) - 1)
            if compile_invoked and status in ("compiled", "failed", "cancelled"):
                entry = {"path": path, "seconds": round(ms / 1000.0, 3), "status": status}
                slowest = self.data["slowest"]
                slowest.append(entry)
                slowest.sort(key=lambda item: item["seconds"], reverse=True)
                del slowest[10:]
            if status == "failed" and detail:
                self.data["errors"].append({"path": path, "output": detail[:4000]})
            file_event = {
                "sequence": self.data["completed"],
                "path": path,
                "source_path": path,
                "object_path": object_path or active_started.get("object_path", ""),
                "status": status,
                "seconds": round((ms if compile_invoked else 0.0) / 1000.0, 3),
                "task_elapsed_ms": round(ms, 3),
                "compile_ms": round(ms if active_started else 0.0, 3),
                "compile_duration_ms": round(ms if active_started else 0.0, 3),
                "compile_invoked": compile_invoked,
                "dependency_check_ms": round(check_elapsed_ms, 3),
                "queue_wait_ms": round(queue_wait_ms, 3),
                "check_started_utc": check_started_utc,
                "submitted_utc": active_started.get("submitted_utc", ""),
                "started_utc": started_utc or active_started.get("started_utc", ""),
                "started_elapsed_ms": round(started_elapsed_ms or
                    float(active_started.get("elapsed_ms", 0.0)), 3),
                "ended_utc": ended_utc,
                "ended_elapsed_ms": round(
                    (time.monotonic() - self.started_monotonic) * 1000, 3),
                "duration_ms": round(ms if active_started else 0.0, 3),
                "wall_time": ended_utc,
                "elapsed_ms": round((time.monotonic() - self.started_monotonic) * 1000, 3),
                "build_attempt_id": self.data.get("build_attempt_id"),
                "source_generation": self.data.get("source_generation"),
                "generation": self.data.get("generation"),
                "revision": self.data.get("revision"),
            }
            if diagnostics is not None:
                file_event["compiler_timing"] = diagnostics
            if compile_invoked:
                file_event["header_cost_dependencies"] = (
                    self.header_cost_dependencies.get(path, [])
                    if self.header_cost_dependencies is not None else None)
                file_event["header_cost_direct_source"] = (
                    path in self.header_cost_changed_sources)
            self.data["last_completed_path"] = path
            self.data["last_completed_utc"] = ended_utc
            self.data["last_completion_ms"] = round(
                ms if compile_invoked else check_elapsed_ms, 3)
            self.data["last_completion_status"] = status
            self.data["last_completion_compile_invoked"] = compile_invoked
            self.data["file_events"].append(file_event)
            del self.data["file_events"][:-100]
            if status == "skipped":
                self._append_locked(f"[SKIP] {self.data['completed']}/{self.data['total']} {path}")
            elif status == "cancelled":
                self._append_locked(f"[CANCEL] {self.data['completed']}/{self.data['total']} {path}")
            else:
                suffix = " FAIL" if status == "failed" else ""
                self._append_locked(
                    f"[CXX ] {self.data['completed']}/{self.data['total']} "
                    f"{ms / 1000.0:.2f}s {path} -> "
                    f"{file_event['object_path']}{suffix}")
            progress_write_started = time.perf_counter()
            self._write_locked()
            file_event["progress_write_ms"] = round(
                (time.perf_counter() - progress_write_started) * 1000, 3)
            file_event["record_overhead_ms"] = round(
                (time.perf_counter() - record_started) * 1000, 3)
            self._timing_locked({
                "event": "translation_unit.completed", **file_event,
                "build_attempt_id": self.data.get("build_attempt_id"),
                "revision": self.data.get("revision"),
            })
            self.output.emit("[GAME_FILE] " + json.dumps(
                file_event, separators=(",", ":")))

    def _append_timing_rows_locked(self, rows: list[dict]) -> None:
        if self.timing_path is None or not rows:
            return
        try:
            self.timing_path.parent.mkdir(parents=True, exist_ok=True)
            with self.timing_path.open("a", encoding="utf-8", newline="\n") as handle:
                for row in rows:
                    handle.write(json.dumps(row, separators=(",", ":")) + "\n")
                handle.flush()
        except OSError:
            pass

    def bulk_file_events(self, rows: list[dict]) -> None:
        """Persist cache-scan rows without a progress write per source."""
        if not rows:
            return
        with self.lock:
            self.data["file_events"].extend(rows)
            del self.data["file_events"][:-100]
            self._append_timing_rows_locked(rows)
            self.dirty = True

    def scan_snapshot(self, *, scanned: int, skipped: int, stale: int,
                      completed: int, scan_seconds: float,
                      dependency_check_ms: float, parse_ms: float,
                      stat_ms: float, unique_dependencies: int,
                      scan_mode: str = "dependency_index",
                      cache_marker_reused_count: int = 0) -> None:
        with self.lock:
            self.data.update({
                "scan_scanned": scanned,
                "completed": completed,
                "skipped": skipped,
                "stale_count": stale,
                "object_scan_s": round(scan_seconds, 3),
                "dependency_check_ms": round(dependency_check_ms, 3),
                "scan_parse_ms": round(parse_ms, 3),
                "scan_stat_ms": round(stat_ms, 3),
                "scan_unique_dependencies": unique_dependencies,
                "scan_mode": scan_mode,
                "cache_marker_reused_count": cache_marker_reused_count,
            })
            self._append_locked(
                f"[SCAN] {scanned}/{self.data['total']} "
                f"skipped={skipped} stale={stale} {scan_seconds:.2f}s")
            self._timing_locked({
                "event": "scan.snapshot", "time_utc": utc_now(),
                "scanned": scanned, "skipped": skipped, "stale": stale,
                "scan_seconds": round(scan_seconds, 3),
                "dependency_check_ms": round(dependency_check_ms, 3),
                "parse_ms": round(parse_ms, 3), "stat_ms": round(stat_ms, 3),
                "unique_dependencies": unique_dependencies,
                "scan_mode": scan_mode,
                "cache_marker_reused_count": cache_marker_reused_count,
                "build_attempt_id": self.data.get("build_attempt_id"),
                "revision": self.data.get("revision"),
            })
            self.dirty = True

    def scan_prepass(self, *, parsed: int, total: int, current: str,
                     elapsed_s: float) -> None:
        with self.lock:
            self.data.update({
                "phase": "object_cache_scan",
                "scan_phase": "dependency_prepass",
                "scan_parsed": parsed,
                "scan_total": total,
                "scan_current": current,
                "scan_prepass_elapsed_s": round(elapsed_s, 3),
                "last_progress_utc": utc_now(),
            })
            self.dirty = True

    def subphase_start(self, name: str, **fields) -> float:
        started = time.monotonic()
        utc = utc_now()
        with self.lock:
            phase = str(self.data.get("phase") or "")
            self.data.update({"subphase": name,
                              "subphase_started_monotonic": started,
                              "subphase_started_utc": utc,
                              "subphase_elapsed_ms": 0.0,
                              **fields})
            event = {"event": "subphase.started", "phase": phase,
                     "subphase": name, "time_utc": utc,
                     "elapsed_ms": round((started - self.started_monotonic) * 1000, 3),
                     "build_attempt_id": self.data.get("build_attempt_id"),
                     "revision": self.data.get("revision")}
            self.data.setdefault("timeline", []).append(event)
            del self.data["timeline"][:-128]
            self._timing_locked(event)
            self._write_locked()
        return started

    def subphase_end(self, name: str, started: float, **fields) -> float:
        ended = time.monotonic()
        duration_ms = round((ended - started) * 1000, 3)
        with self.lock:
            event = {"event": "subphase.completed",
                     "phase": str(self.data.get("phase") or ""),
                     "subphase": name, "time_utc": utc_now(),
                     "duration_ms": duration_ms,
                     "elapsed_ms": round((ended - self.started_monotonic) * 1000, 3),
                     **fields,
                     "build_attempt_id": self.data.get("build_attempt_id"),
                     "revision": self.data.get("revision")}
            self.data.setdefault("subphase_durations_ms", {})[name] = duration_ms
            self.data.setdefault("timeline", []).append(event)
            self.data["subphase"] = ""
            self.data.pop("subphase_started_monotonic", None)
            self.data.pop("subphase_started_utc", None)
            self.data["subphase_elapsed_ms"] = 0.0
            self.data.update(fields)
            del self.data["timeline"][:-128]
            self._timing_locked(event)
            self._write_locked()
        return duration_ms

    def record_overlapped_subphase(self, name: str, duration_ms: float,
                                   **fields) -> None:
        """Record a subphase that ran concurrently inside another phase."""
        duration = round(max(0.0, float(duration_ms)), 3)
        now = time.monotonic()
        with self.lock:
            event = {"event": "subphase.completed",
                     "phase": str(self.data.get("phase") or ""),
                     "subphase": name, "time_utc": utc_now(),
                     "duration_ms": duration,
                     "elapsed_ms": round(
                         (now - self.started_monotonic) * 1000, 3),
                     **fields,
                     "build_attempt_id": self.data.get("build_attempt_id"),
                     "revision": self.data.get("revision")}
            self.data.setdefault("subphase_durations_ms", {})[name] = duration
            self.data.setdefault("timeline", []).append(event)
            del self.data["timeline"][:-128]
            self._timing_locked(event)
            self._write_locked()

    def record_cache_invalidations(self, rows: list[dict]) -> None:
        if not rows:
            return
        with self.lock:
            self.data["cache_invalidations"] = rows[-32:]
            self._append_timing_rows_locked([
                {"event": "cache.invalidation", "time_utc": utc_now(), **row,
                 "build_attempt_id": self.data.get("build_attempt_id"),
                 "revision": self.data.get("revision")}
                for row in rows])
            self.dirty = True

    def finish(self, status: str, **kwargs) -> None:
        with self.lock:
            now = time.monotonic()
            phase = str(self.data.get("phase") or "")
            phase_duration_ms = round((now - self.phase_started_monotonic) * 1000, 3)
            if phase:
                self.data.setdefault("phase_durations_ms", {})[phase] = phase_duration_ms
                ended = {"event": "phase.completed", "phase": phase,
                         "time_utc": utc_now(), "duration_ms": phase_duration_ms,
                         "elapsed_ms": round((now - self.started_monotonic) * 1000, 3),
                         "accounting_scope": "inclusive_wall_interval"}
                self.data.setdefault("timeline", []).append(ended)
                self._timing_locked({**ended,
                                     "build_attempt_id": self.data.get("build_attempt_id"),
                                     "revision": self.data.get("revision")})
            if status not in ("running", "ok"):
                self.data["last_completed_phase"] = phase
            self.data["status"] = status
            self.data["phase"] = "done" if status == "ok" else "failed"
            self.data["total_s"] = round(now - self.started_monotonic, 3)
            self.data["elapsed_s"] = self.data["total_s"]
            self.data["phase_elapsed_ms"] = phase_duration_ms
            self.data["completed_utc"] = utc_now()
            self.data.update(kwargs)
            self.stop_heartbeat.set()
            self._write_locked()

    def set_phase(self, phase: str, **fields) -> None:
        with self.lock:
            now = time.monotonic()
            utc = utc_now()
            previous = str(self.data.get("phase") or "")
            if previous and previous != phase:
                duration_ms = round((now - self.phase_started_monotonic) * 1000, 3)
                self.data.setdefault("phase_durations_ms", {})[previous] = duration_ms
                ended = {"event": "phase.completed", "phase": previous,
                         "time_utc": utc, "duration_ms": duration_ms,
                         "elapsed_ms": round((now - self.started_monotonic) * 1000, 3),
                         "accounting_scope": "inclusive_wall_interval"}
                self.data.setdefault("timeline", []).append(ended)
                self._timing_locked({**ended,
                                     "build_attempt_id": self.data.get("build_attempt_id"),
                                     "revision": self.data.get("revision")})
            self.phase_started_monotonic = now
            self.data.update(fields)
            self.data["phase"] = phase
            self.data["phase_started_utc"] = utc
            self.data.setdefault("timeline", []).append({
                "event": "phase.started", "phase": phase, "time_utc": utc,
                "elapsed_ms": round((now - self.started_monotonic) * 1000, 3),
                "accounting_scope": "inclusive_wall_interval",
            })
            self._timing_locked({
                "event": "phase.started", "phase": phase, "time_utc": utc,
                "elapsed_ms": round((now - self.started_monotonic) * 1000, 3),
                "accounting_scope": "inclusive_wall_interval",
                "build_attempt_id": self.data.get("build_attempt_id"),
                "revision": self.data.get("revision"),
            })
            del self.data["timeline"][:-128]
            self._write_locked()


def select_game_sources(manifest: dict) -> list[dict]:
    # R-RL-PHYSICS-ISOLATION-01: the isolated RL physics core has its own
    # cached C++20 target and is linked as an archive, never compiled as a game
    # translation unit under the game-wide C++17 flags.
    return sorted(
        (item for item in manifest.get("sources", [])
         if item.get("owner") == GAME_OWNER
         and not str(item.get("path", "")).startswith("src/rl_physics/")),
        key=lambda item: item["path"])


def sources_from_file(path: Path) -> tuple[list[dict], dict]:
    payload = read_json(path)
    entries = payload.get("sources", []) if isinstance(payload, dict) else payload
    build_args = payload.get("build_args", {}) if isinstance(payload, dict) else {}
    result: list[dict] = []
    for entry in entries or []:
        rel = entry.get("path") if isinstance(entry, dict) else entry
        if not isinstance(rel, str) or not rel:
            continue
        source = SOURCE_ROOT / rel
        if not source.is_file():
            raise FileNotFoundError(f"probe source not found: {rel}")
        digest, size, mtime_ns = sha256_with_stamp(source)
        result.append({"path": rel, "sha256": digest,
                       "size": size, "mtime_ns": mtime_ns})
    if not result:
        raise ValueError(f"no sources listed in {path}")
    return sorted(result, key=lambda item: item["path"]), build_args


def verify_coherent(root: Path, sources: list[dict]) -> list[str]:
    errors: list[str] = []
    for item in sources:
        path = root / item["path"]
        if not path.is_file():
            errors.append(f"missing game source: {item['path']}")
            continue
        expected_size = item.get("size")
        expected_mtime = item.get("mtime_ns")
        if expected_size is not None and expected_mtime is not None:
            try:
                stat = path.stat()
            except OSError:
                errors.append(f"missing game source: {item['path']}")
                continue
            if stat.st_size == expected_size and stat.st_mtime_ns == expected_mtime:
                continue
        if sha256_file(path) != item["sha256"]:
            errors.append(f"changed during build: {item['path']}")
    return errors


def live_source_drift(root: Path, sources: list[dict],
                      headers: list[dict] | None = None,
                      limit: int = 20) -> list[dict]:
    """Return structured live-vs-snapshot drift for snapshot publishing.

    The build compiles an immutable snapshot. A save after the manifest scan is
    not in that snapshot, so the published generation must name those paths.
    The caller publishes the snapshot and records these paths as
    `pending_after_generation`; the next batch picks them up. This is the
    structural guarantee that a mid-build save cannot interrupt a build.
    """
    drift: list[dict] = []
    for item in [*sources, *(headers or [])]:
        rel = str(item.get("path") or "")
        expected = str(item.get("sha256") or "")
        if not rel or not expected:
            continue
        path = root / rel
        # Fast path: an unchanged size+mtime cannot have been replaced by a
        # normal editor save. Hash only when the stat differs.
        expected_size = item.get("size")
        expected_mtime = item.get("mtime_ns")
        try:
            stat = path.stat()
        except OSError:
            drift.append({"path": rel, "expected_sha256": expected,
                          "actual_sha256": "", "reason": "missing"})
            if len(drift) >= limit:
                break
            continue
        if (expected_size is not None and expected_mtime is not None
                and stat.st_size == expected_size
                and stat.st_mtime_ns == expected_mtime):
            continue
        try:
            actual = sha256_file(path)
        except OSError:
            drift.append({"path": rel, "expected_sha256": expected,
                          "actual_sha256": "", "reason": "missing"})
        else:
            if actual != expected:
                drift.append({"path": rel, "expected_sha256": expected,
                              "actual_sha256": actual, "reason": "changed"})
        if len(drift) >= limit:
            break
    return drift


def verify_live_sources(root: Path, sources: list[dict],
                        headers: list[dict] | None = None,
                        limit: int = 20) -> list[str]:
    """Compatibility wrapper that renders drift as human-readable errors.

    Publishing now uses `live_source_drift`; this wrapper remains for callers
    and tests that only need a pass/fail string list.
    """
    errors: list[str] = []
    for item in live_source_drift(root, sources, headers, limit):
        if item.get("reason") == "missing":
            errors.append(f"live source missing: {item['path']}")
        else:
            errors.append(
                f"live source changed during build: {item['path']} "
                f"(expected {str(item['expected_sha256'])[:12]} "
                f"got {str(item['actual_sha256'])[:12]})")
    return errors


def object_key(item: dict) -> str:
    path = str(item["path"]).replace("\\", "/")
    identity = f"{path}:{item['sha256']}"
    if path in PCH_EXCLUDED_SOURCES:
        identity += ":pch-off-v1"
    if path in ROCKETSIM_CXX20_SOURCES:
        # Keep a C++20 object from ever satisfying a C++17 request.
        identity += ":gnu++20-v1"
    return hashlib.sha256(identity.encode("utf-8")).hexdigest()[:20]


def source_only_changed_paths(change_report: dict | None) -> set[str] | None:
    """Return changed source paths only when the manifest proves no fan-out.

    Any added/removed/renamed input, header change, ownership change, malformed
    report, or non-C++ path must use the full dependency scan.
    """
    if not isinstance(change_report, dict):
        return None
    list_fields = (
        "added", "removed", "renamed", "changed", "added_headers",
        "removed_headers", "changed_headers", "changed_owners",
    )
    if any(not isinstance(change_report.get(key), list) for key in list_fields):
        return None
    if any(change_report[key] for key in list_fields if key != "changed"):
        return None
    if not change_report.get("old_revision") or not change_report.get("new_revision"):
        return None
    paths: set[str] = set()
    for value in change_report["changed"]:
        if not isinstance(value, str):
            return None
        path = value.replace("\\", "/")
        if (not path or path.startswith("/")
                or any(part == ".." for part in path.split("/"))
                or not path.lower().endswith(".cpp")
                or path in paths):
            return None
        paths.add(path)
    return paths or None


def source_only_preflight_eligible(
        change_report: dict | None, changed_cpp_paths: set[str]) -> bool:
    """Keep the early compile wave only when the report proves no fan-out."""
    reported = source_only_changed_paths(change_report)
    normalized_paths = {str(path).replace("\\", "/")
                        for path in changed_cpp_paths}
    return bool(normalized_paths) and reported == normalized_paths


def source_uses_pch(path: str, enabled: bool) -> bool:
    normalized_path = str(path).replace("\\", "/")
    return enabled and normalized_path not in PCH_EXCLUDED_SOURCES


def flags_identity(cxx: str, base_flags: list[str], build_mode: str, pch: bool) -> str:
    text = "\n".join([cxx, f"mode={build_mode}", f"pch={int(pch)}", *base_flags])
    return hashlib.sha256(text.encode("utf-8")).hexdigest()[:16]


def identity_text() -> str:
    """Return the stable wrapper-facing identity declarations.

    Generation and source revision live in one generated object per DLL. Keeping
    these declarations byte-for-byte stable prevents every module wrapper from
    rebuilding just because a new game generation was published.
    """
    return ("#pragma once\n"
            "#include <cstdint>\n"
            "namespace mimita_module_identity {\n"
            "extern const std::uint32_t generation;\n"
            "extern const char source_hash[];\n"
            "extern const std::uint32_t state_schema;\n"
            "}\n"
            "#define MIMITA_MODULE_GENERATION (::mimita_module_identity::generation)\n"
            "#define MIMITA_MODULE_SOURCE_HASH (::mimita_module_identity::source_hash)\n"
            "#define MIMITA_MODULE_STATE_SCHEMA (::mimita_module_identity::state_schema)\n")


def identity_provider_text(generation: int, revision: str) -> str:
    """Generate one tiny TU carrying the values for this DLL generation."""
    return ("#include <cstdint>\n"
            "#include \"module-identity.h\"\n"
            "namespace mimita_module_identity {\n"
            f"const std::uint32_t generation = {int(generation)}u;\n"
            f'const char source_hash[] = "{revision}";\n'
            "const std::uint32_t state_schema = 1u;\n"
            "}\n")


def write_identity_if_changed(path: Path) -> bool:
    """Write stable module identity declarations only when their bytes change.

    Cache freshness uses file mtimes, so rewriting an identical header would
    invalidate every module wrapper for no reason. Per-generation values are
    supplied by identity_provider_text() instead.
    """
    text = identity_text()
    path.parent.mkdir(parents=True, exist_ok=True)
    if path.is_file():
        try:
            if path.read_text(encoding="utf-8") == text:
                return False
        except OSError:
            pass
    path.write_text(text, encoding="utf-8")
    return True


def identity_matches(path: Path) -> bool:
    if not path.is_file():
        return False
    try:
        return path.read_text(encoding="utf-8") == identity_text()
    except OSError:
        return False


COFF_MACHINE_TYPES = {0x014C, 0x8664, 0xAA64}


def verify_link_object_inputs(objects: list[Path]) -> list[str]:
    """Fail before the linker if any expected object is missing or empty.

    A skipped cache entry can still be absent from disk. The link must name the
    exact path instead of failing on an undefined symbol after a long link.
    288-byte empty stubs are rejected by the COFF machine check.
    """
    problems: list[str] = []
    for path in objects:
        try:
            size = path.stat().st_size
        except OSError as error:
            problems.append(f"missing object {path}: {error}")
            continue
        if size < 20:
            problems.append(f"empty object {path} ({size} bytes)")
            continue
        try:
            with path.open("rb") as handle:
                head = handle.read(2)
        except OSError as error:
            problems.append(f"unreadable object {path}: {error}")
            continue
        machine = int.from_bytes(head, "little") if len(head) == 2 else 0
        if machine not in COFF_MACHINE_TYPES:
            problems.append(
                f"invalid COFF object {path} "
                f"(machine 0x{machine:04x}, {size} bytes)")
    return problems


def marker_objects(object_dir: Path) -> dict[str, tuple[int, int]] | None:
    try:
        with os.scandir(object_dir) as entries:
            found = {}
            for entry in entries:
                if entry.name.endswith(".o"):
                    stat = entry.stat()
                    found[entry.name] = (stat.st_size, stat.st_mtime_ns)
            return found
    except OSError:
        return None


PROJECT_FRESHNESS_ROOTS = ("src", "include")
PROJECT_FRESHNESS_SUFFIXES = (".h", ".hpp", ".cpp", ".inc", ".inl")


def newest_project_mtime_ns(ignore_paths: set[str] | None = None) -> int:
    """Newest mtime among the project's own compilation inputs.

    The marker fast path returns a no-op from the published object set without
    reading depfiles, so it must still notice a project edit. One scandir walk of
    src/ and include/ (about 2000 stats) converts the silent stale-object case -
    a header grew but the object was reused - into a dependency scan.

    Source-only marker reuse explicitly excludes the changed source files from
    this walk: those TUs were just compiled and validated separately, and their
    source mtime is naturally newer than every unchanged published object.
    """
    ignored = {str(path).replace("\\", "/") for path in (ignore_paths or ())}
    newest = 0
    pending = [ROOT / name for name in PROJECT_FRESHNESS_ROOTS]
    while pending:
        directory = pending.pop()
        try:
            entries = list(os.scandir(directory))
        except OSError:
            continue
        for entry in entries:
            try:
                if entry.is_dir(follow_symlinks=False):
                    pending.append(Path(entry.path))
                elif entry.name.endswith(PROJECT_FRESHNESS_SUFFIXES):
                    if ignored:
                        try:
                            relative = Path(entry.path).relative_to(
                                ROOT).as_posix()
                        except ValueError:
                            relative = ""
                        if relative in ignored:
                            continue
                    mtime = entry.stat(follow_symlinks=False).st_mtime_ns
                    if mtime > newest:
                        newest = mtime
            except OSError:
                continue
    return newest


def cache_marker_valid(marker: dict, object_dir: Path, objects: list[Path],
                       published: dict, revision: str, flags_hash: str,
                       link_identity: str, compiler_stamp: str,
                       use_pch: bool,
                       ignore_project_paths: set[str] | None = None) -> bool:
    """Validate the fast no-op marker without reading depfiles."""
    if not marker:
        return False
    try:
        schema = int(marker.get("schema_version") or 0)
        marker_generation = int(marker.get("generation") or 0)
        published_generation = int(published.get("generation") or 0)
    except (TypeError, ValueError):
        return False
    if schema != 2:
        return False
    if (str(marker.get("revision") or "") != revision
            or str(marker.get("flags_identity") or "") != flags_hash
            or str(marker.get("link_identity") or "") != link_identity
            or str(marker.get("compiler_stamp") or "") != compiler_stamp
            or marker_generation != published_generation
            or str(marker.get("code_hash") or "") != str(published.get("code_hash") or "")):
        return False
    expected = marker.get("objects")
    if not isinstance(expected, dict) or not expected:
        return False
    found = marker_objects(object_dir)
    if found is None:
        return False
    expected_names = {path.name for path in objects}
    if set(expected) != expected_names or not expected_names.issubset(found):
        return False
    for name, value in expected.items():
        try:
            size, mtime_ns = int(value[0]), int(value[1])
        except (TypeError, ValueError, IndexError):
            return False
        if found.get(name) != (size, mtime_ns):
            return False
    try:
        newest_object_mtime = max(int(value[1]) for value in expected.values())
    except (TypeError, ValueError, IndexError):
        return False
    # A project header or source newer than every object means the published
    # object set cannot be reused as a no-op: fall back to the dependency scan
    # so only the affected translation units recompile. Without this the fast
    # path never noticed header edits and shipped mixed-layout DLLs.
    newest_project_mtime = newest_project_mtime_ns(ignore_project_paths)
    if newest_project_mtime and newest_project_mtime > newest_object_mtime:
        return False
    if use_pch:
        pch = ROOT / "src" / "pch.h.gch"
        try:
            if pch.is_file() and pch.stat().st_mtime_ns > newest_object_mtime:
                return False
        except OSError:
            return False
    external = marker.get("external_dependencies")
    if external is not None and not isinstance(external, list):
        return False
    for dependency in external or []:
        path = Path(str(dependency))
        if not path.is_absolute():
            path = ROOT / path
        try:
            if path.stat().st_mtime_ns > newest_object_mtime:
                return False
        except OSError:
            return False
    return True


def source_only_cache_marker_valid(
        change_report: dict | None, current_revision: str,
        changed_paths: set[str], fresh_changed_paths: set[str],
        object_paths_by_source: dict[str, Path], object_dir: Path,
        marker: dict, published: dict, object_cache_rel: str,
        flags_hash: str, link_identity: str, compiler_stamp: str,
        use_pch: bool) -> bool:
    """Reuse a complete published marker for a strictly source-only delta.

    The changed objects are compiled/validated separately. The old marker must
    prove every unchanged object still belongs to the last published generation.
    """
    reported = source_only_changed_paths(change_report)
    normalized_changed = {str(path).replace("\\", "/") for path in changed_paths}
    normalized_fresh = {str(path).replace("\\", "/")
                        for path in fresh_changed_paths}
    normalized_objects = {
        str(path).replace("\\", "/"): Path(obj)
        for path, obj in object_paths_by_source.items()
    }
    if (reported is None or reported != normalized_changed
            or normalized_fresh != normalized_changed
            or not normalized_changed.issubset(normalized_objects)):
        return False
    if (str(change_report.get("old_revision") or "")
            != str(published.get("revision") or "")
            or str(change_report.get("new_revision") or "") != current_revision
            or str(published.get("status") or "") != "ok"
            or str(published.get("object_cache") or "") != object_cache_rel):
        return False
    expected = marker.get("objects") if isinstance(marker, dict) else None
    if not isinstance(expected, dict) or len(expected) != len(normalized_objects):
        return False
    current_names = [path.name for path in normalized_objects.values()]
    if len(set(current_names)) != len(current_names):
        return False
    expected_names = set(expected)
    changed_names = {
        obj.name for path, obj in normalized_objects.items()
        if path in normalized_changed
    }
    unchanged_names = {
        obj.name for path, obj in normalized_objects.items()
        if path not in normalized_changed
    }
    if (not unchanged_names.issubset(expected_names)
            or changed_names.intersection(expected_names)
            or len(expected_names - unchanged_names) != len(normalized_changed)):
        return False
    prior_objects = [object_dir / name for name in expected_names]
    return cache_marker_valid(
        marker, object_dir, prior_objects, published,
        str(published.get("revision") or ""), flags_hash, link_identity,
        compiler_stamp, use_pch,
        ignore_project_paths=normalized_changed)


def write_cache_marker(object_dir: Path, *, revision: str, generation: int,
                       flags_hash: str, link_identity: str,
                       compiler_stamp: str, code_hash: str,
                       objects: list[Path],
                       external_dependencies: list[str]) -> None:
    found = marker_objects(object_dir) or {}
    names = {path.name for path in objects}
    payload = {
        "schema_version": 2,
        "revision": revision,
        "generation": generation,
        "flags_identity": flags_hash,
        "link_identity": link_identity,
        "compiler_stamp": compiler_stamp,
        "code_hash": code_hash,
        "objects": {name: [found[name][0], found[name][1]]
                    for name in names if name in found},
        "external_dependencies": sorted(external_dependencies),
        "generated_utc": utc_now(),
    }
    try:
        write_json_atomic(object_dir / "complete.json", payload)
    except OSError:
        pass


def is_external_dependency(token: str) -> bool:
    text = str(token).replace("\\", "/")
    lowered = text.lower()
    root = str(ROOT).replace("\\", "/").lower().rstrip("/")
    source_root = str(SOURCE_ROOT).replace("\\", "/").lower().rstrip("/")
    if lowered.startswith((root + "/src/", root + "/include/",
                           source_root + "/src/", source_root + "/include/",
                           "src/", "include/", "./src/", "./include/")):
        return False
    return True


def parse_depfile(dep: Path) -> list[str] | None:
    try:
        if dep.stat().st_size == 0:
            return None
        text = dep.read_text(encoding="utf-8", errors="replace")
    except OSError:
        return None
    text = re.sub(r"\\\r?\n", " ", text)
    match = re.match(r"^.*?\.o\s*:\s*(.*)$", text, re.S)
    if not match:
        return None
    return [token for token in match.group(1).split()
            if not token.endswith(":") and not token.endswith("pch.h.gch")]


def header_input_signature(tokens: list[str] | None, headers: dict[str, str],
                           token_cache: dict[str, str]) -> str | None:
    """Hash the manifest identities of the project headers used by one TU."""
    if tokens is None:
        return None
    identities = set()
    for token in tokens:
        if token not in token_cache:
            key = _dependency_cache_key(token)
            token_cache[token] = f"{key}:{headers[key]}" if key in headers else ""
        identity = token_cache[token]
        if identity:
            identities.add(identity)
    return hashlib.sha256("\n".join(sorted(identities)).encode("utf-8")).hexdigest()


def object_header_identity_matches(obj: Path, signature: str | None) -> bool:
    if signature is None:
        return False
    try:
        metadata = read_json(obj.with_suffix(".inputs.json"))
        stat = obj.stat()
        return (metadata.get("header_signature") == signature
                and metadata.get("object_size") == stat.st_size
                and metadata.get("object_mtime_ns") == stat.st_mtime_ns)
    except (OSError, ValueError, TypeError):
        return False


def write_object_header_identity(obj: Path, dep: Path, headers: dict[str, str],
                                 token_cache: dict[str, str]) -> None:
    signature = header_input_signature(parse_depfile(dep), headers, token_cache)
    if signature is None:
        return
    stat = obj.stat()
    write_json_atomic(obj.with_suffix(".inputs.json"), {
        "header_signature": signature, "object_size": stat.st_size,
        "object_mtime_ns": stat.st_mtime_ns,
    })


DEPENDENCY_INDEX_SCHEMA = 1


def _normalized_cache_token(token: str) -> str:
    path = Path(token)
    if SNAPSHOT_DEPENDENCY_MARKER in token.replace("\\", "/"):
        return str(live_project_path(token))
    if path.is_absolute():
        try:
            return str(ROOT / path.relative_to(SOURCE_ROOT))
        except ValueError:
            return str(path)
    return str(ROOT / path)


def _dependency_cache_key(token: str) -> str:
    return os.path.normcase(os.path.normpath(_normalized_cache_token(token)))


def load_dependency_index(path: Path) -> dict:
    try:
        value = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError):
        return {}
    if not isinstance(value, dict) or int(value.get("schema_version") or 0) != DEPENDENCY_INDEX_SCHEMA:
        return {}
    entries = value.get("entries")
    return entries if isinstance(entries, dict) else {}


def save_dependency_index(path: Path, entries: dict) -> None:
    try:
        write_json_atomic(path, {
            "schema_version": DEPENDENCY_INDEX_SCHEMA,
            "entries": entries,
        })
    except OSError:
        pass


def cached_dependency_tokens(entries: dict, source_path: str,
                             source_hash: str, dep: Path) -> list[str] | None:
    entry = entries.get(source_path)
    if not isinstance(entry, dict):
        return None
    if source_hash and str(entry.get("source_hash") or "") != source_hash:
        return None
    try:
        stat = dep.stat()
        dependencies = entry.get("dependencies")
        if (not isinstance(dependencies, list) or
                int(entry.get("dep_size") or -1) != stat.st_size or
                int(entry.get("dep_mtime_ns") or -1) != stat.st_mtime_ns):
            return None
        return [str(item) for item in dependencies]
    except (OSError, TypeError, ValueError):
        return None


def remember_dependency_tokens(entries: dict, source_path: str,
                               source_hash: str, dep: Path,
                               tokens: list[str]) -> bool:
    try:
        stat = dep.stat()
    except OSError:
        return False
    normalized = list(dict.fromkeys(
        _normalized_cache_token(token) for token in tokens))
    entries[source_path] = {
        "source_hash": source_hash,
        "dep_size": stat.st_size,
        "dep_mtime_ns": stat.st_mtime_ns,
        "dependencies": normalized,
    }
    return True


def dependency_relative(token: str) -> str:
    """Return a project-relative header path for fan-out attribution.

    Dependency tokens come from compiler-generated depfiles and the persistent
    dependency index. Resolve them lexically: filesystem ``Path.resolve()`` on
    every unique token was dominating the index prepass despite this result
    being used only for diagnostic header fan-out, not freshness decisions.
    """
    path = Path(token)
    if SNAPSHOT_DEPENDENCY_MARKER in token.replace("\\", "/"):
        path = live_project_path(token)
    if path.is_absolute():
        relative = None
        for base in (SOURCE_ROOT, ROOT):
            try:
                relative = path.relative_to(base)
                break
            except ValueError:
                continue
        if relative is None:
            return ""
    else:
        relative = path
    relative_text = Path(os.path.normpath(str(relative))).as_posix()
    if relative_text == ".." or relative_text.startswith("../"):
        return ""
    if relative_text.startswith("src/") and relative_text.endswith(
            (".h", ".hpp", ".inl")):
        return relative_text
    return ""


def prioritize_changed_header_dependents(
        work: list[tuple[dict, Path, Path]],
        dependent_headers: dict[str, list[str]],
        changed_headers: set[str],
        changed_sources: set[str] | None = None
        ) -> tuple[list[tuple[dict, Path, Path]], dict]:
    """Prioritize directly edited sources, then changed-header dependents.

    The depfile is the authoritative transitive include list. This is only a
    scheduling hint: it never changes which objects are stale or compiled.
    Directly edited translation units run first so their diagnostics surface
    before unrelated stale work. Changed-header dependents run next. Python's
    stable sort preserves manifest order within each priority group.
    """
    changed_source_paths = {
        str(path).replace("\\", "/") for path in (changed_sources or set())}
    if (not changed_headers and not changed_source_paths) or not work:
        return work, {
            "enabled": False,
            "candidate_count": len(work),
            "prioritized_count": 0,
            "changed_header_count": len(changed_headers),
            "direct_changed_source_count": 0,
            "direct_changed_sources": [],
            "prioritized_sources": [],
        }

    def is_directly_changed(entry: tuple[dict, Path, Path]) -> bool:
        source_path = str(entry[0]["path"]).replace("\\", "/")
        return source_path in changed_source_paths

    def has_changed_header(entry: tuple[dict, Path, Path]) -> bool:
        source_path = str(entry[0]["path"]).replace("\\", "/")
        return any(header in changed_headers
                   for header in dependent_headers.get(source_path, ()))

    direct_matches = [entry for entry in work if is_directly_changed(entry)]
    header_matches = [entry for entry in work if has_changed_header(entry)]
    ordered = sorted(
        work,
        key=lambda entry: (0 if is_directly_changed(entry)
                           else 1 if has_changed_header(entry) else 2))
    return ordered, {
        "enabled": True,
        "candidate_count": len(work),
        "prioritized_count": len(header_matches),
        "changed_header_count": len(changed_headers),
        "direct_changed_source_count": len(direct_matches),
        "direct_changed_sources": [
            entry[0]["path"] for entry in direct_matches[:20]],
        "prioritized_sources": [
            entry[0]["path"] for entry in header_matches[:20]],
    }


def cached_stat(token: str, cache: dict[str, os.stat_result | None]) -> os.stat_result | None:
    # A depfile may name the snapshot tree that compiled the object rather than
    # the live tree. Map that back first, so freshness is decided against this
    # attempt's snapshot (or the live tree when no snapshot copy exists) instead
    # of a frozen copy from an older build. Without this, an object compiled
    # before a header grew stayed "fresh" forever and generations linked two
    # layouts of the same resident struct (run 20261210_223230).
    if SNAPSHOT_DEPENDENCY_MARKER in token.replace("\\", "/"):
        token = str(live_project_path(token))
    path = Path(token)
    relative = None
    if path.is_absolute():
        for base in (SOURCE_ROOT, ROOT):
            try:
                relative = path.relative_to(base)
                break
            except ValueError:
                continue
        if relative is None:
            relative = None
    else:
        relative = path

    if relative is not None:
        relative = Path(os.path.normpath(str(relative)))
        if (relative.parts and relative.parts[0] in {"src", "include", "external"}
                and ".." not in relative.parts):
            # Cache validity must describe the exact inputs this attempt built.
            # A live edit after snapshot creation cannot invalidate an object
            # compiled from the older frozen source. Once snapshots are pruned,
            # fall back to ROOT so the persistent dep index remains usable.
            snapshot_path = SOURCE_ROOT / relative
            live_path = ROOT / relative
            path = snapshot_path if snapshot_path.is_file() else live_path
        else:
            path = ROOT / relative
    # Non-project dependencies (toolchain/system headers, generated paths, etc.)
    # keep their original absolute path and are still checked for freshness.
    key = os.path.normcase(os.path.normpath(str(path)))
    if key not in cache:
        try:
            cache[key] = os.stat(path)
        except OSError:
            cache[key] = None
    return cache[key]


def seed_object_cache(out_root: Path, object_dir: Path) -> int:
    """Reuse objects from an earlier generation when flags match.

    The generation dirs from before this change kept their objects in
    generation-N/obj. Copy missing objects/deps into the persistent cache so a
    diagnostic build does not restart from zero.
    """
    candidates: list[tuple[int, Path]] = []
    for obj_dir in out_root.glob("generation-*/obj"):
        if obj_dir.resolve() == object_dir.resolve():
            continue
        count = sum(1 for _ in obj_dir.glob("*.o"))
        if count:
            candidates.append((count, obj_dir))
    if not candidates:
        return 0
    _, source_dir = max(candidates)
    copied = 0
    for obj in source_dir.glob("*.o"):
        destination = object_dir / obj.name
        if not destination.exists():
            shutil.copy2(obj, destination)
            copied += 1
        dep = obj.with_suffix(".d")
        destination_dep = object_dir / dep.name
        if dep.exists() and not destination_dep.exists():
            shutil.copy2(dep, destination_dep)
    return copied


SNAPSHOT_DEPENDENCY_MARKER = "/.dev/build-snapshots/"


def live_project_path(token: str) -> Path:
    """Map a recorded dependency path back to the live working tree.

    A depfile records the tree that compiled the object. Cached objects may
    reference an older ``.dev/build-snapshots/<id>/source/...`` copy, so
    comparing that copy's mtime hides a live header edit for as long as the
    object survives. That is exactly how generation-1192 shipped a stale
    ``server-packets.o`` for over an hour after ``ServerGamemodeState`` grew
    (2026-12-10 run 20261210_223230: the TU kept reading ``matchMode`` at the
    old offset and crashed on the first equip intent).
    """
    norm = token.replace("\\", "/")
    marker_at = norm.find(SNAPSHOT_DEPENDENCY_MARKER)
    if marker_at >= 0:
        source_at = norm.find("/source/", marker_at)
        if source_at >= 0:
            return ROOT / norm[source_at + len("/source/"):]
    path = Path(token)
    if path.is_absolute():
        try:
            return ROOT / path.relative_to(SOURCE_ROOT)
        except ValueError:
            return path
    return ROOT / path


def dep_is_stale(obj: Path, dep: Path, *, use_pch: bool = True) -> bool:
    if not obj.is_file() or not dep.is_file():
        return True
    try:
        if obj.stat().st_size == 0 or dep.stat().st_size == 0:
            return True
        object_time = obj.stat().st_mtime_ns
        object_time_ns = object_time
        text = dep.read_text(encoding="utf-8", errors="replace")
    except OSError:
        return True
    # GCC .d files are Makefile rules with a Windows drive-letter target, so a
    # naive ":" split breaks on the drive letter. Join continuations, drop the
    # target prefix, then split dependencies on whitespace. Backslashes remain
    # part of the path and must not be replaced with spaces. -MP phony targets
    # end with ':' and are not dependencies.
    text = re.sub(r"\\\r?\n", " ", text)
    match = re.match(r"^.*?\.o\s*:\s*(.*)$", text, re.S)
    if not match:
        return True
    if use_pch:
        pch = ROOT / "src" / "pch.h.gch"
        if pch.exists() and pch.stat().st_mtime_ns >= object_time_ns:
            return True
    for token in match.group(1).split():
        if token.endswith(":") or token.endswith("pch.h.gch"):
            continue
        dependency = live_project_path(token)
        try:
            if dependency.stat().st_mtime_ns >= object_time_ns:
                return True
        except OSError:
            return True
    return False


def _native_available_ram_mb():
    """Available physical RAM in MiB via GlobalMemoryStatusEx (no psutil)."""
    try:
        import ctypes

        class MemoryStatusEx(ctypes.Structure):
            _fields_ = [
                ("dwLength", ctypes.c_ulong),
                ("dwMemoryLoad", ctypes.c_ulong),
                ("ullTotalPhys", ctypes.c_ulonglong),
                ("ullAvailPhys", ctypes.c_ulonglong),
                ("ullTotalPageFile", ctypes.c_ulonglong),
                ("ullAvailPageFile", ctypes.c_ulonglong),
                ("ullTotalVirtual", ctypes.c_ulonglong),
                ("ullAvailVirtual", ctypes.c_ulonglong),
                ("ullAvailExtendedVirtual", ctypes.c_ulonglong),
            ]

        status = MemoryStatusEx()
        status.dwLength = ctypes.sizeof(status)
        if ctypes.windll.kernel32.GlobalMemoryStatusEx(ctypes.byref(status)):
            return status.ullAvailPhys / (1024.0 * 1024.0)
    except Exception:
        return None
    return None


def _native_host_cpu_percent(window_seconds: float = 0.4):
    """Whole-host CPU percent from GetSystemTimes deltas (no psutil)."""
    try:
        import ctypes

        class FileTime(ctypes.Structure):
            _fields_ = [("low", ctypes.c_ulong), ("high", ctypes.c_ulong)]

        def read():
            idle, kernel, user = FileTime(), FileTime(), FileTime()
            if not ctypes.windll.kernel32.GetSystemTimes(
                    ctypes.byref(idle), ctypes.byref(kernel), ctypes.byref(user)):
                return None
            def value(item):
                return (int(item.high) << 32) | int(item.low)
            return value(idle), value(kernel), value(user)

        first = read()
        if first is None:
            return None
        time.sleep(max(0.05, window_seconds))
        second = read()
        if second is None:
            return None
        idle_delta = second[0] - first[0]
        total_delta = (second[1] - first[1]) + (second[2] - first[2])
        if total_delta <= 0:
            return None
        return max(0.0, 100.0 * (total_delta - idle_delta) / total_delta)
    except Exception:
        return None


def host_admission_sample(*, cpu_window: float = 0.4) -> dict:
    """Cheap C5 admission evidence: RAM and host CPU.

    Native Windows counters first, psutil only as a fallback (the build worker
    may run under an interpreter without third-party packages). In warn mode the
    caller records evidence and continues; in enforce mode a blocker fails the
    attempt in under two seconds, before the object scan and any compile.
    Thresholds follow docs/specs/dev-loop/build-preflight-and-admission.md and
    are overridable with MIMITA_BUILD_MIN_RAM_MB / MIMITA_BUILD_MAX_CPU.
    """
    fields: dict = {"ram_available_mb": None, "host_cpu_percent": None,
                    "admission_provider": "native"}
    blockers: list[dict] = []
    try:
        min_ram_mb = float(os.environ.get("MIMITA_BUILD_MIN_RAM_MB", "1024"))
    except ValueError:
        min_ram_mb = 1024.0
    try:
        max_cpu = float(os.environ.get("MIMITA_BUILD_MAX_CPU", "90"))
    except ValueError:
        max_cpu = 90.0

    ram_mb = _native_available_ram_mb()
    cpu_percent = _native_host_cpu_percent(cpu_window)
    if ram_mb is None or cpu_percent is None:
        try:
            import psutil  # noqa: PLC0415 - fallback only
            if ram_mb is None:
                ram_mb = psutil.virtual_memory().available / (1024.0 * 1024.0)
            if cpu_percent is None:
                cpu_percent = psutil.cpu_percent(interval=cpu_window)
            fields["admission_provider"] = "psutil"
        except Exception as error:
            fields["admission_error"] = str(error)

    if ram_mb is not None:
        fields["ram_available_mb"] = round(float(ram_mb), 1)
        if fields["ram_available_mb"] < min_ram_mb:
            blockers.append({
                "code": "low_ram",
                "detail": f"{fields['ram_available_mb']:.0f} MB free < {min_ram_mb:.0f} MB"})
    if cpu_percent is not None:
        fields["host_cpu_percent"] = round(float(cpu_percent), 1)
        if fields["host_cpu_percent"] > max_cpu:
            blockers.append({
                "code": "high_cpu",
                "detail": f"{fields['host_cpu_percent']:.0f}% host CPU > {max_cpu:.0f}%"})
    if ram_mb is None and cpu_percent is None:
        fields.setdefault("admission_error", "no counters available")
    return {"fields": fields, "blockers": blockers}


def build(args: argparse.Namespace) -> int:
    gate_mode = os.environ.get("MIMITA_BUILD_GATES", "warn").strip().lower()
    if gate_mode not in ("off", "warn", "enforce"):
        gate_mode = "warn"
    admission_box: dict = {}
    admission_thread = None
    if gate_mode != "off":
        def _sample_admission() -> None:
            admission_box["result"] = host_admission_sample()

        admission_thread = threading.Thread(
            target=_sample_admission, name="game-build-admission", daemon=True)
        admission_thread.start()
    from build_toolchain import compiler, ccache, glfw_include, glfw_lib, runtime_path, run_tool

    worker_entry_started = time.monotonic()
    worker_entry_utc = utc_now()
    attempt_context = {}
    if args.attempt_context:
        try:
            attempt_context = read_json(Path(args.attempt_context))
        except (OSError, json.JSONDecodeError):
            attempt_context = {}
    out_root = (ROOT / args.out).resolve() if not Path(args.out).is_absolute() else Path(args.out)
    progress_path = out_root / "progress.json"
    last_attempt_path = out_root / "last-attempt.json"
    current_path = out_root / "current.json"
    timing_value = attempt_context.get("timing_path")
    timing_path = Path(timing_value) if timing_value else None
    attempt_started = float(attempt_context.get(
        "attempt_started_monotonic", time.monotonic()))
    attempt_id = str(attempt_context.get("build_attempt_id") or "")
    revision = str(attempt_context.get("revision") or "")
    generation: int | None = None
    early_progress = {}
    same_attempt = False
    if progress_path.is_file():
        try:
            candidate = read_json(progress_path)
        except (OSError, json.JSONDecodeError):
            candidate = {}
        if attempt_id and str(candidate.get("build_attempt_id") or "") == attempt_id:
            early_progress = candidate
            same_attempt = True
    if not same_attempt:
        early_progress["timeline"] = []

    def emit_result(payload: dict) -> None:
        encoded = json.dumps(payload, separators=(",", ":"))
        if payload.get("status") == "failed":
            _emit_stdout("[GAME_ERROR] " + encoded, wait=True, timeout=1.0)
        _emit_stdout("[GAME_RESULT] " + encoded, wait=True, timeout=2.0)

    def write_last_attempt(status: str, phase: str, **fields) -> None:
        payload = {
            "schema_version": 1,
            "build_attempt_id": attempt_id,
            "source_generation": attempt_context.get("source_generation"),
            "revision": revision,
            "generation": generation,
            "status": status,
            "phase": phase,
            "generated_utc": utc_now(),
            **fields,
        }
        try:
            write_json_atomic(last_attempt_path, payload)
        except OSError:
            pass

    def early_fail(phase: str, message: str, exit_code: int,
                   **fields) -> int:
        now = time.monotonic()
        ended_elapsed_ms = round((now - attempt_started) * 1000, 3)
        prior_starts = [row for row in early_progress.get("timeline", [])
                        if row.get("event") == "phase.started"
                        and row.get("phase") == phase
                        and isinstance(row.get("elapsed_ms"), (int, float))]
        started_elapsed_ms = (float(prior_starts[-1]["elapsed_ms"])
                              if prior_starts else None)
        failure_event = {
            "event": "phase.failed", "phase": phase, "time_utc": utc_now(),
            "elapsed_ms": ended_elapsed_ms,
            "accounting_scope": "inclusive_wall_interval", "result": "failed",
        }
        if started_elapsed_ms is not None:
            failure_event["started_elapsed_ms"] = started_elapsed_ms
            failure_event["duration_ms"] = round(
                max(0.0, ended_elapsed_ms - started_elapsed_ms), 3)
        early_progress.update({
            "status": "failed", "phase": phase, "failed_phase": phase,
            "error": message, "updated_utc": utc_now(),
            "elapsed_s": round(now - attempt_started, 3),
        })
        early_progress.setdefault("timeline", []).append(failure_event)
        early_progress["timeline"] = early_progress["timeline"][-128:]
        if timing_path is not None:
            try:
                timing_path.parent.mkdir(parents=True, exist_ok=True)
                with timing_path.open("a", encoding="utf-8", newline="\n") as handle:
                    handle.write(json.dumps({**failure_event,
                        "build_attempt_id": attempt_context.get("build_attempt_id"),
                        "revision": attempt_context.get("revision")},
                        separators=(",", ":")) + "\n")
                    handle.flush()
            except OSError:
                pass
        try:
            write_json_atomic(progress_path, early_progress)
        except OSError:
            pass
        write_last_attempt("failed", phase, error=message, **fields)
        emit_result({"status": "failed", "phase": phase, "error": message,
                     "build_attempt_id": attempt_id, "revision": revision,
                     **fields})
        safe_print(f"[GAME BUILD] {message}", file=sys.stderr, flush=True)
        return exit_code

    def early_phase(name: str, started: float | None = None, *, completed: bool = False,
                    **fields) -> float:
        now = time.monotonic()
        utc = utc_now()
        if not completed:
            started = now
            phase_event = {"event": "phase.started", "phase": name, "time_utc": utc,
                           "elapsed_ms": round((now - attempt_started) * 1000, 3),
                           "started_elapsed_ms": round((now - attempt_started) * 1000, 3),
                           "accounting_scope": "inclusive_wall_interval"}
        else:
            duration_ms = round((now - (started or now)) * 1000, 3)
            phase_event = {"event": "phase.completed", "phase": name,
                           "time_utc": utc, "duration_ms": duration_ms,
                           "elapsed_ms": round((now - attempt_started) * 1000, 3),
                           "accounting_scope": "inclusive_wall_interval"}
            fields["phase_duration_ms"] = duration_ms
        phase_event.update(fields)
        early_progress.update({
            "status": "running", "phase": name,
            "phase_started_utc": utc if not completed else early_progress.get("phase_started_utc", utc),
            "updated_utc": utc,
            "elapsed_s": round(now - attempt_started, 3),
        })
        early_progress.setdefault("timeline", []).append(phase_event)
        early_progress["timeline"] = early_progress["timeline"][-128:]
        try:
            write_json_atomic(progress_path, early_progress)
        except OSError:
            pass
        if timing_path is not None:
            try:
                timing_path.parent.mkdir(parents=True, exist_ok=True)
                with timing_path.open("a", encoding="utf-8", newline="\n") as handle:
                    handle.write(json.dumps({**phase_event,
                        "build_attempt_id": attempt_context.get("build_attempt_id"),
                        "revision": attempt_context.get("revision")},
                        separators=(",", ":")) + "\n")
                    handle.flush()
            except OSError:
                pass
        return started if started is not None else now

    input_phase = early_phase("worker_input_validation")

    if args.sources_file:
        sources_path = Path(args.sources_file)
        if not sources_path.is_absolute():
            sources_path = ROOT / sources_path
        try:
            sources, build_args = sources_from_file(sources_path)
        except (OSError, ValueError) as error:
            return early_fail("worker_input_validation", str(error), 3)
        if build_args.get("no_pch"):
            args.pch = False
        revision = hashlib.sha256(
            "\n".join(f"{item['path']}:{item['sha256']}" for item in sources).encode("utf-8")
        ).hexdigest()
        manifest = {"revision": revision, "sources": sources}
    else:
        manifest_path = Path(args.manifest)
        if not manifest_path.is_absolute():
            manifest_path = ROOT / manifest_path
        manifest = read_json(manifest_path)
        revision = str(manifest.get("revision") or "")
        if args.revision and revision != args.revision:
            return early_fail(
                "worker_input_validation",
                f"revision mismatch: {revision} != {args.revision}", 3)
        sources = select_game_sources(manifest)

    if args.revision and args.sources_file and revision != args.revision:
        return early_fail(
            "worker_input_validation",
            f"revision mismatch: {revision} != {args.revision}", 3)

    early_phase("worker_input_validation", input_phase, completed=True,
                source_count=len(sources), revision=str(revision or ""))

    change_report = None
    if args.change_report:
        report_path = Path(args.change_report)
        if not report_path.is_absolute():
            report_path = ROOT / report_path
        change_report = read_json(report_path)
        if not change_report:
            return early_fail("worker_input_validation",
                              f"unreadable change report: {report_path}", 3)
        reported_revision = change_report.get("new_revision", change_report.get("revision"))
        if reported_revision and revision and reported_revision != revision:
            return early_fail(
                "worker_input_validation",
                f"change report revision mismatch: {reported_revision} != {revision}",
                3)
    if not sources:
        return early_fail("worker_input_validation",
                          "no game-owned sources in manifest", 3)
    if args.list:
        safe_print(f"[GAME BUILD] revision={manifest.get('revision')} game_sources={len(sources)}")
        for item in sources:
            safe_print(f"  {item['path']}")
        return 0

    coherence_started = early_phase("initial_source_coherence")
    initial_errors = verify_coherent(SOURCE_ROOT, sources)
    early_phase("initial_source_coherence", coherence_started, completed=True,
                checked_sources=len(sources), error_count=len(initial_errors))
    if initial_errors:
        return early_fail("initial_source_coherence",
                          f"game source changed before build: {initial_errors[0]}",
                          2, errors=initial_errors[:20])

    # The probe module is a separate validation export. The whole-game DLL uses
    # src/game/game-module.cpp as its GameModuleV1 entry point.
    if not args.sources_file:
        sources = [s for s in sources
                   if s.get("path") != "src/game/probe/npc-target-probe-module.cpp"]

    # ── Admission gate (C5, warn-only by default) ────────────────────────
    # MIMITA_BUILD_GATES=off|warn|enforce. Warn records evidence and continues;
    # enforce fails here, before the object scan and any compile, so a doomed
    # attempt costs under two seconds instead of minutes. The host CPU sample
    # runs on a background thread from worker entry so its 0.4 s window overlaps
    # manifest read/coherence instead of serializing them.
    if gate_mode != "off":
        admission = {}
        if admission_thread is not None:
            admission_thread.join(timeout=2.0)
            admission = admission_box.get("result") or {}
        if not admission:
            admission = host_admission_sample()
        remember_host_resource_sample(
            admission.get("fields", {}).get("host_cpu_percent"),
            admission.get("fields", {}).get("ram_available_mb"))
        admission_fields = {"admission_mode": gate_mode, **admission["fields"]}
        admission_blockers = admission["blockers"]
        admission_started = early_phase(
            "admission", admission_status="block" if admission_blockers else "pass",
            admission_blockers=admission_blockers, **admission_fields)
        early_phase("admission", admission_started, completed=True,
                    admission_status="block" if admission_blockers else "pass",
                    admission_blockers=admission_blockers, **admission_fields)
        if admission_blockers and gate_mode == "enforce":
            reason = "; ".join(
                f"{item['code']}: {item['detail']}" for item in admission_blockers)
            return early_fail("admission", f"admission blocked: {reason}", 4,
                              admission_blockers=admission_blockers,
                              **admission_fields)

    toolchain_started = early_phase("toolchain_setup")
    toolchain_started_utc = str(early_progress.get("phase_started_utc") or utc_now())
    try:
        cxx = compiler()
        os.environ["PATH"] = runtime_path(cxx) + os.pathsep + os.environ.get("PATH", "")
        cache = ccache(cxx)
        glfw_inc = glfw_include()
        glfw_lib_dir = glfw_lib()
    except FileNotFoundError as error:
        return early_fail("toolchain_setup", f"toolchain unavailable: {error}", 4)
    toolchain_seconds = round(time.monotonic() - toolchain_started, 3)

    worker_priority = set_process_priority(args.priority)
    compiler_creationflags = build_tool_creation_flags(args.priority)

    active_compile_processes: dict[int, subprocess.Popen] = {}
    active_compile_lock = threading.Lock()
    resource_preempted: set[int] = set()
    stop_event = threading.Event()

    def terminate_compile_process(pid: int,
                                  process: subprocess.Popen) -> None:
        if os.name == "nt":
            try:
                subprocess.run(
                    ["taskkill", "/F", "/T", "/PID", str(pid)],
                    stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                    timeout=5.0,
                    creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
            except (OSError, subprocess.TimeoutExpired):
                pass
        if process.poll() is None:
            try:
                process.kill()
            except OSError:
                pass

    def cancel_active_compile_processes() -> None:
        stop_event.set()
        with active_compile_lock:
            active = list(active_compile_processes.items())
        for pid, process in active:
            terminate_compile_process(pid, process)

    def run_build_tool(command, *, tracked_compile: bool = False, **kwargs):
        if os.name == "nt":
            kwargs["creationflags"] = compiler_creationflags
        if not tracked_compile:
            return run_tool(command, **kwargs)
        return _run_tracked_compile_process(
            command, kwargs, active_processes=active_compile_processes,
            active_lock=active_compile_lock, stop_event=stop_event,
            terminate_process=terminate_compile_process,
            resource_preempted=resource_preempted)

    setup_started = time.monotonic()
    jobs, job_resource = memory_aware_jobs(args.jobs)
    if jobs <= 0:
        # No artificial one-job crawl. The host cannot fund a compile job, so
        # record a clear blocker; the requesting agent waits/asks for resources.
        message = (
            "host resources are below one compile job: "
            f"available_ram_mb={job_resource.get('available_ram_mb')}, "
            f"cpu_percent={job_resource.get('cpu_percent')}, "
            f"reserve_mb={job_resource.get('reserve_mb')}, "
            f"per_job_mb={job_resource.get('per_job_mb')}. "
            "Free memory or wait for the resource gate; not starting a "
            "one-job crawl.")
        safe_print(f"[GAME BUILD] resource_blocked: {message}", flush=True)
        write_last_attempt("failed", "resource_blocked", error=message,
                           resource=job_resource)
        return 2
    if job_resource.get("critical") and args.priority not in (
            "normal", "below_normal", "idle"):
        # Only extreme pressure lowers high/realtime priority; an explicit
        # normal build priority is preserved.
        args.priority = "normal"
        worker_priority = set_process_priority(args.priority)
        compiler_creationflags = build_tool_creation_flags(args.priority)
    common_flags = [
        "-std=c++17",
        "-O2" if args.build_mode == "release" else "-Og",
        "-g" if args.build_mode == "release" else "-g1",
        "-pipe",
        "-MMD",
        "-MP",
        "-fpch-preprocess",
    ]
    rocketsim_backend_enabled = any(
        str(item.get("path") or "").replace("\\", "/") ==
        "src/vehicles/rocketsim-backend.cpp" for item in sources)
    rocketsim_include_dir = ROOT / "build" / "dependencies" / "rocketsim" / "include"
    rocketsim_source_root = Path(
        os.environ.get("MIMITA_ROCKETSIM_ROOT", r"C:\mimita-reference\rocketsim"))
    dependency_include_dirs = (
        [str(rocketsim_include_dir),
         str(rocketsim_source_root / "src"),
         str(rocketsim_source_root / "libsrc" / "bullet3-3.24")]
        if rocketsim_backend_enabled else [])
    # The pinned RocketSim checkout must never shadow standard headers. Its
    # Bullet root contains a VERSION file (content "3.24") and NTFS is
    # case-insensitive, so a plain -I of libsrc/bullet3-3.24 makes
    # `#include <version>` (pulled by nlohmann via avatar.h -> player.h)
    # resolve to that text file and every MiMITA TU fails with
    # "expected unqualified-id before numeric constant".
    # Evidence: game-dll-20261213T181532195498Z-ce3c05 failed phase=compile on
    # src/debug/debug-visuals-scene.cpp with
    # C:\mimita-reference\rocketsim\libsrc\bullet3-3.24/version:1:1.
    # -idirafter searches after the standard system directories, so bullet's
    # BulletCollision/... and RocketSim.h still resolve while <version>,
    # <algorithm>, <cmath> keep their standard meaning. Issue: issue-e5a086b0a441.
    dependency_include_flags = [
        token
        for directory in dependency_include_dirs
        for token in ("-idirafter", directory)
    ]
    # The actual command reads headers from the frozen snapshot (relative to the
    # compile cwd), while the cache identity is computed from the historical
    # repository paths so an unchanged tree keeps its existing object cache.
    base_flags = [*common_flags,
                  *[f"-I{directory}" for directory in INCLUDE_DIRS],
                  *dependency_include_flags,
                  f"-I{glfw_inc}", *DEFINE_FLAGS]
    logical_flags = [*common_flags,
                     *[f"-I{ROOT / directory}" for directory in INCLUDE_DIRS],
                     *dependency_include_flags,
                     f"-I{glfw_inc}", *DEFINE_FLAGS]
    if args.pch:
        # Keep the repository PCH: only pch.h and its includes stay live; every
        # other header comes from the snapshot.
        base_flags += ["-include", str(ROOT / "src" / "pch.h")]
        logical_flags += ["-include", "pch.h"]
    if args.sources_file and not args.no_probe_bridge:
        base_flags.append("-DMIMITA_PROBE_BRIDGE")
        logical_flags.append("-DMIMITA_PROBE_BRIDGE")

    flags_hash = flags_identity(cxx, logical_flags, args.build_mode, args.pch)
    if args.linker == "auto":
        args.linker = ("lld" if (Path(cxx).parent / "ld.lld.exe").is_file()
                       else "gnu")
    linker_name = "ld.lld.exe" if args.linker == "lld" else "ld.exe"
    linker_path = Path(cxx).parent / linker_name
    if not linker_path.is_file():
        message = f"requested game DLL linker is missing: {linker_path}"
        return early_fail("linker_selection", message, 1)
    linker_stat = linker_path.stat()
    linker_stamp = f"{linker_stat.st_size}:{linker_stat.st_mtime_ns}"
    link_identity_parts = [
        *LINK_LIBS, "manifold-prebuilt", f"glfw={Path(glfw_lib_dir).as_posix()}",
        f"abi={ABI_VERSION}"]
    if rocketsim_backend_enabled:
        link_identity_parts.append("rocketsim-backend=enabled")
    if args.linker == "lld":
        link_identity_parts.append(f"linker=lld:{linker_stamp}")
    link_identity = hashlib.sha256(
        "\n".join(link_identity_parts).encode("utf-8")).hexdigest()[:16]
    try:
        compiler_stat = Path(cxx).stat()
        compiler_stamp = f"{compiler_stat.st_size}:{compiler_stat.st_mtime_ns}"
    except OSError:
        compiler_stamp = ""
    object_dir = out_root / "objects" / flags_hash
    object_dir.mkdir(parents=True, exist_ok=True)
    already_seeded = any(object_dir.glob("*.o"))
    seeded = (0 if args.no_seed or already_seeded
              else seed_object_cache(out_root, object_dir))
    try:
        object_cache_rel = str(object_dir.relative_to(ROOT))
    except ValueError:
        object_cache_rel = str(object_dir)
    early_phase("generation_and_cache_setup", setup_started, completed=True,
                object_cache=object_cache_rel, seeded_objects=seeded, jobs=jobs)
    progress = Progress(out_root, revision, len(sources), jobs,
                        args.priority, object_dir, seeded, attempt_context)
    progress.set(job_policy=job_resource, jobs=jobs, resource=job_resource)
    progress.set(worker_priority=worker_priority,
                 compiler_creationflags=compiler_creationflags)
    progress.log(
        f"[PRIORITY] worker requested={args.priority} "
        f"status={worker_priority.get('status')} "
        f"effective_class={worker_priority.get('effective_class', 'unknown')}; "
        f"compiler_child_flags=0x{compiler_creationflags:x}")
    rocketsim_dependency = None
    rl_physics_target = None
    rocketgpu_dependency = None
    rl_rocketgpu_target = None
    if rocketsim_backend_enabled:
        dependency_started = progress.subphase_start(
            "dependency.rocketsim_static",
            source="external/rocketsim pinned checkout",
            compiler=str(cxx), requested_standard="c++17", jobs=jobs)
        try:
            from rocketsim_dependency import (
                RocketSimDependencyError, ensure_rocketsim_library)
            rocketsim_dependency = ensure_rocketsim_library(
                repo_root=ROOT, compiler=cxx, jobs=jobs,
                run_build_tool=run_build_tool, progress=progress)
        except Exception as error:
            elapsed = round(time.monotonic() - dependency_started, 3)
            message = str(error)
            progress.subphase_end(
                "dependency.rocketsim_static", dependency_started,
                outcome="failed", error=message, elapsed_seconds=elapsed)
            progress.finish(
                "rocketsim_dependency_failed", failed_phase="rocketsim_dependency",
                error=message, phase="rocketsim_dependency_failed")
            write_last_attempt("failed", "rocketsim_dependency", error=message,
                               elapsed_seconds=elapsed,
                               requested_revision="c2baacb8f4b441dd8505e63c2aeb5a1679b60b02")
            emit_result({"status": "failed", "phase": "rocketsim_dependency",
                         "error": message, "build_attempt_id": attempt_id,
                         "revision": revision})
            safe_print(f"[GAME BUILD] RocketSim dependency failed: {message}",
                  file=sys.stderr, flush=True)
            return 2
        progress.subphase_end(
            "dependency.rocketsim_static", dependency_started,
            outcome="cache_hit" if rocketsim_dependency["cache_hit"] else "built",
            cache_key=rocketsim_dependency["cache_key"],
            library_sha256=rocketsim_dependency["library_sha256"],
            source_count=rocketsim_dependency["source_count"],
            build_seconds=rocketsim_dependency["build_seconds"])
        progress.data["dependency_artifacts"] = {
            "rocketsim": rocketsim_dependency}
        link_identity_parts.append(
            f"rocketsim-sha256={rocketsim_dependency['library_sha256']}")
        link_identity = hashlib.sha256(
            "\n".join(link_identity_parts).encode("utf-8")).hexdigest()[:16]
        progress.set(dependency_artifacts={"rocketsim": rocketsim_dependency})
        dependency_started = progress.subphase_start(
            "dependency.rl_physics_isolated",
            source="src/rl_physics", compiler=str(cxx),
            requested_standard="c++17", jobs=jobs)
        try:
            from rl_physics_target import (
                RLPhysicsTargetError, ensure_rl_physics_target)
            rl_physics_target = ensure_rl_physics_target(
                repo_root=ROOT, compiler=cxx, jobs=jobs,
                run_build_tool=run_build_tool, progress=progress,
                rocketsim=rocketsim_dependency)
        except Exception as error:
            elapsed = round(time.monotonic() - dependency_started, 3)
            message = str(error)
            progress.subphase_end(
                "dependency.rl_physics_isolated", dependency_started,
                outcome="failed", error=message, elapsed_seconds=elapsed)
            progress.finish(
                "rl_physics_target_failed",
                failed_phase="rl_physics_target", error=message,
                phase="rl_physics_target_failed")
            write_last_attempt(
                "failed", "rl_physics_target", error=message,
                elapsed_seconds=elapsed)
            emit_result({"status": "failed", "phase": "rl_physics_target",
                         "error": message, "build_attempt_id": attempt_id,
                         "revision": revision})
            safe_print(f"[GAME BUILD] RL physics target failed: {message}",
                  file=sys.stderr, flush=True)
            return 2
        progress.subphase_end(
            "dependency.rl_physics_isolated", dependency_started,
            outcome=("cache_hit" if rl_physics_target["core_cache_hit"]
                     and rl_physics_target["worker_cache_hit"] else "built"),
            core_cache_key=rl_physics_target["core_cache_key"],
            worker_cache_key=rl_physics_target["worker_cache_key"],
            core_archive_sha256=rl_physics_target["core_archive_sha256"],
            core_build_seconds=rl_physics_target["core_build_seconds"],
            worker_build_seconds=rl_physics_target["worker_build_seconds"])
        progress.data["dependency_artifacts"] = {
            "rocketsim": rocketsim_dependency,
            "rl_physics": rl_physics_target}
        link_identity_parts.append(
            "rl-physics-core-sha256=" +
            rl_physics_target["core_archive_sha256"])
        link_identity = hashlib.sha256(
            "\n".join(link_identity_parts).encode("utf-8")).hexdigest()[:16]
    rocketgpu_root = Path(os.environ.get(
        "MIMITA_ROCKETGPU_ROOT", r"C:\mimita-reference\rocketgpu"))
    if rocketgpu_root.is_dir():
        dependency_started = progress.subphase_start(
            "dependency.rocketgpu_cpu",
            source="external/rocketgpu pinned checkout",
            compiler=str(cxx), requested_standard="c++17", jobs=jobs)
        try:
            from rocketgpu_dependency import (
                RocketGPUDependencyError, ensure_rocketgpu_runtime)
            rocketgpu_dependency = ensure_rocketgpu_runtime(
                repo_root=ROOT, compiler=cxx, jobs=jobs,
                run_build_tool=run_build_tool, progress=progress)
        except Exception as error:
            elapsed = round(time.monotonic() - dependency_started, 3)
            message = f"{error}\n{traceback.format_exc()}"
            progress.subphase_end(
                "dependency.rocketgpu_cpu", dependency_started,
                outcome="failed", error=message, elapsed_seconds=elapsed)
            progress.finish(
                "rocketgpu_dependency_failed",
                failed_phase="rocketgpu_dependency", error=message,
                phase="rocketgpu_dependency_failed")
            write_last_attempt(
                "failed", "rocketgpu_dependency", error=message,
                elapsed_seconds=elapsed)
            emit_result({"status": "failed", "phase": "rocketgpu_dependency",
                         "error": message, "build_attempt_id": attempt_id,
                         "revision": revision})
            safe_print(f"[GAME BUILD] RocketGPU dependency failed: {message}",
                  file=sys.stderr, flush=True)
            return 2
        progress.subphase_end(
            "dependency.rocketgpu_cpu", dependency_started,
            outcome="cache_hit" if rocketgpu_dependency["cache_hit"]
            and rocketgpu_dependency["worker_cache_hit"] else "built",
            cache_key=rocketgpu_dependency["cache_key"],
            worker_cache_key=rocketgpu_dependency["worker_sha256"],
            library_sha256=rocketgpu_dependency["library_sha256"],
            build_seconds=rocketgpu_dependency["build_seconds"],
            worker_build_seconds=rocketgpu_dependency["worker_build_seconds"])
        progress.data.setdefault("dependency_artifacts", {})[
            "rocketgpu"] = rocketgpu_dependency
    dependency_started = progress.subphase_start(
        "dependency.rl_rocketgpu_simulation",
        source="src/rl_physics/rl_simulation.cpp + RocketGPU adapter",
        compiler=str(cxx), requested_standard="gnu++17", jobs=jobs)
    try:
        from rl_physics_target import (
            RLPhysicsTargetError, ensure_rl_rocketgpu_target)
        rl_rocketgpu_target = ensure_rl_rocketgpu_target(
            repo_root=ROOT, compiler=cxx, jobs=jobs,
            run_build_tool=run_build_tool, progress=progress,
            rocketgpu=rocketgpu_dependency)
    except Exception as error:
        elapsed = round(time.monotonic() - dependency_started, 3)
        message = f"{error}\n{traceback.format_exc()}"
        progress.subphase_end(
            "dependency.rl_rocketgpu_simulation", dependency_started,
            outcome="failed", error=message, elapsed_seconds=elapsed)
        progress.finish(
            "rl_rocketgpu_target_failed",
            failed_phase="rl_rocketgpu_target", error=message,
            phase="rl_rocketgpu_target_failed")
        write_last_attempt(
            "failed", "rl_rocketgpu_target", error=message,
            elapsed_seconds=elapsed)
        emit_result({"status": "failed", "phase": "rl_rocketgpu_target",
                     "error": message, "build_attempt_id": attempt_id,
                     "revision": revision})
        safe_print(f"[GAME BUILD] RL RocketGPU target failed: {message}",
              file=sys.stderr, flush=True)
        return 2
    progress.subphase_end(
        "dependency.rl_rocketgpu_simulation", dependency_started,
        outcome="cache_hit" if rl_rocketgpu_target["cache_hit"] else "built",
        cache_key=rl_rocketgpu_target["cache_key"],
        archive_sha256=rl_rocketgpu_target["archive_sha256"],
        build_seconds=rl_rocketgpu_target["build_seconds"])
    progress.data.setdefault("dependency_artifacts", {})[
        "rl_rocketgpu_simulation"] = rl_rocketgpu_target
    link_identity_parts.append(
        "rl-rocketgpu-simulation-sha256=" +
        rl_rocketgpu_target["archive_sha256"])
    if rocketgpu_dependency is not None:
        link_identity_parts.append(
            "rocketgpu-library-sha256=" +
            rocketgpu_dependency["library_sha256"])
    link_identity = hashlib.sha256(
        "\n".join(link_identity_parts).encode("utf-8")).hexdigest()[:16]
    progress.worker_started_monotonic = worker_entry_started
    progress.data["worker_started_utc"] = worker_entry_utc
    progress.data["phase"] = "toolchain_setup"
    progress.phase_started_monotonic = toolchain_started
    progress.data["phase_started_utc"] = toolchain_started_utc
    progress.set_phase("identity_and_cache",
                       compiler=str(cxx), flags_identity=flags_hash,
                       link_identity=link_identity,
                       linker=args.linker, linker_path=str(linker_path),
                       linker_stamp=linker_stamp,
                       compiler_stamp=compiler_stamp,
                       object_cache=object_cache_rel,
                       seeded_objects=seeded, toolchain_seconds=toolchain_seconds)
    progress.log(f"[GAME BUILD] revision={revision} sources={len(sources)} "
                 f"jobs={jobs} priority={args.priority} seed={seeded} "
                 f"policy={job_resource.get('mode')} "
                 f"cpu={job_resource.get('cpu_percent')} "
                 f"ram_mb={job_resource.get('available_ram_mb')}")
    if job_resource.get("over_limit"):
        progress.log(
            f"[BUILD PRESSURE] host saturated ({job_resource.get('reason')}); "
            f"using aggressive memory-aware jobs={jobs}")
    safe_print(f"[GAME BUILD] revision={revision} sources={len(sources)} "
          f"jobs={jobs} priority={args.priority} cache={object_cache_rel} "
          f"seeded={seeded} policy={job_resource.get('mode')} "
          f"cpu={job_resource.get('cpu_percent')} "
          f"ram_mb={job_resource.get('available_ram_mb')}", flush=True)

    entries: list[tuple[dict, Path, Path]] = []
    objects: list[Path] = []
    for item in sources:
        key = object_key(item)
        obj = object_dir / f"{key}.o"
        dep = object_dir / f"{key}.d"
        entries.append((item, obj, dep))
        objects.append(obj)

    ccache_prefix = [cache] if cache and os.path.isfile(cache) else []
    failures: list[dict] = []

    def normalized(path: str) -> str:
        return str(path).replace("\\", "/")

    changed_header_paths: dict[str, str] = {}
    header_hashes = {
        _dependency_cache_key(str(item["path"])): str(item["sha256"])
        for item in manifest.get("headers", [])
    }
    header_token_cache: dict[str, str] = {}

    def object_inputs_current(obj: Path, dep: Path) -> bool:
        return object_header_identity_matches(
            obj, header_input_signature(parse_depfile(dep), header_hashes,
                                        header_token_cache))

    if change_report:
        for path in ((change_report.get("changed_headers") or []) +
                     (change_report.get("added_headers") or [])):
            changed_header_paths[_dependency_cache_key(path)] = normalized(path)
        progress.header_cost_changed_sources = {
            normalized(path) for path in ((change_report.get("changed") or []) +
                                           (change_report.get("added") or []))
            if str(path).endswith(".cpp")}

    timing_report_paths = {
        normalized(str(path))
        for path in progress.data.get("changed_paths", [])
        if str(path).lower().endswith(".cpp")
    }

    def module_extra_flags(source_path: str) -> list[str]:
        if Path(source_path).name == IDENTITY_PROVIDER_SOURCE:
            return [f"-I{identity_dir}"]
        symbol = FOLDED_MODULE_SYMBOLS.get(source_path)
        if symbol:
            return [f"-I{identity_dir}", "-DMIMITA_MODULE_BUILD",
                    f"-DGetMimitaModuleAPI={symbol}"]
        if source_path in IDENTITY_ONLY_SOURCES:
            return [f"-I{identity_dir}", "-DMIMITA_MODULE_BUILD"]
        return []

    def compile_command(item: dict, obj: Path, dep: Path, *,
                        time_report: bool = False) -> list[str]:
        source_path = normalized(item["path"])
        if Path(source_path).name == IDENTITY_PROVIDER_SOURCE:
            # This generated TU only defines three primitive identity values.
            # Loading the full game PCH made this 258-byte source take 5.26s;
            # compile it with the same MinGW C++ compiler but only its own
            # stable header dependency.
            return [*ccache_prefix, cxx, "-std=c++17", "-O0", "-g0",
                    f"-I{identity_dir}", "-c", item["path"], "-o", str(obj)]
        source_flags = base_flags
        if not source_uses_pch(source_path, args.pch):
            source_flags = list(base_flags)
            pch_path = str(ROOT / "src" / "pch.h")
            for flag_index in range(len(source_flags) - 1):
                if (source_flags[flag_index] == "-include"
                        and source_flags[flag_index + 1] == pch_path):
                    del source_flags[flag_index:flag_index + 2]
                    break
        command = [*ccache_prefix, cxx, *source_flags,
                   *module_extra_flags(source_path)]
        if source_path in ROCKETSIM_CXX20_SOURCES:
            # Last -std wins. RocketSim headers require C++20 + GNU extensions;
            # see ROCKETSIM_CXX20_SOURCES.
            command.append("-std=gnu++20")
        if time_report:
            # Diagnostic-only: this flag does not change generated code or the
            # persistent object-cache identity. It is limited to explicitly
            # changed .cpp inputs so a header fan-out does not flood logs.
            command.append("-ftime-report")
        command.extend(["-MF", str(dep), "-c", item["path"], "-o", str(obj)])
        return command

    def compile_one(item: dict, obj: Path, dep: Path, submitted: float,
                    submitted_utc: str
                    ) -> tuple[str, dict, float, str, float, str, float,
                               dict | None, str]:
        if stop_event.is_set():
            return ("skipped", item, 0.0, "", 0.0, "", 0.0, None,
                    str(obj))
        queue_wait_ms = (time.monotonic() - submitted) * 1000.0
        started_utc, started_elapsed_ms = progress.start_source(
            item["path"], queue_wait_ms=queue_wait_ms,
            submitted_utc=submitted_utc, object_path=str(obj))
        started = time.perf_counter()
        source_path = normalized(item["path"])
        report_requested = source_path in timing_report_paths
        report_started = time.perf_counter()
        result = run_build_tool(compile_command(
                              item, obj, dep, time_report=report_requested),
                          cwd=str(SOURCE_ROOT),
                          stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                          text=True, tracked_compile=True)
        if getattr(result, "resource_preempted", False):
            return ("resource_preempted", item, 0.0, "", queue_wait_ms,
                    started_utc, started_elapsed_ms, None, str(obj))
        output = result.stdout or ""
        diagnostics = None
        if report_requested:
            probe_ms = (time.perf_counter() - report_started) * 1000.0
            diagnostics = parse_gcc_time_report(output)
            if result.returncode != 0 and is_unsupported_time_report(output):
                # Optional compiler instrumentation must not turn a valid game
                # compile into a failed candidate. Retry without the flag only
                # when the compiler clearly rejected that diagnostic option.
                first_output = output
                fallback_started = time.perf_counter()
                result = run_build_tool(compile_command(item, obj, dep),
                                  cwd=str(SOURCE_ROOT),
                                  stdout=subprocess.PIPE,
                                  stderr=subprocess.STDOUT, text=True,
                                  tracked_compile=True)
                if getattr(result, "resource_preempted", False):
                    return ("resource_preempted", item, 0.0, "", queue_wait_ms,
                            started_utc, started_elapsed_ms, None, str(obj))
                fallback_ms = (time.perf_counter() - fallback_started) * 1000.0
                output = result.stdout or ""
                diagnostics = {
                    "format": "gcc-ftime-report",
                    "status": "unsupported_fallback",
                    "unsupported_probe_ms": round(probe_ms, 3),
                    "fallback_compile_ms": round(fallback_ms, 3),
                    "error": first_output[:600],
                }
                if result.returncode != 0:
                    output = (first_output[:1000]
                              + "\n--- retry without optional timing flag ---\n"
                              + output)
        elapsed_ms = (time.perf_counter() - started) * 1000.0
        if result.returncode != 0:
            if stop_event.is_set():
                return ("cancelled", item, elapsed_ms,
                        "cancelled after another translation unit failed",
                        queue_wait_ms, started_utc, started_elapsed_ms,
                        diagnostics, str(obj))
            cancel_active_compile_processes()
            return ("failed", item, elapsed_ms, output,
                    queue_wait_ms, started_utc, started_elapsed_ms,
                    diagnostics, str(obj))
        return ("compiled", item, elapsed_ms, "", queue_wait_ms,
                started_utc, started_elapsed_ms, diagnostics, str(obj))

    def record_compile_result(result: tuple) -> str:
        (status, item, elapsed_ms, output, queue_wait_ms,
         started_utc, started_elapsed_ms, diagnostics, object_path) = result
        if status == "skipped":
            return status
        if status == "compiled":
            obj = Path(object_path)
            write_object_header_identity(obj, obj.with_suffix(".d"),
                                         header_hashes, header_token_cache)
        progress.record(status, item["path"], elapsed_ms, output,
                        queue_wait_ms=queue_wait_ms,
                        started_utc=started_utc,
                        started_elapsed_ms=started_elapsed_ms,
                        object_path=object_path,
                        diagnostics=diagnostics)
        if status == "failed":
            failures.append({"path": normalized(item["path"]),
                             "output": output[:4000]})
        return status

    def run_compile_batch(batch: list[tuple[dict, Path, Path]],
                          max_workers: int) -> None:
        if not batch:
            return
        from dev_loop.build_resource_sampler import COMPILE_JOB_HARD_MAX

        pool_max = min(COMPILE_JOB_HARD_MAX, max(1, int(max_workers)),
                       len(batch))
        capacity, resource = memory_aware_jobs(args.jobs)
        capacity = max(1, min(pool_max, capacity))
        gate = _LiveCompileGate(capacity)
        progress.record_worker_capacity(capacity, resource)
        monitor_stop = threading.Event()

        def monitor_capacity() -> None:
            # The executor stays bounded; resource samples resize admission to
            # it, so increases take effect immediately and decreases wait for
            # active compiler processes to finish before admitting more work.
            current_capacity = capacity
            pressure_samples = 0
            while not monitor_stop.wait(5.0) and not stop_event.is_set():
                ceiling, sample = memory_aware_jobs(args.jobs)
                ceiling = max(1, min(pool_max, ceiling))
                next_capacity, pressure_samples = _adjust_compile_capacity(
                    current_capacity, ceiling, sample, pressure_samples)
                previous = gate.resize(next_capacity)
                current_capacity = next_capacity
                available_mb = sample.get("available_ram_mb")
                if next_capacity > previous and available_mb is not None:
                    required_mb = (
                        sample.get("reserve_mb", 1024)
                        + next_capacity * sample.get("per_job_mb", 384)
                        + 128)
                    if available_mb < required_mb:
                        next_capacity = previous
                        gate.resize(next_capacity)
                    current_capacity = next_capacity
                # Only preempt our own tracked compilers under critical RAM
                # pressure. Their translation units are retried after admission.
                if isinstance(available_mb, (int, float)) and available_mb < 512:
                    with active_compile_lock:
                        candidates = [(pid, proc) for pid, proc in
                                      active_compile_processes.items()
                                      if pid not in resource_preempted
                                      and proc.poll() is None]
                        victims = candidates[-min(2, max(0, len(candidates) - 1)):] \
                            if len(candidates) > 1 else []
                        resource_preempted.update(pid for pid, _ in victims)
                    for pid, process in victims:
                        terminate_compile_process(pid, process)
                    if victims:
                        progress.log(f"[BUILD WORKERS] preempted {len(victims)} "
                                     f"compiler(s) for critical RAM {available_mb} MB")
                progress.record_worker_capacity(next_capacity, sample)
                if previous != next_capacity:
                    progress.log(
                        f"[BUILD WORKERS] capacity {previous}->{next_capacity} "
                        f"ram_mb={sample.get('available_ram_mb')} "
                        f"cpu={sample.get('cpu_percent')} "
                        f"reason={sample.get('reason')}")

        def compile_with_capacity(item: dict, obj: Path, dep: Path,
                                  submitted: float, submitted_utc: str) -> tuple:
            while True:
                if not gate.acquire(stop_event):
                    return ("cancelled", item, 0.0,
                            "cancelled before a compile slot became available",
                            0.0, submitted_utc,
                            (submitted - progress.started_monotonic) * 1000.0,
                            None, str(obj))
                try:
                    result = compile_one(item, obj, dep, submitted, submitted_utc)
                finally:
                    gate.release()
                if result[0] != "resource_preempted":
                    return result
                # An interrupted compiler may leave partial artifacts.
                progress.preempt_source(item["path"])
                obj.unlink(missing_ok=True)
                dep.unlink(missing_ok=True)

        monitor = threading.Thread(
            target=monitor_capacity, name="game-build-capacity", daemon=True)
        monitor.start()
        try:
            with ThreadPoolExecutor(max_workers=pool_max) as executor:
                futures = []
                for item, obj, dep in batch:
                    if stop_event.is_set():
                        break
                    futures.append(executor.submit(
                        compile_with_capacity, item, obj, dep,
                        time.monotonic(), utc_now()))
                for future in as_completed(futures):
                    try:
                        result = future.result()
                    except CancelledError:
                        continue
                    if record_compile_result(result) == "failed":
                        stop_event.set()
                        for pending in futures:
                            pending.cancel()
                        if len(failures) >= args.max_errors:
                            break
        finally:
            monitor_stop.set()
            monitor.join(timeout=1.0)

    def scan_entries(scan_list: list[tuple[dict, Path, Path]], *,
                     handled: set[str], quiet: bool) -> dict:
        base_completed = int(progress.data.get("completed") or 0)
        base_skipped = int(progress.data.get("skipped") or 0)
        scan_started = time.monotonic()
        scan_rows: list[dict] = []
        stale: list[tuple[dict, Path, Path]] = []
        stale_changed_header_dependencies: dict[str, list[str]] = {}
        stat_cache: dict[str, os.stat_result | None] = {}
        external_dependencies: set[str] = set()
        pch = ROOT / "src" / "pch.h.gch"
        try:
            pch_stat = (pch.stat() if args.pch and pch.is_file() else None)
        except OSError:
            pch_stat = None
        scanned = skipped = 0
        dependency_check_ms = parse_ms = stat_ms = 0.0
        dependency_check_rows: list[tuple[str, float]] = []
        dependency_path_and_fanout_ms = 0.0
        dependency_path_normalization_ms = 0.0
        external_dependency_classification_ms = 0.0
        last_snapshot = scan_started
        parsed_tokens: dict[str, list[str] | None] = {}
        stat_targets: set[str] = set()
        header_counts: Counter[str] = Counter()
        prepass_started = time.perf_counter()
        prepass_phase_started = progress.subphase_start(
            "scan.dependency_index_prepass", depfile_total=len(scan_list))
        last_prepass_update = prepass_started
        dep_index_path = object_dir / "dependency-index.json"
        dependency_metadata: dict[str, tuple[bool, str]] = {}
        index_load_started = time.perf_counter()
        dep_index = load_dependency_index(dep_index_path)
        dep_index_load_ms = (time.perf_counter() - index_load_started) * 1000.0
        dep_index_changed = False
        dep_index_seen: set[str] = set()
        progress.scan_prepass(parsed=0, total=len(scan_list), current="",
                              elapsed_s=0.0)
        for index, (item, _obj, dep) in enumerate(scan_list, 1):
            source_path = normalized(item["path"])
            dep_index_seen.add(source_path)
            source_hash = str(item.get("sha256") or "")
            tokens = cached_dependency_tokens(
                dep_index, source_path, source_hash, dep)
            if tokens is None:
                parsed_started = time.perf_counter()
                tokens = parse_depfile(dep)
                parse_ms += (time.perf_counter() - parsed_started) * 1000.0
                if tokens is not None:
                    dep_index_changed = remember_dependency_tokens(
                        dep_index, source_path, source_hash, dep, tokens
                    ) or dep_index_changed
            parsed_tokens[source_path] = tokens
            path_walk_started = time.perf_counter()
            for token in tokens or ():
                metadata = dependency_metadata.get(token)
                if metadata is None:
                    external_started = time.perf_counter()
                    is_external = is_external_dependency(token)
                    external_dependency_classification_ms += (
                        time.perf_counter() - external_started) * 1000.0
                    normalize_started = time.perf_counter()
                    relative = dependency_relative(token)
                    dependency_path_normalization_ms += (
                        time.perf_counter() - normalize_started) * 1000.0
                    metadata = (is_external, relative)
                    dependency_metadata[token] = metadata
                is_external, relative = metadata
                if is_external:
                    external_dependencies.add(token)
                if relative:
                    header_counts[relative] += 1
            dependency_path_and_fanout_ms += (
                time.perf_counter() - path_walk_started) * 1000.0
            if source_path not in handled and tokens:
                stat_targets.update(tokens)
            now = time.perf_counter()
            if index == len(scan_list) or now - last_prepass_update >= 0.5:
                progress.scan_prepass(
                    parsed=index, total=len(scan_list), current=source_path,
                    elapsed_s=now - prepass_started)
                last_prepass_update = now
        index_save_ms = 0.0
        if dep_index_changed or len(dep_index) != len(dep_index_seen):
            index_save_started = time.perf_counter()
            dep_index = {key: value for key, value in dep_index.items()
                         if key in dep_index_seen}
            save_dependency_index(dep_index_path, dep_index)
            index_save_ms = (time.perf_counter() - index_save_started) * 1000.0
        dependency_prepass_ms = (time.perf_counter() - prepass_started) * 1000.0
        dependency_prepass_other_ms = max(
            0.0, dependency_prepass_ms - parse_ms - dependency_path_and_fanout_ms
            - dep_index_load_ms - index_save_ms)
        progress.subphase_end(
            "scan.dependency_index_prepass", prepass_phase_started,
            depfile_count=len(scan_list), parse_ms=round(parse_ms, 3),
            path_and_fanout_ms=round(dependency_path_and_fanout_ms, 3),
            path_normalization_ms=round(dependency_path_normalization_ms, 3),
            external_classification_ms=round(
                external_dependency_classification_ms, 3),
            index_load_ms=round(dep_index_load_ms, 3),
            index_save_ms=round(index_save_ms, 3),
            remaining_loop_work_ms=round(dependency_prepass_other_ms, 3))
        progress.set(scan_phase="object_checks", scan_parsed=len(scan_list),
                     scan_current="", scan_prepass_elapsed_s=round(
                         dependency_prepass_ms / 1000.0),
                     dependency_prepass_ms=round(dependency_prepass_ms, 3),
                     dependency_index_load_ms=round(dep_index_load_ms, 3),
                     dependency_index_save_ms=round(index_save_ms, 3),
                     dependency_path_and_fanout_ms=round(
                         dependency_path_and_fanout_ms, 3))
        stat_prewarm_ms = 0.0
        if stat_targets:
            stat_phase_started = progress.subphase_start(
                "scan.unique_dependency_stat_prewarm",
                unique_path_count=len(stat_targets))
            stat_started = time.perf_counter()
            workers = min(16, max(2, (os.cpu_count() or 4) * 2))
            with ThreadPoolExecutor(max_workers=workers) as executor:
                list(executor.map(
                    lambda token: cached_stat(token, stat_cache),
                    sorted(stat_targets)))
            stat_prewarm_ms = (time.perf_counter() - stat_started) * 1000.0
            progress.subphase_end(
                "scan.unique_dependency_stat_prewarm", stat_phase_started,
                unique_path_count=len(stat_targets))
        progress.set(stat_prewarm_ms=round(stat_prewarm_ms, 3),
                     unique_stat_targets=len(stat_targets))
        object_check_started = time.perf_counter()
        object_check_phase_started = progress.subphase_start(
            "scan.object_freshness_checks", object_count=len(scan_list))
        invalidation_rows: list[dict] = []
        dependency_stats_by_token: dict[str, os.stat_result | None] = {}
        for index, (item, obj, dep) in enumerate(scan_list, 1):
            source_path = normalized(item["path"])
            if source_path in handled:
                continue
            scanned += 1
            check_started = time.perf_counter()
            check_started_utc = utc_now()
            awaiting = (time.monotonic() - progress.started_monotonic) * 1000.0
            dep_tokens = parsed_tokens.get(source_path)
            is_stale = args.force or dep_tokens is None
            stale_reason = ("forced rebuild" if args.force else
                            "missing or invalid dependency file" if dep_tokens is None else "")
            if not is_stale:
                signature = header_input_signature(
                    dep_tokens, header_hashes, header_token_cache)
                if not object_header_identity_matches(obj, signature):
                    is_stale = True
                    stale_reason = "missing or changed header input identity"
            if not is_stale:
                try:
                    object_stat = os.stat(obj)
                except OSError:
                    is_stale = True
                    object_stat = None
                    stale_reason = "object file missing"
                if not is_stale and object_stat.st_size == 0:
                    is_stale = True
                    stale_reason = "object file is empty"
                if not is_stale:
                    # The source itself must be newer-checked here, not only via
                    # the change report. A build whose changed set came from a
                    # stale manifest skipped two edited .cpp files whose callers
                    # recompiled, and the link failed with undefined symbols
                    # after 593 s of compile (attempt
                    # game-dll-20261128T204054281833Z-f985d2). One stat per TU
                    # closes that class permanently.
                    try:
                        source_stat = os.stat(ROOT / source_path)
                        if source_stat.st_mtime >= object_stat.st_mtime:
                            is_stale = True
                            stale_reason = "source newer than object"
                    except OSError:
                        is_stale = True
                        stale_reason = "source missing or unreadable"
                if (not is_stale and pch_stat is not None
                        and source_uses_pch(source_path, args.pch)
                        and pch_stat.st_mtime >= object_stat.st_mtime):
                    is_stale = True
                    stale_reason = "precompiled header is newer than object"
                if not is_stale:
                    for token in dep_tokens or ():
                        if token not in dependency_stats_by_token:
                            dependency_stats_by_token[token] = cached_stat(
                                token, stat_cache)
                        dependency = dependency_stats_by_token[token]
                        if dependency is None:
                            is_stale = True
                            stale_reason = f"dependency missing or unreadable: {token}"
                            break
                        if dependency.st_mtime >= object_stat.st_mtime:
                            is_stale = True
                            stale_reason = f"dependency newer than object: {token}"
                            break
            entry_ms = (time.perf_counter() - check_started) * 1000.0
            dependency_check_ms += entry_ms
            dependency_check_rows.append((item["path"], entry_ms))
            if is_stale:
                stale.append((item, obj, dep))
                if changed_header_paths and dep_tokens:
                    matching_headers = sorted({
                        changed_header_paths[key] for token in dep_tokens
                        if (key := _dependency_cache_key(token))
                        in changed_header_paths})
                    if matching_headers:
                        stale_changed_header_dependencies[
                            normalized(item["path"])] = matching_headers
                invalidation_rows.append({"path": item["path"],
                                          "reason": stale_reason or "unknown stale condition",
                                          "dependency_check_ms": round(entry_ms, 3)})
                continue
            skipped += 1
            check_ended_utc = utc_now()
            check_ended_elapsed_ms = round(
                (time.monotonic() - progress.started_monotonic) * 1000.0, 3)
            skip_row = cache_skipped_translation_unit(
                source_path=source_path, object_path=str(obj),
                dependency_check_ms=entry_ms,
                check_started_utc=check_started_utc,
                check_ended_utc=check_ended_utc,
                started_elapsed_ms=awaiting,
                ended_elapsed_ms=check_ended_elapsed_ms,
                build_attempt_id=str(progress.data.get("build_attempt_id") or ""),
                source_generation=progress.data.get("source_generation"),
                generation=progress.data.get("generation"),
                revision=str(progress.data.get("revision") or ""))
            skip_row["sequence"] = base_completed + skipped
            scan_rows.append(skip_row)
            if not quiet and (time.monotonic() - last_snapshot >= 0.25
                              or index == len(scan_list)):
                progress.bulk_file_events(scan_rows)
                scan_rows = []
                progress.scan_snapshot(
                    scanned=scanned,
                    skipped=base_skipped + skipped,
                    stale=len(stale),
                    completed=base_completed + skipped,
                    scan_seconds=time.monotonic() - scan_started,
                    dependency_check_ms=dependency_check_ms,
                    parse_ms=parse_ms,
                    stat_ms=stat_prewarm_ms,
                    unique_dependencies=len(stat_cache))
                last_snapshot = time.monotonic()
        object_check_wall_ms = (time.perf_counter() - object_check_started) * 1000.0
        object_check_overhead_ms = max(0.0, object_check_wall_ms - dependency_check_ms)
        progress.subphase_end(
            "scan.object_freshness_checks", object_check_phase_started,
            object_count=scanned, dependency_check_sum_ms=round(dependency_check_ms, 3),
            event_and_loop_overhead_ms=round(object_check_overhead_ms, 3),
            stale_count=len(stale), skipped_count=skipped)
        progress.record_cache_invalidations(invalidation_rows)
        sorted_checks = sorted(dependency_check_rows, key=lambda row: row[1], reverse=True)
        progress.set(dependency_prepass_ms=round(dependency_prepass_ms, 3),
                     dependency_index_load_ms=round(dep_index_load_ms, 3),
                     dependency_index_save_ms=round(index_save_ms, 3),
                     dependency_path_and_fanout_ms=round(
                         dependency_path_and_fanout_ms, 3),
                     dependency_path_normalization_ms=round(
                         dependency_path_normalization_ms, 3),
                     external_dependency_classification_ms=round(
                         external_dependency_classification_ms, 3),
                     unique_dependency_metadata=len(dependency_metadata),
                     dependency_prepass_other_ms=round(
                         dependency_prepass_other_ms, 3),
                     stat_prewarm_ms=round(stat_prewarm_ms, 3),
                     unique_stat_targets=len(stat_targets),
                     unique_dependency_token_stat_checks=len(
                         dependency_stats_by_token),
                     object_check_wall_ms=round(object_check_wall_ms, 3),
                     object_check_overhead_ms=round(object_check_overhead_ms, 3),
                     dependency_check_count=len(dependency_check_rows),
                     dependency_check_min_ms=round(min(
                         (row[1] for row in dependency_check_rows), default=0.0), 3),
                     dependency_check_max_ms=round(
                         sorted_checks[0][1] if sorted_checks else 0.0, 3),
                     dependency_check_avg_ms=round(
                         dependency_check_ms / len(dependency_check_rows), 3)
                         if dependency_check_rows else 0.0,
                     dependency_check_slowest=[
                         {"path": path, "milliseconds": round(duration, 3)}
                         for path, duration in sorted_checks[:10]])
        scan_seconds = round(time.monotonic() - scan_started, 3)
        stat_ms = stat_prewarm_ms
        if not quiet:
            progress.bulk_file_events(scan_rows)
            scan_rows = []
            progress.scan_snapshot(
                scanned=scanned, skipped=base_skipped + skipped,
                stale=len(stale), completed=base_completed + skipped,
                scan_seconds=scan_seconds,
                dependency_check_ms=dependency_check_ms, parse_ms=parse_ms,
                stat_ms=stat_ms, unique_dependencies=len(stat_cache))
        return {"stale": stale, "rows": scan_rows, "scanned": scanned,
                "skipped": skipped, "scan_seconds": scan_seconds,
                "dependency_check_ms": dependency_check_ms,
                "parse_ms": parse_ms, "stat_ms": stat_ms,
                "unique_dependencies": len(stat_cache),
                "header_fanout": dict(header_counts),
                "stale_changed_header_dependencies":
                    stale_changed_header_dependencies,
                "external_dependencies": sorted(external_dependencies)}

    identity_dir = out_root / "identity"
    identity_path = identity_dir / IDENTITY_HEADER
    published = read_json(current_path) if current_path.is_file() else {}
    changed_paths = set()
    if change_report:
        for key in ("changed", "added"):
            changed_paths.update(normalized(path)
                                 for path in change_report.get(key, []))
    changed_entries = [entry for entry in entries
                       if normalized(entry[0]["path"]) in changed_paths
                       and str(entry[0]["path"]).endswith(".cpp")]
    changed_cpp_paths = {
        normalized(entry[0]["path"]) for entry in changed_entries}
    preflight_handled: set[str] = set()
    preflight_recorded_paths: set[str] = set()
    source_only_preflight = source_only_preflight_eligible(
        change_report, changed_cpp_paths)
    preflight_seconds = 0.0
    marker_verified_object_names: set[str] | None = None

    def next_generation() -> int:
        existing = [int(path.name.split("-")[-1])
                    for path in out_root.glob("generation-*")
                    if path.name.split("-")[-1].isdigit()]
        return (max(existing) + 1) if existing else 1

    published_generation = int(published.get("generation") or 0)
    published_dll_value = str(published.get("dll") or "")
    published_dll = Path(published_dll_value)
    if published_dll_value and not published_dll.is_absolute():
        published_dll = ROOT / published_dll

    def link_inputs_unchanged() -> bool:
        try:
            publish_stamp = published_dll.stat().st_mtime_ns
        except OSError:
            return False
        for path in (ROOT / "src" / "glad.c",
                     ROOT / "external/manifold-prebuilt/lib/libmanifold.a",
                     Path(cxx)):
            try:
                if path.is_file() and path.stat().st_mtime_ns > publish_stamp:
                    return False
            except OSError:
                return False
        return True

    def finish_no_op(*, scan_seconds: float, skipped: int, parse_ms: float,
                     stat_ms: float, unique_dependencies: int,
                     external_dependencies: list[str],
                     write_marker: bool) -> int:
        progress.scan_snapshot(
            scanned=len(entries), skipped=skipped, stale=0,
            completed=skipped, scan_seconds=scan_seconds,
            dependency_check_ms=parse_ms + stat_ms,
            parse_ms=parse_ms, stat_ms=stat_ms,
            unique_dependencies=unique_dependencies)
        if write_marker:
            write_cache_marker(
                object_dir, revision=revision, generation=generation,
                flags_hash=flags_hash, link_identity=link_identity,
                compiler_stamp=compiler_stamp,
                code_hash=str(published.get("code_hash") or ""),
                objects=objects, external_dependencies=external_dependencies)
        total_seconds = round(time.monotonic() - progress.started_monotonic, 3)
        worker_seconds = round(time.monotonic() - worker_entry_started, 3)
        progress.set_phase("no_op", no_op=True, generation=generation)
        progress.finish(
            "ok", compile_s=0.0, link_s=0.0, publish_s=0.0,
            total_s=total_seconds, worker_total_s=worker_seconds,
            no_op=True, generation=generation,
            object_scan_s=scan_seconds,
            dependency_check_ms=round(parse_ms + stat_ms, 3),
            scan_parse_ms=round(parse_ms, 3), scan_stat_ms=round(stat_ms, 3),
            scan_unique_dependencies=unique_dependencies,
            build_cause="no_op",
            phase="no_op")
        write_last_attempt(
            "ok", "no_op", no_op=True, generation=generation,
            dll=str(published.get("dll") or ""),
            code_hash=str(published.get("code_hash") or ""),
            total_seconds=total_seconds, worker_total_seconds=worker_seconds,
            worker_started_utc=worker_entry_utc,
            object_scan_seconds=scan_seconds, skipped=skipped,
            build_cause="no_op")
        emit_result({"status": "ok", "no_op": True,
                     "generation": generation, "revision": revision,
                     "build_attempt_id": attempt_id,
                     "object_scan_seconds": scan_seconds,
                     "total_seconds": total_seconds,
                     "worker_total_seconds": worker_seconds})
        safe_print(f"[GAME BUILD] no_op generation={generation} "
              f"revision={revision} skipped={skipped} "
              f"scan={scan_seconds}s worker={worker_seconds}s "
              f"total={total_seconds}s", flush=True)
        return 0

    candidate = bool(
        not args.force and not args.sources_file and not changed_entries
        and str(published.get("status") or "") == "ok"
        and str(published.get("revision") or "") == revision
        and published_generation > 0
        and str(published.get("build_mode") or "") == args.build_mode
        and (str(published.get("flags_identity") or "") == flags_hash
             or str(published.get("object_cache") or "") == object_cache_rel)
        and str(published.get("link_identity") or "") == link_identity
        and published_dll.is_file()
        and link_inputs_unchanged())

    probe_scan = None
    identity_header_changed = False
    if candidate:
        generation = published_generation
        progress.data["generation"] = generation
        if identity_matches(identity_path):
            marker_started = time.monotonic()
            progress.set_phase("object_cache_scan",
                               cache_candidates=len(entries),
                               scan_mode="complete_marker")
            try:
                marker = read_json(object_dir / "complete.json")
            except (OSError, json.JSONDecodeError):
                marker = {}
            if cache_marker_valid(
                    marker, object_dir, objects, published, revision,
                    flags_hash, link_identity, compiler_stamp, args.pch):
                fast_seconds = round(time.monotonic() - marker_started, 3)
                return finish_no_op(
                    scan_seconds=fast_seconds, skipped=len(entries),
                    parse_ms=0.0, stat_ms=fast_seconds * 1000.0,
                    unique_dependencies=len(marker.get("external_dependencies") or []),
                    external_dependencies=[], write_marker=False)
        identity_header_changed = write_identity_if_changed(identity_path)
        if not identity_header_changed:
            progress.set_phase("object_cache_scan",
                               cache_candidates=len(entries),
                               scan_mode="dependency_probe")
            probe_scan = scan_entries(entries, handled=set(), quiet=True)
            if not probe_scan["stale"]:
                progress.bulk_file_events(probe_scan["rows"])
                return finish_no_op(
                    scan_seconds=probe_scan["scan_seconds"],
                    skipped=probe_scan["skipped"],
                    parse_ms=probe_scan["parse_ms"],
                    stat_ms=probe_scan["stat_ms"],
                    unique_dependencies=probe_scan["unique_dependencies"],
                    external_dependencies=probe_scan["external_dependencies"],
                    write_marker=True)

    generation = args.generation if args.generation > 0 else next_generation()
    progress.data["generation"] = generation
    progress.set(total=len(sources) + 1, generated_compile_units=1)
    identity_header_changed = (write_identity_if_changed(identity_path)
                               or identity_header_changed)
    generation_dir = out_root / f"generation-{generation}"
    generation_dir.mkdir(parents=True, exist_ok=True)
    dll_path = generation_dir / f"game-g{generation}.dll"
    staging = generation_dir / f"game-g{generation}.build.dll"

    progress.set_phase("identity_provider_source_generation")
    identity_source_started = progress.subphase_start(
        "identity.provider_source_generation")
    identity_provider_source = generation_dir / IDENTITY_PROVIDER_SOURCE
    identity_provider_contents = identity_provider_text(generation, revision)
    identity_provider_source.write_text(identity_provider_contents,
                                        encoding="utf-8")
    progress.subphase_end(
        "identity.provider_source_generation", identity_source_started,
        generated_source=str(identity_provider_source.relative_to(ROOT)),
        source_bytes=len(identity_provider_contents.encode("utf-8")),
        generation=generation, revision=revision)
    identity_provider_object = generation_dir / "module-identity-provider.o"
    identity_provider_dep = generation_dir / "module-identity-provider.d"
    identity_provider_entry = (
        {"path": str(identity_provider_source),
         "sha256": hashlib.sha256(
             identity_provider_contents.encode("utf-8")).hexdigest()},
        identity_provider_object,
        identity_provider_dep,
    )
    identity_compiled = False
    identity_provider_compile_ms = 0.0

    def last_identity_compile_ms() -> float:
        events = progress.data.get("file_events") or []
        for row in reversed(events):
            if row.get("path") == str(identity_provider_source):
                return float(row.get("compile_duration_ms") or 0.0)
        return 0.0

    if source_only_preflight:
        # Keep the fast source-only cache-marker path: these directly changed
        # TUs can be validated before reusing the unchanged object set.
        to_build = [entry for entry in changed_entries
                    if args.force or not object_inputs_current(entry[1], entry[2])
                    or dep_is_stale(
                        entry[1], entry[2],
                        use_pch=source_uses_pch(entry[0]["path"], args.pch))]
        progress.set_phase("changed_source_preflight",
                           preflight_candidates=len(to_build))
        preflight_started = time.monotonic()
        if to_build:
            # Overlap the tiny generated identity TU with the changed source
            # compile in one bounded batch instead of serializing a second
            # compiler startup after the scan.
            preflight_recorded_paths = {
                normalized(item["path"]) for item, _obj, _dep in to_build}
            preflight_batch = [*to_build, identity_provider_entry]
            run_compile_batch(preflight_batch, len(preflight_batch))
            identity_compiled = True
            identity_provider_compile_ms = last_identity_compile_ms()
            progress.record_overlapped_subphase(
                "compile.module_identity_provider",
                identity_provider_compile_ms,
                generated_source=str(identity_provider_source.relative_to(ROOT)),
                generated_object=str(identity_provider_object.relative_to(ROOT)),
                outcome="failed" if failures else "ok",
                overlapped_with="changed_source_preflight")
            preflight_handled = {
                normalized(item["path"]) for item, obj, dep in to_build
                if not dep_is_stale(
                        obj, dep,
                        use_pch=source_uses_pch(item["path"], args.pch))}
        preflight_seconds = round(time.monotonic() - preflight_started, 3)
        if failures:
            failure = failures[0]
            message = (f"changed-source preflight failed: {failure['path']} "
                       f"in {preflight_seconds}s")
            progress.log(f"[GAME BUILD] {message}")
            progress.log(failure["output"])
            progress.finish(
                "compile_failed", compile_s=preflight_seconds,
                changed_source_preflight_s=preflight_seconds,
                failed=len(failures), failed_phase="changed_source_preflight",
                errors=[{"path": item["path"], "output": item["output"][:2000]}
                        for item in failures[:args.max_errors]],
                phase="compile_failed")
            write_last_attempt(
                "failed", "changed_source_preflight", error=message,
                errors=[{"path": item["path"], "output": item["output"][:2000]}
                        for item in failures[:args.max_errors]],
                preflight_seconds=preflight_seconds)
            emit_result({"status": "failed",
                         "phase": "changed_source_preflight",
                         "error": message,
                         "build_attempt_id": attempt_id,
                         "revision": revision,
                         "paths": [failure["path"]]})
            safe_print(message, file=sys.stderr, flush=True)
            return 1
        stop_event.clear()
    # Mixed source/header changes must discover header dependents before
    # compiling. Put directly changed TUs and stale header dependents into the
    # same bounded compile wave to avoid a serial compile barrier. Hard GCC
    # diagnostics cancel the wave immediately.

    if probe_scan is None:
        progress.set_phase("object_cache_scan", cache_candidates=len(entries))
    if probe_scan is not None:
        scan = probe_scan
        stale = list(scan["stale"])
        rows = scan["rows"]
        if identity_header_changed:
            identity_paths = {normalized(path) for path in IDENTITY_SOURCE_PATHS}
            stale.extend(entry for entry in entries
                         if normalized(entry[0]["path"]) in identity_paths
                         and entry not in stale)
            rows = [row for row in rows
                    if normalized(row["path"]) not in identity_paths]
        for row in rows:
            row["generation"] = generation
        progress.bulk_file_events(rows)
        completed = (int(progress.data.get("completed") or 0)
                     + len(rows))
        progress.scan_snapshot(
            scanned=scan["scanned"], skipped=len(rows), stale=len(stale),
            completed=completed, scan_seconds=scan["scan_seconds"],
            dependency_check_ms=scan["dependency_check_ms"],
            parse_ms=scan["parse_ms"], stat_ms=scan["stat_ms"],
            unique_dependencies=scan["unique_dependencies"])
        dependency_scan_seconds = scan["scan_seconds"]
        dependency_check_ms = scan["dependency_check_ms"]
        scan_parse_ms = scan["parse_ms"]
        scan_stat_ms = scan["stat_ms"]
        scan_unique_dependencies = scan["unique_dependencies"]
    else:
        scan = None
        source_only_paths = source_only_changed_paths(change_report)
        current_changed_paths = {
            normalized(item["path"]) for item, _obj, _dep in changed_entries
        }
        object_paths_by_source = {
            normalized(item["path"]): obj for item, obj, _dep in entries
        }
        source_only_scan_started = time.perf_counter()
        if (source_only_paths == current_changed_paths
                and not args.force and not args.sources_file
                and not identity_header_changed
                and len(object_paths_by_source) == len(entries)):
            fresh_changed_paths = set(preflight_handled)
            for item, obj, dep in changed_entries:
                source_path = normalized(item["path"])
                if (source_path not in fresh_changed_paths
                        and not dep_is_stale(
                            obj, dep,
                            use_pch=source_uses_pch(
                                item["path"], args.pch))):
                    fresh_changed_paths.add(source_path)
            marker_path = object_dir / "complete.json"
            try:
                marker = read_json(marker_path)
            except (OSError, json.JSONDecodeError):
                marker = {}
            marker_phase_started = progress.subphase_start(
                "scan.source_only_cache_marker",
                cache_candidates=len(entries),
                changed_source_count=len(current_changed_paths))
            marker_valid = source_only_cache_marker_valid(
                change_report, revision, current_changed_paths,
                fresh_changed_paths, object_paths_by_source, object_dir,
                marker, published, object_cache_rel, flags_hash,
                link_identity, compiler_stamp, args.pch)
            marker_validation_ms = progress.subphase_end(
                "scan.source_only_cache_marker", marker_phase_started,
                outcome="reused" if marker_valid else "fallback_full_scan")
            if marker_valid:
                marker_verified_object_names = set(marker.get("objects") or {})
                progress.set_phase(
                    "object_cache_scan", cache_candidates=len(entries),
                    scan_mode="source_only_complete_marker")
                base_completed = int(progress.data.get("completed") or 0)
                base_skipped = int(progress.data.get("skipped") or 0)
                now_utc = utc_now()
                now_ms = round(
                    (time.monotonic() - progress.started_monotonic) * 1000.0,
                    3)
                skip_rows = [
                    cache_skipped_translation_unit(
                        source_path=normalized(item["path"]),
                        object_path=str(obj),
                        dependency_check_ms=0.0,
                        check_started_utc=now_utc, check_ended_utc=now_utc,
                        started_elapsed_ms=now_ms,
                        ended_elapsed_ms=now_ms,
                        build_attempt_id=attempt_id,
                        source_generation=attempt_context.get(
                            "source_generation"),
                        generation=generation, revision=revision)
                    for item, obj, _dep in entries
                    if normalized(item["path"]) not in preflight_recorded_paths
                ]
                progress.bulk_file_events(skip_rows)
                skipped = len(skip_rows)
                scan_seconds = time.perf_counter() - source_only_scan_started
                external_dependencies = marker.get(
                    "external_dependencies") or []
                if not isinstance(external_dependencies, list):
                    external_dependencies = []
                progress.scan_snapshot(
                    scanned=len(entries), skipped=base_skipped + skipped,
                    stale=0, completed=base_completed + skipped,
                    scan_seconds=scan_seconds,
                    dependency_check_ms=0.0, parse_ms=0.0,
                    stat_ms=marker_validation_ms,
                    unique_dependencies=len(external_dependencies),
                    scan_mode="source_only_complete_marker",
                    cache_marker_reused_count=skipped)
                scan = {
                    "stale": [], "rows": skip_rows,
                    "scanned": len(entries), "skipped": skipped,
                    "scan_seconds": scan_seconds,
                    "dependency_check_ms": 0.0, "parse_ms": 0.0,
                    "stat_ms": marker_validation_ms,
                    "unique_dependencies": len(external_dependencies),
                    "header_fanout": {},
                    "external_dependencies": external_dependencies,
                }
        if scan is None:
            scan = scan_entries(entries, handled=preflight_handled,
                                quiet=False)
        stale = scan["stale"]
        dependency_scan_seconds = scan["scan_seconds"]
        dependency_check_ms = scan["dependency_check_ms"]
        scan_parse_ms = scan["parse_ms"]
        scan_stat_ms = scan["stat_ms"]
        scan_unique_dependencies = scan["unique_dependencies"]

    header_fanout = scan.get("header_fanout", {})
    # The scan's depfiles describe the previous objects. Preserve all matching
    # changed headers so the report can separate shared from exclusive work.
    progress.header_cost_dependencies = scan.get("stale_changed_header_dependencies")
    changed_headers = []
    if change_report:
        changed_headers = [
            normalized(path) for path in
            (change_report.get("changed_headers") or []) +
            (change_report.get("added_headers") or [])]
    changed_header_fanout = {
        path: int(header_fanout.get(path, 0)) for path in changed_headers}
    changed_sources = []
    if change_report:
        changed_sources = [
            normalized(path) for path in
            (change_report.get("changed") or []) +
            (change_report.get("added") or [])
            if str(path).endswith(".cpp")]
    if changed_headers and changed_sources:
        build_cause = "mixed"
    elif changed_headers:
        build_cause = "header_fanout"
    elif changed_sources:
        build_cause = "changed_sources"
    elif identity_header_changed:
        build_cause = "identity"
    else:
        build_cause = "rebuild"
    fanout_top = [
        {"path": path, "dependents": count}
        for path, count in sorted(
            header_fanout.items(), key=lambda item: (-item[1], item[0]))[:20]]

    work = [entry for entry in stale
            if normalized(entry[0]["path"]) not in preflight_handled]
    priority_started = progress.subphase_start(
        "compile.changed_header_priority",
        stale_candidate_count=len(work),
        changed_header_count=len(changed_header_paths))
    work, compile_priority = prioritize_changed_header_dependents(
        work,
        scan.get("stale_changed_header_dependencies", {}),
        set(changed_header_paths.values()),
        set(changed_sources))
    compile_priority["ordering_ms"] = round(
        (time.perf_counter() - priority_started) * 1000.0, 3)
    progress.subphase_end(
        "compile.changed_header_priority", priority_started,
        **compile_priority)
    progress.set_phase("vendor_compile",
                       dependency_scan_seconds=dependency_scan_seconds,
                       object_scan_s=dependency_scan_seconds,
                       dependency_check_ms=round(dependency_check_ms, 3),
                       scan_parse_ms=round(scan_parse_ms, 3),
                       scan_stat_ms=round(scan_stat_ms, 3),
                       scan_unique_dependencies=scan_unique_dependencies,
                       pending_compile_count=len(work) + 1,
                       identity_provider_pending=1,
                        compile_priority=compile_priority,
                       changed_source_preflight_s=preflight_seconds)

    # Transitional diagnostic link input: the game DLL calls GLAD directly
    # today. Build the resident C dispatcher into the candidate so the whole-game
    # link can be measured; this is not a cutover-safe render boundary and is
    # replaced by CAP_RENDER before cutover.
    vendor_objects: list[Path] = [identity_provider_object]
    if rocketsim_dependency is not None:
        vendor_objects.append(Path(rocketsim_dependency["library"]))
    if rl_physics_target is not None:
        vendor_objects.append(ROOT / rl_physics_target["core_archive"])
    if rl_rocketgpu_target is not None:
        vendor_objects.append(ROOT / rl_rocketgpu_target["archive"])
    if rocketgpu_dependency is not None:
        vendor_objects.append(Path(rocketgpu_dependency["library"]))
    vendor_dir = out_root / "vendor"
    vendor_dir.mkdir(parents=True, exist_ok=True)
    glad_source = SOURCE_ROOT / "src" / "glad.c"
    glad_object = vendor_dir / "glad.o"
    vendor_compile_seconds = 0.0
    if glad_source.is_file() and (
            not glad_object.is_file() or
            glad_source.stat().st_mtime > glad_object.stat().st_mtime):
        progress.log("[VENDOR] compiling src/glad.c for diagnostic link")
        vendor_started = time.monotonic()
        result = run_build_tool(
            ["gcc", "-O2", "-g", "-c", "src/glad.c", "-o", str(glad_object),
             "-Iinclude", "-Isrc"],
            cwd=str(SOURCE_ROOT), stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT, text=True)
        if result.returncode != 0:
            output = result.stdout or "glad compile failed"
            message = "vendor glad compile failed"
            progress.log(output)
            progress.finish("vendor_compile_failed",
                            failed_phase="vendor_compile",
                            error=message, errors=[output[:2000]],
                            phase="vendor_compile_failed")
            write_last_attempt("failed", "vendor_compile", error=message,
                               errors=[output[:2000]])
            emit_result({"status": "failed", "phase": "vendor_compile",
                         "error": message, "build_attempt_id": attempt_id,
                         "revision": revision})
            safe_print(f"[GAME BUILD] {message}", file=sys.stderr, flush=True)
            return 1
        vendor_compile_seconds = round(time.monotonic() - vendor_started, 3)
    if glad_object.is_file():
        vendor_objects.append(glad_object)
    progress.set_phase(
        "compile", vendor_compile_seconds=vendor_compile_seconds,
        pending=len(work) + 1, total=len(sources) + 1,
        generated_compile_units=1,
        identity_provider_source=str(identity_provider_source.relative_to(ROOT)))

    compile_start = time.monotonic()
    if not identity_compiled:
        identity_compile_started = progress.subphase_start(
            "compile.module_identity_provider",
            generated_source=str(identity_provider_source.relative_to(ROOT)))
        if work:
            # Overlap the generated identity TU with stale dependency work in
            # one bounded batch instead of serializing an extra compiler start.
            combined = [identity_provider_entry, *work]
            run_compile_batch(combined, len(combined))
            identity_provider_compile_ms = last_identity_compile_ms()
            progress.record_overlapped_subphase(
                "compile.module_identity_provider",
                identity_provider_compile_ms,
                generated_source=str(identity_provider_source.relative_to(ROOT)),
                generated_object=str(identity_provider_object.relative_to(ROOT)),
                outcome="failed" if failures else "ok",
                overlapped_with="compile")
            work = []
        else:
            run_compile_batch([identity_provider_entry], 1)
            identity_provider_compile_ms = progress.subphase_end(
                "compile.module_identity_provider", identity_compile_started,
                generated_source=str(identity_provider_source.relative_to(ROOT)),
                generated_object=str(identity_provider_object.relative_to(ROOT)),
                outcome="failed" if failures else "ok")
        identity_compiled = True
    if work and not failures:
        stop_event.clear()
        run_compile_batch(work, len(work))
    compile_seconds = round(preflight_seconds + time.monotonic() - compile_start, 3)

    if failures:
        message = (f"compile failed: {len(failures)} file(s) in {compile_seconds}s")
        for failure in failures[:args.max_errors]:
            progress.log(f"[GAME BUILD] FAILED {failure['path']}")
            progress.log(failure["output"])
        progress.finish(
            "compile_failed", compile_s=compile_seconds,
            failed=len(failures), failed_phase="compile",
            errors=[{"path": item["path"], "output": item["output"][:2000]}
                    for item in failures[:args.max_errors]],
            phase="compile_failed")
        write_last_attempt(
            "failed", "compile", error=message,
            errors=[{"path": item["path"], "output": item["output"][:2000]}
                    for item in failures[:args.max_errors]],
            compile_seconds=compile_seconds)
        emit_result({"status": "failed", "phase": "compile", "error": message,
                     "build_attempt_id": attempt_id, "revision": revision,
                     "paths": [failure["path"] for failure in failures[:args.max_errors]]})
        safe_print(message, file=sys.stderr, flush=True)
        return 1

    link_verify_started = progress.subphase_start("link.input_verify")
    if marker_verified_object_names is not None:
        # The source-only marker just proved exact size+mtime for every
        # unchanged published object; those objects were COFF-verified when
        # published. Verify only new/changed objects (plus the generated
        # identity object) instead of re-opening all ~796 files.
        changed_source_objects = [
            obj for obj in objects
            if obj.name not in marker_verified_object_names
        ]
        verified_reused = len(objects) - len(changed_source_objects)
        verify_objects = [*changed_source_objects, identity_provider_object]
        progress.set(link_input_verify_mode="marker_verified_unchanged",
                     link_input_verify_reused=verified_reused,
                     link_input_verify_checked=len(verify_objects))
    else:
        verify_objects = list(objects)
        verified_reused = 0
        progress.set(link_input_verify_mode="full")
    link_input_problems = verify_link_object_inputs(verify_objects)
    progress.subphase_end("link.input_verify", link_verify_started,
                          object_count=len(verify_objects),
                          reused_object_count=verified_reused,
                          mode=("marker_verified_unchanged"
                                if marker_verified_object_names is not None
                                else "full"),
                          problem_count=len(link_input_problems))
    if link_input_problems:
        message = ("object link input invalid: " +
                   "; ".join(link_input_problems[:5]))
        progress.log(f"[GAME BUILD] {message}")
        progress.finish("object_verify_failed", compile_s=compile_seconds,
                        failed_phase="object_verify", error=message,
                        errors=link_input_problems[:20],
                        phase="object_verify_failed")
        write_last_attempt("failed", "object_verify", error=message,
                           errors=link_input_problems[:20],
                           compile_seconds=compile_seconds)
        return 1

    progress.set_phase("link", compile_s=compile_seconds)
    response = generation_dir / "link.rsp"
    link_lines = [path.as_posix() for path in objects]
    link_lines.extend(path.as_posix() for path in vendor_objects)
    link_lines.append((ROOT / "external/manifold-prebuilt/lib/libmanifold.a").as_posix())
    link_lines.append(f"-L{Path(glfw_lib_dir).as_posix()}")
    link_lines.extend(LINK_LIBS)
    link_prepare_started = progress.subphase_start("link.response_file_prepare")
    response.write_text("\n".join(link_lines) + "\n", encoding="utf-8")
    object_input_bytes = 0
    for path in objects:
        try:
            object_input_bytes += path.stat().st_size
        except OSError:
            pass
    extra_object_input_bytes = 0
    for path in vendor_objects:
        try:
            extra_object_input_bytes += path.stat().st_size
        except OSError:
            pass
    progress.subphase_end("link.response_file_prepare", link_prepare_started,
                          response_file_bytes=response.stat().st_size,
                          object_input_count=len(objects),
                          extra_object_input_count=len(vendor_objects),
                          total_object_input_count=(len(objects) +
                                                    len(vendor_objects)),
                          identity_provider_object=(
                              str((generation_dir / "module-identity-provider.o")
                                  .relative_to(ROOT))),
                          linker_argument_count=len(link_lines),
                          object_input_bytes=object_input_bytes,
                          extra_object_input_bytes=extra_object_input_bytes,
                          total_object_input_bytes=(object_input_bytes +
                                                    extra_object_input_bytes))

    link_map = generation_dir / f"game-g{generation}.map"
    link_command = [cxx]
    if args.linker == "lld":
        link_command.extend(["-fuse-ld=lld", f"-B{linker_path.parent}"])
    link_command.extend(["-shared", "-o", str(staging), "-Wl,-Map=" + str(link_map),
                         "@" + str(response)])
    if os.path.isfile(staging):
        os.remove(staging)
    link_start = time.monotonic()
    link_command_started = progress.subphase_start(
        f"link.{args.linker}_linker", linker=str(linker_path),
        object_input_count=len(objects),
        linker_argument_count=len(link_lines),
        response_file=str(response.relative_to(ROOT)))
    link_timeout = _link_timeout_seconds()
    link_result = _run_link_tool(link_command, timeout=link_timeout, cwd=str(ROOT),
                                 stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                 text=True, creationflags=compiler_creationflags)
    link_seconds = round(time.monotonic() - link_start, 3)
    progress.subphase_end(f"link.{args.linker}_linker", link_command_started,
                          outcome="ok" if link_result.returncode == 0 else "failed",
                          exit_code=link_result.returncode,
                          staged_dll_bytes=(staging.stat().st_size
                                            if staging.is_file() else 0))
    if link_result.returncode != 0:
        output = link_result.stdout or ""
        message = (f"link timed out after {link_timeout}s" if link_result.returncode == 124
                   else f"link failed in {link_seconds}s")
        progress.log(f"[GAME BUILD] {message}")
        progress.log(output)
        progress.finish("link_failed", compile_s=compile_seconds,
                        link_s=link_seconds,
                        failed_phase="link", error=message,
                        errors=[output[-4000:]], phase="link_failed")
        write_last_attempt("failed", "link", error=message,
                           errors=[output[-4000:]],
                           compile_seconds=compile_seconds,
                           link_seconds=link_seconds)
        emit_result({"status": "failed", "phase": "link", "error": message,
                     "build_attempt_id": attempt_id, "revision": revision})
        safe_print(f"[GAME BUILD] {message}; see {progress.log_path}",
              file=sys.stderr, flush=True)
        return link_result.returncode or 1

    progress.set_phase("coherence_validation")
    validation_started = time.monotonic()
    final_errors = verify_coherent(SOURCE_ROOT, sources)
    if final_errors:
        message = f"coherence rejected: {final_errors[0]}"
        for error in final_errors:
            progress.log(f"[GAME BUILD] coherence rejected: {error}")
        try:
            staging.unlink()
        except OSError:
            pass
        progress.finish("coherence_failed", compile_s=compile_seconds,
                        link_s=link_seconds,
                        validation_seconds=round(time.monotonic() - validation_started, 3),
                        failed_phase="coherence_validation", error=message,
                        errors=final_errors[:20])
        write_last_attempt("failed", "coherence_validation", error=message,
                           errors=final_errors[:20],
                           compile_seconds=compile_seconds,
                           link_seconds=link_seconds)
        emit_result({"status": "failed", "phase": "coherence_validation",
                     "error": message, "build_attempt_id": attempt_id,
                     "revision": revision, "paths": final_errors[:20]})
        safe_print(f"[GAME BUILD] {message}", file=sys.stderr, flush=True)
        return 2

    live_drift = live_source_drift(
        ROOT, sources, manifest.get("headers", []))
    if live_drift:
        # Snapshot publish policy: the compiled snapshot is coherent and is
        # published. Saves that landed after the scan are not in this
        # generation; they are dirty in the live tree and the next batch picks
        # them up. A save can no longer interrupt or invalidate a build.
        for item in live_drift:
            progress.log(
                f"[GAME BUILD] snapshot publish: {item['path']} changed "
                f"during build; queued for the next batch")

    progress.set_phase("publish")
    publish_started = time.monotonic()
    publish_hash_started = progress.subphase_start("publish.rename_and_hash")
    try:
        os.replace(staging, dll_path)
        code_hash = sha256_file(dll_path)
    except OSError as error:
        progress.subphase_end("publish.rename_and_hash", publish_hash_started,
                              outcome="failed", error=str(error)[:300])
        message = f"publish failed: {error}"
        progress.finish("publish_failed", compile_s=compile_seconds,
                        link_s=link_seconds, failed_phase="publish",
                        error=message, errors=[message])
        write_last_attempt("failed", "publish", error=message,
                           compile_seconds=compile_seconds,
                           link_seconds=link_seconds)
        emit_result({"status": "failed", "phase": "publish", "error": message,
                     "build_attempt_id": attempt_id, "revision": revision})
        safe_print(f"[GAME BUILD] {message}", file=sys.stderr, flush=True)
        return 1
    progress.subphase_end("publish.rename_and_hash", publish_hash_started,
                          outcome="ok", dll_size_bytes=dll_path.stat().st_size)
    publish_seconds = round(time.monotonic() - publish_started, 3)
    total_seconds = round(time.monotonic() - progress.started_monotonic, 3)
    worker_seconds = round(time.monotonic() - worker_entry_started, 3)
    progress.data["worker_started_utc"] = worker_entry_utc
    current = {
        "status": "ok",
        "no_op": False,
        "build_attempt_id": attempt_id,
        "request_ids": list(attempt_context.get("request_ids") or []),
        "abi_version": ABI_VERSION,
        "generation": generation,
        "revision": revision,
        "code_hash": code_hash,
        "dll": str(dll_path.relative_to(ROOT)) if dll_path.is_relative_to(ROOT) else str(dll_path),
        "source_count": len(sources),
        "source_root": (str(SOURCE_ROOT.relative_to(ROOT))
                        if SOURCE_ROOT.is_relative_to(ROOT) else str(SOURCE_ROOT)),
        "compiled": progress.data["compiled"],
        "skipped": progress.data["skipped"],
        "build_mode": args.build_mode,
        "flags_identity": flags_hash,
        "link_identity": link_identity,
        "linker": args.linker,
        "linker_path": str(linker_path),
        "compiler_stamp": compiler_stamp,
        "dependencies": ({
            **({"rocketsim": rocketsim_dependency}
               if rocketsim_dependency is not None else {}),
            **({"rl_physics": rl_physics_target}
               if rl_physics_target is not None else {}),
            **({"rl_rocketgpu": rl_rocketgpu_target}
               if rl_rocketgpu_target is not None else {}),
            **({"rocketgpu": rocketgpu_dependency}
               if rocketgpu_dependency is not None else {}),
        }),
        "jobs": progress.data.get("jobs_peak", jobs),
        "jobs_initial": progress.data.get("jobs_initial", jobs),
        "jobs_final": progress.data.get("jobs_final", jobs),
        "jobs_peak": progress.data.get("jobs_peak", jobs),
        "worker_capacity_history": progress.data.get(
            "worker_capacity_history", []),
        "worker_resource_samples": progress.data.get(
            "worker_resource_samples", []),
        "priority": args.priority,
        "compile_seconds": compile_seconds,
        "link_seconds": link_seconds,
        "publish_seconds": publish_seconds,
        "object_scan_seconds": dependency_scan_seconds,
        "dependency_check_ms": round(dependency_check_ms, 3),
        "scan_parse_ms": round(scan_parse_ms, 3),
        "scan_stat_ms": round(scan_stat_ms, 3),
        "scan_unique_dependencies": scan_unique_dependencies,
        "build_cause": build_cause,
        "changed_sources": changed_sources,
        "published_from_snapshot": True,
        "snapshot_lags_live_tree": bool(live_drift),
        "pending_after_generation": live_drift,
        "changed_headers": changed_headers,
        "changed_header_fanout": changed_header_fanout,
        "compile_priority": compile_priority,
        "header_fanout_top": fanout_top,
        "identity_wrapper_count": (len(IDENTITY_SOURCE_PATHS)
                                   if identity_header_changed else 0),
        "generated_compile_units": 1,
        "identity_provider_source": str(
            identity_provider_source.relative_to(ROOT)),
        "identity_provider_object": str(
            identity_provider_object.relative_to(ROOT)),
        "identity_provider_compile_ms": identity_provider_compile_ms,
        "changed_source_preflight_seconds": preflight_seconds,
        "total_seconds": total_seconds,
        "worker_total_seconds": worker_seconds,
        "worker_started_utc": worker_entry_utc,
        "object_cache": object_cache_rel,
        "seeded_objects": seeded,
        "slowest_compiles": progress.data["slowest"],
        "generated_utc": utc_now(),
    }
    if change_report is not None:
        current["change_report"] = change_report
    current_write_started = progress.subphase_start("publish.current_metadata")
    write_json_atomic(current_path, current, retries=40, delay=0.05)
    progress.subphase_end("publish.current_metadata", current_write_started,
                          path=str(current_path.relative_to(ROOT)))
    generation_write_started = progress.subphase_start("publish.generation_metadata")
    write_json_atomic(generation_dir / "generation.json", current,
                      retries=40, delay=0.05)
    progress.subphase_end("publish.generation_metadata", generation_write_started,
                          path=str((generation_dir / "generation.json").relative_to(ROOT)))
    dependency_manifest_started = progress.subphase_start(
        "publish.external_dependency_manifest")
    # scan_entries already parsed the depfiles and classified their tokens.
    # Reuse that complete result instead of rereading all depfiles after link.
    external_dependencies = list(scan.get("external_dependencies") or ())
    progress.subphase_end("publish.external_dependency_manifest",
                          dependency_manifest_started,
                          dependency_count=len(external_dependencies),
                          depfile_count=len(entries),
                          source="object_cache_scan")
    cache_marker_started = progress.subphase_start("publish.cache_marker")
    write_cache_marker(
        object_dir, revision=revision, generation=generation,
        flags_hash=flags_hash, link_identity=link_identity,
        compiler_stamp=compiler_stamp, code_hash=code_hash,
        objects=objects,
        external_dependencies=external_dependencies)
    progress.subphase_end("publish.cache_marker", cache_marker_started,
                          object_count=len(objects),
                          dependency_count=len(external_dependencies))
    progress.finish("ok", compile_s=compile_seconds, link_s=link_seconds,
                    publish_s=publish_seconds, total_s=total_seconds,
                    worker_total_s=worker_seconds, no_op=False,
                    generation=generation,
                    object_scan_s=dependency_scan_seconds,
                    dependency_check_ms=round(dependency_check_ms, 3),
                    scan_parse_ms=round(scan_parse_ms, 3),
                    scan_stat_ms=round(scan_stat_ms, 3),
                    scan_unique_dependencies=scan_unique_dependencies,
                    build_cause=build_cause,
                    changed_headers=changed_headers,
                    changed_header_fanout=changed_header_fanout,
                    header_fanout_top=fanout_top,
                    changed_source_preflight_s=preflight_seconds,
                    pending_after_generation=len(live_drift),
                    phase="done")
    write_last_attempt(
        "ok", "done", no_op=False, generation=generation,
        dll=current["dll"], code_hash=code_hash,
        compile_seconds=compile_seconds, link_seconds=link_seconds,
        publish_seconds=publish_seconds, total_seconds=total_seconds,
        worker_total_seconds=worker_seconds,
        worker_started_utc=worker_entry_utc,
        object_scan_seconds=dependency_scan_seconds,
        dependency_check_ms=round(dependency_check_ms, 3),
        build_cause=build_cause,
        changed_headers=changed_headers,
        changed_header_fanout=changed_header_fanout,
        header_fanout_top=fanout_top,
        changed_source_preflight_seconds=preflight_seconds)
    emit_result({"status": "ok", "no_op": False, "generation": generation,
                 "revision": revision, "build_attempt_id": attempt_id,
                 "dll": current["dll"], "code_hash": code_hash,
                 "compiled": current["compiled"],
                 "skipped": current["skipped"],
                 "object_scan_seconds": dependency_scan_seconds,
                 "compile_seconds": compile_seconds,
                 "link_seconds": link_seconds,
                 "total_seconds": total_seconds,
                 "worker_total_seconds": worker_seconds,
                 "pending_after_generation": len(live_drift)})
    safe_print(f"[GAME BUILD] generation={generation} revision={revision} "
          f"compiled={current['compiled']} skipped={current['skipped']} "
          f"compile={compile_seconds}s link={link_seconds}s total={total_seconds}s "
          f"worker={worker_seconds}s dll={current['dll']}", flush=True)
    if live_drift:
        safe_print(f"[GAME BUILD] published from snapshot; {len(live_drift)} live "
              f"source(s) queued for the next batch: "
              + ", ".join(item["path"] for item in live_drift[:5]), flush=True)
    for entry in current["slowest_compiles"][:5]:
        safe_print(f"[GAME BUILD] slow {entry['seconds']:.2f}s {entry['path']}", flush=True)
    if change_report is not None:
        safe_print(f"[GAME BUILD] change {change_report.get('old_revision')} -> "
              f"{change_report.get('new_revision')} "
              f"added={len(change_report.get('added', []))} "
              f"removed={len(change_report.get('removed', []))} "
              f"changed={len(change_report.get('changed', []))} "
              f"headers={len(change_report.get('changed_headers', []))}", flush=True)
    return 0


def main(argv: list[str] | None = None) -> int:
    global SOURCE_ROOT
    parser = argparse.ArgumentParser(description="Whole-game candidate DLL builder")
    parser.add_argument("--manifest", default="build/source-manifest.json")
    parser.add_argument("--source-root", default="",
                        help="frozen source tree to compile (defaults to the repository root)")
    parser.add_argument("--sources-file", default="",
                        help="explicit probe source set (JSON list or {\"sources\": [...]})")
    parser.add_argument("--out", default="build/game")
    parser.add_argument("--generation", type=int, default=0)
    parser.add_argument("--build-mode", choices=("debug", "release"), default="debug")
    parser.add_argument("--linker", choices=("auto", "gnu", "lld"), default="auto",
                        help="linker for this candidate generation; auto prefers LLD and uses GNU ld if LLD is absent")
    parser.add_argument("--revision", default="", help="required manifest revision")
    parser.add_argument("--change-report", default="",
                        help="source diff report to attach to current/generation metadata")
    parser.add_argument("--attempt-context", default="",
                        help="dev-loop build attempt timing and annotation context")
    parser.add_argument("--jobs", type=int, default=0,
                        help="compile workers; 0 = RAM-aware auto (minimum 1, max 10)")
    parser.add_argument("--priority", choices=tuple(PRIORITY_CLASSES), default="high")
    parser.add_argument("--max-errors", type=int, default=20)
    parser.add_argument("--no-seed", action="store_true", help="do not reuse older generation objects")
    parser.add_argument("--no-probe-bridge", action="store_true",
                        help="explicit whole-game source set, not a probe bridge build")
    parser.add_argument("--no-pch", dest="pch", action="store_false", default=True)
    parser.add_argument("--force", action="store_true")
    parser.add_argument("--list", action="store_true")
    args = parser.parse_args(argv)
    if args.source_root:
        SOURCE_ROOT = Path(args.source_root).resolve()

    try:
        return build(args)
    except OSError as error:
        safe_print(f"[GAME BUILD] {error}", file=sys.stderr)
        return 4


if __name__ == "__main__":
    raise SystemExit(main())
